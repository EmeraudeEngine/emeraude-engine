---
id: 2026-12-29-rtx-3070-ti-layered-material-wetness
title: The wetness of the layered material — the fixed band, then the band and the sheet which follow the waves
date: 2026-12-29
kind: measurement
machines:
  - hardware: "Intel Core i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@5bde4da3 + the working tree of the lot
  emeraude-engine: develop@29017065 + the working tree of the lot
  emeraude-base: develop@c0fe35c
  projet-alpha.data: main@e3df506 + the working tree of the lot
idle: true
supersedes: []
tags: [measurement, validation, materials, layered-material, wetness, ocean, terrain, console]
---

# The wetness of the layered material — the fixed band, then the band and the sheet which follow the waves

## Goal

The layered material gained a wetness (graphics doc `63-layered-materials.md` § The wetness, § The wetness which
follows the waves): does it load, refuse what it must, draw without a validation error, leave the caustics of the sea
as they were, and what does it cost on the 8 GB card?

## Setup

- The testbed's `terrain`, `--demo-options day-duration=100000,start-phase=25,forest=false` (the sun frozen, no
  forest; `clouds=false` for the pictures compared), window-less (1280 × 720), its own configuration, cache and CEF
  folders, the ray-traced lane. A data directory replaces the one file `Materials/Grounds/TerrainLayers.json`:
  without the key `Wetness` (dry), with the fixed band (`HeightAboveWater` up to 0.4 m, gone 0.5 m higher, a noise of
  ±0.25 m over 12 m), with the band which follows the waves and the sheet (`"Waves"` 3 for the proofs, 5 for the
  cost, the owner's value; `"Sheet": { "Depth": 0.2 }`).
- Proofs: under `VK_LAYER_KHRONOS_validation` (its insertion read in the loader's trace), the exposure pinned
  (f/8, 1/250 s, ISO 100), `light-and-shadow-debug` for a scene without a sea.
- Cost: WITHOUT the validation layer, `Core/Graphics/GPUProfiler/Enabled` in the settings copy, a frozen copy of the
  binary, three launches of each side alternated, four poses, three windows of 8 s per pose (frames from
  `getFrameDiagnostics().renderedFrame`), the scene pass from `getGPUTimings()` cleared at each pose. Before the
  series: no other instance, no build, GPU at 11 % (a desktop and a chat application), 1.1 GiB of its memory used.

## Results

### The proofs (every launch: exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, the journal closed)

- The fixed band: five poses on a shore with and without the key, `sea=false`, the C++ twin
  (`getLayeredMaterialLayersAt(..., 200)`: wetness 1 at 2 m and at 2 cm under the level and 0.2 m above it, 0.62 at
  0.5 m above, 0 at 0.9 m and at 2 m), a material written in GLSL which reads `i.sea`: (200, 1) in `terrain`, (0, 0)
  in `light-and-shadow-debug`. 0 `[Error]` outside the refusals asked for.
- The waves: the C++ twin 0.9 m above the level answers 0 without waves, 0.33 with 0.1 m, 1 with 0.3 m; 2 m above,
  0 with 0.3 m, 1 with 0.6 m; a `waveHeight` of −1 refused. `testOceanWaves`: "RMS height per cascade: 0.545187,
  0.0810444, 0.0100248 m" realised, "0.545755, 0.0822989, 0.0100823 m" from the spectrum. `getSea()` on the scene
  (wind 16 m/s, sheltered shares 0 / 0.3 / 1): `"waves":{"cascades":[0.2776,0.10636,0.013594],"open":0.29759,"sheltered":0.034682}`.
- The sheet: with a temporary probe which wrote its share in red (removed before the gate), 7 763 to 59 974 red
  pixels a picture, along the waterline, moving with the foam.
- A material written in GLSL asking `SeaLevel` and `SeaWaves`: its four functions agree in `terrain` (the crate
  green), all answer 0 in `light-and-shadow-debug` (blue). The trial compilation of that file failed before
  `SurfaceProgram::standaloneFunctionsGLSL()` ("'emSeaOpenWaveHeight' : no matching overloaded function found").
- 22 refusals of 22 on both scenes, each with its reason (the list: doc 63 § Proof); the `[Error]` lines of
  those runs are the three of each refusal (its reason, the resource chain, the container), none else.
- The caustics, the binary of the fixed band against the final one, the same file, eight pictures each under the
  water: mean luminance 101.5 against 101.64 of 255, median 96.62 against 96.87, 99th centile 162.17 against 157.17,
  standard deviation 19.82 against 19.16.
- The bounds change no picture: the file as it is against the same file with the band's noise shared by a layer's
  rule (computed everywhere), the final binary, five pictures each from above the band. Mean absolute difference
  between two pictures of ONE launch 4.13 to 4.28 of 255; between the two sides 2.62 to 4.27; means 122.83 against
  122.85. Not told apart; a difference under that floor is not excluded.

### The cost (medians of three launches; scene pass in ms, then frames per second)

| Pose | No wetness | Fixed band | Waves 5 and sheet |
|---|---|---|---|
| shore: 9 m above a shore, along its line | 1.681 / 131.4 | 1.792 / 129.1 | 1.802 / 129.3 |
| band: 4 m above the waterline, looking down | 0.585 / 153.9 | 0.612 / 153.5 | 0.626 / 153.8 |
| mid: the eye at Y 510 over 1 km of relief | 2.218 / 133.3 | 2.371 / 130.6 | 2.343 / 131.4 |
| down: the eye at Y 330 over a ground far from the sea | 0.626 / 166.1 | 0.651 / 164.8 | 0.654 / 164.7 |

The three launches, scene pass: no wetness 1.739, 1.681, 1.679 / 0.590, 0.582, 0.585 / 2.270, 2.218, 2.216 / 0.647,
0.626, 0.626; fixed band 1.851, 1.784, 1.792 / 0.641, 0.612, 0.612 / 2.425, 2.358, 2.371 / 0.650, 0.659, 0.651;
waves 1.794, 1.809, 1.802 / 0.625, 0.627, 0.626 / 2.330, 2.358, 2.343 / 0.655, 0.654, 0.653.

With `setSeaShelteredShares(1, 1, 1)` sent before the poses (the shore as an open one):

| Pose | No wetness | Waves 5 and sheet |
|---|---|---|
| shore | 1.686 / 132.1 | 1.823 / 130.0 |
| band | 0.582 / 155.3 | 0.639 / 154.6 |
| mid | 2.212 / 135.3 | 2.331 / 132.9 |
| down | 0.627 / 167.9 | 0.656 / 166.8 |

An earlier series of the same day, BEFORE the bounds (`emMayBeWet`, `emWetEdge`), no wetness against the fixed band:
1.701 → 1.814, 0.603 → 0.644, 2.250 → 2.380, 0.645 → 0.683 ms; 129.9 → 129.2, 153.1 → 152.3, 133.2 → 130.6,
165.1 → 162.7 frames per second.

## Observations

- The first launch of the series is slower than the two next ones on every pose (1.739 against 1.68 ms): the
  medians hide it, a single launch would not.
- The bounds gained 0.01 ms on the two near poses and nothing measurable on the two others. A ground far from any
  water still pays 0.03 ms.
- The waves and the sheet cost at most 0.03 ms more than the fixed band, on an opened shore.
- The owner judged the look on a window with the temporal anti-aliasing switched off: with it the swell leaves a
  trail on the shore (item `taa-smears-the-swell-on-a-shore`).
- 1280 × 720 only. Not run on macOS, Windows, AMD.

## References

- `docs/subsystems/graphics/63-layered-materials.md` (§ The wetness, § The wetness which follows the waves, § Proof,
  § Cost), `45-the-sun-under-a-sea.md`, `docs/todo/wetness-modifier-of-the-layered-material.md`.
