---
id: 2026-12-19-uhd-raptor-lake-resize-storm-report-heads
title: The resize-storm bench at the report's own heads does not hang (Intel iGPU, Windows)
date: 2026-12-19
kind: test-series
machines:
  - hardware: "Lenovo laptop, Intel Core i7-13850HX (20 cores, 28 threads), 80 GB, Intel UHD Graphics (Raptor Lake-S mobile, forced) + NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB (not used)"
    os: "Windows 11 Pro 10.0.26300 (the build of 2026-10-14 was never recorded)"
    driver: "Intel 32.0.101.7088, Vulkan API 1.4.329"
build: Release (MSVC 19.44, 873/873, 0 error / 0 warning, nothing patched)
heads:
  projet-alpha: main@c345584 (2026-10-13 23:21:26 +0200, unreachable since the squash, found with git fsck)
  emeraude-engine: develop@900846fe (2026-10-13 23:21:22 +0200)
  emeraude-base: develop@a673299 (the last develop commit before the engine commit's date)
idle: unknown
supersedes: []
tags: [vulkan, intel, windows, resize, swap-chain, deadlock, not-reproducible, peer]
---

# The resize-storm bench at the report's own heads does not hang (Intel iGPU, Windows)

## Goal

The second half of the owner's positive control (2026-12-19) for item
`intel-hang-render-thread-frees-memory-during-resize`. The bench is replayed at engine `900846fe`, where the report of
2026-10-14 hanged in 11 of 11 launches. A hang there proves the bench on today's driver and OS. No hang says the
environment changed, and the defect cannot be reproduced at all. Run by the Windows peer session, recorded here by the
owning session from its report.

## Setup

- Worktrees at the heads above. The GLFW submodule is at the engine's SHA of that date (f4360311); the other submodules
  are identical to today's. The web engine is that projet-alpha's own (154.0.28, downloaded by the configure); ext-deps
  are today's.
- The menu (HTML / CSS / JS) is copied from that projet-alpha's `resources/data`. Only the assets of `default` and the
  glTF samples are today's.
- projet-alpha `8aef401` (the first candidate) failed to configure: `The dependency target "EmeraudeTemplateGuard" of
  target "projet-alpha" does not exist` (that target came into the engine on 2026-10-19). `c345584` is the owner's
  commit made 4 s after the engine commit; its CMakeLists.txt does not reference the guard.
- At that head `Core/Video/FrameRateLimit` exists (default 0) and `updateNoScenePacing` does not: the menu loop is
  unpaced by construction. The bench ran with `FrameRateLimit = 0`, VSync off, and `ForceGPU` Intel through a settings
  copy.
- The bench is exactly the positive control's: 30 menu bursts, then `Stage.loadDemo(default)`, then 10 scene bursts.
  A burst is 20 back-to-back `Core.WindowService.resize` calls cycling 1280×720 / 1440×810 / 1600×900 / 1366×768, then
  1280×720, then 3 s of pause. Windowed, no click or key.
- Every launch carries `--disable-settings-autosave`, a scratch log, console 7780, MCP 17779, a scratch web-engine
  cache directory and a scratch cache directory.

## Results

| Launch | Layer | Hang | Menu FPS, median of 30 | Scene FPS, median of 10 | Swap-chain creations* | `recreateSceneTarget` | VUID | `[Error]` | Exit |
|---|---|---|---|---|---|---|---|---|---|
| q1 | off | 0 | 378.5 | 43 | 137 | 25 | 0 | 0 | 0 |
| q2 | off | 0 | 333 | 44 | 148 | 30 | 0 | 0 | 0 |
| q3 | off | 0 | 263 | 44 | 143 | 30 | 0 | 0 | 0 |
| q4 | off | 0 | 307 | 44 | 148 | 32 | 0 | 0 | 0 |
| q5 | on | 0 | 307 | 43 | 144 | 31 | 0 | 0 | 0 |

(*) Lines `The swap-chain will use UNORM surface format (VK_FORMAT_B8G8R8A8_UNORM).` in the journal, the first creation
included.

- **0 hang in 5 launches, 200 bursts.** Every console answer arrived within its burst, and 0 resizes were refused.
- The menu's per-burst samples range from 263 to 451 FPS. The first sample of q1, after `openMenu`:
  `menu | FPS: 414 (avg: 39.6667) Resolution: 1280x720`.
- Each launch logs 3 to 13 `[OverlaySurface][Warning]` lines. Example: `Surface 'ApplicationMenuCEF' transition buffer
  size (1601x900px) diverges from the content provider's painted size (1440x810px). Recreating the transition buffer at
  the painted size.` This is expected after a burst.
- `Graphics capable physical device selected: Intel(R) RaptorLake-S Mobile Graphics Controller (FORCED)`;
  `Present mode selected: VK_PRESENT_MODE_IMMEDIATE_KHR`.
- Layer proof q5: `Insert instance layer "VK_LAYER_KHRONOS_validation"`.

## Observations

- **The report's present rate cannot be recreated.** At the report's heads, on the same iGPU with the same driver, the
  menu presents at 263-451 FPS. The report gave ~4 800 FPS on 2026-10-14. That is the same rate as the positive control
  at later heads (~380 FPS), so the code does not explain the ×12. The machine and the driver are the same. Windows
  changed (its build of 2026-10-14 was never recorded), and so may have the desktop or display conditions; which of
  them matters is not known.
- Verdict, by the owner's rule: **not reproducible**. The item closes, and its knowledge goes to the Vulkan doc 12.
  A new hang on Intel during a resize is a new finding.

## References

- Item `intel-hang-render-thread-frees-memory-during-resize` (closed by this run).
- Runs `2026-12-19-uhd-raptor-lake-resize-storm-current-head` and `2026-12-19-uhd-raptor-lake-resize-storm-positive-control`.
- Vulkan doc 12, `docs/subsystems/vulkan/12-critical-deferred-destruction-contract.md`.
