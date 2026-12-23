---
id: 2026-12-23-rtx-3500-ada-pointer-lock-and-mesh-layers-validation
title: The pointer lock without a window and the layers read once published, on Windows - no crash left, the same contacts
date: 2026-12-23
kind: validation
machines:
  - hardware: "Lenovo laptop, Intel Core i7-13850HX (20 cores, 28 threads), 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 (26H2), MSVC 19.44"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (597.34), driver version 597.34, Vulkan 1.4.329."
build: Release (one launch in Debug, named)
heads:
  projet-alpha: main@4a6753b4a8bd12ad17e38444b7ba209a714b016a
  emeraude-engine: develop@396e4f08a1d8f603d2c76cf69fb44215111d4fb2
  emeraude-base: develop@02a9700817c6756d83b8ad7fe89f9fabc17a7f90
idle: false
supersedes: []
tags: [crash, window-less, input, editor, loading, physics, rendering, windows, peer]
---

# The pointer lock without a window and the layers read once published, on Windows

## Goal

Two changes proven on Linux the same day: the editor's key and the mouse-lock key no longer end a window-less instance
(`2026-12-23-rtx-3070-ti-pointer-lock-without-a-window.md`), and the layers of a mesh are read only once it is published
(`2026-12-23-rtx-3070-ti-mesh-layers-read-once-published.md`). Do they hold on Windows, where the first one ended in
`0xC0000005` in Release and in an assertion in Debug on 2026-12-22?

## Setup

- Release and Debug trees at the heads above: 0 error, 0 warning.
- The testbed, one instance at a time, no CEF, no sound device, a test port, its own configuration and cache folders (empty at
  the first launch). The keys and the click come from the remote console: `keyPress(292, 1)` (the editor), `keyPress(72, 0)`
  (the mouse lock), `mouseClick(640, 400, 0)`.
- The validation layer on the lock without a window and on the probe, proven loaded
  (`Insert instance layer "VK_LAYER_KHRONOS_validation"`); not on the other runs.
- The gate (clang-tidy, cppcheck) ran beside the window-less lock, the balls and the first three probe launches. The scene
  changes, the lock with a window and the last two probe launches had the machine to themselves.

## Results

15 launches: exit 0 each time, 0 `VUID-`, 0 assertion, `Log file closed properly`.

**The lock without a window**, `light-and-shadow-debug`

| Case | Measured |
|---|---|
| Release: the editor, the click, the editor, the lock, the lock | "Selected entity: 'MultiLayerMesh5'", the palm outlined; "Mouse lock : ON"; exit 0 |
| Debug: the same | the same two pictures; exit 0, no assertion |
| Release, the engine paused before the editor's key | "Editor mode activated."; exit 0 |

**The lock with a window**, Release, `Core.InputManagerService.pointerState()` after each key: the answers of Linux

| After | isPointerLocked() | GLFW cursor mode | Dispatch |
|---|---|---|---|
| the launch | false | NORMAL (visible, not grabbed) | absolute |
| the mouse-lock key | true | DISABLED (invisible, grabbed) | relative (FPS) |
| the same key | false | NORMAL (visible, not grabbed) | absolute |
| the mouse-lock key, then the editor's | false | NORMAL (visible, not grabbed) | absolute |

**The layers read once published**

| Case | Measured |
|---|---|
| `default` / `node-relation` in turn, 7 changes 5 s apart, 3 launches | no crash; "Unable to load the movie": 0, 0, 0 |
| `reflexion-debug`, `reflection=camera-continuous`, 5 launches | the sphere reflects the palm, the sky with the sun and the dragon (Observations for two of them) |
| `game-logic`, the first rebound of 50 balls, 3 launches | 50 each; speed after / before: 0.84991418, 0.84991417, 0.84991417 to 0.84991513 |
| the most common rebound | cycle 83, -13.69207 to 11.6370974 m/s, the values read on Linux; 49, 49 and 47 balls of 50 |

**The analysis of the lot**: clang-tidy 0 on the changed lines, 7 TUs; cppcheck 0, 7 TUs. Among the including TUs that are only
reviewed, `Graphics/Renderable/TerrainResource.cpp` was not read (magic_enum's static assertion under clang-cl, a known limit
of the gate there).

## Observations

- **Seven seconds are too short for a picture with an empty texture cache.** One picture of `reflexion-debug` has no ground:
  its normal map was still being compressed, `ReflexionDebugFloor` was loaded at 14.09 s and the screenshot asked at 14.01 s.
  In another launch with an empty cache the ground was loaded at 13.73 s and is on the picture asked at 14.05 s.
- **Unexplained, seen once**: the first launch of `reflexion-debug`, with an empty cache and the gate beside it, answered
  `No frame was presented within 5000 ms` to `screenshot()` and took 6.7 s to stop (exit 0). The four others gave their picture
  and stopped in 0.4 to 0.9 s.
- One to three balls of 50 do not rebound as the others, and their values change from one launch to the next (cycle 84,
  -13.8541498 or -13.8541489 m/s). The reason was not looked for.
- Window-less, `pointerState()` answers `No usable window — pointer state is meaningless.`: the lock was read on the picture.
- The movie refused while its images are released (`docs/todo/movie-refused-while-its-images-are-released.md`) did not show in
  21 changes: that does not prove it absent on Windows.
- The only `[Error]`: `There is no audio input device on the system!`.
- Not tested: the Intel GPU, a real keyboard or mouse, the validation layer with a window, on the scene changes and on the
  balls, CEF. ThreadSanitizer does not exist with MSVC: the race itself is proven closed on Linux only.

## References

- `docs/subsystems/input/05-the-pointer-lock-without-a-window.md`.
- The crash before the change: `docs/rundb/2026-12-22-rtx-3500-ada-paused-engine-draws-on-demand-validation.md`.
