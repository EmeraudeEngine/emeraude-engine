---
id: 2026-12-27-apple-m6-smoke-in-full-sun
title: The outline of a smoke of particles in full sun, after the two thresholds, on macOS
date: 2026-12-27
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3 or 27.3.1 (the report does not say which)"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@51670d07, its data at f10eeb6
  emeraude-engine: develop@2faab69f
  emeraude-base: develop@be18a82
idle: false (not stated by the report: pictures only, no time measured)
supersedes: []
tags: [particles, smoke, taa, sun, macos]
---

# The outline of a smoke of particles in full sun, on macOS

## Goal
Are the pale contour lines of the run `2026-12-27-apple-m6-live-dust-and-lit-smoke` gone with the two thresholds of the run `2026-12-27-rtx-3070-ti-smoke-in-full-sun`?

## Setup
Screen-space lane, `--window-less`, 1280 × 720, `--disable-cef`, the validation layer loaded.
- `city`, the clock at noon and stopped, exposure pinned at f/8, 1/250 s, ISO 100, the missile launcher fired: twice with the anti-aliasing, once without, once with it and the `Reflections` slot off.
- `light-and-shadow-debug particles=smoke`, with the anti-aliasing: 16 consecutive captures, two launches before the correction and two after.

## Results
- The build: 0 error, 0 warning. 0 `VUID-`, 0 error line.
- `city`: no contour line on the walls, the pavement or the road; the edge of the smoke is soft.
- The bright patch with a hard border on the road is there with the reflections, absent without them.
- The mean change from a capture to the next on the faint pixels of the smoke, in levels of 255: 4.08 and 3.99 before, 3.38 and 3.61 after.

## Observations
- Read as "not worse", not as a gain: two launches a side.
- In one of the launches with the anti-aliasing, small dark grey curls stood before the blue sky, just above the smoke. Their cause was not looked for.

## References
Graphics doc 57. Items `ssr-mirrors-a-smoke-with-a-hard-border`, `particles-and-translucents-report-no-motion`.
