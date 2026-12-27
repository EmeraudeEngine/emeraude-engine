---
id: 2026-12-27-apple-m6-sun-of-the-imposters-in-the-deferred-resolve
title: The sun of the distant trees resolved from the G-buffer, on macOS, Apple M6 - and a forward pass that loses leaves
date: 2026-12-27
kind: ab
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release (Debug compiled, not run)
heads:
  projet-alpha: main@21a45ac6
  emeraude-engine: develop@48f0048a, against 2faab69f (which lacks the smoke lots in between too)
  emeraude-base: develop@be18a82
  projet-alpha.data: f10eeb6
idle: true for the timings (one-minute load 2.01, 1.22, 1.20, 1.12, 1.26 and 0.97 before the six launches)
supersedes: []
tags: [performance, validation, imposters, depth, directional-light, tile-based-gpu, macos]
---

# The sun of the distant trees resolved from the G-buffer, on macOS, Apple M6 - and a forward pass that loses leaves

## Goal

The same as [the Linux run](2026-12-27-rtx-3070-ti-sun-of-the-imposters-in-the-deferred-resolve.md): speed, picture, stability, on a tile-based GPU where a depth written by the shader may cost more.

## Setup

- `terrain`, `--window-less` (1280×720), `--disable-cef`, screen-space lane (no ray tracing on this device), quality factor 1. Pose A: (0, 460, 0) looking at (700, 150, 700); pose B: (0, 760, 0) looking at (900, 150, 300).
- Speed: no layer, no frame limit, temporal anti-aliasing on, the GPU profiler on; three launches per program in the order new, old, old, new, new, old; five alternated pairs (sun forward 0, resolved 1) per pose, windows of 1.6 s.
- Pictures: validation layer loaded, temporal anti-aliasing off, f/8, 0.004 s, ISO 100, one launch per program.

## Results

Images per second, median of the three launch medians (extremes of all windows), before → after:

| | sun resolved | sun forward |
|---|---|---|
| launch pose | 35.23 (34.61-35.79) → 37.76 (37.16-37.88), +7 % | 30.42 (30.23-31.10) → 30.40 (30.21-30.98) |
| A | 36.38 (35.79-36.62) → 42.74 (42.41-43.36), +17 % | 34.08 (33.94-34.70) → 32.78 (32.28-32.98), −4 % |
| B | 47.02 (46.44-47.30) → 58.00 (57.67-58.36), +23 % | 43.45 (43.15-44.18) → 40.21 (39.59-40.38), −7 % |

GPU milliseconds, sun resolved, before → after:

| | launch pose | A | B |
|---|---|---|---|
| `ScenePass` | 6.52 → 5.09 | 9.38 → 5.03 | 9.23 → 5.09 |
| `DeferredLights` | 0.75 → 0.74 | 0.36 → 0.79 | 0.58 → 0.89 |
| `Frame` | 19.42 → 17.67 | 18.37 → 14.17 | 17.63 → 13.63 |

Mean level of the woods alone (A: rows 300 to 719; B: rows 560 to 719, columns 0 to 899):

| | sun forward, before → after | sun resolved, before → after |
|---|---|---|
| A | 22.03 → **18.27** | 22.18 → 20.93 |
| B | 30.63 → **22.63** | 30.98 → 30.06 |

Stability, 16 still images, beyond 8 / beyond 16 levels, before → after: A 0.99 / 0.08 % → 0.97 / 0.11 %; B 0.87 / 0.38 % → 0.79 / 0.30 %.

Release and Debug: 0 error, 0 warning. 0 `VUID-`, 0 `[Error]`. clang-tidy 0 on the changed lines (12 TUs), cppcheck 0 (12 TUs).

## Observations

- **A defect, macOS only: with the sun drawn FORWARD, part of the leaves stays dark**: 66 542 of the 537 600 pixels of the woods at A, 40 256 of the 144 000 at B, more than 8 levels darker than before. The resolved
  sun, the default, is right: no tree cut, no hole, no bright speckle. Supposed, not proven: the light pass does not find to the bit the depth the ambient pass wrote. Item `imposters-lose-leaves-in-a-forward-light-pass`.
- A depth written by the shader costs this GPU less than it brings, as long as the sun is resolved.
- Not run: the flight, the pictures without the effects, five launches per program (three), ASan.

## References

- Topic doc `docs/subsystems/graphics/56-deferred-directional-lights.md` § The imposters.
