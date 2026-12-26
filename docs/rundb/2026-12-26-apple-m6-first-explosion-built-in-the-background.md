---
id: 2026-12-26-apple-m6-first-explosion-built-in-the-background
title: The first explosion of a scene on Apple M6, its shaders built in the background
date: 2026-12-26
kind: ab
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "MoltenVK 1.4.2, Vulkan 1.3.357, com.apple.AGXG18G 363.5.5"
build: Release
heads:
  projet-alpha: main@ce23f51c
  projet-alpha.data: main@d4ec38c
  emeraude-engine: develop@80d3432d (new), develop@1f96b84f (old)
  emeraude-base: develop@1dc471f
idle: false (no other instance, no build; load average 5.8 before the old binary, 3.4 and 2.2 before the two launches of the new one)
supersedes: []
tags: [ab, validation, explosion, volumetric, pipeline-cache, stall]
---

# The first explosion of a scene on Apple M6, its shaders built in the background

## Goal
Is the freeze of about a second at the first explosion (`2026-12-26-apple-m6-overlapping-explosions-corrected`) gone with the shaders built on the thread pool?

## Setup
- `physics-debug`, headless 1280 x 720, screen-space lane, `TemporalAA/Enabled` true, `Core/Graphics/GPUProfiler/Enabled` true, no validation layer, a new empty
  folder given to `--cache-directory` at each launch, 15 s of wait after the load. The three binaries ran from copies at new paths.
- `temporalCapture(60, 6, …)` around `BlastVolume.detonate(E, -30, 0, -30, barrel, 4, 60000, 1.7)`, then the same three seconds later (the control).
- Then, with the validation layer proven loaded: `Core.shutdown()` as soon as the scene is loaded; and the pictures of the earlier runs (mode `live`).

## Results
Build: 278 steps, 0 error, 0 warning.

| Launch | First explosion, longest / median, ms | Second explosion | "Slow pipeline creation" after the first `detonate` | The pass ready after |
|---|---|---|---|---|
| Old | **884.2** / 12.0 | 10.5 / 9.3 | four: 211, 161, 221, 193 ms | in that frame |
| New, 1 | **126.9** / 9.8 | 10.5 / 9.5 | one: 115 ms | 3647 ms, before the `detonate` |
| New, 2 | 14.2 / 9.5 | 10.2 / 9.5 | none | 357 ms |

- New 1 is the cold one: 77 slow creations in its journal. New 2 has none although the engine's cache was empty: the system most likely served its own shader
  cache, so its 14 ms is the figure of a warm launch.
- Shutdown during the preparation: exit 0 in 0.6 s, 0 `VUID-`, no "What draws the flames" line. The system's cache was warm: this is not a shutdown during a long
  compilation. 6 `[Error]` lines: two sprite materials the thread pool refused while it stopped.
- Pictures: 0 `VUID-`, 5 `[Error]` lines (the refusals the script provokes), exit 0; 0.7 to 1.2 levels of 255 from the RTX 3070 Ti, 0.14 to 0.40 from the old
  binary on the same machine, no pixel above 16.

## Observations
- The 115 ms left: "an unlabelled pipeline", on the thread which renders, right after `FullscreenPostProcessVS` is read from the SPIR-V cache. By reading the code
  and from the RTX 3070 Ti run, the deferred resolve of the punctual lights, created in the frame of the first lamp of the scene, here the
  explosion's own light. Not proven on this machine: the pipeline has no label.
- Not run: a second cold launch of the new binary, a shutdown during a cold compilation, `game-logic`, the base suite (unchanged), Debug.

## References
- Graphics doc 50 § *The first explosion*; `2026-12-26-rtx-3070-ti-first-explosion-built-in-the-background`.
- Items `logic-stalls-on-runtime-pipeline-compile` (its decision 11 covers the deferred resolve), `label-effect-and-compute-pipelines`.
