---
id: 2026-12-26-rtx-3500-ada-first-explosion-built-in-the-background
title: The first explosion of a scene on an RTX 3500 Ada under Windows, its shaders built in the background
date: 2026-12-26
kind: ab
machines:
  - hardware: "Laptop, Intel Core i7-13850HX, 80 GB RAM, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 (26H2)"
    driver: "'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@ce23f51c
  projet-alpha.data: main@d4ec38c
  emeraude-engine: develop@80d3432d (new), develop@1f96b84f (old)
  emeraude-base: develop@1dc471f
idle: true (no other instance, no build; CPU 4 to 5 %, GPU 0 to 3 % before the launches; the reading failed before the last one)
supersedes: []
tags: [ab, validation, explosion, volumetric, pipeline-cache, stall]
---

# The first explosion of a scene on an RTX 3500 Ada under Windows, its shaders built in the background

## Goal
Does the first explosion still freeze the picture under Windows, and does MSVC build the change?

## Setup
- `physics-debug`, headless 1280 x 720, ray-traced lane, `TemporalAA/Enabled` true, `Core/Graphics/GPUProfiler/Enabled` true, no validation layer, a new empty folder
  given to `--cache-directory` at each launch.
- `temporalCapture(60, 6, …)` around `BlastVolume.detonate(E, -30, 0, -30, barrel, 4, 60000, 1.7)`, then the same three seconds later (the control).
- Then, with the validation layer proven loaded: `Core.shutdown()` once the scene is loaded; and the pictures of the earlier runs (mode `live`).

## Results
Build (MSVC 14.44): 274 steps, 0 error, 0 warning.

| Launch | First explosion, longest / median, ms | Second explosion | The pass ready after |
|---|---|---|---|
| Old | **167.7** / 3.5 | 11.3 / 3.1 | in that frame |
| New, 1 | **8.1** / 3.0 | 10.7 / 3.0 | 502 ms, long before the `detonate` |
| New, 2 | **7.8** / 3.0 | 10.6 / 3.0 | 546 ms, the same |

- No "Slow pipeline creation" in any journal, the old binary's included: no single pipeline reached 50 ms. The journal does not itemise the 167.7 ms.
- Exit 0 and 0 `[Error]` in the three launches.
- Shutdown: exit 0, 0 `VUID-`, 0 `[Error]`, 0.5 s. ⚠️ The preparation (593 ms) ended as the command left: the wait for a running job is not exercised here.
- Pictures: 0 `VUID-`, 5 `[Error]` lines (the refusals the script provokes), exit 0; contact sheet 0.73 of 255 from the RTX 3070 Ti (max 15), 0.41 from the old
  binary on the same machine (max 8).

## Observations
- ⚠️ Not cold: the driver's own shader cache was neither emptied nor disabled, and the old binary had already run on this machine. A really cold machine would freeze
  longer with the old binary, and the new numbers are not cold ones either.
- The second explosion holds a frame of about 11 ms, the 4th, in the old binary too (about 4 ms on the RTX 3070 Ti). Cause not looked for.
- Not run: a shutdown during the preparation, a cold driver cache, a scene which announces nothing, the Intel UHD, the screen-space lane, a window, a resize,
  `game-logic`, Debug, the base suite (unchanged).

## References
- Graphics doc 50 § *The first explosion*; `2026-12-26-rtx-3070-ti-first-explosion-built-in-the-background`,
  `2026-12-26-apple-m6-first-explosion-built-in-the-background`.
