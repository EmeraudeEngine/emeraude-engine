---
id: 2026-12-27-rtx-3070-ti-reversed-depth
title: The depth of the views reversed, and the sun's shadow looked up as far as its filter needs, before and after
date: 2026-12-27
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: before = main@93640271; after = the same + the two halves of the bench, not committed at the time of the run
  emeraude-engine: before = develop@ac66b091; after = the same + the lot this run verifies, not committed
  emeraude-base: develop@cde7bc5 on both sides
idle: true for the cost (nothing else ran); false for the pictures (up to three instances side by side)
supersedes: []
tags: [depth, precision, shadows, cascades, imposters, ssao, ab]
---

# The depth of the views reversed, and the sun's shadow looked up as far as its filter needs

## Goal

The depth of every view goes from 1 at the near plane to 0 at the far one ([graphics doc 60](../subsystems/graphics/60-the-reversed-depth-of-the-views.md)). What does it repair, what does it change that nobody asked for, what does it cost? The second change of the lot,
the offset of the cascades along the normal ([shadow mapping](../shadow-mapping.md) § Normal-offset), came out of this run.

## Setup

- `--window-less` (1280 × 720), a settings copy with `PCFSamples` 4, the validation layer loaded except for the pictures of `terrain` and the cost.
- Pictures "raw": `PostProcess.bypassSceneEffects(1)`, exposure pinned, screen-space lane. "Forward": `RendererService.setDeferredDirectionalLights(0)`. "No shadow map": `RendererService.setShadowMapsEnabled(0)`.
- ⚠️ The scenes were NOT paused, except for `reflexion-debug`, `balls-of-steel` and the focus of `sponza`: the scripts sent the pause to a console object which does not exist, found at the end of the run. A scene which moves
  is therefore compared by its still parts.

## Results

### The bench of the depth, `depth-precision`

Share of the pixels of a pair which show the panel BEHIND, in percent, camera at its start place. Before (the bench had one order of the panels), two launches, one table:

| Gap | 1 m | 10 m | 100 m | 500 m | 1 km | 2 km | 5 km | 10 km | 20 km |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| 10 m | 0.0 | 0.0 | 0.0 | 0.0 | 0.0 | 26.6 | 45.9 | 0.0 | 100.0 |
| 1 m | 0.0 | 0.0 | 0.0 | 0.0 | 53.9 | 31.8 | 100.0 | 100.0 | 100.0 |
| 10 cm | 0.0 | 0.0 | 0.0 | 23.6 | 73.1 | 99.8 | 46.8 | 100.0 | 100.0 |
| 1 cm | 0.0 | 0.0 | 47.4 | 55.2 | 0.0 | 58.2 | 100.0 | 100.0 | 100.0 |
| 1 mm | 0.0 | 0.0 | 50.6 | 100.0 | 75.2 | 100.0 | 72.9 | 50.7 | 100.0 |

After (both orders, the worse half), six launches, one table: **0.0 everywhere**, except 0.2 at 1 m for the gaps of 10 m and 1 mm (the edge of the panels).
From another place (0, −1.645, 0.03), the 1 mm pair at 10 km is wrong at 100 %, in eight launches: the coordinates of the panels are themselves rounded to about 1 mm there.

### A light drawn forward was counted several times on far meshes

`terrain`, `imposters=false`, camera (0, 460, 0) toward (700, 150, 700), raw. Green light of the woods, forward divided by resolved, by band of the picture from the farthest:

| Rows of the picture | 0.27-0.33 | 0.33-0.38 | 0.38-0.45 | 0.45-0.60 | 0.60-0.80 | 0.80-1.00 |
|---|---:|---:|---:|---:|---:|---:|
| Before | 1.57 | 2.56 | 1.92 | 1.41 | 1.07 | 0.99 |
| After | 0.92 | 1.02 | 0.97 | 0.95 | 0.97 | 0.97 |

### The sun resolved from the G-buffer against the sun drawn forward

- `water-world`, the palms of the far island, raw: mean signed difference +2.59 before, +0.04 after; pixels beyond 8 levels 14.9 % before, 0.20 % after. The margin which thinned their shadows is gone.
- `terrain`, high sun, camera (0, 760, 0) toward (900, 150, 300): 308 600 pixels beyond 8 levels before, 1 900 after.

### The surface in its own shadow

The same view of `terrain`, against the picture without shadow maps, resolved sun:

| | Mean | Darker by more than 4 levels | more than 8 | more than 20 |
|---|---:|---:|---:|---:|
| Before | −2.63 | 159 942 | 109 361 | 46 676 |
| Reversed depth alone | −6.60 | 554 860 | 189 590 | 53 836 |
| Reversed depth, offset of one texel | −4.13 | 198 586 | 107 395 | 46 056 |

The margin of the old resolve hid stripes which the forward sun always had (565 197 pixels before). An open flat floor of `reflexion-debug`, lit divided by unshadowed:

| | Near | Far | Horizon | Under the sphere |
|---|---:|---:|---:|---:|
| No offset | 0.91 | 0.88 | 0.90 | 0.054 |
| One texel (`PCFSamples` 4) | 1.00 | 0.99 | 1.00 | 0.055 |
| One texel, capped at 2 ‰ of the distance: dropped | 0.94 | 0.98 | 1.00 | 0.054 |
| Three texels, no cap | 1.00 | 1.00 | 1.00 | 0.055 |
| Five texels (`PCFSamples` 8) | 0.98 to 0.99 | 0.98 | 0.99 | 0.105 |

`light-and-shadow-debug`: 293 174 pixels brighter by more than 3 levels, the lit floor, where the difference draws the stripes; 273 darker.

### The ambient occlusion of the screen on bare far slopes

`terrain` from 760 m, levels of the image the occlusion takes, from top to bottom: 0.81, 1.84, 1.48 before; 0.03, 0.28, 1.13 after (the surface under a sample interpolated between four texels).

### Nothing else moved

- 0 `VUID-` in every launch with the layer; the only `[Error]` is the missing audio input, on both sides (`world-lobby` has one more on both sides).
- Mean difference of the finished picture, reversed depth alone, levels of 255: `default` 0.02, `geometry-loader` 0.02, `asset-loader` 0.02, `post-processor-effect-debug` (lens flare) 0.04, `paths` 0.04, `doom-loader` 0.09, `jungle-ruins` 0.12, `node-relation` 0.12,
  `geometry-generator` 0.13, `labyrinth` 0.16, `coordinates-debug` 0.17, `collision-debug` 0.19, `citadel` 0.21, `tree-generator` 0.22, `city` 0.24 and 0.25 at two places, `physics-debug` 0.27, `beams` 0.30, `global-illumination` 0.84, `sponza` 1.39.
- Scenes which move, or place their objects at random, are not comparable this way: `game-logic`, `balls-of-steel`, `reflexion-debug` (its dragon), `water-world`, `collision`, `basic-scenery`, `sprite`, `normal-map-debug` (its turning lamps), `animation-debug`. Looked at: nothing wrong.
- The depth of field of `sponza`, focused at 3 m then at 200 m, paused: 1.1 and 1.0 level of difference between the two builds, 2.8 between the two focuses.
- The editor of `collision-debug`: three clicks select the same three objects (`NodeCubeD3`, `StaticCubeA0`, `BenchSpinner20`) on both builds; the outline of the selection is the same.

### Cost

Five launches of each build, alternated, ray-traced lane, camera at its start place (`terrain` also from (0, 760, 0) toward (900, 150, 300)), layer not loaded. Median of the five, extremes in brackets:

| | Images per second, before | after | GPU ms, before | after | `ScenePass` ms, before | after |
|---|---:|---:|---:|---:|---:|---:|
| `terrain` | 73.5 (72.5-73.8) | 73.5 (72.7-76.5) | 13.83 | 13.84 | 3.27 (3.16-3.38) | 2.96 (2.94-3.07) |
| `terrain`, high | 127.6 (126.9-133.4) | 133.3 (126.7-134.2) | 8.09 | 7.77 | 2.32 (2.12-2.34) | 2.05 (2.03-2.27) |
| `sponza` | 58.4 (58.3-58.8) | 58.6 (58.1-58.9) | 16.96 | 17.04 | 2.58 (2.57-2.59) | 2.59 (2.58-2.60) |
| `city` | 110.7 (99.4-111.7) | 110.7 (110.1-111.4) | 11.19 | 11.52 | 1.89 (1.87-1.89) | 1.94 (1.91-1.96) |

The image costs the same. `ScenePass` of `terrain` loses 10 to 12 %. Not explained: the trace of the reflections of `sponza`, 1.18 to 1.32 ms (`terrain` and `city`: the same on both sides). The 11.19 to 11.52 of `city` is the bake of an
imposter, drawn once, whose last value stays in the table.

`sponza` again with the screen-space lane (settings copy, `LightingLane` = `ScreenSpace`), whose ambient occlusion reads four texels per sample now:

| | Before | After |
|---|---:|---:|
| Images per second | 126.0 (123.8-130.1) | 127.6 (126.8-128.0) |
| GPU ms | 7.92 (7.63-8.07) | 7.80 (7.76-7.82) |
| `SSAOEffect/trace` ms | 0.131 (0.130-0.132) | 0.204 (0.202-0.216) |

A first series of this table was thrown away: three launches in a row, of both builds, had run at 40 to 61 images per second, slowed by something else on the machine.

## Observations

- ⚠️ A margin written for steps of a metre hides other errors for as long as it is there. Three came out with it: the occlusion of the screen, the shadow stripes, and the light counted several times.
- ⚠️ The pause of a test script is to be READ, not supposed: `Core.InputManagerService.keyPress(284, 0)`; `Core.keyPress` answers an error the scripts ignored.
- ⚠️ Two instances which take a picture in the same second get the same file: `labyrinth` and `collision` had to be run again.

## References

- [Graphics doc 60](../subsystems/graphics/60-the-reversed-depth-of-the-views.md), [56](../subsystems/graphics/56-deferred-directional-lights.md), [shadow mapping](../shadow-mapping.md); the bench: projet-alpha's `depth-precision`, `tools/depth-precision-bench.py`.
- [The Apple M6 before](2026-12-27-apple-m6-flat-meshes.md), [Windows before](2026-12-27-multi-windows-flat-meshes.md), [the light passes without a margin](2026-12-25-rtx-3070-ti-light-passes-without-a-margin.md).
