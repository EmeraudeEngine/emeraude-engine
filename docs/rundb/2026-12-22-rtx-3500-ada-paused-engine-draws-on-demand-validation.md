---
id: 2026-12-22-rtx-3500-ada-paused-engine-draws-on-demand-validation
title: A paused engine that draws on demand, on Windows — 0 frame at rest, the pause kept by the window's events; the slow stop after a long pause is the GPU waking up
date: 2026-12-22
kind: validation
machines:
  - hardware: "Lenovo laptop, Intel Core i7-13850HX (20 cores, 28 threads), 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 (26H2), MSVC 19.44"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (597.34), driver version 597.34, Vulkan 1.4.329."
build: Release
heads:
  projet-alpha: main@584e54a9b3ac9c283aa8ca69151f0c03b7bdd898
  emeraude-engine: develop@2a51c2d79d93197936ada6e7bac4fba0222f521e
  emeraude-base: develop@02a9700817c6756d83b8ad7fe89f9fabc17a7f90
idle: false
supersedes: []
tags: [pause, core, on-demand, rendering, console, window, editor, shutdown, windows, peer]
---

# A paused engine that draws on demand, on Windows

## Goal

Does the drawing on demand of a paused engine, proven on Linux (`2026-12-22-rtx-3070-ti-paused-engine-draws-on-demand.md`),
hold on Windows? And why is the stop slower after a long pause, as measured there the same day
(`2026-12-22-rtx-3500-ada-paused-engine-one-main-loop-validation.md`)? Run by the Windows peer session, recorded from its
report.

## Setup

- Release and Debug trees at the heads above: 0 error, 0 warning.
- `default` unless said (its sky is drawn at random: here a town at night, almost black, a mean level of 2.8 over 255), a new
  CEF cache per launch, test ports, one screen at 125 %. 23 launches.
- The gate ran beside two of the test launches; the stops after a long pause were measured on the idle machine, window-less,
  the two cases alternated.

## Results

| Case | Expected | Measured |
|---|---|---|
| paused, at rest | 0 frame, GPU 0 % | 0 frame (805 a second running); GPU 0 to 2 %, P8, 210 MHz (running 100 %, P0) |
| CPU, paused (one core = 100 %) | 3.4 to 7.3 %, the lot before | 2.9 to 5.7 % (main thread 0.8 to 2.3 %); running 22.7 % (1.6 %) |
| `screenshot()` in a pause | under 1 s | 61 and 71 ms, 92 ms under the validation layer; 0 frame 4 s later |
| a menu over the paused scene | on the picture, then 0 frame | on the picture; 0 frame 4 s after it closed; the scene before / after: 0.002 |
| the window resized to 1000 × 600, against the resume | 0.06 to 0.65 | `default` 0.002; `labyrinth` 0.110 (p99 2), as two pictures of the running scene (0.113) |
| the same, read from the SCREEN | the window repainted | 0.002 and 0.133; `screenshot()` against the screen: 0.007 and 0.105 |
| another window in front, then back | still paused | still paused |
| minimised then restored | still paused | still paused, the screen against before: 0.002 |
| restored by `SW_SHOWNOACTIVATE`, another window in front | still paused | still paused, the screen against before: 0.002 |
| the camera panel, with a window | drawn while shown | 802 frames a second at 2 s and at 6 s; closed, 0 |
| the editor, with a window | drawn while open | 796 frames a second; closed, 0 |
| `Stage.loadDemo(labyrinth)` in a pause | the pause is lifted | `The user-application resumed !`, 57 frames a second |
| `water-world`, a menu opened and closed between two pictures | 0.00 | 0.095 (p99 2): Observations |
| `tools/mcp-conformance.py`, paused | 2209 passed, 0 failed | 2209 passed, 0 failed, 22.5 s |
| `Core.shutdown()` and `WM_CLOSE`, paused | exit 0, no helper left | exit 0, no helper left; `WM_CLOSE` 587 ms |
| validation layer, inserted: a screenshot, a menu, a resize, the camera panel, the editor, a scene loaded | 0 `VUID-` | 0 `VUID-`, exit 0 |
| Debug: a pause, the menu, the panels, the resume, the stop | clean | exit 0 in 1456 ms; 0 frame at rest |

**The stop after 20 s of pause**, three launches of each:

| | The whole stop | From `WindowService … terminated` to `PlatformManagerService … terminated` |
|---|---|---|
| `Core.shutdown()` at once | 1919, 1824, 1716 ms | 1318, 1294, 1152 ms |
| `screenshot()`, one second, `Core.shutdown()` | 577, 509, 489 ms | 342, 256, 254 ms |

`CefShutdown()` follows: about 200 ms against 59 ms.

**The analysis of the lot**: clang-tidy 0 on the changed lines, 17 TUs, one of them not read (`Overlay/Surface.cpp`:
magic_enum's static assertion under clang-cl, a known limit of the gate there); cppcheck 0 (1 + 16 TUs), none given up.

## Observations

- **The slow stop after a long pause is the GPU waking up**: one picture drawn a second before brings the stop back to 0.5 s.
  Nothing is drawn during a pause, the laptop GPU goes to P8, and the driver pays its way back when the device is destroyed.
- **The waves do not move in a pause, but two pictures of it are not identical**: 0.098 to 0.167 between three captures of one
  pause without any menu, 0.096 to 0.120 with one; two captures may also give 0.002. Running, one second changes 5.35 (p99
  49). As on macOS the same day.
- ⚠️ **Older than this lot: the editor's key ends a window-less instance**, paused or running: `0xC0000005` in Release (2 of
  2); in Debug `Assertion failed: window != NULL`, `glfw\src\input.c`, line 591, and the process stays there. Known:
  `docs/todo/editor-toggle-aborts-a-window-less-instance.md`. The 20 other launches: exit 0, `Log file closed properly`.
- The only `[Error]`: `There is no audio input device on the system!`.
- Not tested: the Intel GPU, another screen scale, a video recording and `temporalCapture()` in a pause, the engine's dialog in
  a pause, a click in the panels, the focus brought back by a click or by Alt + Tab (the focus came back when the other window
  closed, and by a restoration).

## References

- `docs/subsystems/source-tree/02-main-components.md` § *Core - Drawing during a pause*, § *The pause is a state of the main
  loop*.
