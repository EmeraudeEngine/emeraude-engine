---
id: 2026-12-28-apple-m6-reflections-and-lamps
title: The reflection at the edge of the screen and the lamps on the distant trees, on macOS, Apple M6
date: 2026-12-28
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release (Debug compiled, not run)
heads:
  projet-alpha: main@4e871bbd
  emeraude-engine: before = develop@fea7345e, after = develop@b8f4e78f
  emeraude-base: develop@cde7bc5
idle: true for the cost, as far as known
supersedes: []
tags: [validation, reflections, imposters, lamps, macos]
---

# The reflection at the edge of the screen and the lamps on the distant trees, on macOS

## Goal

The checks of [the reflections](2026-12-28-rtx-3070-ti-reflections-at-the-edge-of-the-screen.md) and of [the lamps](2026-12-28-rtx-3070-ti-lamps-on-the-imposters.md) on macOS, and a shadowed lamp near the imposters.

## Setup

Screen-space lane (the only one there), scenes, poses and exposure of the two runs. The shadowed lamps, a point light (map of 512) and a spot (1024), were built into `terrain` for the run and taken out.

## Results

Release and Debug: 0 error, 0 warning. Layer loaded in 7 launches, 0 `VUID-`, 0 `[Error]`.

**The mirror sphere of `reflexion-debug`**: the paving is whole, with a soft fade, with `PixelDoubling` off and on.

**Four glTF lamps**, resolved against forward:

| | Whole light | Difference per pixel, median | the worst tenth, from | Pixels |
|---|---:|---:|---:|---:|
| Before | 0.967 | 13 % | x 3.2 | 60 345 |
| After | 1.005 | 0.2 % | 9 % | 57 026 |

A glTF spot, forward against resolved: median 1.00, 5th to 95th percentile 0.97 to 1.03 (0.86, 0.57 to 1.10 before).

**Shadowed lamps**, pixels lit without the shadow and black with it: 17 884 of 51 548 (both), 16 310 of 42 110 (the point light), 1 575 of 9 430 (the spot). These are the shadows themselves. Black pixels ALONE among lit ones (18 or more
of their 25 neighbours lit): 25, 16 and 9. The shadows are large and continuous, the lit crowns are whole.

Cost, three alternated launches, ms (develop@4d3fce6b, two lots of the explosions and of the smoke in the reflections, is in the difference):

| | Before | After |
|---|---:|---:|
| `terrain` `SSREffect/trace` | 1.422 (1.417-1.430) | 1.432 (1.431-1.446) |
| `sponza` `SSREffect/trace` | 1.736 (1.735-1.746) | 1.844 (1.837-1.844) |
| `terrain` `Frame` | 20.118 (20.111-20.127) | 20.522 (20.506-20.581) |
| `sponza` `Frame` | 21.785 (21.781-21.848) | 21.962 (21.912-21.979) |
| `terrain` `VeilingGlareEffect` | 0.078 | 0.225 |
| `terrain` `ToneMappingEffect` | 0.082 | 0.123 |

## Observations

- No program with the defect was run with a shadowed lamp: there is no picture of before for that case.
- The 0.11 ms of the reflections of `sponza` and the two zones of `terrain` are not attributed to one of the four commits.
