---
id: 2026-12-27-rtx-3070-ti-smoke-in-full-sun
title: The outline of a smoke of particles in full sun, before and after two thresholds
date: 2026-12-27
kind: ab
machines:
  - hardware: "Intel i9-14900K, 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@51670d07, its data at f10eeb6
  emeraude-engine: develop@90846a59, then the same with the two thresholds (uncommitted at the time of the run)
  emeraude-base: develop@be18a82
idle: false (other instances ran: pictures only, no time measured)
supersedes: []
tags: [particles, smoke, taa, sun]
---

# The outline of a smoke of particles in full sun

## Goal
Where do the pale contour lines around the trail of a missile come from (run `2026-12-27-apple-m6-live-dust-and-lit-smoke`)?

## Setup
`city`, `revenants=0`, the clock at noon and stopped, camera at (24, 1, 0) looking at (24, 2, −60), exposure pinned at f/8, 1/250 s, ISO 100, the missile launcher fired, 12 consecutive frames 0.25 s later. `--window-less`, 1280 × 720, the anti-aliasing on. One
launch per case; read by eye, no measure of the lines.

## Results

| Tag of the history from | Sprite drawn from an opacity of | Reflections | Lines | Edge of the smoke |
|---|---|---|---|---|
| 4 codes of 255 | 0.01 | on | yes, several nested | hard |
| half a code | 0.01 | on | none | hard |
| half a code | 0.01 | off | none | small steps, seen with the contrast × 3 |
| half a code | 0.002 | off | none | soft |
| half a code | 0.002 | on | none | soft, and a bright patch on the road with a hard border |
| half a code | 0.002 | ray-traced lane | none | soft, no patch |

With the layer loaded: 0 `VUID-`, 0 `[Error]` in both lanes, in `light-and-shadow-debug particles=smoke` (screen-space) and in `particles` (ray-traced).

## Observations
- A white smoke in full sun is hundreds of times brighter than a wall in the shade: one hundredth of it is seen.
- The hard border left is the screen-space reflection of the smoke: item `ssr-mirrors-a-smoke-with-a-hard-border`.
- ⚠️ One comparison was made on a build which had failed, both sides the same program: it is not in the table.

## References
Graphics docs 57 and 13-12 § 06.
