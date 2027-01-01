---
id: crash-on-llvmpipe-with-four-processors
title: A scene crashes on llvmpipe when the process is allowed four processors
status: open
priority: high
scope: src/Vulkan, src/Graphics (the scene's shaders), src/PrimaryServices.cpp (the thread pool's size); or Mesa
opened: 2026-12-31
tags: [crash, llvmpipe, software-rasterizer, affinity, thread-sanitizer]
needs: [linux]
---

# A scene crashes on llvmpipe when the process is allowed four processors

## Why

A scene of the testbed dies of a SIGSEGV on Mesa's llvmpipe as soon as the process may use four processors only
(`taskset -c 0,2,4,6`), 4 to 30 s after the launch, every time. With 8, 16 or all the processors of the same machine
it runs and stops properly. Whether the fault is the engine's or Mesa's is NOT known. It matters either way:

- llvmpipe is the device of the engine's ThreadSanitizer instance runs, and of a machine without a GPU driver;
- a four-core machine is a user's machine, and one launch on a hardware GPU proves nothing about a fault which may be
  an out-of-bounds access a hardware driver tolerates.

## What is known (2026-12-31)

One desktop (24 cores / 32 threads, Debian 13), Mesa 25.0.7 (llvmpipe, LLVM 19.1.7, 256 bits), Release, window-less,
`--disable-cef`, the testbed's `default` scene (and `basic-scenery`), engine `280d87b7` and `68748ef5`, two builds
(GCC) by two sessions:

| Processors allowed | Device | `LP_NUM_THREADS` | Result |
|---|---|---|---|
| all | llvmpipe | unset, or 4 | exit 0 |
| 16, 8 | llvmpipe | unset | exit 0 |
| 4 (several sets) | llvmpipe | unset, 0, 1, 4, 16 | SIGSEGV, each of 15 launches |
| 4 | a hardware GPU (NVIDIA) | — | exit 0 (ONE launch of 40 s) |

- **Not llvmpipe's thread count**: forced to 0, 1 or 16 under the same pin, it still dies; forced to 4 with every
  processor allowed, it does not. What changes with the pin on the engine's side: `std::thread::hardware_concurrency()`
  (the size of the thread pool, `PrimaryServices`), and the timing of everything. On Mesa's side: its own reading of
  the processors and caches.
- **Where**: the clang AddressSanitizer build reports no fault of the engine's before the signal, then
  `SEGV on unknown address … The signal is caused by a READ memory access`, two frames in `<unknown module>`
  (generated code), in a thread created by `libvulkan_lvp.so`. In the GCC Release build under gdb the signal came from
  glibc's `_mid_memalign` called from generated code, the thread's arena pointer overwritten: the same generated code
  WRITES out of bounds too.
- **The validation layer sees nothing**: 0 `VUID-`, 0 `UNASSIGNED-` before the signal, with the core checks and with
  the GPU-assisted validation (its buffer bounds checks compiled into the shaders).
- **A scene is needed**: no scene loaded (the menu alone), pinned to four processors as well: exit 0 after 134 s (one
  launch), while `basic-scenery`, pinned beside it, died just after its load.
- Performance and efficiency cores alike (the sets 0,2,4,6 and 16-19, 20-23 of a hybrid processor); 128-bit and
  256-bit vectors alike (`LP_NATIVE_VECTOR_WIDTH`).
- **Another Mesa, another architecture: no crash.** A four-core arm64 board (Mesa 26.2.8, 128-bit vectors), the same
  heads and scene: 110 s, exit 0 (one run; the ray tracing is off there by the engine's guard). Mesa 25.0.7 on x86_64
  is the only place where it was seen: that leans towards the driver without proving it.
- Sound is not the cause (real driver or file writer), nor `MALLOC_ARENA_MAX=1`, nor the lighting lane (Auto,
  ScreenSpace, None).

## What remains

1. **Ours or Mesa's**: the same pin on x86_64 with a newer Mesa, and with a Vulkan program which is not the engine (a conformance or demo program drawing with a
   compute pipeline). If Mesa's alone: a caution point, a report upstream, and the ThreadSanitizer instance recipe says
   "never pinned under eight processors".
2. **If ours**: name the shader. The pipelines are created just before the signal (the journal's "Slow pipeline
   creation" lines); switch the scene's passes off one by one (`PostProcess.disable`, the lighting mode, the shadows)
   under the pin until it survives; read the generated code's fault address against the bound resources. An image
   read out of its bounds (`texelFetch`) is checked by no validation and tolerated by a hardware driver.
3. Processors 1 to 3 and 5 to 7; a soak of a hardware GPU under the same pin (an hour, several scenes).
4. The thread pool's size apart from the pin (four threads with every processor allowed), to split "the engine with
   four workers" from "Mesa with four processors": it needs a way to give the pool its size at launch — an owner
   decision (a setting or an argument).

## ⚠️ Traps

- A launch which is not pinned proves nothing here, and a report which leaves the pin out cannot be reproduced.
- An instance on llvmpipe run with the user's cache folder replaces their Vulkan pipeline cache at exit: its own
  `--cache-directory`.
- AddressSanitizer cannot name a write made by generated code: its silence before the signal clears the engine's C++
  only, not its shaders.

## References

- `docs/caution-points.md`, the other llvmpipe entries (none at this place).
- `src/PrimaryServices.cpp` (the thread pool), emeraude-base `src/ThreadPool.hpp`.
