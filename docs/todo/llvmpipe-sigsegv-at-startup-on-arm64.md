---
id: llvmpipe-sigsegv-at-startup-on-arm64
title: The engine dies on a SIGSEGV about 8 s after start on llvmpipe (Linux arm64) — engine buffer or llvmpipe bug
status: open
priority: high
scope: src/Vulkan, src/Graphics (to be located)
opened: 2026-12-22
tags: [crash, llvmpipe, arm64, vulkan]
needs: [linux, arm64]
---

# The engine dies on a SIGSEGV about 8 s after start on llvmpipe (Linux arm64)

## Why

A crash, so a defect (owner, 2026-12-22: an item, `high`). First run of the engine on a Raspberry Pi 5 (Debian 13
arm64, Mesa 26.2.8). The VideoCore VII is refused at device selection, exact line:
`[Error][VulkanInstanceService] The physical device 'V3D 7.1.10.2' is missing 'descriptorIndexing' feature !` (it
also leaves 26 of the 55 Vulkan 1.0 core features unadvertised). The engine then selects
`llvmpipe (LLVM 19.1.7, 128 bits) (Performance mode)` (API 1.4.354, score 196), which advertises ray tracing:
`Ray tracing extensions detected and enabled (VK_KHR_acceleration_structure + VK_KHR_ray_query)`.

## What was seen (2026-12-22, Release, PORTABLE ON, window-less, validation layer ON: 0 VUID)

- The downstream testbed's `default` demo dies with SIGSEGV (exit 139), 3 runs out of 3, about 8 s after the launch,
  right after `The resource 'OverlayQuad' (IndexedVertexResource) has no more dependency to wait for loading !`; the
  last warning before it: `[VulkanComputePipeline] Slow pipeline creation: an unlabelled pipeline took 125 ms (a
  pipeline cache MISS)`.
- Under gdb, same site in the 3 runs: the faulting PC and its link register are in an anonymous `r-xp` mapping — JIT
  code, most likely a shader llvmpipe compiled. The instruction is a vector scatter store `st1 {v7.s}[2], [x10]`,
  its address computed by `add v1.2d, v19.2d, v1.2d` then `fmov x10, d1`: an out-of-bounds store by a shader.
- Not settled: an engine buffer or descriptor range too small for what a shader writes (a defect a real GPU might
  hide), or an llvmpipe bug (its ray-query or compute path on arm64).

## What remains

1. A run with ray tracing off (a settings copy with the lighting lane on screen space) — if it survives, the RT path.
2. A Debug build for a symbolized backtrace of the thread that submitted (the JIT frame itself has no symbol), and
   `VK_LAYER_KHRONOS_validation` with GPU-assisted validation (out-of-bounds descriptor access) on llvmpipe.
3. The same scene on llvmpipe on Linux x86_64 (`VK_LOADER_DRIVERS_SELECT=*lvp*` or a forced device): an arm64-only
   crash points at llvmpipe's arm64 code generation, a crash on both at the engine.
4. Fix in the repository at fault, or a report upstream (Mesa) plus the engine's answer for that device.

## ⚠️ Traps

- llvmpipe is a software rasterizer: it is selected here only because the V3D is refused. Whether the engine should
  refuse software rasterizers is a separate owner decision, not this item.
- Linux arm64 has no patched CEF build: the testbed runs there with the official linuxarm64 CEF.

## References

- `docs/subsystems/vulkan/22-startup-refusals-told-to-the-user.md` (device refusals).
