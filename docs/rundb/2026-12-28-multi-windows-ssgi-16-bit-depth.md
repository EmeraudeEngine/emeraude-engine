---
id: 2026-12-28-multi-windows-ssgi-16-bit-depth
title: The 16-bit depth of the SSGI on Windows, NVIDIA and Intel
date: 2026-12-28
kind: ab
machines:
  - hardware: "Laptop, Intel Core i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB and Intel UHD Graphics (Raptor Lake-S)"
    os: "Windows 11 (26H2)"
    driver: "'NVIDIA RTX 3500 Ada Generation Laptop GPU', driver version 621.47, Vulkan 1.4.357; 'Intel(R) RaptorLake-S Mobile Graphics Controller', driver version 101.7095, Vulkan 1.4.323"
build: Release
heads:
  projet-alpha: conventional = main@93640271, before = main@4cbb83f2, after = main@c99c5b26
  emeraude-engine: conventional = develop@ac66b091, before = develop@486bc015, after = develop@bd9f3bd5
  emeraude-base: develop@cde7bc5
idle: true
supersedes: []
tags: [ab, performance, depth, ssgi, windows, intel]
---

# The 16-bit depth of the SSGI on Windows

## Goal

[The 16-bit copy](2026-12-28-multi-ssgi-depth-formats.md) with MSVC and the Windows drivers. Between before and after, the sources of the SSGI alone change.

## Setup

`--window-less`, 1280 x 720, screen-space lane. The pictures: exposure pinned, scene paused, layer loaded. The cost: `sponza`, start pose, no layer, no vertical synchronization, no frame limit, quality factor forced to 1, one
instance at a time, three launches a side in rotated order, each one the median of 9 s (16 s on Intel).

## Results

Release: 0 error, 0 warning. `sponza` and `terrain` on both GPUs, before and after: 0 `VUID-`, no visible difference side by side.

GPU ms, median [minimum - maximum]; the copy is recorded inside `SSGIEffect/internal`:

| | | Conventional depth | Before | After |
|---|---|---:|---:|---:|
| RTX 3500 Ada | `SSGIEffect/internal` | 1.736 [1.677 - 1.874] | 1.869 [1.843 - 1.872] | 1.833 [1.824 - 1.864] |
| | `Frame` | 6.233 [6.076 - 6.419] | 6.511 [6.378 - 6.516] | 6.500 [6.399 - 6.501] |
| Intel UHD | `SSGIEffect/internal` | 32.152 [32.008 - 32.187] | 35.273 [35.221 - 35.486] | 28.093 [28.087 - 28.097] |
| | `Frame` | 111.774 [111.552 - 112.148] | 117.282 [116.813 - 117.287] | 109.929 [109.768 - 109.990] |

Mean level of the picture, before / after: RTX `sponza` 57.40 / 57.41, `terrain` 56.33 / 56.33; Intel `terrain` 56.36 / 56.39; Intel `sponza`, three launches a side, 57.82 57.14 57.56 / 56.96 57.06 57.28.

## Observations

- **The Intel GPU gains 20 % here and loses 1.5 % on Linux** (UHD 770, Mesa): two drivers, two results for the same family of GPU.
- The RTX 3500 Ada does not see the change. It warmed from 74 to 84 °C over the nine launches: its conventional column is not separated from the others.
- Intel `sponza`: the ranges overlap, and two launches of before differ by 0.68. A darkening of half a level out of 255 is not excluded by three launches; the same comparison on the UHD 770 under Linux shows none.
- NOT run: Debug, another scene for the cost, a moving camera.

## References

- [Graphics doc 60](../subsystems/graphics/60-the-reversed-depth-of-the-views.md) § The 16-bit copy the SSGI reads.
