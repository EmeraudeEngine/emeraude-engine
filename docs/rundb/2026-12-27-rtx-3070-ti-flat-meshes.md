---
id: 2026-12-27-rtx-3070-ti-flat-meshes
title: Flat meshes drawn wherever they stand and solid with their default collider, before and after
date: 2026-12-27
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@9a58fef5 + the demo and the stations of this lot, not committed at the time of the run
  emeraude-engine: before = develop@f846d5da; after = the same + the lot this run verifies, not committed
  emeraude-base: before = develop@abb0387; after = the same + the lot this run verifies, not committed
idle: false (functional runs, up to three instances side by side; the two openings of the viewer are the only durations)
supersedes: []
tags: [culling, physics, collision, viewers, ab]
---

# Flat meshes drawn wherever they stand and solid with their default collider

## Goal

A flat mesh has a box of zero thickness, which `AACuboid::isValid()` refuses. What does an entity made of flat meshes lose by it, and what does the least thickness given to its box give back, without touching the others?

## Setup

- `--window-less` (1280 × 720), validation layer loaded, `Core.SceneManagerService.getRenderStatistics()` for the draws.
- `depth-precision`: 90 flat panels from 1 m to 20 km, camera left at its start place, the origin of the world.
- `collision-debug`: the physics bench, cycles 60 to 3660, three new stations (projet-alpha builtin doc 30, row 12): a ball dropped from 1 m on a 4 m flat panel at 2 m, the same on a 1 m panel whose entity is scaled four times,
  a 10 kg flat plate dropped from 1 m. All with the collider the engine derives from the visual.
- The model viewer on `TextureTransformTest` (nine flat quads), opened with `Core.openFiles()` once the act is unloaded.

## Results

| | Before | After |
|---|---|---|
| `depth-precision`, instances drawn | 0 of 90 | 90 of 90 |
| Ball on the flat panel, height at rest | 0.4994 m: it went through and lies on the ground | 2.5007 m, asleep at cycle 97 |
| Ball on the scaled panel, height at rest | 0.4994 m | 2.5007 m, asleep at cycle 97 |
| Flat plate | still at 1 m after 3660 cycles, in the air: never filed in the physics octree, never stepped | on the ground, 0.5 mm, asleep |
| The 58 other stations | | identical at each of the 3600 cycles |
| Viewer, `TextureTransformTest` | 5.1 s, fallback framing | 0.04 s, framed on its box, no fallback |
| `sponza`, instances drawn | 290 | 318: 28 flat parts more (doors, floors) |
| `light-and-shadow-debug` | 7 instances | 7 instances, mean difference 0.09 of 255 (its noise) |

`normal-map-debug` draws its quad in both: it stands at the origin of the world. Its lights turn, its pictures do not compare. 0 `VUID-` in every launch.

## Observations

- The height at rest is 2 m + 1 mm + the radius of the ball, less the 0.28 mm of the soft contact.
- The same panel behind a scaling of four gives the same height: the thickness is in metres of the world.
- Run again on the engine's develop@ab7f92a6 with the same lot: the 61 stations identical to the first "after" at each cycle, the same counts of draws, 0 `VUID-`.
- The file of `sponza` holds 33 nodes whose mesh is flat (doors, a floor, wooden parts): each one was missing whenever the origin of the world was out of the picture.

## References

- `docs/subsystems/physics/11-collisionmodelinterface.md` § *A flat mesh*; `AbstractEntity::withWorldThickness()`.
