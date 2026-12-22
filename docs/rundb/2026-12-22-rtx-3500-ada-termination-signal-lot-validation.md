---
id: 2026-12-22-rtx-3500-ada-termination-signal-lot-validation
title: The start-up signal lot on Windows — builds and stops unchanged, the refused start-up still shows its dialog
date: 2026-12-22
kind: validation
machines:
  - hardware: "Lenovo laptop, Intel Core i7-13850HX (20 cores, 28 threads), 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 (26H2), MSVC 19.44"
    driver: "Graphics capable physical device selected: NVIDIA RTX 3500 Ada Generation Laptop GPU (Performance mode); driver 'NVIDIA' (597.34), driver version 597.34, Vulkan 1.4.329 (Windows: 32.0.15.9734)"
build: Release
heads:
  projet-alpha: main@9a1951fb7ee8e96df067eaae7b1b69fb3ae1bbcf
  emeraude-engine: develop@e9165cf7f9db6f295cf3e0d2981d6ee21d151059
  emeraude-base: develop@5eec24e6ede123657611be83f81fddf63d306a4f
idle: unknown
supersedes: []
tags: [signals, shutdown, startup, windows, cppcheck, peer]
---

# The start-up signal lot on Windows

## Goal

Windows has no termination signal and `TerminationSignalCatcher` is empty there: does the lot build, and are a stop and a
refused start-up unchanged? Run by the Windows peer session, recorded from its report.

## Setup

Release, `default`, `--window-less`, the HTML menu open, no sound, a new CEF cache per run, detached worktrees.

## Results

- **Builds** (incremental, both at once, 14 jobs each): Release 70 / 70 in 122 s, Debug 70 / 70 in 104 s; 0 error, 0
  warning. `Helpers.windows.cpp`, `Core.cpp` and `Core.startup.cpp` compiled in both.
- **Analysis**: clang-tidy 4 TUs, 0 finding on the changed lines (382 s); cppcheck 4 TUs, 0 finding (744 s). Two faults
  planted in a copy of `Core.cpp`, `Core.startup.cpp` and `Helpers.windows.cpp`: 6 of 6 seen; the fourth TU had no such
  control. Review list, not a verdict: 288 findings on unchanged lines, 15 TUs set aside.
- **Stops** through `Core.shutdown()`:

| Run | Exit | Process gone after | `[BOOT:WINDOWS] CefShutdown() took` |
|---|---|---|---|
| 1 | 0 | 460 ms | 56.9792 ms |
| 2 | 0 | 413 ms | 54.4824 ms |
| 3, validation layer | 0 | 541 ms | 60.3927 ms |

  Four helpers each time, none left. The layer's proof: `Insert instance layer "VK_LAYER_KHRONOS_validation"`; 0 `VUID-`.
  The only `[Error]`: no audio input device.
- **A start-up refused for the driver** (`VK_DRIVER_FILES` on a missing file): the box "Graphics driver required" opens
  1.52 s after the launch and is still there 3 s later; `The system requested the stop`: 0 occurrence, the new branch
  does not run. `WM_CLOSE` sent to the box: exit 97 79 ms later, `CefShutdown() took 46.2034 ms.`

## Observations

- Not tested: Debug launches (built only); the end of a Windows session (`WM_QUERYENDSESSION`).

## References

- `2026-12-22-rtx-3070-ti-termination-signal-during-startup.md` (Linux), `docs/caution-points.md` § *The system's stop*.
