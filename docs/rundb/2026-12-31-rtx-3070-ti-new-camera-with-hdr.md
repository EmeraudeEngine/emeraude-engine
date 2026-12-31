---
id: 2026-12-31-rtx-3070-ti-new-camera-with-hdr
title: "The picture of a scene made by the console, before and after a new camera has its HDR on"
date: 2026-12-31
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "nvidia 620.70.10"
build: Release
heads:
  projet-alpha: main@98cba0e8 (before - main@4ae6443d)
  emeraude-engine: develop@68748ef5 + the change of this run (before - d9c37e35, published as 29e7b125; the image viewer's before - an older build of the same day)
  emeraude-base: develop@aa9602c (before - develop@a75349e)
  projet-alpha.data: main@7838898
idle: false (several instances side by side; nothing here is read from a clock)
supersedes: []
tags: [console, camera, exposure]
---

# The picture of a scene made by the console, before and after a new camera has its HDR on

## Goal

Does the camera's HDR explain the white picture of a scene made by the console? Is the picture exposed once a new camera has it? Does `Camera.enableEffect()` switch the four effects, and does the image viewer keep its raw values?

## Setup

- The downstream testbed, `--window-less --set-vk-layers=VK_LAYER_KHRONOS_validation`, own configuration, caches and ports, 1280 × 720. No demo active (`Stage.unloadAct(1)`), scenes of boundary 100 m, the camera at (0, 5, 20), one picture 5 s after the scene.
- "Sky": `createScene(Probe, 100, Obs, 0, 5, 20, Miramar, default)`. "No sky": the same without its last two arguments, then `setGround(default)`. "JSON": the sky with `ApplyLighting`, a `Basic` ground, a camera. "JSON, no camera": the engine
  makes a default one.
- The refusals: a copy of the settings with `Core/Graphics/PostProcessing/{DepthOfField,MotionBlur}/Enabled` false, another with both true.

## Results

Levels of 255, upper half of the picture (the sky) then lower half (the ground):

| Scene | Before: mean, white pixels | After: mean, white pixels |
|---|---|---|
| Sky | 255.0 / 255.0, 100 % / 100 % | 114.2 / 89.7, 0 / 0 |
| JSON | 255.0 / 255.0, 100 % / 100 % | 75.9 / 186.7, 0 / 0 |
| JSON, no camera | 255.0 / 255.0, 100 % / 100 % | 135.7 / 75.0, 0 / 0 |
| No sky | 0.0 / 240.8, 0 / 94.4 % | **the same** |
| No sky, `setExposure(Obs, ObsCamera, 8, 0.008, 100)` | not measured | 0.0 / 126.6, 0 / 0 |

- `attachCamera()` on a second node: exposed too, `"HDR": true`.
- `enableEffect(…, HDR, 0)`: all white again; `(…, HDR, 1)`: 114.2 / 89.7 again.
- Depth of field, motion blur and bloom switched on together, at a pinned exposure, focus at 0.3 m: 4.03 levels of mean difference, 82 at most; switched off: the first picture, to the pixel.
- Settings that refuse: `The settings refuse DepthOfField: 'Core/Graphics/PostProcessing/DepthOfField/Enabled' is false. It is read when the application starts.`, the same for `MotionBlur`; the camera is left as it was. Switching one off is accepted.
- An unknown effect, entity or component, a missing argument: refused, each with its reason.
- Image viewer, a chart of 960 × 540 opened by `Core.openFiles()`: the same picture before and after, to the pixel.
- `tools/mcp-conformance.py`: 2582 checks, 0 failed. `tools/console-conformance.py`: 6962 checks, 0 failed.
- Every launch: exit 0, 0 `VUID-`, 0 `[Error]`.

## Observations

- Without a sky the picture stays white, and black above: the meter averages the logarithm of the whole frame, the black background included. It reads 0.156 nits (`getFrameDiagnostics()`) and asks for ISO 12 800 at 1/60 s. A pinned exposure gives the right picture. Item `automatic-exposure-is-fooled-by-a-black-background`.
- `PostProcess.*` still does not exist for such a scene: the chain the renderer makes for a camera is not given to the console, on purpose (`Scenes::Manager::enableScene()`).
- The first run of the two conformance benches failed on the new command: they sent a word that is none of the choices before the wrong value they were to test. They now send a named value there.
- Not seen: the motion blur alone (nothing moves in these scenes), an orthographic camera (no command makes one; its refusal was read, not run).

## References

- `docs/ai-runtime-control.md` § Driving an entity's components, `docs/subsystems/graphics/13-12-post-processing-effects/23-background-photometric-contract-the-sky-is-a-light-source-au.md` § Physical camera.
