---
id: 2026-12-30-rtx-3070-ti-layered-relief-as-geometry
title: The relief of the layers of a layered material as geometry, on a terrain's mesh-shading detail window, proof and cost
date: 2026-12-30
kind: measurement
machines:
  - hardware: "Intel Core i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@04e4293c
  emeraude-engine: develop@dda33f8c + the working tree of the lot
  emeraude-base: develop@dc5ffac
  projet-alpha.data: main@67173c7
idle: true
supersedes: []
tags: [measurement, materials, layered-material, relief, mesh-shader, terrain, shadows, cost]
---

# The relief of the layers of a layered material as geometry, on a terrain's mesh-shading detail window, proof and cost

## Goal

A layered material drew a terrain without any relief: its detail window was cancelled. Does the relief of its
layers, mixed in the mesh stage by the shares of the picture, stay inside each layer; do the fallbacks and the
refusals answer as written; and what does it cost against the same ground without relief?

## Setup

- The testbed's `terrain`, `--demo-options forest=false,start-phase=25,day-duration=100000`, Release, window-less
  (1280 × 720), its own ports, configuration, cache and CEF folders, the settings never written.
- The proof: under the validation layer (`--set-vk-layers=VK_LAYER_KHRONOS_validation`), the exposure pinned
  (f/8, 1/400 s, ISO 100), free fly, six poses 1.2 to 2 m over the ground (the height asked of
  `getGroundLevel(x, z)`), one screenshot per pose 5 s after it. The ground of the demo
  (`Grounds/TerrainLayers`: mud, sand, grass, forest floor, painted gravel, rock twice) against copies of it given
  by `--data-directory`, whose only difference is the key `ReliefDepth` of the layers:
  - "flat": every layer at 0;
  - "mud": the mud at 0.5, the others at 0;
  - "rock": the two rock layers at 0.6, the others at 0;
  - "gravel": the painted gravel at 0.5, the others at 0;
  - "water": no `ReliefDepth`, the first term of the sand's rule rewritten from `Altitude` (max 204) to
    `HeightAboveWater` (max 4);
  - three refused ones: the mud's `ReliefDepth` at −0.1, at 10.5, at the text "deep".
- Also one launch each: `sun-shadows=classic`; `ground=mud`; the testbed's `water-world` (default options).
- The poses (X, Z of the eye → of the target): mud (70, −25 → 80, −30); mud border (52, −12 → 62, −14); gravel bed
  (−17, 52 → −17, 62); rock slope (22, −45 → 32, −55); mud seen from above (85, −30 → 85.3, −30.2); grass
  (0, 0 → 6, 2).
- The cost: WITHOUT the validation layer, the GPU profiler on in a settings copy
  (`Core/Graphics/GPUProfiler/Enabled`), the demo's ground against "flat", three launches of each alternated; per
  pose 6 s of settling, the timings reset, three windows of 8 s of rendered frames
  (`getFrameDiagnostics().renderedFrame`), then `getGPUTimings()`. Poses: the eye 1.645 m over the grass
  (0, 0 → 12, 4), over the mud (70, −25 → 82, −31), over the rock slope (22, −45 → 32, −55), and 200 m over the
  origin looking at a point 100 m lower at (900, −400). Another session was told of the quiet window; a watcher
  read the load every 10 s: load average 0.57 to 3.67, no compiler process, one instance.
- The four variants of the proof were run three times: the first round on wrong poses, the second before the
  place handed to the pixels (`i.reliefOffset`) existed, the third on the tree measured here. The table is the
  third.

## Results

### The launches

28 launches. The 22 under the validation layer: exit 0, 0 `VUID-`, 0 `UNASSIGNED`, the journal closed properly;
0 `[Error]` in 19 of them, 26 `[Error]` lines in each of the three refusals (the material refused, then what
depends on it). The six of the cost: exit 0, 0 `[Error]`.

### What the terrain logs

| Ground | Line |
|---|---|
| the demo's | "mesh-shading detail window enabled, a relief of 240 mm as geometry up to 48 m at most, by its size on the screen." |
| flat | "no detail window, the material has no relief. The CDLOD draws the whole ground." |
| mud at 0.5 | "… a relief of 500 mm as geometry up to 48 m at most …" |
| rock at 0.6 | "… a relief of 600 mm …" |
| gravel at 0.5 | "… a relief of 500 mm …" |
| `ground=mud` (a standard material) | "… a relief of 80 mm as geometry up to 48 m at most …" |
| `water-world` (a standard material) | "Terrain 'WaterWorldSceneFloor': mesh-shading detail window enabled, a relief of 14 mm as geometry up to 60 m at most, by its size on the screen." |
| each refusal | "[Error][MaterialLayeredResource] Layer 0 of the layered material 'Grounds/TerrainLayers' is refused: its 'ReliefDepth' is a number of metres from 0 to 10 !" then "[Warning][TerrainResource] Terrain 'TerrainSceneFloor': unable to load its detail window, the CDLOD draws the whole ground." |

### Pixels which differ from the flat ground by more than 16 of 255 (of 921 600)

| Pose | The demo's ground | Mud alone | Rock alone | Gravel alone | Water rule | Classic shadows |
|---|---|---|---|---|---|---|
| mud | 140 684 | 249 731 | 31 | 21 | 140 526 | 153 486 |
| mud border | 168 998 | 242 564 | 19 | 16 | 169 034 | 190 806 |
| gravel bed | 294 102 | 19 | 17 | 67 246 | 294 331 | 303 947 |
| rock slope | 230 428 | 160 137 | 222 750 | 27 | 230 468 | 242 199 |
| mud from above | 168 440 | 423 299 | 0 | 0 | 168 259 | 189 955 |
| grass | 286 225 | 49 | 21 | 21 | 286 295 | 294 241 |

- Against the demo's ground itself, the water rule differs by 3, 6, 10, 16, 0 and 4 pixels at the six poses, the
  classic shadows by 4, 5, 0, 32, 0 and 5.
- The gravel alone, at the gravel bed: the 67 246 pixels lie in rows 183 to 652 and draw the bed from one side of
  the picture to the other; nothing outside it.

### Cost (medians of three launches; frames per second, then milliseconds of GPU time)

| Pose | Frames per second, flat (three launches) | With the relief | `ScenePass` | `ShadowMap/SunShadowMapSampler` | `Frame` |
|---|---|---|---|---|---|
| grass | 155.5 (157.9 / 154.7 / 155.5) | 126.8 (126.8 / 128.2 / 126.5) | 0.849 → 1.700 | 1.819 → 2.351 | 4.417 → 5.329 |
| mud | 149.6 (151.2 / 148.6 / 149.6) | 125.0 (124.6 / 126.0 / 125.0) | 1.041 → 1.742 | 1.858 → 2.397 | 4.676 → 5.401 |
| rock slope | 132.8 (132.8 / 132.8 / 130.5) | 114.0 (114.1 / 113.8 / 114.0) | 1.369 → 2.028 | 1.824 → 2.374 | 5.553 → 6.231 |
| 200 m up | 132.9 (132.9 / 132.7 / 134.1) | 130.4 (130.4 / 131.2 / 130.1) | 2.066 → 2.128 | 1.632 → 1.767 | 5.679 → 5.703 |

The four cascades at the grass pose: 0.295 → 0.419, 0.424 → 0.554, 0.451 → 0.590, 0.650 → 0.788 ms. No other zone
moves by more than 0.05 ms at any pose.

## Observations

- A relief stays inside its layer: the rock's, the mud's and the painted gravel's each move the pixels of their
  own layer only. The painted mask is read at the vertex.
- With the mud alone at 0.5 m, 160 137 pixels move on the rock slope, where the rock digs nothing: at the border
  the two layers mix, and a vertex reads the heights at the level of its spacing, a pixel at its own. Not a defect
  at the depths of the store's materials; written in the topic's known gaps.
- The first pictures showed vertical streaks on the sides of the triplanar rock's relief: a pixel read the rock at
  its moved position, where the top plane of the projection is constant along the height. The pixels are now
  handed the way back to their place before the relief.
- The cost is the whole detail window's: the flat side draws no mesh-shading surface. −14 to −18.5 % of the frame
  rate at eye height at 1280 × 720, about +1.4 ms, a third of it in the shadow maps; nothing where no relief is
  geometry. The share of the layers against a standard material's window was not measured.
- The band where the relief is geometry is sized by the deepest layer (240 mm, the rock) over the whole ground.
- Not isolated: the shadow a relief of 8 to 24 cm casts. Not run: a flat displaced grid wearing a stack, a device
  without mesh shader, a layer without a height map carrying a `ReliefDepth`.
- The captures folder: every screenshot of the runs deleted by the harness after its copy was proven by sha256;
  the folder holds no file of these runs.

## References

- Graphics doc 63 (`docs/subsystems/graphics/63-layered-materials.md`) § The relief as geometry, § Proof, § Cost.
- Saphir doc 21 (`docs/subsystems/saphir/21-the-mesh-shading-surface.md`): what a material is given and gives back.
- The item `multi-layer-splat-material`, step 5.
