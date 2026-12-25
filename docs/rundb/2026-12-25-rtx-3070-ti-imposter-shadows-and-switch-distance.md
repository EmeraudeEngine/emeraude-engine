---
id: 2026-12-25-rtx-3070-ti-imposter-shadows-and-switch-distance
title: The shadows cast by the imposters of a forest, and the distance where the meshes hand over to them
date: 2026-12-25
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@10693c09 + the working tree of the lot this run verifies (not committed when it ran)
  emeraude-engine: develop@300ef544 + the working tree of the lot this run verifies (not committed when it ran)
  emeraude-base: develop@4dd1a6b
idle: true (no build, no gate and no other test instance; the desktop session was open)
supersedes: [2026-12-25-rtx-3070-ti-imposter-light-from-the-spread-of-its-normals]
tags: [vegetation, lod, imposter, shadows, lighting]
---

# The shadows cast by the imposters of a forest, and the distance where the meshes hand over to them

## Goal

What the shadows of the far trees change in the light of the woods, what they cost, and where the meshes should hand over to the imposters.

## Setup

`terrain`, `day-duration=100000,start-phase=25`, `--window-less` (1280×720), ray-traced lane, exposure pinned, the perceptual quality factor held at 1,
three poses 460, 330 and 760 m high. Images per second counted over 4 s, GPU zones averaged over the same 4 s. The reference of the light is the
same forest with meshes, and their shadows, up to 600 m.

## Results

**The light**, linear luminance over that of the reference, zones right behind the 250 m switch at 460 m:

| Zone | No far shadow | Shadow without the margin | Final |
|---|---|---|---|
| Slope | 1.49 | 0.91 | 0.98 |
| Mixed woods | 1.57 | 0.92 | 1.04 |
| Arc of the switch | 1.61 | 0.91 | 1.03 |

(The middle column has the depth and one view per texel, but not the margin of 0.05 radius.)

**The sun's shadow maps at 460 m**, ms: 3.03 without, 4.01 flat cards, 6.50 depth and three views, 4.97 one view, 4.63 one view and 8-bit normals.

**Images per second**, switch at 250 m, two launches each, alternated:

| Pose | Without | With |
|---|---|---|
| 460 m | 48.9 - 49.2 | 45.2 - 46.4 |
| 330 m | 48.9 - 49.0 | 45.0 - 45.2 |
| 760 m | 88.9 - 89.1 | 80.2 - 80.7 |

**The switch distance**, the final code (three launches without the far shadows, one at 250 m with them, four at 150 m with them):

| Pose | 250 m, no far shadow | 250 m | 150 m |
|---|---|---|---|
| 460 m | 48.6 - 54.6 | 46.9 | 58.2 - 60.3 |
| 330 m | 46.7 - 48.4 | 43.5 | 47.8 - 50.7 |
| 760 m | 88.1 - 91.2 | 82.6 | 79.4 - 85.5 |

**The logic thread**, CPU time of the thread over 5 s per pose, two launches each: 94 to 100 % of a core at 250 m without the far shadows, 98 to 100 % at
150 m with them. Cycles over 16.7 ms, of 300: 8 to 149 against 35 to 257; two launches of the same case differ as much (10 and 110 at 460 m).

Trials of the same day, one launch each, 460 / 330 / 760 m: 100 m 67.0 / 54.0 / 81.6; 250 m with the view held at level 3 of the trees 40.5 / 38.5 / 80.6.
A bake one level coarser: light 0.92 of the usual bake on the far slope, two levels 0.86; red over green 0.971 and 0.942 instead of 0.997 (the meshes: 0.888).

Validation layer loaded, 0 `VUID-`, exit 0: `terrain` in both lanes, `city` and `citadel` in the ray-traced lane.

## Observations

- The "0.97 to 0.98" of the superseded run after its change is too good: its mask kept the green pixels only.
- The meshes are a reference near the switch only: farther they are drawn with their coarsest level, a few large bright leaves (0.81 on the conifers).
- From 150 to 250 m the conifers of a slope in the shade have 0.88 of the light of the meshes: not explained.
- The scene pass changes from one launch to the next with the same program (9.7 to 14.5 ms at 460 m): cause not looked for. It is why the images per second
  of two launches differ by more than the shadow maps do.
- The logic thread is full in both cases (item `scene-publication-republishes-every-entity-at-every-cycle`): this measure cannot show a small cost of the far
  shadows, only that none stands out of the spread between launches.
- A launch beside another instance was discarded (one pair of the logic measure).
- The three-view sampling, not the depth written, made the first version cost 15 to 19 % of the images per second.

## References

- Graphics topic 24-15e, § *The shadow of an imposter* and § *Where to switch*; item `imposter-lighting-validation-against-mesh`.
