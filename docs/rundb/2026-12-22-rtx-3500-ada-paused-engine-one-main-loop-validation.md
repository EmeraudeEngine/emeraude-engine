---
id: 2026-12-22-rtx-3500-ada-paused-engine-one-main-loop-validation
title: A paused engine served by the main loop, on Windows — stops complete, the end of a session included; a long pause slows the stop of Vulkan
date: 2026-12-22
kind: validation
machines:
  - hardware: "Lenovo laptop, Intel Core i7-13850HX (20 cores, 28 threads), 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 (26H2), MSVC 19.44"
    driver: "Graphics capable physical device selected: NVIDIA RTX 3500 Ada Generation Laptop GPU (Performance mode); driver 'NVIDIA' (597.34), driver version 597.34, Vulkan 1.4.329"
build: Release
heads:
  projet-alpha: main@cb890fab9dbae7bbec4e8f03fc5b1071411aa30c
  emeraude-engine: develop@e5114bb45c53b2f59a6ebd12f689fcb5e883c11a
  emeraude-base: develop@02a9700817c6756d83b8ad7fe89f9fabc17a7f90
idle: false
supersedes: []
tags: [pause, core, shutdown, windows, session-end, console, cef, peer]
---

# A paused engine served by the main loop, on Windows

## Goal

Does the pause as a state of the one main loop, proven on Linux (`2026-12-22-rtx-3070-ti-paused-engine-one-main-loop.md`),
hold on Windows, the end of a session included? Run by the Windows peer session, recorded from its report.

## Setup

- Release and Debug trees at the heads above: 0 error, 0 warning (96 and 101 s).
- `default`, `--window-less` unless said, a new CEF cache per launch, test ports: 22 launches, all exit 0, `Log file closed
  properly`, no helper left. A duration goes from the request to the end of the process.
- The end of the session is SIMULATED: `WM_QUERYENDSESSION` then `WM_ENDSESSION` sent to the window of the instance alone.

## Results

**Stops**, Release:

| Request | State | Duration | `CefShutdown()` |
|---|---|---|---|
| `Core.shutdown()` | paused a moment | 504 ms | 53.2 ms |
| `Core.shutdown()`, 26 s after the start | running | 523 ms | 92.1 ms |
| the end of the session, a window | running | 546 ms (answer in 23 ms, `WM_ENDSESSION` returned in 108 ms) | 58.4 ms |
| the end of the session, a window | paused | 498 ms (11 ms, 104 ms) | 63.7 ms |
| `WM_CLOSE` | paused | 532 ms | 60.2 ms |
| `Core.shutdown()`, 20 s running then 2 s of pause | paused | 1187 ms | 113.7 ms |
| `Core.shutdown()`, about 20 s of pause (5 launches) | paused | 1722, 1737, 1728, 1990, 1903 ms | 146.0 to 231.4 ms |

**A console command** (`getStatus()`, 20 calls, min / median / max): running 1.4 / 5.9 / 10.1 ms, paused 3.7 / 5.6 / 7.2 ms.

**CPU**, one core = 100 %, 3 launches, 6 s windows: running 24 to 28 % (main thread 3.1 to 3.7 %), paused 3.4 to 7.3 %
(main thread 0.8 to 2.3 %).

**Validation layer**, inserted, three pauses and resumes: 0 `VUID-`.

**The window**, at these heads: another window in front, still paused; ours focused again, the pause is LIFTED; minimised
then restored, lifted, and so by `SW_SHOWNOACTIVATE`: the visibility is enough. As on Linux.

**Debug**: a pause then the stop, 6073 ms; the same without a pause, stopped as early, 5859 ms; after 25 s running, 665 ms;
25 s running then 10 s of pause, 2089 ms.

**The analysis of the lot**: clang-tidy 0 on the changed lines; cppcheck on the engine's file, 0.

## Observations

- ⚠️ **The stop after a long pause**: 1.3 to 1.4 s between `WindowService … terminated` and `PlatformManagerService …
  terminated`, so in the stop of `VulkanInstanceService`, against 0.17 s without a pause. The main loop is not involved.
  Hypothesis, not proven: the laptop GPU goes to sleep when nothing is drawn (`nvidia-smi`: mostly P8, 210 MHz) and the
  driver takes that time to destroy the device. No figure of the engine of before: paused, it did not answer.
- In a real end of session, Windows may cut the process as soon as `WM_ENDSESSION` returns (108 ms here), and the whole stop
  takes about 500 ms. Not tested.
- The only `[Error]`: `There is no audio input device on the system! `.
- Not tested: the MCP server and the lost device in a pause, a stop past the 3 s deadline, Debug with a window or with the
  layer, the Intel GPU.

## References

- `docs/subsystems/source-tree/02-main-components.md` § *The pause is a state of the main loop*.
