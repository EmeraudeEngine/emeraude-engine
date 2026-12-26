---
id: 2026-12-25-apple-m6-flame-lines-corrected
title: The thin lines across the volumetric flame are gone on Apple M6, against a witness of the binary before
date: 2026-12-25
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "'Apple M6', driver 'MoltenVK' (1.4.2), Vulkan 1.3.357"
build: Release
heads:
  projet-alpha: main@46adbd9
  emeraude-engine: develop@4cea5a80
  emeraude-base: develop@aa9b811
idle: true (CPU 98 % idle before the measurement)
supersedes: []
tags: [validation, fire, volumetric, post-process, taa]
---

# The flame's lines corrected, on Apple M6

## Goal

Does the clip a volumetric flame asks of the temporal anti-aliasing remove, on MoltenVK, the lines seen there first
(`2026-12-25-apple-m6-volumetric-flame-validation.md`), and what does it cost?

## Setup

- `game-logic`, `fire=volume`, headless 1280 × 720, screen-space lane, `TemporalAA/Enabled` true, camera at (-5, 0.6, 7) looking at
  (-5, 1.9, 4).
- Function: the validation layer loaded, `temporalCapture(10)` twice, 1 s apart. The same script first on engine 0c012167, the witness.
- Cost: no layer, `Core/Graphics/GPUProfiler/Enabled` true, zone `TAAEffect`, 40 readings of `last` per state, volume and sprite
  alternated twice, two launches.

## Results

- Build: 0 error, 0 warning. 0 `VUID-`, 0 error, exit 0.
- Witness: horizontal and vertical lines, and a dashed oblique one along the top of a wall. Corrected: none, horizon included (16 of
  the 20 frames looked at enlarged, one whole at full resolution).
- `TAAEffect`, milliseconds, median [least - most]:

| Launch | Volume | Sprite |
|---|---|---|
| 1 | 0.346 [0.235 - 0.362] | 0.311 [0.189 - 0.334] |
| 1 | 0.347 [0.222 - 0.378] | 0.311 [0.187 - 0.354] |
| 2 | 0.341 [0.224 - 0.520] | 0.314 [0.191 - 0.336] |
| 2 | 0.344 [0.226 - 0.361] | 0.314 [0.186 - 0.335] |

## Observations

- The correction costs 0.027 to 0.036 ms while a flame burns, about 10 % of the pass.
- A yellow block with clean edges at the foot of the flame: read as a barrel standing behind the fire, not proven.

## References

- Graphics doc 13-12 § 06, *A volumetric flame asks for a CLIP*; `2026-12-25-rtx-3070-ti-flame-lines-under-taa.md`.
