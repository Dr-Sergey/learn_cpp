# Run ML model inference from C++ with ONNX Runtime

**Category:** GPU and Heterogeneous Computing  
**Standard:** C++17 (ONNX Runtime 1.16+ C++ API)  
**Reference:** <https://onnxruntime.ai/docs/api/c/>  

---

## Topic Overview

Machine-learning models are usually trained in Python, but often *deployed* in C++: inside a game, a trading system, a camera pipeline, a desktop application, or a service where Python's startup time, memory use or GIL are unacceptable. The common route is to export the trained model to **ONNX** (Open Neural Network Exchange), a framework-neutral file format, and run it with an inference engine:

| Engine | Strengths |
| --- | --- |
| **ONNX Runtime** (Microsoft) | Runs ONNX models from PyTorch, TensorFlow and scikit-learn; pluggable *execution providers* for CPU, CUDA, TensorRT, DirectML, CoreML, OpenVINO |
| LibTorch | PyTorch's C++ API, for TorchScript or exported models; large dependency |
| TensorRT | Maximum performance on NVIDIA GPUs |
| OpenVINO | Intel CPUs, GPUs and NPUs |
| ggml / llama.cpp | Large language models on CPUs and consumer GPUs, with quantized weights |
| TensorFlow Lite / LiteRT | Mobile and embedded |

ONNX Runtime's C++ API is a thin header-only wrapper (`onnxruntime_cxx_api.h`) over its C API. The core objects:

| Object | Role |
| --- | --- |
| `Ort::Env` | Process-wide runtime state and logging. Create one and keep it alive |
| `Ort::SessionOptions` | Threads, graph optimization level, execution providers |
| `Ort::Session` | A loaded, optimized model. Thread-safe for concurrent `Run` calls |
| `Ort::Value` | A tensor: either wrapping your buffer, or allocated by the runtime |
| `Ort::MemoryInfo` | Where a tensor's memory lives (CPU, GPU) |

---

## Self-Assessment

### Q1: Load a model and run one inference

The example runs an image classifier that takes a `1x3x224x224` float tensor and returns `1x1000` scores, such as a ResNet exported from PyTorch:

<!-- compile: needs third-party library ONNX Runtime (onnxruntime_cxx_api.h) and a model file -->
```cpp
#include <onnxruntime_cxx_api.h>
#include <algorithm>
#include <array>
#include <iostream>
#include <vector>

int main() {
    Ort::Env env(ORT_LOGGING_LEVEL_WARNING, "classifier");
    Ort::SessionOptions options;
    options.SetIntraOpNumThreads(4);
    options.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);

#ifdef _WIN32
    Ort::Session session(env, L"resnet50.onnx", options);     // wide-character path on Windows
#else
    Ort::Session session(env, "resnet50.onnx", options);
#endif

    Ort::AllocatorWithDefaultOptions allocator;
    auto input_name  = session.GetInputNameAllocated(0, allocator);
    auto output_name = session.GetOutputNameAllocated(0, allocator);

    std::array<int64_t, 4> shape{1, 3, 224, 224};
    std::vector<float> pixels(1 * 3 * 224 * 224, 0.5f);       // preprocessed image data

    auto memory = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);
    Ort::Value input = Ort::Value::CreateTensor<float>(memory, pixels.data(), pixels.size(),
                                                       shape.data(), shape.size());   // no copy

    const char* inputs[]  = {input_name.get()};
    const char* outputs[] = {output_name.get()};
    auto results = session.Run(Ort::RunOptions{nullptr}, inputs, &input, 1, outputs, 1);

    const float* scores = results[0].GetTensorData<float>();
    auto best = std::max_element(scores, scores + 1000) - scores;
    std::cout << "predicted class " << best << " (score " << scores[best] << ")\n";
}
```

`CreateTensor` wraps your existing buffer, so the vector must stay alive while the tensor is used. The output tensor is allocated by the runtime and freed when `results` goes out of scope.

### Q2: Use a GPU and make inference fast in production

Execution providers are appended to the session options in order of preference. Operators the first provider cannot run fall back to the next, usually the CPU:

<!-- compile: needs third-party library ONNX Runtime built with CUDA -->
```cpp
#include <onnxruntime_cxx_api.h>

Ort::SessionOptions make_gpu_options() {
    Ort::SessionOptions options;
    OrtCUDAProviderOptions cuda{};
    cuda.device_id = 0;
    options.AppendExecutionProvider_CUDA(cuda);        // try the GPU first
    options.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
    return options;                                     // CPU remains the fallback
}
```

Beyond choosing hardware, the biggest wins are usually:

- **Batching.** Run several inputs per call (shape `Nx3x224x224`). Per-call overhead and GPU launch latency are amortized.
- **Reusing sessions.** Creating a session parses and optimizes the model, which can take seconds. Create sessions once at startup and share them between threads, since `Run` is thread-safe.
- **Avoiding copies.** Keep input tensors in preallocated buffers, and use I/O binding (`Ort::IoBinding`) to place inputs and outputs directly in GPU memory.
- **Quantization.** An INT8-quantized model is typically about 4 times smaller and often 2-4 times faster on CPUs, at a small accuracy cost that must be measured for your model.

### Q3: What usually goes wrong when moving a model from Python to C++?

Almost always the *preprocessing*, not the model:

- The C++ code resizes, crops or normalizes images slightly differently (bilinear vs bicubic, different mean and standard deviation, RGB vs BGR channel order, HWC vs CHW layout).
- Tokenization of text differs from the Python tokenizer.
- Inputs are `float64` where the model expects `float32`, or vice versa.

Treat the preprocessing as part of the model. Write a test that feeds the same raw input through the Python pipeline and the C++ pipeline and compares the tensors given to the model, and the outputs, within a tolerance. Where possible, export the preprocessing into the ONNX graph itself (resize and normalize operators), so both sides run identical code.

---

## Notes

- Link with the `onnxruntime` library and ship its shared library (and provider libraries such as `onnxruntime_providers_cuda`) next to the executable.
- `Ort::Env` must outlive all sessions. Creating it once as a global or a long-lived member avoids subtle shutdown-order crashes.
- Model inputs have names and shapes discoverable at run time (`GetInputTypeInfo`). Check them at startup instead of hard-coding them, so a re-exported model with different names fails clearly.
- For large language models on CPUs, llama.cpp with quantized GGUF weights is usually more practical than ONNX Runtime.
