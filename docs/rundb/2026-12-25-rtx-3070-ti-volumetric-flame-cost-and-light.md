---
id: 2026-12-25-rtx-3070-ti-volumetric-flame-cost-and-light
title: The volumetric flame, its cost before and after the reduced pass, and the light its pixels hold
date: 2026-12-25
kind: measurement
machines:
  - hardware: "Intel i9-14900K, 128 GB, NVIDIA RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: "main@f013436e + the lot, not pushed"
  emeraude-engine: "develop@823fb3bd + the lot, not pushed"
  emeraude-base: "develop@d7993ca + the lot, not pushed"
idle: true
supersedes: []
tags: [fire, volumetric, post-process, photometry]
---

# The volumetric flame, its cost before and after the reduced pass, and the light its pixels hold

## Goal

What does a wood fire of 4 m cost, from far to inside it, and what does the reduced pass bring? Do the pixels of a flame hold the
luminous power its author asked for?

## Setup

- `game-logic`, `fire=volume`, headless 1280 × 720, audio off, the ray-traced lane.
- Cost: no validation layer, `Core/Graphics/GPUProfiler/Enabled` true, the engine running, the machine at rest. Four poses in front of
  the fire; 40 readings of the zone `VolumetricMediaEffect` each, 0.06 s apart. One launch per row.
- Light: the validation layer loaded, `TemporalAA` on, bloom off, exposure pinned at f/8, 1/500 s, ISO 100. The fire moved up in the
  air (a test edit) so that no object of the demo stands before it; 30 000 lm; its companion light switched off. Fifteen paused
  frames from three sides, 9 m away. Each screenshot is turned back into nits through the inverse of the tone curve, less a picture of
  the same view at 0 lm; the luminance times the solid angle of each pixel, summed, times the distance squared, is compared with
  the candelas `FlameVolume.getState()` gives for the same pause.
- ⚠️ The LIGHT part ran beside another instance (a scene at 100 % of the GPU): it reads no time, on paused frames.

## Results

Cost of the pass in milliseconds, median [least - most]:

| Program | Out of view | 5.5 m | 3 m | 1.5 m |
|---|---|---|---|---|
| Every pixel, 64 steps, first writing | 0.03 [0.03-0.03] | 0.33 [0.32-0.52] | 1.74 [1.73-1.93] | 3.54 [3.38-3.73] |
| Every pixel, 64 steps, the empty space jumped | 0.03 [0.03-0.22] | 0.32 [0.30-0.51] | 1.55 [1.48-1.76] | 2.90 [2.56-3.25] |
| Reduced pass, 128 steps over the width, run 1 | 0.04 [0.04-0.04] | 0.32 [0.30-0.52] | 0.49 [0.38-0.68] | 0.67 [0.58-0.90] |
| Reduced pass, 128 steps, run 2 | 0.04 [0.04-0.04] | 0.32 [0.30-0.53] | 0.46 [0.42-0.63] | 0.75 [0.68-0.97] |
| Reduced pass, 192 steps (the default), run 1 | 0.04 [0.04-0.04] | 0.44 [0.41-0.55] | 0.62 [0.56-0.82] | 0.95 [0.85-1.18] |
| Reduced pass, 192 steps, run 2 | 0.04 [0.04-0.07] | 0.44 [0.41-0.63] | 0.56 [0.53-0.73] | 0.85 [0.68-1.28] |

Candelas of the pixels over candelas of the light, same frame:

| Side | Ratios |
|---|---|
| Front | 0.989, 0.896, 0.982, 0.835, 0.915 |
| Left | 0.880, 0.976, 0.918, 1.152, 0.886 |
| Corner | 1.166, 0.956, 0.867, 1.063, 0.973 |

Mean 0.964, standard deviation 0.095. The light itself went from 1 450 to 3 040 cd over the fifteen frames, for 2 387 expected on
average (30 000 lm / 4π). 0 `VUID-`, 0 error, exit 0.

## Observations

- 128 steps are cheaper and leave a grain on the small flames; 192 do not.
- The spread of the ratios is expected: a flame is brighter from one side than from another at one moment, its light is not.
- A first series with the fire at its usual place gave 0.46 to 1.10: crates and balls stood before the flame. Look at the pictures
  before believing such a sum.
- Not measured: 1440p, another GPU, several fires.

## References

- Graphics doc 49, item `fire-and-explosion-volumes` (lot 3).
