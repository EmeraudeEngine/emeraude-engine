---
id: 2026-12-22-rtx-3070-ti-paused-engine-draws-on-demand
title: A paused engine draws on demand — its picture follows the window, the menu and the commands, and nothing is drawn at rest
date: 2026-12-22
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@cb890fab
  emeraude-engine: develop@e5114bb4 (before), the same + this change, uncommitted (after)
  emeraude-base: develop@02a97008
idle: false
supersedes: []
tags: [pause, core, on-demand, rendering, console, window, editor]
---

# A paused engine draws on demand

## Goal

A paused engine drew nothing: a restored window stayed black, a menu opened over the scene was invisible, `screenshot()`
failed after 5 s. It now draws when something changes what it shows, for 3 s after the last change (source-tree doc 02,
*Core - Drawing during a pause*). Is the picture of a pause the one the resume shows, and does the GPU rest otherwise?

## Setup

- The testbed, one to three instances at a time, each on a private X server (Xvfb 1600 × 900, metacity), a window unless
  said, a new CEF cache, no sound device, other ports. X11 only: Wayland was not run.
- The keys and the window's changes come from the X server (XTEST, `XResizeWindow()`, `_NET_ACTIVE_WINDOW`), the commands
  from the remote console. "Before" is the build of the same morning, without this change.
- A picture is read from the X server, not by `screenshot()`: what the user sees. The gap between two pictures is the mean
  absolute difference over 255; p99, the 99th percentile. "The reference" is the same instance, 4 s after its resume.
- No build and no analysis ran during the pictures and the load table; the load average was still falling from a build
  when the load table started (15, then 6).

## Results

**The load**, `global-illumination` (ray-traced lane), 5 s of GPU utilization and of process CPU (one core = 100 %):

| | GPU | CPU | Frames |
|---|---|---|---|
| running | 37 % | 102.4 % | 129 in 3 s |
| paused, once the picture has settled | 0 % | 3.8 % | 0 in 3 s |
| paused, a menu open (web page) | 0 % | 2.4 % | 0 in 3 s |
| paused, the camera panel shown (ImGUI) | 37 % | 102.2 % | 131 in 3 s |
| before this change, paused | 0 % | 2.4 % | 0 in 2 s |

**A window resized during a pause** (1600 × 863 → 1000 × 600), against the reference:

| Demo | Gap | p99 | Before this change |
|---|---|---|---|
| `global-illumination` | 0.65 | 2 | a black window until the resume |
| `labyrinth` | 0.19 | 2 | |
| `default` | 0.35 | 1 | |

**Two pictures of one pause**, a menu opened and closed between them, and what one second of the running scene changes:

| What moves | Demo | In a pause | Running |
|---|---|---|---|
| the ocean's waves | `water-world` | 0.00 (p99 0) | 5.42 (p99 51) |
| the clouds | `game-logic` | 0.12 (p99 2) | 1.75 (p99 25) |
| the clouds, the wind | `forest` | 0.32 (p99 2) | 6.09 (p99 86) |
| the film grain and the flicker, "Super 8" | `default` | 0.00 (p99 0) | 8.01 (p99 40) |

Before the animation time (`Renderer::animationTime()`), the same ocean gave 4.92 (p99 46): the waves jumped.

**A command during a pause**, against the reference, and what the command itself changed:

| Demo | Command | Gap to the reference | What it changed |
|---|---|---|---|
| `default` | the sun's colour (`DirectionalLight.setColor()`) | 0.01 | 20.6 |
| `light-and-shadow-debug` | a spot light switched off (`SpotLight.setEnabled()`) | 0.11 | 15.0 |
| `default` | the exposure pinned (`Camera.setExposure()`) | 0.00 | 80.3 |

- `screenshot()`: 0.15 s (before: refused after 5 s). `temporalCapture(5)`: 0.35 s. `temporalCapture(12, 4, …)`, a pinned
  exposure as its command: it shows from picture 4 on.
- A video recording: 111 frames drawn in 2 s, 0 after its end; the file reads whole, 151 frames of 1600 × 862.
- `tools/mcp-conformance.py`, paused: 2209 checks passed, 0 failed (2205 and 1 before, the screenshot).

**Who sets and lifts a pause:**

| Case | Result |
|---|---|
| the user's pause, the window minimised then restored, or left then focused | still paused, the picture back |
| `m_pausable` set (debugger): minimised, then activated | paused by the window, then lifted by it |
| the same, the user's pause first | still paused |
| the Pause key, the application refusing the default keys (debugger) | ignored, 50 frames in 1 s |
| the engine's message dialog, paused / running | still paused / running again |
| a scene loaded during a pause | the pause is lifted; `labyrinth` against a normal load: 0.37 at 5 s, 0.20 at 10 s |
| the scene's timers during a pause (`lighten-marbles`) | 92 → 92 marbles, then they run |

**Stops during a pause**: SIGTERM, SIGHUP, SIGINT 0.36 s; the window's button 0.27 to 0.42 s; `Core.shutdown()` 0.37 s;
all exit 0, journal closed. A fault-injection build: the lost device exits 98, the lost display 96, by themselves.

**The tools:**

- Validation layer, proven loaded, six scenarios (a pause, a menu, three resizes, a minimise and a restore, a screenshot, the
  camera panel, the editor with its gizmo, scenes loaded and unloaded during a pause): 0 `VUID-`.
- AddressSanitizer + UBSan (clang, without CEF), five scenarios: 0 error. LeakSanitizer: 14 to 20 KB in 32 to 43
  allocations, every one from the NVIDIA driver, libxcb or libdbus, none with a frame of the engine.
- ThreadSanitizer (GCC, Debug, llvmpipe, without CEF): two reports in the first run, fixed with this change (Observations);
  then the same scenarios, a pause with the camera panel, the editor, a scene loaded with the editor open: only the older
  defect below, and 0 report in the last run, on the final code.

## Observations

- ⚠️ Found by ThreadSanitizer, older than this change: the logic thread read the editor's state after its cycle, with no
  access held, while the main thread switched it on or off; and the visibility of an ImGUI screen was a plain word written by
  a key and read by a frame. Both have a protocol now (scenes doc 12's table).
- ⚠️ Also older, open: an entity reads the layers of its mesh while a pool worker adds them
  (`docs/todo/mesh-layers-read-while-their-loader-adds-them.md`).
- ⚠️ A trap of the test, not a defect: a tool that sends `WM_DELETE_WINDOW` to EVERY window with that protocol reaches the
  window manager's frame too; metacity destroys it with the client inside, and the application dies on `BadWindow` (exit 1,
  a hang or a SIGSEGV: Xlib's default handler calls `exit()` under the running threads). Send it only to a window that
  carries `WM_STATE`. With CEF the same accident is invisible: CEF installs its own X error handler.
- ⚠️ `libvulkan_lvp.so` still needs the traced diffuse, reflections and occlusion off in the settings copy (caution point on
  the software device): without them the ThreadSanitizer run died on the first scene loaded.
- An object that finishes loading during a pause appears at the resume (a known gap, source-tree doc 02).

## References

- Source-tree doc 02, *Core - Drawing during a pause*; `docs/caution-points.md`, "Drawing while the logic stands still".
- `docs/rundb/2026-12-22-rtx-3070-ti-paused-engine-one-main-loop.md`, the lot before.
