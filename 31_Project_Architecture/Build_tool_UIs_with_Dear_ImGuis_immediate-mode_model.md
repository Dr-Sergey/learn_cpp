# Build tool UIs with Dear ImGui's immediate-mode model

**Category:** Project Architecture  
**Standard:** C++11 or later (Dear ImGui 1.9x)  
**Reference:** <https://github.com/ocornut/imgui/wiki>  

---

## Topic Overview

Most GUI toolkits are *retained mode*: you create widget objects once, keep them in a tree, and update them when your data changes. Dear ImGui is *immediate mode*: every frame, your code calls functions that both draw a widget and report its interaction, and the library keeps almost no state about your UI:

```cpp
// called every frame, e.g. 60 times per second
ImGui::Begin("Simulation");
ImGui::SliderFloat("speed", &params.speed, 0.0f, 10.0f);   // draws, and edits params.speed directly
if (ImGui::Button("Reset"))                                 // true on the frame it is clicked
    sim.reset();
ImGui::Text("particles: %d", sim.count());
ImGui::End();
```

There are no widget objects, no callbacks, and no synchronization between UI state and application state, because the UI *is* a function of the application state, re-run each frame. That makes it extremely fast to build developer tools, debug overlays, editors and profilers. It is the de facto standard for in-game tools and is used in many professional applications.

| | Retained mode (Qt, WinUI, GTK) | Immediate mode (Dear ImGui) |
| --- | --- | --- |
| Widget state | Objects you create and own | Your own variables, passed by pointer each frame |
| Updating the UI | Signals, bindings, invalidation | Automatic: the next frame shows the new state |
| Typical frame cost | Only changed parts repaint | Whole UI rebuilt each frame (cheap: microseconds to a few ms) |
| Styling, accessibility, native look | Strong | Limited by design |
| Best for | End-user applications | Tools, debugging UIs, embedded editors |

Dear ImGui does not create windows or talk to the GPU itself. *Backends* in its repository connect it to a platform (GLFW, SDL, Win32) and a renderer (OpenGL, Vulkan, DirectX, Metal).

---

## Self-Assessment

### Q1: Set up the frame loop with a platform and renderer backend

The skeleton is the same for every backend combination: initialize, then each frame start a new frame, build the UI, render:

<!-- compile: needs third-party libraries Dear ImGui, GLFW and OpenGL -->
```cpp
#include <GLFW/glfw3.h>
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

int main() {
    glfwInit();
    GLFWwindow* window = glfwCreateWindow(1280, 720, "Tool", nullptr, nullptr);
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);                                   // vsync

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 130");

    float speed = 1.0f;
    bool show_stats = true;
    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        ImGui::Begin("Controls");
        ImGui::SliderFloat("speed", &speed, 0.0f, 10.0f);
        ImGui::Checkbox("show stats", &show_stats);
        ImGui::End();
        if (show_stats) {
            ImGui::Begin("Stats", &show_stats);            // the close button clears show_stats
            ImGui::Text("%.1f FPS", ImGui::GetIO().Framerate);
            ImGui::End();
        }

        ImGui::Render();
        int w, h;
        glfwGetFramebufferSize(window, &w, &h);
        glViewport(0, 0, w, h);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
}
```

Dear ImGui is distributed as source files you add to your build (or through vcpkg and Conan, with the backends selected as features), not as a prebuilt library.

### Q2: Why do widgets with the same label conflict, and how do IDs work?

Because there are no widget objects, ImGui identifies each widget by an ID hashed from its label and the current ID stack. Two buttons labelled "Delete" in the same window share an ID, so clicking one activates both, or only the first. Two tools fix it:

<!-- compile: fragment: Dear ImGui ID handling -->
```cpp
for (int i = 0; i < static_cast<int>(items.size()); ++i) {
    ImGui::PushID(i);                         // scope: IDs below are unique per item
    ImGui::Text("%s", items[i].name.c_str());
    ImGui::SameLine();
    if (ImGui::Button("Delete")) remove_index = i;
    ImGui::PopID();
}

ImGui::Button("Save##toolbar");               // visible text "Save", ID includes "##toolbar"
ImGui::Button("Save##menu");                  // another "Save" button, distinct ID
```

Everything after `##` is part of the ID but not shown. `###` makes *only* the part after it the ID, which keeps a window's identity stable while its title changes ("Progress 45%###progress").

### Q3: How should application code be structured around an immediate-mode UI?

Keep UI functions as thin views over your state:

- **State lives in your structs**, not in the UI. Widgets take pointers to it, so the UI code is just "show and edit this state".
- **One function per panel** (`draw_inspector(Scene&)`, `draw_profiler(const Stats&)`), called each frame. They are easy to add, remove or reorder.
- **Commands, not logic, in UI code.** `if (ImGui::Button("Export")) commands.push(Export{path});`. The application processes the commands outside the UI code, which keeps rendering fast and makes actions testable and undoable.
- **Do not hold locks while drawing.** If the state is updated by other threads, copy a snapshot for the UI each frame.

This is close to the "view as a function of state" model of web frameworks like React, and it is why ImGui code tends to stay small even as tools grow.

---

## Notes

- ImGui's frame cost is usually small (well under a millisecond for typical tools), but rendering large tables or plots every frame adds up. Use `ImGuiListClipper` to draw only visible rows.
- The `docking` branch adds dockable windows and multi-viewport support (dragging windows outside the main window). Most tool projects use it.
- ImPlot and imgui-node-editor are popular extensions for plotting and node graphs.
- For end-user applications that need accessibility, native look, text input methods and complex layout, a retained-mode toolkit such as Qt is the better fit.
