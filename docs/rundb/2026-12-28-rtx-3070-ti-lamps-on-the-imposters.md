---
id: 2026-12-28-rtx-3070-ti-lamps-on-the-imposters
title: Lamps on the distant trees, resolved from the G-buffer and drawn forward, before and after
date: 2026-12-28
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@4e871bbd
  emeraude-engine: pictures "before" = develop@ac66b091, "after" = develop@fea7345e + the lot; cost and second table = develop@4d3fce6b without, then with the lot (not committed)
  emeraude-base: develop@cde7bc5
idle: true for the cost (nothing else ran); false for the pictures (two or three instances side by side)
supersedes: []
tags: [imposters, lamps, deferred, gbuffer, ab]
---

# Lamps on the distant trees, resolved and forward

## Goal

Does a lamp light an imposter the same way by the two paths, and as the meshes it replaces?

## Setup

- `terrain`, `day-duration=100000,start-phase=75,clouds=false,lens-flare=false,imposter-distance=50`, `--window-less` (1280 x 720), validation layer loaded, exposure pinned (f/2.8, 1/50 s, ISO 800),
  `PostProcess.bypassSceneEffects(1)`, camera (0, 460, 0) toward (700, 150, 700), paused.
- Four point lights of 250 000 cd, reach 90 m, 14 to 16 m above the ground, 140 to 330 m ahead: a glTF file with `KHR_lights_punctual`, `SceneManagerService.loadGLTF(path, 0, 1)`. No code needed.
- One launch, three pictures: `RendererService.setDeferredPunctualLights(0)`, `(1)`, then the lamps off (`PointLight.setEnabled`). The light of the lamps is the difference with the last one, linear (gamma 2.2).
- Meshes: the same with `imposters=false`.

## Results

Resolved against forward, pixels lit by the lamps, saturated ones left out:

| | Pixels | Light, resolved / forward | Difference per pixel, median | the worst tenth, from |
|---|---:|---:|---:|---:|
| Before | 58 410 | 1.004 | 12 % | x 16 |
| The resolve reads the agreement | 57 675 | 0.974 | 6 % | 58 % |
| + the forward lamps start from the relief | 55 774 | 1.008 | 0.4 % | 8 % |
| Meshes (control) | 52 043 | 1.006 | 0.0 % | 3 % |

Dark by the resolve and lit by the forward pass: 3 545 pixels before, 480, then 52 (meshes: 62).

Against the meshes, light of the lamps:

| | Whole light | Blocks of 16 pixels: median ratio | median difference |
|---|---:|---:|---:|
| Before, resolved (what is seen by default) | 0.998 | 0.918 | 16 % |
| After, resolved | 0.973 | 0.891 | 15 % |
| Before, forward | 0.994 | 0.890 | 16 % |
| After, forward | 0.961 | 0.868 | 17 % |

Other lamps, built into `terrain` for the run and taken out: a point light and a spot with a shadow map, a point light which projects a cubemap, a spot which projects a picture, a tube. All drawn, resolved / forward 1.001
(1.008 before), 0 `VUID-`, 0 `[Error]` but the missing audio input.

Cost, `labyrinth` (548 lamps), five launches of each build, alternated, median and extremes:

| | Before | After |
|---|---:|---:|
| Images per second | 200.2 (187.1-201.5) | 189.1 (185.9-203.1) |
| `DeferredLights` ms | 0.208 (0.177-0.235) | 0.185 (0.178-0.210) |
| `ScenePass` ms | 0.453 (0.429-0.482) | 0.447 (0.430-0.470) |

The images per second fall in two groups, near 187 and near 201, on both sides: no difference outside the noise.

## Observations

- The two paths agree now; the picture gains little. What is left against the meshes is not the light: a crown on a card hides other leaves than the mesh does.
- ⚠️ A first "perfect" result (median 0.000) was false: the light program of the imposters was refused by the compiler, the trees were missing from both pictures. The script refuses a run with an `[Error]` line since.

## References

- [Graphics doc 38](../subsystems/graphics/38-deferred-punctual-lights.md) § A distant tree, [56](../subsystems/graphics/56-deferred-directional-lights.md) § The imposters.
