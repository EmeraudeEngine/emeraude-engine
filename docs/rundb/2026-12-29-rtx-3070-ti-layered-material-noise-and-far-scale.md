---
id: 2026-12-29-rtx-3070-ti-layered-material-noise-and-far-scale
title: The layered material with a noise in its rule, a far scale and a variation, proofs and cost
date: 2026-12-29
kind: measurement
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@dd874d79 + the working tree of the lot (two initializers of the terrain demo)
  emeraude-engine: develop@1b126fa3 + the working tree of the lot (not committed when measured)
  emeraude-base: develop@cde7bc5
  projet-alpha.data: main@88e5d17 + the working tree of the lot (the file of the layered ground rewritten)
idle: false (a desktop with a browser and chat applications; GPU at 7 to 20 % and a load average near 1 before the series; no build, no gate and no other instance during a run; one instance at a time)
supersedes: []
tags: [measurement, materials, layered-material, noise, terrain, cost, ave-performus]
---

# The layered material with a noise in its rule, a far scale and a variation, proofs and cost

## Goal

The layered material gained a noise (a term moved by it, a term of type `Noise`), a `Variation` of the tint, a far
scale per layer (`FarRepeat`, `FarTileSize`) and, under them, the `ViewSize` requirement of
`Material::SurfaceProgram` (graphics doc `63-layered-materials.md`). Does every new key refuse a wrong value with
its reason; do the limits load and draw; does a material written in GLSL receive the size of the view; what does the
terrain's new ground cost against its default one and against the layered ground of the first picture; do two
reductions of that cost pay?

## Setup

Window-less instances (1280 × 720), own configuration, cache and CEF folders, console 7780, MCP 17779,
`--disable-settings-autosave`, the journal in a scratch folder.

- **Proofs**: under `--set-vk-layers=VK_LAYER_KHRONOS_validation`.
  - `light-and-shadow-debug` with a scratch data directory added: 13 malformed files and 2 accepted ones loaded by
    name through the resource manager (`loadResource("MaterialLayeredResource", …)`), then three crates added by
    the console: one with the fullest accepted stack (16 layers, 8 terms each, 8 noises, a variation, two scales),
    one with a three-layer stack whose noise is written for its size, one with a material written in GLSL which
    asks for `ViewSize` (green where `i.viewSize` is 1280 × 720, red elsewhere, a cutout in a checker).
  - the testbed's `terrain`, `day-duration=100000,start-phase=25,forest=false`, with `ground=layers` and with its
    default ground, five poses in free fly.
- **Cost**: the same terrain launches WITHOUT the validation layer, `Core/Graphics/GPUProfiler/Enabled` in the
  settings copy; three poses, at each one the statistics cleared then three windows of 8 s (frames rendered over
  the wall clock) and the average of the GPU zones. Series A: three launches of each ground, alternated. Series B
  and C (one reduction each): three launches of the layered ground and one of the default ground as a control.

The layered ground is the file of the testbed's data at that date: five layers of 1024² (earth as the ground,
sand, grass, rock twice), a far scale on each, four noises in its rules (11 terms, 6 of them moved by a noise, one
of type `Noise`) and a variation: five different fields.

## Results

### Proofs

- **The refusals: 13 of 13**, each traced with its reason, the material failed; 0 `VUID-` in that launch, exit 0,
  `Log file closed properly` (its 78 `[Error]` lines are the refusals and their consequences):

  ```
  Layer 1 of the layered material 'LayerProof/BadFarRepeat' is refused: its 'FarRepeat' is a number above 0 and under its 'Repeat' !
  The layered material 'LayerProof/BadFarTile' is refused: its 'FarTileSize' is a share of the height of the view, from 0.005 to 1 !
  The layered material 'LayerProof/BadVariation' is refused: its 'Variation' has an 'Amplitude' from 0 to 1 !
  The layered material 'LayerProof/VariationNotObject' is refused: its 'Variation' is not a JSON object !
  Term 0 of the rule of layer 1 of the layered material 'LayerProof/NoiseOnNoise' is refused: a 'Noise' term is not moved by a 'Noise' of its own !
  Term 0 of the rule of layer 1 of the layered material 'LayerProof/NoiseNoScale' is refused: its noise has a 'Scale' in metres, above 0 !
  Term 0 of the rule of layer 1 of the layered material 'LayerProof/BadNoiseScale' is refused: its noise has a 'Scale' in metres, above 0 !
  Term 0 of the rule of layer 1 of the layered material 'LayerProof/BadOctaves' is refused: its noise has 'Octaves' from 1 to 4 !
  Term 0 of the rule of layer 1 of the layered material 'LayerProof/BadSeed' is refused: its noise has a 'Seed' from 0 to 65535 !
  Term 0 of the rule of layer 1 of the layered material 'LayerProof/BadAmplitude' is refused: its 'Noise' has an 'Amplitude' of 0 or more, in the unit of the term !
  Term 0 of the rule of layer 1 of the layered material 'LayerProof/NoiseNotObject' is refused: its 'Noise' is not a JSON object !
  Term 2 of the rule of layer 3 of the layered material 'LayerProof/TooManyFields' is refused: the material already holds 8 different noises (a 'Scale', an 'Octaves' and a 'Seed' make one) !
  Term 0 of the rule of layer 1 of the layered material 'LayerProof/BadType' is refused: its 'Type' is 'Slope' (degrees), 'Altitude' (metres) or 'Noise' (from 0 to 1) !
  ```
- **The limits accepted**:

  ```
  The layered material 'LayerProof/StackNoise' holds 3 layer(s) in three array textures of 1024 texels a side.
  The layered material 'LayerProof/FullNoise' holds 16 layer(s) in three array textures of 512 texels a side.
  ```

  The picture, looked at: the crate of the fullest stack shows its bands with wavy borders; the three-layer crate
  shows its noise patches; **the crate of the GLSL material is green** (the size of the view reached `surface()`),
  with its checker of holes, and its shadow on the floor has the holes (the shadow pass reads the view too).
- **The terrain with `ground=layers`**: exit 0, 0 `VUID-`, 0 `[Error]`,
  `The layered material 'Grounds/TerrainLayers' holds 5 layer(s) in three array textures of 1024 texels a side.`
  Five poses looked at: the borders of the grass, of the rock and of the shore sand no longer follow level lines;
  earth patches in the grass; no repetition visible at 600 m; the ground under the camera at 2 m is the one of
  before the far scale.
- **The terrain with its default ground**: exit 0, 0 `VUID-`, 0 `[Error]`; against the pictures of the previous
  binary at the same five poses: 0.06 to 0.15 / 255 of mean difference, 2 pixels above 16 / 255 in one pose (the
  water).
- The final binary against the first binary of the lot, same file, same poses: 0.03 to 0.10 / 255 on four poses,
  0 pixel above 16; the fifth (600 m up, a third of it water) 1.0 / 255, every differing pixel on the water (its
  waves move).

### Cost (series A, the code kept)

| Pose | Frames per second, default ground (three launches) | Median | Layered ground | Median |
|---|---|---|---|---|
| 40 m up, along the relief | 173.6, 176.3, 177.1 | 176.3 | 163.9, 163.8, 167.6 | 163.9 (−7.0 %) |
| 200 m up, over 1 km of relief | 164.9, 169.1, 168.1 | 168.1 | 144.8, 143.7, 146.8 | 144.8 (−13.9 %) |
| 20 m up, straight down | 171.3, 174.9, 174.6 | 174.6 | 168.2, 167.9, 172.1 | 168.2 (−3.7 %) |

| Pose | Scene pass on the GPU, default ground | Median | Layered ground | Median |
|---|---|---|---|---|
| 40 m up, along the relief | 0.678, 0.668, 0.667 ms | 0.668 | 1.013, 1.033, 1.010 ms | 1.013 (+0.35) |
| 200 m up, over 1 km of relief | 0.963, 0.922, 0.923 ms | 0.923 | 1.824, 1.837, 1.800 ms | 1.824 (+0.90) |
| 20 m up, straight down | 0.467, 0.450, 0.448 ms | 0.450 | 0.610, 0.623, 0.593 ms | 0.610 (+0.16) |

For the record, the layered ground of the first picture (no noise, one scale, another stack; run
`2026-12-29-rtx-3070-ti-layered-material-first-picture`, same poses, same protocol) was at +0.18, +0.46 and
+0.03 ms.

Every one of the six launches: exit 0, 0 `[Error]`, `Log file closed properly`.

### Two reductions tried, neither kept (Ave Performus: 5 % or nothing)

| | Scene pass, 40 m | 200 m | Straight down | Control launch of the default ground |
|---|---|---|---|---|
| Series A, the code kept | 1.013 | 1.824 | 0.610 | 0.668 / 0.923 / 0.450 |
| Series B: an octave of noise under a pixel is not computed (a branch around its four hashes) | 1.042 | 1.849 | 0.624 | 0.679 / 0.941 / 0.458 |
| Series C: every mask first, then nothing read under the highest layer whose mask is 1 | 0.982 (−3.1 %) | 1.772 (−2.9 %) | 0.586 (−3.9 %) | 0.667 / 0.923 / 0.449 |

Medians of three launches, in ms. Series C launches: 0.984, 0.981, 0.982 / 1.789, 1.765, 1.772 / 0.586, 0.586,
0.584; series B: 1.062, 1.042, 1.032 / 1.907, 1.840, 1.849 / 0.624, 0.630, 0.612. Both gave the same pictures as
the code kept (0.03 to 0.10 / 255 outside the water).

- B gains nothing (inside the spread, on the wrong side).
- C is a real gain, outside the spread of its launches, and under the 5 % the plan asks: not kept.

Captures: every file the runs added to the captures folder was deleted, each proven by its hash; the folder is back
to its listing of before.

## Observations

- **The noise, the far scale and the richer stack about double what the layered ground costs over one material**
  (+0.90 ms against +0.46 ms in the widest view, at 1280 × 720). The straight-down pose, one layer on the screen at
  its near scale, isolates the noise: about +0.13 ms for five fields of three octaves over the whole picture. The
  rest is not attributed: the file changed with the code (more borders: every border moved by a noise and every
  patch is a band of pixels which read two layers), and no variant of the file was measured.
- **Reading fewer textures hardly pays on that device**: series C halves the reads inside a layer (the ground is no
  longer read under a full layer) for 3 %. The cost is not in the fetches of hidden layers. Where it is (the
  arithmetic of the masks and of the noise, the anisotropic reads of what shows, the overdraw of a relief drawn
  without a depth pre-pass) was not measured.
- **Measured at 1280 × 720 only.** The scene pass follows the pixels drawn: about four times those differences are
  to be expected at 2560 × 1440.
- Not run: macOS, Windows, AMD; a frame cost on another device; a far scale on a view higher than 720 pixels (the
  transition moves with the height of the view: by design, not looked at).

## References

- Graphics docs `63-layered-materials.md`, `46-materials-written-in-a-file.md`,
  `61-the-family-level-of-the-materials.md`; item `docs/todo/multi-layer-splat-material.md`.
- Earlier run: `2026-12-29-rtx-3070-ti-layered-material-first-picture`.
- pcg2d: M. Jarzynski, M. Olano, "Hash Functions for GPU Rendering", JCGT 9(3), 2020.
