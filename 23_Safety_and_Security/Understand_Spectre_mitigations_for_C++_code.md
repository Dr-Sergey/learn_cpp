# Understand Spectre mitigations for C++ code

**Category:** Safety and Security  
**Standard:** Not version-specific (compiler options and intrinsics)  
**Reference:** <https://llvm.org/docs/SpeculativeLoadHardening.html>  

---

## Topic Overview

Modern CPUs execute instructions *speculatively*: they guess which way a branch goes, or where an indirect call leads, and run ahead before the guess is confirmed. Wrong guesses are rolled back, but not their effect on the cache. The Spectre family of attacks (2018) exploits that: an attacker trains the predictor so the victim speculatively reads secret memory and uses it as an index, then measures which cache line got loaded.

The two variants that matter most for application code:

| Variant | Attack | Typical code shape |
| --- | --- | --- |
| **Spectre v1**, bounds check bypass | Mistrain a conditional branch so an out-of-bounds read runs speculatively | `if (i < size) value = table[data[i] * 64];` with attacker-controlled `i` |
| **Spectre v2**, branch target injection | Mistrain an indirect branch (virtual call, function pointer, `switch` jump table) to jump to a "gadget" | Any indirect call in a process sharing predictors with the attacker |

Spectre only matters when untrusted code or data shares a process or core with secrets: browsers running JavaScript, kernels, hypervisors, sandboxes, interpreters for user-supplied code, and services processing data for many tenants in one process. Most applications are protected mainly by OS and hardware mitigations plus process isolation, and do not need source changes.

### Compiler mitigations

| Mitigation | Compiler option | Protects against | Cost |
| --- | --- | --- | --- |
| Speculation barriers after bounds checks | MSVC `/Qspectre` (inserts `lfence` at detected patterns) | v1, known patterns only | Low |
| Speculative load hardening | Clang `-mspeculative-load-hardening` | v1, all conditional branches | High (often 20-50%) |
| Retpolines | Clang `-mretpoline`, GCC `-mindirect-branch=thunk` | v2 | Moderate on indirect-call-heavy code |
| Hardware: IBRS, eIBRS, STIBP | OS and microcode | v2 | Varies by CPU |

---

## Self-Assessment

### Q1: Harden a bounds check against Spectre v1 with index masking

Instead of relying only on a branch, make the index itself safe: compute a mask that is all ones when the index is in range and zero otherwise, without a branch, and apply it. Even if the CPU speculates past the `if`, the masked index points at element 0:

```cpp
#include <cstddef>
#include <cstdint>
#include <cstdio>

// All ones if i < size, zero otherwise, computed without a conditional branch.
inline std::size_t index_mask(std::size_t i, std::size_t size) noexcept {
    return std::size_t{0} - static_cast<std::size_t>(i < size);
}

std::uint8_t safe_load(const std::uint8_t* table, std::size_t size, std::size_t i) {
    if (i >= size) return 0;               // architectural check
    i &= index_mask(i, size);              // speculative safety: out-of-range i becomes 0
    return table[i];
}

int main() {
    const std::uint8_t table[4] = {10, 20, 30, 40};
    std::printf("%d %d\n", safe_load(table, 4, 2), safe_load(table, 4, 100));
}
// Output:
// 30 0
```

The compiler could, in principle, turn the mask computation back into a branch. The Linux kernel's `array_index_nospec` uses inline assembly for that reason, and GCC offers `__builtin_speculation_safe_value`. Check the generated code (it should contain `cmp` and `sbb` or `setb`, not a conditional jump) wherever this really matters.

### Q2: Why is speculative load hardening so expensive, and when is it worth it?

`-mspeculative-load-hardening` protects *every* load after *every* conditional branch, not only patterns that look dangerous. It keeps a "misspeculation" mask in a register, updated with branchless instructions at each branch, and ORs it into the addresses of loads (or their results), so a load on a mispredicted path reads garbage instead of secrets. That turns cheap loads into dependent chains and blocks some optimizations, so it typically costs 20-50% in branch-heavy code.

It is worth it in the few places where untrusted input drives code that can read secrets in the same address space: cryptographic key handling inside a multi-tenant process, a JIT or interpreter running untrusted code, a sandbox boundary. Apply it to those translation units or functions only (Clang supports `__attribute__((speculative_load_hardening))` per function), not the whole program.

### Q3: What is the most effective mitigation for most C++ applications?

**Isolation.** Spectre leaks data within an address space, or between processes on the same core that share predictor state. Putting untrusted code in a separate process, which browsers do with site isolation, removes the shared address space entirely and lets the OS apply its cross-process protections (flushing or partitioning predictors on context switch). Compared with that:

- compiler mitigations target specific variants and cost performance on every run;
- source-level fixes (masking, barriers) need to find every vulnerable pattern, and new variants keep appearing;
- keeping the OS, microcode and compiler up to date is necessary but outside the application's control.

So the practical rule is: keep secrets and untrusted code in different processes, enable the vendor-recommended compiler options for code that must share a process with untrusted input, and use masking at the specific bounds checks that guard secret-indexed accesses.

---

## Notes

- `std::hardware_destructive_interference_size` and cache-line padding are unrelated to Spectre. They address false sharing, not side channels.
- `lfence` (`_mm_lfence()`) stops speculation on x86 but costs tens of cycles. Use it at a few chosen points, never in loops.
- Constant-time code (see the related topic) addresses *architectural* timing leaks. Spectre is about *speculative* ones. Sensitive code may need both.
- Mitigation needs are hardware-specific: newer CPUs include fixes for some variants, and the Linux file `/sys/devices/system/cpu/vulnerabilities/` lists which ones apply.
