---
id: 2026-12-25-rtx-3070-ti-imposter-lit-after-the-filter
title: The imposters of a forest lit one texel at a time, their bark coarser than their leaves
date: 2026-12-25
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@f013436e
  emeraude-engine: develop@3fa79056 + the working tree of the lot this run verifies (not committed when it ran)
  emeraude-base: develop@0d933b0
idle: true (no build, no gate and no other test instance during the speed and pixel series; the desktop session was open)
supersedes: []
tags: [vegetation, lod, imposter, lighting, shadows]
---

# The imposters of a forest lit one texel at a time, their bark coarser than their leaves

## Goal

Why the woods lose their contrast where the pictures replace the meshes, and what lighting ONE texel drawn at random, instead of the average of the
filter, changes in the picture, in motion and in speed. The bark of the pictures is baked two levels coarser than the leaves in the same lot.

## Setup

`terrain`, `day-duration=100000,start-phase=25`, `--window-less` (1280×720), ray-traced lane, exposure pinned, the perceptual quality factor held at 1,
three poses 460, 330 and 760 m high. "Before" is the engine at 3fa79056. The reference is the same forest whose meshes go to 250 m instead of 150 m: the
figures are read on the blocks where the two pictures differ (982 blocks of 16 pixels at 460 m, 154 at 330 m; none at 760 m). Contrast = standard deviation over mean of
the linear luminance, per size of detail. Images per second counted over 4 s; before and after alternated, four launches each.

## Results

**Contrast by size of detail**, in pixels:

| Pose | Forest | 1 | 2 | 4 | 8 | 16 and more |
|---|---|---|---|---|---|---|
| 460 m | meshes | 0.69 | 0.50 | 0.37 | 0.28 | 0.34 |
| | before | 0.42 | 0.32 | 0.25 | 0.22 | 0.34 |
| | after | 0.64 | 0.43 | 0.30 | 0.23 | 0.31 |
| 330 m | meshes | 0.51 | 0.35 | 0.31 | 0.30 | 0.89 |
| | before | 0.30 | 0.23 | 0.24 | 0.26 | 0.76 |
| | after | 0.50 | 0.34 | 0.28 | 0.28 | 0.81 |

**Light and hue**, light over that of the meshes, then red over green:

| Pose | Before | After, roughness 0.7 | After, roughness 0.5 (kept) | Meshes |
|---|---|---|---|---|
| 460 m | 0.936, 0.962 | 0.920, 0.883 | 0.925, 0.887 | 1, 0.905 |
| 330 m | 1.050, 0.981 | 0.999, 0.888 | 1.004, 0.892 | 1, 0.955 |

**A step of 0.1 m aside**, mean change of the picture over its mean light (460 / 330 m), measured on the trial build, same shaders with a roughness of 0.7:
meshes 0.602 / 0.508, before 0.250 / 0.156, after 0.484 / 0.415.

**Images per second** (after: roughness 0.7; one launch at 0.5 gave 61.4 / 51.9 / 81.8):

| Pose | Before | Median | After | Median |
|---|---|---|---|---|
| 460 m | 58.4, 58.5, 59.4, 58.9 | 58.7 | 71.1, 61.4, 61.1, 61.2 | 61.3 |
| 330 m | 49.7, 48.9, 47.7, 49.9 | 49.3 | 52.5, 49.9, 51.5, 52.5 | 52.0 |
| 760 m | 82.6, 83.2, 80.5, 82.2 | 82.4 | 83.6, 81.7, 82.2, 82.1 | 82.2 |

**GPU zones**, ms, the four launches:

| Pose | Zone | Before | After |
|---|---|---|---|
| 460 m | Sun shadow maps | 4.61, 4.60, 4.63, 4.58 | 3.39, 3.44, 3.42, 3.39 |
| | Scene pass | 8.56, 7.39, 11.38, 7.64 | 6.74, 8.09, 9.01, 7.78 |
| 330 m | Sun shadow maps | 5.32, 5.30, 5.34, 5.30 | 4.10, 4.11, 4.14, 4.15 |
| | Scene pass | 8.84, 9.27, 8.86, 8.83 | 9.06, 9.99, 9.40, 9.06 |
| 760 m | Sun shadow maps | 2.20, 2.20, 2.19, 2.20 | 1.78, 1.77, 1.78, 1.76 |
| | Scene pass | 6.45, 6.41, 6.41, 6.51 | 6.73, 6.88, 6.86, 6.87 |

Validation layer loaded, 0 `VUID-`, exit 0 (roughness 0.7): `terrain` in both lanes, `forest`, `citadel` and `city` in the ray-traced lane. `citadel` changes by 0.25 to 0.76
of 255 against before on four headings, `city` by at most 0.09 (at night, no other light there).

Checked again on develop@5ef4099a + the same working tree (base develop@aa9b811, projet-alpha main@46adbd9f), one launch: the same contrast, light and hue; 61.2 / 50.9 / 82.7 images per
second; 0 `VUID-` in both lanes of `terrain`, `city` and `citadel`.

## Observations

- The first launch of the series was faster at 460 m (71.1 for 61.1 to 61.4 after it): the medians are the figures to keep. The scene pass at 460 m still
  changes from one launch to the next with the same program, before and after.
- The pictures are 7 % darker than the meshes at 460 m, right at 330 m: not explained.
- The pictures of the `Colonized` trees go from redder than the meshes to greener, 0.02 at 460 m and 0.06 at 330 m on the ratio.

## References

- [`imposter-lighting-validation-against-mesh`](../todo/imposter-lighting-validation-against-mesh.md), graphics topic
  [24-15e](../subsystems/graphics/24-15e-octahedral-imposters-the-last-rung-of-a-tree.md) § *Lit after the filter*.
- The run before it, the shadows and the switch distance: [`2026-12-25-rtx-3070-ti-imposter-shadows-and-switch-distance`](2026-12-25-rtx-3070-ti-imposter-shadows-and-switch-distance.md).
