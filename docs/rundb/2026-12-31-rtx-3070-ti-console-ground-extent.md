---
id: 2026-12-31-rtx-3070-ti-console-ground-extent
title: "How far the ground given by the console goes, before and after its correction"
date: 2026-12-31
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "nvidia 620.70.10"
build: Release
heads:
  projet-alpha: main@4ae6443d
  emeraude-engine: develop@e0e21e2c + the change of this run (before - develop@29afdc7f and the wall lot published as a2d15a84)
  emeraude-base: develop@a75349e
  projet-alpha.data: main@7838898
idle: false (several instances side by side; nothing here is read from a clock)
supersedes: []
tags: [console, ground]
---

# How far the ground given by the console goes, before and after its correction

## Goal

Does the ground made by `setGround()`, by `createScene()` and by the `Ground` of a JSON scene reach the walls of the scene?

## Setup

- The downstream testbed, `--window-less --set-vk-layers=VK_LAYER_KHRONOS_validation`, own configuration, caches and ports. Scenes of boundary 100 m, so 200 m wide.
- `getGroundLevel(x, z)` at 0, 49, 51, 75, 99 and 101 % of the boundary, in six directions (the four axes, two diagonals): 36 points. A point has a ground when `surface` is not null.
- `collision-debug` with its bench: `setGround(default)`, then the height of its 114 bodies 8 s later.
- Scenes made with no demo active (`Stage.unloadAct(1)`), one launch for each kind of JSON ground, `GridDivision` 64, no `UVMultiplier`.

## Results

| Ground | Before: reaches | After: reaches |
|---|---|---|
| The demo's own | 99 %, none at 101 % | the same |
| `createScene(…, default)` | 99 %, none at 101 % | the same |
| `setGround(default)`, in the demo and in a scene of the console | 49 %, none at 51 % | 99 %, none at 101 % |
| JSON, `Basic`, `PerlinNoise`, `DiamondSquare` | 49 %, none at 51 % | 99 %, none at 101 % |

- Bodies of the bench under the ground 8 s after `setGround()`: 29 of 114 before, 0 after.
- Texture: `setGround(Grounds/Pavement003)` in `collision-debug`, the same camera, one picture of each binary: the joints of the slabs are at the same places. It was repeated once a metre before too.
- Every launch: exit 0, 0 `VUID-`, 0 `[Error]`.

## Observations

- The relief of a JSON ground spans the ground: on one twice as wide, with the same numbers, the hills are twice as wide and as high as before.
- A scene made by the console is drawn all white with a sky and all black without one, whatever the exposure, with both binaries: its camera has no HDR chain. Item `console-scene-is-drawn-without-hdr`.
- Two more defects seen on the way: items `console-reads-one-json-scene-per-run` and `ground-commands-accept-an-unknown-material`.

## References

- `docs/ai-runtime-control.md` § Scene with ground, § JSON Scene Format Specification.
