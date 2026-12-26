---
id: 2026-12-25-rtx-3500-ada-flame-lines-corrected
title: The dark outlines across the volumetric flame are gone on Windows, RTX 3500 Ada
date: 2026-12-25
kind: validation
machines:
  - hardware: "Laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB (+ Intel UHD)"
    os: "Windows 11 (26H2)"
    driver: "'NVIDIA RTX 3500 Ada Generation Laptop GPU', driver 'NVIDIA' (621.47), Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@46adbd9
  emeraude-engine: develop@4cea5a80
  emeraude-base: develop@aa9b811
idle: true before each launch (CPU 2 to 3 %, GPU 1 to 5 %, mains power)
supersedes: []
tags: [validation, fire, volumetric, post-process, taa]
---

# The flame's dark outlines corrected, on Windows

## Goal

Does the clip a volumetric flame asks of the temporal anti-aliasing remove, on Windows, the dark outlines of the far objects seen
through it (`2026-12-25-rtx-3500-ada-volumetric-flame-validation.md`), and what does it cost?

## Setup

- `game-logic`, `fire=volume`, headless 1280 × 720, lane `Auto` (ray tracing selected; the four lighting effects on their fallback in
  this scene), `TemporalAA/Enabled` true, camera at (-5, 0.6, 7) looking at (-5, 1.9, 4).
- Function: the validation layer loaded, `temporalCapture(10)` twice, 1 s apart.
- Cost: no layer, `Core/Graphics/GPUProfiler/Enabled` true, zone `TAAEffect`, 40 readings of `last` per state, volume and sprite
  alternated twice, two launches.

## Results

- Build, MSVC 14.44: 0 error, 0 warning, no C2026. 0 `VUID-`, 0 error, exit 0.
- No outline around the far objects, no thin vertical line, no line at the far edge of the ground (the flame looked at on the 20
  frames, four of them enlarged four times).
- `TAAEffect`, milliseconds, median [least - most]:

| Launch | Volume | Sprite |
|---|---|---|
| 1 | 0.114 [0.110 - 0.162] | 0.092 [0.090 - 0.140] |
| 1 | 0.124 [0.123 - 0.161] | 0.091 [0.090 - 0.273] |
| 2 | 0.115 [0.111 - 0.164] | 0.092 [0.090 - 0.142] |
| 2 | 0.115 [0.113 - 0.408] | 0.092 [0.090 - 0.141] |

## Observations

- The correction costs 0.022 to 0.033 ms while a flame burns, as on the RTX 3070 Ti (0.111 against 0.089 ms).
- No witness of the binary before in this run: the outlines are those of the earlier validation, at the same pose.

## References

- Graphics doc 13-12 § 06, *A volumetric flame asks for a CLIP*; `2026-12-25-rtx-3070-ti-flame-lines-under-taa.md`.
