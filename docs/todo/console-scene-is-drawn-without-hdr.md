---
id: console-scene-is-drawn-without-hdr
title: A scene made by the console is drawn without its HDR chain
status: open
priority: high
scope: Scenes/Manager.console.cpp (createScene), Scenes/DefinitionResource.cpp (the cameras of a JSON scene)
opened: 2026-12-31
tags: [console, camera, exposure, defect]
---

# A scene made by the console is drawn without its HDR chain

## Why

`createScene()` builds a bare camera: `Camera.getState()` answers `"HDR": false`, and `PostProcess.*` does not exist for such a scene. The picture is then not exposed: on 2026-12-31, `createScene(…, Miramar)` with a
ground gave a picture all white (255 everywhere) at the default exposure and at f/8, 1/125 s, ISO 100; without a sky, all black at f/2.8 and at f/22, 1/8000 s. `setExposure()` answers that the exposure is pinned, and
nothing changes. Yet `docs/ai-runtime-control.md` gives this command, then a screenshot, as the way for an AI to build a scene and check it.

No console command turns the chain on: `Camera.*` has no HDR.

## What remains

- Confirm the cause: the same scene with `Camera::enableHDR(true)`. Not tried: only the state was read.
- Give the camera of `createScene()`, and the one of a JSON scene, what a viewer's camera gets (`EffectsToolkit/CameraPresets.cpp`). Whether a console command must also switch it is the owner's choice.
- Proof: a picture of the ground and of the sky, exposed, for both ways of making a scene; then reread the examples of the doc.

## References

- `docs/subsystems/graphics/59-the-water-and-what-stands-before-it.md` (a bare camera), run `2026-12-31-rtx-3070-ti-console-ground-extent`.
