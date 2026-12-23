---
id: 2026-12-23-rtx-3070-ti-raw-shader-binary-cache
title: Start-up with and without the SPIR-V cache for raw GLSL sources
date: 2026-12-23
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, GPU NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, kernel 7.2.9"
    driver: "NVIDIA 620.70.10"
build: Release
heads:
  projet-alpha: main@47cd5234
  emeraude-engine: develop@53ea70c1
  emeraude-base: develop@3c75e4b
idle: true
supersedes: []
tags: [shaders, cache, startup]
---

# Start-up with and without the SPIR-V cache for raw GLSL sources

## Goal

What the effects' raw GLSL costs at every launch, once it goes through the SPIR-V binary cache like generated GLSL.

## Setup

- "Before": the heads above. "After": the same heads plus the uncommitted change of the item `saphir-shader-source-files`.
- `--load-demo global-illumination --window-less`, no validation layer, one settings copy and one cache directory a side, the
  compressed textures already cached.
- Two launches a side to fill the SPIR-V and pipeline caches, then five a side, alternated.
- Times read in the journal (nanosecond stamps), from its first line: the scene's creation, then the load of
  `PostProcessingVertexShader`, the final pass, which comes after every effect.

## Results

| | Scene created (s) | Final pass reached (s) | Median |
|---|---|---|---|
| Before | 0.80, 0.82, 0.79, 0.79, 0.78 | 1.04, 1.06, 1.02, 1.03, 1.02 | **1.03** |
| After | 0.68, 0.68, 0.72, 0.69, 0.68 | 0.88, 0.89, 0.92, 0.89, 0.88 | **0.89** |

| | Shaders served from the cache | Files in the cache |
|---|---|---|
| Before | 68 | 68 |
| After | 113 | 101 |

The 68 files common to both sides are identical (SHA-256).

## Observations

- 0.14 s less at each launch, about 14 %; most of it before the scene is created.
- 45 requests for 33 files: some sources are asked for several times (the fullscreen vertex shader).
- The first launch of a machine still compiles everything; it was not timed here.

## References

`docs/subsystems/saphir/26-the-three-shader-cache-stages-what-each-one-actually-caches.md` § Stage 2.
