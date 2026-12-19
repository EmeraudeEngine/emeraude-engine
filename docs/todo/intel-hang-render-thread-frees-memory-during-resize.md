---
id: intel-hang-render-thread-frees-memory-during-resize
title: Intel iGPU hard hang — a render-thread vkFreeMemory deadlocks the driver during a resize storm
status: open
priority: high
scope: Vulkan/DeferredDestructor, Graphics/Renderer (GrabPass recreation), Vulkan memory (VMA block release), Overlay resize path
opened: 2026-10-14
tags: [vulkan, intel, windows, resize, deadlock, defect]
needs: [windows, intel-igpu]
---

# Intel iGPU hard hang — a render-thread vkFreeMemory deadlocks the driver during a resize storm

## Why

Windows peer, 2026-10-14, Intel RaptorLake-S iGPU (driver 101.7088, forced through a settings copy): the application
freezes for good (Windows: "Not Responding", never recovers). Pre-existing: reproduced at d58de797, before the
2026-10-13 overlay work, and at 900846fe.

Repro: launch with no demo, `Stage.openMenu()`, then bursts of 20 back-to-back `Core.WindowService.resize` between
1280x720 / 1440x810 / 1600x900 (/1366x768), ending at 1280x720, 3 s apart. Hangs within the first 1-3 bursts in
**11 of 11** launches — with the validation layer, without it, and with every implicit layer disabled. NVIDIA (same
machine): 0 hang in 4 x 15 bursts.

Symbolized stacks (Release + PDB, the same in every capture):
- render thread: `Core::renderingTask` → `Renderer::renderFrame` → `DeferredDestructor::tick` → `GrabPass::destroy`
  (once `~LTCTexture`) → `Image::~Image` → `vmaDestroyImage` → `VmaDeviceMemoryBlock::Destroy` → `vkFreeMemory` →
  igvk64, waiting on a condition variable inside the driver;
- the driver's own present thread: `igxelpicd64!DrvSwapBuffers` → `DrvPresentBuffers` → igvk64,
  `RtlAcquireSRWLockShared`;
- main thread: blocked in whatever driver entry it reached — `glfwSetWindowSizeWin32` → `NtUserSetWindowPos` → a
  window-message hook into igxelpicd64 (`RtlEnterCriticalSection`); or `Overlay::Manager::onWindowResized` →
  `Surface::createFramebufferResources` → `TransferManager::transitionImageLayout` → `vkQueueSubmit`
  (`RtlAcquireSRWLockExclusive`); at d58de797 `Surface::updatePhysicalRepresentation` → `Device::waitIdle`.

Reading (peer, not proven): an Intel driver deadlock between `vkFreeMemory` (freeing the emptied VMA block of the
old-size GrabPass / LTC images retired after the resize-triggered recreation) and its asynchronous present while the
window is being resized. The engine is the trigger: render-thread frees during a resize storm, continuous present,
and the bare menu rendered unpaced (~4 800 FPS before 6bdef322 — re-measure on it).

## What remains

- **The positive control (owner, 2026-12-19) did NOT hang**: the audit's bench at the heads before `79b4533f`
  (projet-alpha b1cc317, engine 1c01630f, base f3f6334), same iGPU and driver, 5 launches, 200 bursts, 0 hang (run
  `docs/rundb/2026-12-19-uhd-raptor-lake-resize-storm-positive-control.md`). **This bench cannot catch the defect**: the
  audit below proves nothing either way, and the item stays open. A difference seen, not proven: the report's menu
  presented at ~4 800 FPS, the menu of those heads at ~380 FPS on the iGPU even unpaced.
- Next, an owner decision: replay at the report's own head `900846fe` (2026-10-13, 11 of 11 hangs then), with
  projet-alpha of that date, its older web-engine archive (~370 MB download) and that era's ext-deps (which may no
  longer build). A hang there proves the bench on today's driver and OS, and the audit becomes a proof; no hang there
  says the environment changed (driver, OS, the menu's cost) and the defect cannot be reproduced at all.
- Re-measured at b70090cb (bare menu paced, ~64 FPS on Intel then): **0 hang in 75 bursts, 5 launches** (Windows peer,
  2026-10-14) — most likely MASKED by the lower present rate, not fixed: a scene, another refresh rate or another load
  can bring the rate back. Keep the item open; reproduce with a scene loaded (unpaced) before concluding.
- Confirm the vkFreeMemory link: e.g. keep VMA's empty blocks (no `VmaDeviceMemoryBlock::Destroy` right after a
  recreation) for one run — if the hang vanishes, the trigger is proven.
- Options for the owner, after the proof: VMA keeps empty blocks / a deferred block release outside the resize window;
  idle the present queue before such frees; check the Intel driver's known issues and a newer driver. Owner decision.

## ⚠️ Traps

- A single 20-resize burst per phase does NOT reproduce it (the peer's earlier runs): several bursts, menu open, no demo.
- Force the Intel GPU through a settings COPY, `--disable-settings-autosave` always.

## Audit (2026-12-19, Windows) — not reproduced, and the positive control did not hang either

Windows, Intel RaptorLake-S iGPU forced through a settings COPY (`ForceGPU`), **the same driver as the report
(101.7088)**, `EnableVSync = false` (`VK_PRESENT_MODE_IMMEDIATE_KHR`), Release, engine `c4124146` (+ the tracer patch,
which touches no rendering path), windowed (a resize needs a window). The report's recipe: no demo,
`Stage.openMenu()`, bursts of 20 back-to-back `Core.WindowService.resize` cycling 1280x720 / 1440x810 / 1600x900 /
1366x768, ending at 1280x720, 3 s apart; then the `default` demo loaded and the same bursts.

| Runs | Menu present rate | Bursts | Swap-chain recreations | Hangs |
|---|---|---|---|---|
| 1 launch, menu paced (60 Hz, by design) + `default` | 60 FPS / 44 FPS | 15 + 15 | 94 | 0 |
| 1 launch, `coordinates-debug` | 30 FPS | 40 | 82 | 0 |
| 6 launches, menu UNPACED (`FrameRateLimit = 100000`) + `default` | 215-451 FPS / 43-45 FPS | 5 x 40 + 30 | 122-152 each | 0 |
| 2 launches, the same with 150 ms between resizes (one recreation per resize) | 372-376 FPS / 44-45 FPS | 2 x 40 | 771, 769 | 0 |

The report hanged in 11 of 11 launches within the first 1-3 bursts. Here: **0 hang in 10 launches, 380 bursts,
2 564 swap-chain recreations**, every console answer within the burst, every exit 0; 0 `VUID-`, 0 `[Error]` (one of
the unpaced launches ran with `VK_LAYER_KHRONOS_validation`, proven loaded by `VK_LOADER_DEBUG=layer`).

The peer's reading was "most likely gone, not only masked" (below); the positive control (What remains) did not hang
either, so this bench cannot tell. Run `docs/rundb/2026-12-19-uhd-raptor-lake-resize-storm-current-head.md`.
Why it looked gone:
- the masking the 2026-10-14 re-measure feared (a paced menu) is removed here: the software limiter at 100 000 FPS
  replaces the 60 Hz no-scene pacing (`Core::updateNoScenePacing()` stands down when the limiter is on), and the menu
  ran at 215-451 FPS through every burst;
- the release path of the report's stack changed: since `79b4533f` (2026-11-19), what a swap-chain recreation retires
  (the old GrabPass, scene target, LTC images) is released by `Renderer::recreateRenderingSubSystem()` right after its
  `waitIdle()` (`retirementMark()` / `releaseRetiredUpTo()`), no longer by `DeferredDestructor::tick()` of a later
  frame racing the driver's asynchronous present of a resizing window.

Not reached: the report's ~4 800 FPS bare menu no longer exists (the CEF menu renders at ~350 FPS on this iGPU even
unpaced); the vkFreeMemory link was never proven, and with no reproduction the "keep VMA's empty blocks" experiment
has nothing to compare. A new hang on Intel during a resize is a new finding (stacks first: `windows-build-and-run`
skill § 4).

## References

- Windows peer report 2026-10-14 (stacks out15-19 `*-stacks.txt` on that machine).
- VMA documentation, "Allocation algorithm / empty blocks" (`VMA_ALLOCATION_CREATE_*`, `vmaSetCurrentFrameIndex`).
