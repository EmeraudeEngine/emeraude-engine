---
id: 2026-12-30-rtx-3070-ti-feet-on-the-ground-cost
title: What the feet on the ground cost, one ray per place against the grouped search
date: 2026-12-30
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "nvidia 620.70.10"
build: Release
heads:
  projet-alpha: main@2c8b298f + the working tree of the lot
  emeraude-engine: develop@22484b07 + the working tree of the lot
  emeraude-base: develop@c45924c5 + the working tree of the lot
idle: true
supersedes: []
tags: [animation, skeletal, feet, ray-cast, cost, cpu]
---

# What the feet on the ground cost, one ray per place against the grouped search

## Goal

What does the correction of the feet add to a logic cycle, for a crowd and for one character of several meshes? What does
`Scene::groundUnder()` gain over one `Scene::castRay()` per place?

## Setup

- `./projet-alpha --window-less --set-vk-layers= --disable-cef --load-demo city --demo-options revenants=64` (twice, under a memory cap of
  8 GB), then `animation-debug`, `model=paladin-ways` (once). Own configuration, cache directory and ports.
- A temporary probe (removed since) timed `Visual::evaluatePose()` around the animator's update, and the search of the ground inside it. It
  changed the mode every 4 s inside one launch: the clips alone, one `castRay()` per place, `groundUnder()`. The first window, which holds the
  load, is not counted.
- 60 logic cycles per second: 240 cycles a window. No build, no analysis and no other instance ran.
- One thread: the logic thread.

## Results

`city`, 64 revenants, one mesh and two feet each, six places per character and per cycle. Every place found a ground.

| Mode | Windows | Whole pose, ms per cycle | Search of the ground, ms per cycle | Per place, µs | Per character, µs |
|---|---|---|---|---|---|
| Clips alone | 4 | 0.069 to 0.074 | 0 | — | 1.1 to 1.2 |
| One `castRay()` per place | 4 | 3.275 to 3.405 | 3.103 to 3.244 | 8.30 to 8.49 | 51.2 to 53.2 |
| `groundUnder()` | 3 | 0.654 to 0.673 | 0.501 to 0.511 | 1.30 to 1.33 | 10.2 to 10.5 |

`animation-debug`, one paladin of four skinned meshes: four animators, 24 places per cycle.

| Mode | Windows | Whole pose, µs per cycle | Search of the ground, µs per cycle | Per place, µs |
|---|---|---|---|---|
| Clips alone | 2 | 57 and 86 | 0 | — |
| One `castRay()` per place | 2 | 215 and 224 | 153 and 158 | 6.39 and 6.60 |
| `groundUnder()` | 2 | 88 and 91 | 27 and 29 | 1.13 and 1.19 |

Longest single call in the grouped mode: 188 µs in `city`, 77 µs in `animation-debug`. Every launch: exit 0, 0 `[Error]`.

## Observations

- The grouped search divides the cost of a place by about 6.4 in `city`, by about 5.6 in the small scene.
- With it, the feet of 64 characters add about 0.6 ms to a logic cycle of 16.7 ms (3.5 %); 0.5 ms of it is the search.
- The four meshes of the paladin look for the same ground four times. Sharing it would save about 20 µs per cycle and per paladin.
- The clips of the paladin alone went from 57 to 86 µs between two windows: what the feet add to that character is not readable to better than
  that, only the search of the ground is.
- Not recorded: what the revenants were doing. Not measured: another machine, a crowd whose characters have several meshes.

## References

- Animations doc 11 § Cost; scenes doc 27 § The ground under several places; item `ray-cast-walks-every-sector-of-the-physics-octree`.
