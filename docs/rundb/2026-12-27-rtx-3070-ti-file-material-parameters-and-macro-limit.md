---
id: 2026-12-27-rtx-3070-ti-file-material-parameters-and-macro-limit
title: Materials written in a file - their parameters changed from the console, and the macros that never end refused
date: 2026-12-27
kind: validation
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads (36 MB of L3), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@e139d5fc
  emeraude-engine: develop@363d9b72 + the lot this run verifies, not committed at the time of the run
  emeraude-base: develop@be18a82 + the lot this run verifies, not committed at the time of the run
idle: false (functional runs, up to two instances side by side; no figure here is a duration)
supersedes: []
tags: [materials, saphir, console, glsl, robustness]
---

# Materials written in a file - their parameters changed from the console, and the macros that never end refused

## Goal

Does `setShaderMaterialParameter()` change the picture and refuse what is not a value, and does a material file whose macros double leave the engine alive?

## Setup

`--window-less` (1280×720), validation layer loaded. The material `Debug/ParticleRing` of `light-and-shadow-debug` (`particles=cutout`) for the parameters; for the macros, three materials of a data directory added for the run
(`--add-data-directory=`) on `light-and-shadow-debug`: an ordinary one with two macros, one of twenty macros each made of the one before twice (2^19 words asked), one of 150 macros nested by their text.

## Results

**Parameters**

| Asked | Answer |
|---|---|
| `BandHeight` 0.05 (0.25 before) | taken, 3.54 % of the pixels beyond 8 levels |
| `HighColor` `[0.0, 0.0, 1.0, 1.0]` | taken, 3.64 % of the pixels |
| `BandHeight` 1000, then −1 | brought to 10, then to 0.01: the declared limits |
| `nan`, `abc`, `[1, 2]`, `true` for a `Float` | refused |
| `0.5`, `[1, 2`, `[1e999, 0, 0]`, `{}`, nothing, three numbers for a `Color` | refused |
| an unknown parameter, an unknown material | refused by name |

**Macros**

| Material | Memory of the process, before / after (peak) | Outcome |
|---|---|---|
| two ordinary macros | 1.60 / 1.60 GiB | drawn |
| twenty that double | 1.60 / 1.60 GiB | `The shader source 'Materials/TestBomb.glsl' is refused: Materials/TestBomb.glsl:24: the macros make more than 262144 words at 'M19', the compiler would take all the memory !`, then the material is drawn in magenta |
| 150 nested by their text | 1.60 / 1.60 GiB | drawn: the limit of 128 is on the calls written inside other calls |

Given to glslang 16.6 alone, without the limit: 16 doubling macros 226 MiB and 0.3 s, 18 827 MiB and 1.07 s, 20 3.2 GiB and 4.3 s.

0 `VUID-` in every run.

## References

- Base doc 38 (source-tree), `docs/subsystems/saphir/28-shader-sources-as-files.md`, `docs/subsystems/graphics/46-materials-written-in-a-file.md`.
