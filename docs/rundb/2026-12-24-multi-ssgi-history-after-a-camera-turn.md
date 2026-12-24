---
id: 2026-12-24-multi-ssgi-history-after-a-camera-turn
title: The step on the floor after a camera turn is the screen-space indirect diffuse's history, on every device
date: 2026-12-24
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "NVIDIA 620.70.10, Vulkan 1.4.357; llvmpipe (LLVM 19.1.7, 256 bits), Mesa 26.3.3 built from source, Vulkan 1.4.363"
build: Release
heads:
  projet-alpha: main@82c34272
  emeraude-engine: develop@a0511f63
  emeraude-base: develop@f6567fb
idle: false (up to four instances at a time; pictures at a pinned exposure, the time given in frames where the rate was limited)
supersedes: []
tags: [ssgi, gi, temporal, screen-space, llvmpipe]
---

# The step on the floor after a camera turn

## Goal

The run `2026-12-24-multi-llvmpipe-anisotropic-cube-edge` left one difference NOT explained: with the camera turned to a
corner of the cube, the floor had a vertical step near column 515 on llvmpipe and none on the RTX 3070 Ti. The driver or
the engine?

## Setup

`default`, `--window-less --disable-cef`, 1280 x 720, the validation layer on, caches and a settings copy of their own,
`LightingLane` = `ScreenSpace` unless said otherwise. Through the console:

```
Core.SceneManagerService.setBackground(Backrooms, 1)
Core.SceneManagerService.Camera.setExposure(Head, Eyes, 8.0, 0.008, 12800)
Core.SceneManagerService.Act.lookAt(-10, 11.655, -10)      (from the start view, along -Z: 45 degrees aside, 35 up)
Core.RendererService.screenshot()                           (repeated)
```

"Step": mean of 6 pixels right of the line minus 6 pixels left of it, over rows 645 to 715, on the mean of the three
channels, over 255. "Floor": columns 560 to 640, rows 650 to 715, minus the last picture of the series. The frame rate is
limited with `Core/Video/FrameRateLimit`. The slow turn is 12 `lookAt()` one after the other.

## Results

The step's place: a vertical plane through the camera, x / z = 1.62 to 1.65 on the ten rows measured. The start view's
edge is at 640 / 392.9 = 1.629.

RTX 3070 Ti limited to 5 FPS, and llvmpipe (5 to 17 FPS), seconds after the first picture:

| RTX, s | 0 | 2.0 | 3.9 | 6.0 | 8.0 | 10.0 | 12.0 | 13.9 | 18.0 | 22.0 | 25.9 | 29.9 | 33.7 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| step | 19.2 | 16.2 | 12.5 | 9.7 | 7.9 | 6.4 | 5.1 | 4.1 | 2.5 | 1.6 | 1.0 | 0.6 | 0.2 |
| floor | 24.1 | 18.2 | 14.5 | 12.0 | 10.0 | 8.4 | 7.0 | 5.8 | 3.9 | 2.4 | 1.3 | 0.5 | 0 |

| llvmpipe, s | 0 | 2.1 | 3.9 | 5.7 | 7.8 | 9.5 | 11.6 | 13.3 | 17.1 | 20.7 | 24.3 | 28.2 | 31.6 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| step | 21.3 | 13.8 | 9.9 | 7.4 | 6.0 | 4.6 | 3.5 | 2.8 | 1.6 | 0.8 | 0.5 | 0.2 | 0 |

| Other runs | First picture | Then |
|---|---|---|
| RTX 3070 Ti, no limit (~600 FPS) | step 16.7, floor 20.2 | step -0.2 at 1.3 s |
| RTX, 60 FPS, instant turn, 0.5 s waited | step 12.0, floor 15.7 | 0 at 4.7 s |
| RTX, 60 FPS, turn in 12 steps | step 6.0, floor 21.0 | step 4.2, floor 11.1 at 0.7 s; 0 at 5.4 s |
| RTX, 5 FPS, ray-traced lane (RTGI) | step 0.7, floor 1.1 | 0.2 / 0.9 at 2 s |
| llvmpipe, `IndirectDiffuse/Temporal/Enabled` = false | the raw estimate, no step visible | every picture identical |

llvmpipe, the effects switched off one at a time: the step stays without `Reflections` and without `AmbientOcclusion`; it
is gone (0 to 0.3) in every combination without `IndirectDiffuse`. 0 `VUID-`, 0 `[Error]`, exit 0 in every run.

## Observations

- The cause is the engine's: item `docs/todo/ssgi-history-keeps-the-previous-view-light.md`. Every device has it; it is
  counted in frames, so a slow one shows it for seconds.
- The earlier run compared a settled picture (RTX, 600 FPS) with one taken a few frames after the turn (llvmpipe). Its
  figures "pixels further than 20 from the RTX 3070 Ti" for the second view hold a part of this step on both sides of its
  comparison; its conclusion on the cube edges (columns 247 and 1033, first view, no turn) is not touched.
- The bright dashes on the horizon of that second view fade the same way.
- NOT verified: another scene, a camera that moves without turning, Windows, macOS.

## References

- `docs/subsystems/graphics/13-12-post-processing-effects/16-gidenoiser-the-shared-gi-temporal-denoiser-component.md`,
  `43-the-temporal-discontinuity-contract.md`.
- The run `2026-12-24-multi-llvmpipe-anisotropic-cube-edge`.
