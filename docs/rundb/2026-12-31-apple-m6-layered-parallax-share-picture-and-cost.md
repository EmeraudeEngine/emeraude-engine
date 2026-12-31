---
id: 2026-12-31-apple-m6-layered-parallax-share-picture-and-cost
title: The averaged share of the march on an Apple M6, its picture and what it costs
date: 2026-12-31
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4), no mesh shader"
    os: "macOS 27.2.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@adf95710 (new); main@15dbd83c (the binary of before, kept beside)
  emeraude-engine: develop@72558673 (new); develop@8ad709f8 (before)
  emeraude-base: develop@48ac427 (new); develop@dc95e04 (before)
  projet-alpha.data: main@35623a5
idle: true
supersedes: []
tags: [validation, measurement, ab, materials, layered-material, parallax, terrain, macos, moltenvk, cost]
---

# The averaged share of the march on an Apple M6, its picture and what it costs

## Goal

The share of a layer in the march of the parallax became its height averaged over the depth of the relief
(engine 72558673, run `2026-12-31-multi-layered-parallax-shares-of-the-march`, judged on an Intel integrated GPU). On
the device where the curtains were first seen: are they gone, are the crests of a rock slope kept, and what does the
averaged read cost? The item `layered-parallax-curtains-where-a-thin-layer-covers` asked for both.

## Setup

A peer session ran it; these are its lines, scrubbed of paths. Reconfigured, Release build exit 0, 30 steps, 0 error,
0 warning. The binary of before was copied before the pull and run from a folder and a cache of its own; the framework
each launch loaded was read with `lsof`. Journal: "Mesh shaders not supported by this device." and "Terrain
'TerrainSceneFloor': no detail window, the device has no mesh shader. The CDLOD draws the whole ground, its relief is
the parallax of the material."

Demo `terrain`, the options and the poses of the run of the shares: `shore-low` ((794.29, 201.06, 1763.57) looking at
(800.0, 199.63, 1763.0)) and `rock` ((22.0, 317.70, -45.0) looking at (32.0, 321.60, -55.0)), the count of steps set
by `Core/Graphics/Texture/POMIterations` (0, 4, 16).

- **Round 1, the picture**: 5 launches (new at 0 / 4 / 16 steps, before at 4 / 16), the validation layer inserted, the
  exposure pinned.
- **Round 2, the cost**: 25 launches, no layer, the GPU profiler on, 5 per configuration, the order reversed every
  other round; one reading per launch and pose, the average of the zone `ScenePass` over 7 s. Then 10 more launches at
  0 steps, 5 for each binary, same method.

Machine: nothing else built or ran; before each round the processor 97 to 99 % idle, 77 to 78 % of the memory free; a
terminal, an IDE's toolbox and system processes at a few percent each.

## Results

**Round 1**: every launch exit 0, 0 `ID:VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`, the journal closed properly.

- `shore-low`, 4 steps: no curtain. Before: tufts drawn down into wide skirts. New: small separate tufts.
- `shore-low`, 16 steps: no stacked slice. Before: thin horizontal shelves at many tuft edges. New: none seen.
- On the crop (0,330)-(320,570), mean absolute difference in levels of 255: new 4 against new 16 steps 1.20; before 4
  against before 16 steps 2.76; two pictures of one launch 0.25.
- `rock`, 4 steps: the crests are there (dark ledges, grass standing over the rock), at the places of the binary of
  before and a little softer; not a carpet. The rock face is made of rounded bumps in both, slightly more regular in
  the new one. Before against new, lower half: 2.88 (two pictures of one launch: 0.41).
- ⚠️ Under some tufts of grass on the slope, short vertical streaks remain, before and new, at 4 and 16 steps. No
  geometry picture exists on this device to judge them against.

**Round 2**, `ScenePass` in ms, median [min – max] of 5 launches:

| Pose | Steps | Before | New | The averaged read |
|---|---|---|---|---|
| rock | 0 | 3.074 [3.069 – 3.084] | 3.088 [3.070 – 3.116] | +0.014 |
| rock | 4 | 3.799 [3.788 – 3.801] | 4.458 [4.441 – 4.460] | **+0.66** |
| rock | 16 | 4.175 [4.169 – 4.194] | 5.100 [5.095 – 5.117] | **+0.93** |
| shore-low | 0 | 4.047 [4.036 – 4.050] | 4.058 [4.053 – 4.067] | +0.011 |
| shore-low | 4 | 4.511 [4.511 – 4.519] | 4.774 [4.762 – 4.777] | **+0.26** |
| shore-low | 16 | 4.746 [4.737 – 4.751] | 5.076 [5.070 – 5.081] | **+0.33** |

(The new binary at 0 steps in the first 25 launches: rock 3.080 [3.070 – 3.099], shore-low 4.052 [4.046 – 4.057].)

The whole parallax against 0 steps: at `rock`, 4 steps +0.72 → +1.38 ms and 16 steps +1.10 → +2.02 ms; at `shore-low`,
4 steps +0.46 → +0.72 ms and 16 steps +0.69 → +1.02 ms. Frames per second, median: `rock` 68.7 at 0 steps, 65.5 → 62.9
at 4, 64.2 → 60.5 at 16; `shore-low` 59.2, 57.7 → 56.8, 56.9 → 55.9. At 0 steps: whole frame 11.708 / 11.718 ms at
`rock`, 13.903 / 13.909 ms at `shore-low`, 68.6 / 68.6 and 59.2 / 59.2 frames per second.

Captures: 20 added, 20 deleted, each proven by its sha256; the folder back to its count. No instance left running.

## Observations

- **The picture is right on the device which showed the defect**: the item's question for macOS is answered.
- **The averaged read nearly doubles the price of the parallax on a rock slope**: +0.66 ms at 4 steps, where the whole
  parallax cost +0.72 ms before. At 0 steps the two binaries cost the same (0.01 ms): the march alone carries it.
- **Most of it does not grow with the count of steps** (+0.66 at 4, +0.93 at 16). A pixel reads the relief once, then
  once per linear step until it crosses, then a fixed count of bisections: the fixed calls dominate, and each call now
  reads a layer which covers in part twice (its fine height and its averaged one; three planes each when it is
  triplanar, as the rock is).
- At `shore-low` and 0 steps the two sets of five do not overlap (4.036 – 4.050 against 4.053 – 4.067): an offset of
  about 0.01 ms may be real (another folder and cache for the binary of before, or another change between the two
  heads); 4 % of the smallest figure above.
- The binary of before also lacks two lots which do not touch the materials (console commands of the physics joints,
  MIDI music).
- A figure of 2026-12-30 on this device (+0.64 ms for the parallax) was taken at another rock pose: not comparable.

## References

- Item `layered-parallax-curtains-where-a-thin-layer-covers`; graphics doc 63 § The parallax of the layers, § Cost,
  Known gaps.
- Earlier runs: `2026-12-31-multi-layered-parallax-shares-of-the-march`,
  `2026-12-30-multi-layered-parallax-on-macos-and-windows`.
