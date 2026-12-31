---
id: 2026-12-31-multi-layered-parallax-share-read-at-a-level-of-detail
title: The averaged height of the share read once at a level of detail, three forms compared
date: 2026-12-31
kind: ab
machines:
  - hardware: "Desktop, Intel Core i9-14900K 24 cores / 32 threads, 128 GB, its Intel UHD Graphics 770 forced (no mesh shader)"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'Intel(R) Graphics (RPL-S)' (Integrated GPU device, vendor 0x8086, device 0xa780), driver 'Intel open-source Mesa driver' (Mesa 25.0.7-2+deb13u1), driver version 25.0.7, Vulkan 1.4.305."
  - hardware: "the same desktop, NVIDIA GeForce RTX 3070 Ti 8 GB (mesh shader: the relief of the near ground is geometry)"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@cf34e525
  emeraude-engine: develop@3887fe6f + the working tree (a temporary probe, then the form kept)
  emeraude-base: develop@2d20473
  projet-alpha.data: main@35623a5
idle: false
supersedes: []
tags: [ab, measurement, materials, layered-material, parallax, terrain, linux, intel-igpu, mesh-shader, cost]
---

# The averaged height of the share read once at a level of detail, three forms compared

## Goal

The share of a layer in the march of the parallax is its height averaged over the depth of the relief (run
`2026-12-31-multi-layered-parallax-shares-of-the-march`). Read by an anisotropic `textureGrad` over gradients widened
to that width, at each call of the march, it nearly doubled the price of the parallax on a rock slope (runs
`2026-12-31-apple-m6-layered-parallax-share-picture-and-cost`, `2026-12-31-multi-layered-parallax-share-on-windows`).
Which cheaper read keeps the picture?

## Setup

Demo `terrain` (`forest=false,start-phase=25,day-duration=100000`), window-less 1280×720, the twelve poses and the
method of the run of the shares, `Core/Graphics/Texture/POMIterations` 4 unless said, the exposure pinned
(f/11, 0.008 s, ISO 100). The forms were chosen at shader generation by a temporary probe (an environment variable,
an empty shader cache per launch), removed before the form kept was written:

- **published**: `textureGrad`, the gradients of the pixel widened to the depth of the relief, at each call;
- **level**: one `textureLod` at each call, at the level of detail of that width (the level of a width W in texels is
  `log2(W) + bias`; bias 0, −1 and −2 tried);
- **once**: the published read, once per pixel at its place before any shift, carried through the march.

Pictures: one launch per form under the validation layer (proven inserted). Differences are mean absolute differences
in levels of 255, on the lower half of a picture, and on the crop (0,330)-(320,570) of `shore-low` (the grass thinning
out over the sand, no sea in it). References, all of the published binary or older: the RTX's picture (its relief is
geometry there), the Intel GPU's at 4 and 16 steps, and the Intel GPU's of before the share (the curtains).

Cost: no layer, the GPU profiler on, `ScenePass` averaged over 8 s after a reset, at `rock` and `shore-low`, on the
Intel GPU.

⚠️ The machine was NOT at rest: other sessions' instances ran beside some launches (on the other GPU) and builds ran
(load average 2 to 20). The pictures do not depend on it (pinned exposure); the costs are an order of size, the
figures at rest are the peers' to take.

## Results

Every launch: exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`, the journal closed properly; 12 pictures taken and 12
deleted from the captures folder, none left.

**The probe, Intel GPU, 4 steps:**

| Form | `rock` against the RTX | crop against the RTX | crop against the curtains | crop against published |
|---|---|---|---|---|
| published (an earlier launch) | 8.38 | 6.86 | 4.16 | — |
| published (this binary) | 8.38 | 6.84 | 4.13 | 0.30 |
| level, bias 0 | 8.45 | 7.11 | 4.43 | 2.03 |
| **level, bias −1** | **8.36** | **6.84** | **4.16** | **1.19** |
| level, bias −2 | 8.05 | 7.23 | 3.75 | 2.24 |
| once | 8.44 | 7.37 | 4.73 | 2.98 |

For scale: the curtains of before the share are at 7.56 from the RTX on the crop, the mask alone (tried on
2026-12-30) at 8.54 and at 14.46 at `rock`. Level at bias 0 on the RTX: 0.64 from the published RTX on the crop (two
RTX launches of one binary: 0.58 to 0.67).

`ScenePass`, Intel GPU, 4 steps, ms (two launches each; no parallax: one launch, 29.95 / 42.08):

| Form | `rock` | `shore-low` |
|---|---|---|
| published | 36.81, 37.54 | 45.11, 46.06 |
| level (bias 0) | 34.32, 34.28 | 43.08, 43.16 |
| once | 45.19, 46.08 | 61.32, 61.16 |

**The form kept** (level, bias −1, written without the probe):

| Pose | Intel: new against published | Intel against the RTX: new (published) | RTX: new against published |
|---|---|---|---|
| mud | 0.10 | 4.22 (4.22) | 0.12 |
| mud-border | 0.16 | 3.86 (3.86) | 0.12 |
| bed | 0.24 | 7.06 (7.05) | 0.17 |
| rock | 0.70 | 8.37 (8.38) | 0.21 |
| mud-down | 0.10 | 3.36 (3.37) | 0.18 |
| grass | 0.21 | 9.37 (9.38) | 0.10 |
| rock-far | 0.30 | 3.62 (3.62) | 0.12 |
| mud-far | 0.26 | 4.02 (4.05) | 0.14 |
| grass-far | 0.27 | 7.42 (7.41) | 0.13 |

(The three shore poses hold the sea, which moves from one launch to the next: 19 to 72 between two launches, not
read.) The crop: 1.17 from the published form, 6.83 from the RTX (published 6.86), 4.16 from the curtains (published
4.16); on the RTX 0.59 from the published RTX. 4 against 16 steps on the crop: 1.04 (published 0.89, before the share
3.13); at `rock` 1.23 (published 1.24). Looked at: separate tufts at 4 and at 16 steps, no curtain, no stacked slice.

`ScenePass` of the form kept, Intel GPU, 4 steps: `rock` 34.28, 34.47; `shore-low` 43.00, 44.89.

## Observations

- **One read at a level of detail, its texel half the width, gives the picture of the published form**: within the
  noise against the RTX's geometry at every land pose and on the crop. A read between two levels averages over two
  texels of its level: the bias of −1 is that, not a tuned figure, and bias 0 (twice the width) is measurably softer,
  bias −2 closer to the curtains.
- **It takes back most of what the averaged read cost on the Intel GPU**: about 2.5 to 3.3 ms less than the published
  form at `rock` (the parallax +4.4 ms instead of +7.2 ms over none), 1.2 to 3 ms less at `shore-low`.
- **Read once per pixel is the most expensive form and the least faithful**: +9 ms at `rock` and +15 ms at
  `shore-low` over the published form. Not explained (a guess, not checked: the driver reads every layer's
  averaged height without its condition, where the march reads only the layers which cover in part).
- The second `shore-low` cost of the form kept (44.89) is out of line with the three other level readings (43.00 to
  43.16): one launch on a loaded machine.

## References

- Item `layered-parallax-curtains-where-a-thin-layer-covers`; graphics doc 63 § The parallax of the layers ("The
  shares of the march"), § Cost, § Known gaps.
- `Graphics/Material/LayeredResource.cpp`: `marchHeightGLSL()`, `marchGLSL()`, `ReliefShareLevelText`.
