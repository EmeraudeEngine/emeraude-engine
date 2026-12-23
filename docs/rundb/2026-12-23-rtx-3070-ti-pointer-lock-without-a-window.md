---
id: 2026-12-23-rtx-3070-ti-pointer-lock-without-a-window
title: The pointer lock without a window - the editor and the mouse lock no longer end a window-less instance
date: 2026-12-23
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@584e54a9
  emeraude-engine: develop@2a51c2d7 (before), the same + this change, uncommitted (after)
  emeraude-base: develop@02a97008
idle: false
supersedes: []
tags: [crash, window-less, input, editor]
---

# The pointer lock without a window

## Goal

`Input::Manager::lockPointer()` and `unlockPointer()` handed a null window to GLFW in a window-less instance: the editor's key
and the mouse-lock key ended the process. They now keep the state and touch the cursor only when there is a window (input
doc 05). Do the two keys work without a window, and does anything change with one?

## Setup

- The testbed's `light-and-shadow-debug`, one instance at a time, its own configuration and cache folders, no CEF, no sound
  device, other ports. The keys and the click come from the remote console: `Core.InputManagerService.keyPress(292, 1)` (the
  editor), `keyPress(72, 0)` (the mouse lock), `mouseClick(640, 400, 0)`.
- "Before" is the engine's library of the same head without this change, put in front of the new one at launch: the
  application's binary is the same.
- Window-less: `--window-less`, the validation layer loaded and proven
  (`Insert instance layer "VK_LAYER_KHRONOS_validation"`) for the runs "after".
- With a window: X11, a private X server (Xvfb 1600 × 900), without the validation layer. Wayland was not run.

## Results

**Window-less**

| Keys | Before | After |
|---|---|---|
| the editor's key | exit -11 (SIGSEGV) | the editor opens; the click selects the palm and outlines it; the key closes it |
| the mouse-lock key, twice | exit -11 (SIGSEGV) | "Mouse lock : ON", then "OFF" on the screen |
| the end of the run | | `Core.shutdown()`: exit 0, 0 `VUID-` (two launches) |

**With a window**, `Core.InputManagerService.pointerState()` after each key, the same answers before and after:

| After | isPointerLocked() | GLFW cursor mode | Dispatch |
|---|---|---|---|
| the launch | false | NORMAL (visible, not grabbed) | absolute |
| the mouse-lock key | true | DISABLED (invisible, grabbed) | relative (FPS) |
| the same key | false | NORMAL (visible, not grabbed) | absolute |
| the mouse-lock key, then the editor's | false | NORMAL (visible, not grabbed) | absolute |

Exit 0 on both sides.

## Observations

- The usual `[Error]` of a machine without a microphone (`There is no audio input device on the system!`) is the only one of
  the window-less runs. With a window, one more on both sides: the Intel GPU does not present on that private X server.
- macOS and Windows, which showed the same crash on 2026-12-22, were not run with this change.

## References

- `docs/subsystems/input/05-the-pointer-lock-without-a-window.md`.
- The crash: `docs/rundb/2026-12-22-apple-m6-paused-engine-draws-on-demand-validation.md`,
  `docs/rundb/2026-12-22-rtx-3500-ada-paused-engine-draws-on-demand-validation.md`; item
  `editor-toggle-aborts-a-window-less-instance`, closed by this change.
