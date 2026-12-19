---
id: 2026-12-19-uhd-raptor-lake-resize-storm-current-head
title: The Intel iGPU resize-storm hang, not reproduced at the current head (Windows, driver 101.7088)
date: 2026-12-19
kind: test-series
machines:
  - hardware: "Lenovo laptop, Intel Core i7-13850HX (20 cores, 28 threads), 80 GB, Intel UHD Graphics (Raptor Lake-S mobile, forced) + NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB (not used)"
    os: "Windows 11 (26H2)"
    driver: "Intel 101.7088, Vulkan 1.4.323 (the journal: \"driver version 101.7088, Vulkan 1.4.323\")"
build: Release
heads:
  emeraude-engine: develop@c4124146 (plus the uncommitted tracer lot, which touches no rendering path)
  projet-alpha: not reported
  emeraude-base: not reported
idle: unknown
supersedes: []
tags: [vulkan, intel, windows, resize, swap-chain, deadlock, deferred-destruction, peer]
---

# The Intel iGPU resize-storm hang, not reproduced at the current head (Windows, driver 101.7088)

## Goal

Item `intel-hang-render-thread-frees-memory-during-resize`: does the hard hang of 2026-10-14 (11 of 11 launches, a
render-thread `vkFreeMemory` deadlocking the Intel driver against its asynchronous present during a resize storm)
still reproduce at the current head, on the same iGPU and driver? Run by the Windows peer session, recorded here by the
owning session from its report.

## Setup

- The Intel iGPU forced through a settings COPY (`ForceGPU`), `EnableVSync = false` (`VK_PRESENT_MODE_IMMEDIATE_KHR`),
  windowed (a resize needs a window), console and MCP on test ports, `--disable-settings-autosave`, `--enable-log`.
- The report's recipe: no demo, `Stage.openMenu()`, bursts of 20 back-to-back `Core.WindowService.resize` cycling
  1280x720 / 1440x810 / 1600x900 / 1366x768 and ending at 1280x720, 3 s apart (none refused); then
  `Stage.loadDemo(default)` and the same bursts.
- The menu unpaced: `Core/Video/FrameRateLimit = 100000` in the settings copy (`Core::updateNoScenePacing()` paces a
  sceneless loop at 60 Hz and stands down when the software limiter is on).
- Hang detector: a console answer slower than 20 s.

## Results

| Runs | Present rate (menu / scene) | Bursts | Swap-chain recreations | Hangs |
|---|---|---|---|---|
| 1 launch, menu paced (60 Hz by design) + `default` | 60 / 44 FPS | 15 + 15 | 94 | 0 |
| 1 launch, `coordinates-debug` | 30 FPS | 40 | 82 | 0 |
| 6 launches, menu UNPACED + `default` | 215-451 / 43-45 FPS | 5 x 40 + 30 | 122-152 each | 0 |
| 2 launches, the same, 150 ms between resizes | 372-376 / 44-45 FPS | 2 x 40 | 771, 769 | 0 |

- Total: **0 hang in 10 launches, 380 bursts, 2 564 swap-chain recreations**. Every exit 0; 0 `VUID-`, 0 `[Error]`.
- One unpaced launch ran with `--set-vk-layers=VK_LAYER_KHRONOS_validation`, the layer proven loaded
  (`Insert instance layer "VK_LAYER_KHRONOS_validation"` under `VK_LOADER_DEBUG=layer`): 0 VUID.
- The captures folder: identical before and after.

## Observations

- The report's ~4 800 FPS bare menu no longer exists: the CEF menu renders at about 350 FPS on this iGPU even
  unpaced. A scene is GPU-bound on it (30 to 45 FPS).
- Since engine `79b4533f` (2026-11-19), what a recreation retires is released by
  `Renderer::recreateRenderingSubSystem()` right after its `waitIdle()`, no longer by a later frame's
  `DeferredDestructor::tick()`: the peer's reading was "most likely fixed, not masked". The positive control at the
  pre-fix heads (run `2026-12-19-uhd-raptor-lake-resize-storm-positive-control`) did not hang either: this bench cannot
  tell fixed from masked.

## References

- Item `intel-hang-render-thread-frees-memory-during-resize`; Vulkan doc 12 (`12-critical-deferred-destruction-contract.md`).
