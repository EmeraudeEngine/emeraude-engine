---
id: 2026-12-26-rtx-3070-ti-static-draw-table-memory
title: The memory of the process with and without the static draw table
date: 2026-12-26
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@46adbd9f
  emeraude-engine: before = develop@b5b12a2e; after = develop@b5b12a2e + the static draw table (uncommitted when built)
  emeraude-base: develop@aa9b811
idle: true (no build and no other test instance; the desktop session was open)
supersedes: []
tags: [scenes, render-lists, memory]
---

# The memory of the process with and without the static draw table

## Goal

The footprint of `terrain` grows by about 45 MB on Apple M6 with the table (run `2026-12-26-apple-m6-static-draw-table-validation`). Is it the content of the table?

## Setup

`terrain`, `day-duration=100000,start-phase=25`, `--window-less`, no layer. `Pss_Anon` and `Rss` of `/proc/<pid>/smaps_rollup`, 5, 15 and 25 s after the scene is there. Launches in the order before, after, before, after.

## Results

| Launch | Anonymous memory, MB | Resident memory, MB |
|---|---|---|
| before 1 | 2274.8, 2277.5, 2277.6 | 2765.4, 2768.1, 2768.1 |
| after 1 | 2251.7, 2252.6, 2252.6 | 2742.3, 2743.1, 2743.2 |
| before 2 | 2286.7, 2287.9, 2288.0 | 2776.8, 2778.1, 2778.1 |
| after 2 | 2223.7, 2234.8, 2235.1 | 2713.8, 2724.9, 2725.3 |

## Observations

- The memory does not grow here: 25 to 53 MB less with the table. Two launches of one version differ by 10 to 17 MB; why it falls was not searched.
- By reading, the table weighs 10 to 12 MB on this scene (13 970 entities, 79 638 instances). The 45 MB of the Mac are not explained by its content.

## References

- Scenes doc 30. Runs `2026-12-26-rtx-3070-ti-static-draw-table`, `2026-12-26-apple-m6-static-draw-table-validation`.
