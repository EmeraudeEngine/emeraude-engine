---
id: 2026-12-25-apple-m6-imposter-lit-after-the-filter-validation
title: The imposters lit one texel at a time and the flipbook of the seas on Apple M6 - builds, validation layer, water, forest before and after
date: 2026-12-25
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "Apple M6, MoltenVK 1.4.2, Vulkan 1.3.357"
build: Release (Debug built, not launched)
heads:
  projet-alpha: main@46adbd9f
  emeraude-engine: develop@0c012167 (before - develop@5ef4099a)
  emeraude-base: develop@aa9b811
idle: true (97.9 % idle before the series)
supersedes: []
tags: [validation, vegetation, lod, imposter, sea]
---

# The imposters lit one texel at a time and the flipbook of the seas on Apple M6

## Goal

Do the shaders that light one texel of the atlas hold on MoltenVK, what do they change in the picture, in motion, in speed and in memory, and does the water move.

## Setup

Screen-space lane, `--window-less` 1280×720. A is engine 5ef4099a, B is 0c012167. `terrain`, `day-duration=100000,start-phase=25`, order A1 B1 A2 B2, two readings of 3 s per pose. The water: `forest=false,clouds=false`
on top, the camera still 12 m above the sea at (4500, 6000), captures about two seconds apart, mean absolute change of the lower half of the picture, of 255.

## Results

- Builds Release and Debug: 0 error, 0 warning. clang-tidy 21.1.6: nothing on the lines of these two commits (one finding on another lot, in emeraude-base).
- Validation layer loaded, 0 `VUID-`, 0 `[Error]`, exit 0, Release: `terrain`, `city`, `citadel`, `liminal`.
- The water of `terrain`: A 0.055, 0.087, 0.087; B 3.42, 3.55, 3.28.

Images per second:

| Pose | A1 | B1 | A2 | B2 |
|---|---|---|---|---|
| 460 m | 39.9 39.9 | 41.5 41.2 | 39.9 40.1 | 41.2 41.2 |
| 330 m | 28.2 28.5 | 29.2 29.2 | 28.3 28.6 | 29.2 29.6 |
| 760 m | 51.8 52.0 | 51.4 51.4 | 51.8 51.9 | 51.8 51.7 |

Six captures about half a second apart at 330 m, mean change between two neighbours, camera still then 2 m aside per step: far trees A 0.22 and 3.39, B 0.54 and 4.77; near trees (meshes)
12.0 and 18.8 on both.

Peak footprint of `terrain`, MB: A 6188 and 5992, B 6150 and 6068.

## Observations

- The far crowns have light and dark leaves. The line of hue at 330 m reported by the run before is nearly gone.
- Enlarged, the pale conifers on the right of the 460 m view are speckled, light dots on dark; at normal size it reads as foliage.
- A flicker from one frame to the next would not show in captures half a second apart.
- Not run: a Debug launch, cppcheck (another version installed), include-what-you-use, the base suite, a window.

## References

- `2026-12-25-rtx-3070-ti-imposter-lit-after-the-filter`, `2026-12-25-rtx-3070-ti-scene-visuals-animation-time`, `2026-12-25-apple-m6-imposter-shadows-validation`; graphics topic 24-15e.
