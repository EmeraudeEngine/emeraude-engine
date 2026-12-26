---
id: 2026-12-26-rtx-3070-ti-first-explosion-built-in-the-background
title: The first explosion of a scene, its shaders built in the frame then on the thread pool, RTX 3070 Ti
date: 2026-12-26
kind: ab
machines:
  - hardware: "Desktop, Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB (+ Intel UHD 770)"
    os: "Debian 13, Linux 7.2.9"
    driver: "'NVIDIA GeForce RTX 3070 Ti', driver 'NVIDIA' (620.70.10), Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@ce23f51c
  emeraude-engine: develop@1f96b84f (before), the same with the working tree of the change (after)
  emeraude-base: develop@1dc471f
idle: false (the desktop's applications open and at rest, no build, no other instance; the effect measured is 20 times larger than what they cost)
supersedes: []
tags: [explosion, volumetric, pipeline, stall, ab]
---

# The first explosion of a scene, built in the frame then in the background

## Goal
How long is the longest frame when something explodes for the first time in a scene, with the shader caches empty and full?

## Setup
- `physics-debug`, `--window-less` (1280 x 720), `--disable-cef --disable-audio --set-vk-layers=`, a settings copy (temporal anti-aliasing on),
  ray-traced lane.
- "Caches empty": a cache directory of its own (the engine's SPIR-V and pipeline caches) and `__GL_SHADER_DISK_CACHE=0` (the driver's). "Caches full": a
  second launch on a directory already used, the driver's cache on.
- Five seconds after the load, `Core.RendererService.temporalCapture(60, 6, "Core.SceneManagerService.BlastVolume.detonate(E, -30, 0, -30, barrel, 4, 60000,
  1.7)")`: the times of the frames around the explosion. A second explosion three seconds later is the control.
- The demos of the testbed announce their explosions (`Scene::expectCombustion()`); "not announced" is a build whose announcement was removed for the run.

## Results
| Longest frame, ms | First explosion | Second explosion | Drawn after |
|---|---|---|---|
| Before, announced, caches empty | **656.3** | 4.2 | in that frame |
| After, not announced, caches empty, two launches | 30.2, 31.1 | 4.1, 4.3 | 371, 299 ms |
| After, not announced, caches full | 14.6 | 4.3 | 13 ms |
| After, announced, caches empty | 21.3 | 4.2 | at once |
| After, announced, caches empty, validation layer | 21.0 | 4.9 | at once |
| After, announced, caches full | **4.6** | 4.2 | at once |

Other scenes, after, announced, caches empty: `animation-debug` 23.0 (second 9.9), `coordinates-debug` 20.5 (4.5), `light-and-shadow-debug` 49.4 (9.2; 10.3 then 9.4
with full caches).

The 656 ms, from the journal of the run: four pipelines of the march 68, 52, 211 and 157 ms ("Slow pipeline creation"), the two of the clouds about 45 and
42, the detail noise and the images about 28, the scene target and the passes which follow it built again 26 to 30.

0 `VUID-`, 0 `[Error]`, exit code 0 in every run.

## Observations
- Before, the announcement prepared nothing: `physics-debug` announces, and froze all the same.
- What stays with empty caches is not the fire: the last files written in the SPIR-V cache at the explosion are `DeferredLightResolveFS` and, in
  `light-and-shadow-debug`, two `CombineFS`: the first lamp of the scene, here the explosion's light.
- With empty caches the pass is ready 0.8 to 7 s after the scene: the rendering thread is inside its first frames, which compile the pipelines of the scene
  itself (36 slow ones in `game-logic`, the last 5.9 s after the load, the fire ready 1.3 s later). With full caches: 0.4 s.

## References
- `docs/subsystems/graphics/50-the-volumetric-explosion.md` (The first explosion), `docs/subsystems/graphics/13-12-post-processing-effects/31-an-effect-that-is-not-created-is-never-recorded.md`,
  item `docs/todo/fire-and-explosion-volumes.md`.
- `2026-12-26-apple-m6-overlapping-explosions-corrected`: the freeze of about a second which started this.
