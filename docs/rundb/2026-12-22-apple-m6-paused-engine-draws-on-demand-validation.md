---
id: 2026-12-22-apple-m6-paused-engine-draws-on-demand-validation
title: A paused engine that draws on demand, on macOS — 0 frame at rest, the pause kept through a minimise and a change of application
date: 2026-12-22
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.2.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b02020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@584e54a9
  emeraude-engine: develop@2a51c2d7
  emeraude-base: develop@02a9700
idle: true
supersedes: []
tags: [pause, core, on-demand, rendering, console, window, editor, peer]
---

# A paused engine that draws on demand, on macOS

## Goal

Does the drawing on demand of a paused engine, proven on Linux (`2026-12-22-rtx-3070-ti-paused-engine-draws-on-demand.md`),
hold on macOS? Run by the macOS peer session, recorded from its report.

## Setup

- Release and Debug arm64 trees at the heads above: 0 error, 0 warning; `-fsyntax-only -Wdocumentation -Werror` on the
  touched `.cpp` files, 22 of 22 in the two configurations.
- `default` unless said, a new CEF cache per launch, test ports. No build and no analysis during the measurements. A frame
  count is the difference of two `getFrameDiagnostics()`. Every picture comes from `screenshot()`, none from the screen.
- The screen was locked, except for the change of application.

## Results

| Case | Expected | Measured |
|---|---|---|
| paused, at rest (window-less) | 0 frame | 0 in 1 s, 0 in 3 s; running, 276 a second |
| CPU, paused, three windows of 6 s (one core = 100 %) | 5.8 to 8.3 %, the lot before | 4.8, 5.6, 4.8 % (main thread 1.48, 2.24, 1.40 %); running 95.9 % |
| `screenshot()` in a pause | under 1 s | 0.189 s window-less (1280 × 720), 0.30 to 0.50 s with a window (up to 2560 × 1440); 0 frame 4 s later |
| a menu over the paused scene | on the picture, then 0 frame | on the picture; 0 frame 4 s after it opened, 0 after it closed; the scene before / after: 0.005 |
| the window resized to 1000 × 600, against the resume | 0.06 to 0.65 | 0.009 (p99 0), 0.011 under the validation layer; two pictures of the running scene 1 s apart: 0.002 and 0.004 |
| minimised then restored | still paused | still paused, 64 frames then 0, the picture identical within 0.002 |
| another application in front, then back | still paused | still paused, the picture identical within 0.013 |
| the camera panel, with a window | drawn while shown | 61 frames a second at 2 s, 58 at 6 s; closed, 0 |
| the editor, with a window | drawn while open | 60 and 59 frames a second; closed, 0 |
| `Stage.loadDemo(labyrinth)` in a pause | the pause is lifted | `The user-application resumed !`; 21 frames a second at 2560 × 1440, 34 to 36 at 2000 × 1200 |
| `water-world`, a menu opened and closed between two pictures | 0.00 | 0.12 (p99 2): Observations |
| `tools/mcp-conformance.py`, paused | 2209 passed, 0 failed | 2209 passed, 0 failed |

**Stops**, from the request to the end of the process; exit 0, `Log file closed properly` once, no process left:

| Request | State | Duration | `CefShutdown() took` |
|---|---|---|---|
| `Core.shutdown()`, window-less | paused | 0.163 s | 21.25 ms |
| `Core.shutdown()`, with a window | paused | 0.187 s | 24.86 ms |
| SIGTERM | paused | 0.129 s | 20.05 ms |
| SIGINT | paused | 0.139 s | 21.75 ms |
| SIGTERM, two launches | running | 0.213, 0.162 s | 19.79, 22.16 ms |
| `Core.shutdown()`, validation layer | running | 0.169 s | 23.24 ms |
| `Core.shutdown()`, Debug | paused | 0.354 s | 28.11 ms |

**Validation layer**, inserted, with a window, one launch (a screenshot, a menu, a resize, a minimise and a restore, the camera
panel, the editor, a scene loaded in a pause): 0 `VUID-`.

**Debug**: menu, camera panel, editor, resume, stop: all pass, 0 frame at rest; a screenshot takes 1.08 to 1.21 s.

**The analysis of the lot**: clang-tidy 0 on the changed lines (17 TUs); cppcheck 0 (1 + 16 TUs, 115 s); include-what-you-use
asks for changes in 11 engine files, none on Linux (`docs/static-analysis-ledger.md`, the row of this lot).

## Observations

- **The waves do not move in a pause, but two pictures of it are not identical**: six captures 4 s apart in ONE pause, two
  launches, differ by 0.15 to 0.19 window-less and 0.22 to 0.27 with a window, with or without a menu between them, and do
  not drift (first against last: 0.17 and 0.27). Captures 1 and 4, 2 and 5 are identical (0.000). The difference sits on the
  contours (shore, palms, foam), not on the surface; running, one second changes 5.97. The peer's reading: the phase of the
  temporal jitter when the drawing stops. Not proven by a run without temporal anti-aliasing.
- ⚠️ **Older than this lot: the editor's key ends a window-less instance with a SIGSEGV**, 2 of 2, one paused, one running
  (`KERN_INVALID_ADDRESS at 0x90`, main thread): `glfwSetInputMode` ← `Input::Manager::unlockPointer()` ←
  `Scenes::Editor::Manager::activate()` ← `Scenes::Manager::toggleEditorMode()` ← `Core::onKeyRelease()`. Known:
  `docs/todo/editor-toggle-aborts-a-window-less-instance.md`.
- The camera panel is never drawn in a window-less instance, on purpose: its key wakes the engine for 3 s, then 0 frame. That
  test needs a window.
- The only `[Error]`: `There is no audio input device on the system!`.
- Not tested: the window's close button, SIGHUP, the picture against what the screen really shows.

## References

- `docs/subsystems/source-tree/02-main-components.md` § *Core - Drawing during a pause*.
- `docs/rundb/2026-12-22-apple-m6-paused-engine-one-main-loop-validation.md`, the lot before.
