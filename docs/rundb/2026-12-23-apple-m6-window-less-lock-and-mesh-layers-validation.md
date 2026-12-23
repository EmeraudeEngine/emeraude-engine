---
id: 2026-12-23-apple-m6-window-less-lock-and-mesh-layers-validation
title: The pointer lock without a window and the layers of a published mesh, on macOS - the crash is gone, the same rebounds to the bit
date: 2026-12-23
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.2.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b02020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release, and Debug where said
heads:
  projet-alpha: main@4a6753b4
  emeraude-engine: develop@396e4f08
  emeraude-base: develop@02a97008
idle: unknown (not stated by the report)
supersedes: []
tags: [window-less, input, editor, crash, loading, physics, peer]
---

# The pointer lock without a window and the layers of a published mesh, on macOS

## Goal

Two changes proven on Linux (`2026-12-23-rtx-3070-ti-pointer-lock-without-a-window.md`,
`2026-12-23-rtx-3070-ti-mesh-layers-read-once-published.md`): do they hold on macOS, where the first defect was a crash two times
of two on 2026-12-22? Run by the macOS peer session, recorded from its report.

## Setup

- The testbed, `--disable-cef`, each launch with its own configuration and cache folders. The keys, the click and the scene
  changes come from the remote console, about 1 s apart (5 s between two scene changes).
- The validation layer where the table says so, proven loaded:
  `Insert instance layer "VK_LAYER_KHRONOS_validation" (…/libVkLayer_khronos_validation.dylib)`.
- The pictures come from `screenshot()` and were looked at.
- The launch with a window (1280 × 720, a framebuffer of 2560 × 1440) came an hour later, the screen unlocked, nobody at the
  keyboard or the mouse during the test.

## Results

**Builds**: Release and Debug, 0 error, 0 warning; `-Wdocumentation -Werror` on the five touched sources with both sets of options, 10 of 10.

**The pointer lock without a window**, `light-and-shadow-debug`: the editor's key, a click, the editor's key, the mouse-lock key twice, then
`Core.shutdown()`:

| Launch | Crash | Exit | Stop | `VUID-` |
|---|---|---|---|---|
| Release, validation layer | no | 0 | 0.147 s | 0 |
| Debug, validation layer | no | 0 | 0.364 s | 0 |
| Release, the engine paused before the editor's key | no | 0 | 0.151 s | without the layer |

On the first picture of each launch: "Selected entity: 'MultiLayerMesh5'", "Editor mode activated.", the palm outlined, trunk and
leaves. On the second: "Mouse lock : ON", "Editor mode deactivated.", no outline. The paused engine shows the same and stays paused.

**The pointer lock with a window**, Release, validation layer, `Core.InputManagerService.pointerState()` after each key: the answers
of Linux and Windows; exit 0, 0 `VUID-`, stop 0.239 s

| After | isPointerLocked() | GLFW cursor mode | Dispatch |
|---|---|---|---|
| the launch | false | NORMAL (visible, not grabbed) | absolute |
| the mouse-lock key | true | DISABLED (invisible, grabbed) | relative (FPS) |
| the same key | false | NORMAL (visible, not grabbed) | absolute |
| the mouse-lock key, then the editor's | false | NORMAL (visible, not grabbed) | absolute |

**The scene changes**, Release: three launches of seven changes (`node-relation` / `default`), exit 0, the 21 loads answer "loaded and
active", no "Unable to load the movie".

**A probe drawn at each frame**, `reflexion-debug`, `reflection=camera-continuous`, validation layer: exit 0, 0 `VUID-`; the sphere reflects
the palm, the sky with the sun, the dragon and the paving.

**The balls** of `game-logic`, Release: 50 first rebounds, all at the ratio 0.8499151260547164, one of them from -13.69207 to
11.6370974 m/s at cycle 83: the three numbers of Linux.

Nine launches, nine exits 0, "Log file closed properly" each time, no crash report.

## Observations

- include-what-you-use asks for changes in four of the touched files, none on Linux: `<string_view>` in `Input/Manager.hpp` and
  `Scenes/Scene.rendering.cpp`, `<ranges>` removed from `Input/Manager.cpp` and `Scenes/AbstractEntity.cpp`. The change touches none
  of these includes. Not applied.
- With a window, the journal never says "Raw mouse motion enabled!": expected, GLFW offers no raw motion on macOS
  (`_glfwRawMouseMotionSupportedCocoa()` answers false).
- Not tested: the cursor seen or moved by a person (the keys come from the console, the state from GLFW); Debug with a window; the
  race itself, no ThreadSanitizer build there; the engine with its web interface.

## References

- `docs/subsystems/input/05-the-pointer-lock-without-a-window.md`,
  `docs/subsystems/scenes/12-frame-synchronization-double-buffering-contract.md` (rule 5).
- The crash on this machine: `2026-12-22-apple-m6-paused-engine-draws-on-demand-validation.md`.
