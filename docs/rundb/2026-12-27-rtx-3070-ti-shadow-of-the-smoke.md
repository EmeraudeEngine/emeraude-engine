---
id: 2026-12-27-rtx-3070-ti-shadow-of-the-smoke
title: The shadow of the smoke for the sun and the lamps, its picture and what 1 to 32 explosions cost, RTX 3070 Ti
date: 2026-12-27
kind: ab
machines:
  - hardware: "Desktop, Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB (+ Intel UHD 770)"
    os: "Debian 13, Linux 7.2.9"
    driver: "'NVIDIA GeForce RTX 3070 Ti', driver 'NVIDIA' (620.70.10), Vulkan 1.4.357"
build: Release (and a clang ASan + UBSan tree for the memory series)
heads:
  projet-alpha: main@3c9886d2
  emeraude-engine: develop@bc25d498 with the working tree of the shadow of the smoke
  emeraude-base: develop@1026c92
idle: false (the desktop's applications open, some runs beside a static analysis: the times are an order of magnitude, never a reference)
supersedes: []
tags: [explosion, smoke, volumetric, shadow, lighting, ab]
---

# The shadow of the smoke

## Goal
Is the shadow which the smoke casts on the scene the one of a much finer march? What does it cost when many explosions burn side by side by night? Is it free
of validation errors and of memory errors?

## Setup
- `--window-less` (1280 x 720), `--disable-audio`, a settings copy (GPU profiler on), `city`, `revenants=0`. "Without" is
  `Core/Graphics/PostProcessing/Combustion/ShadowsEnabled` at false, same build.
- The clock of the sky stopped, by day then by night, exposure pinned.
- Picture: three views by day, nine by night, one barrel held; the reference is the same build with 64 steps on every ray (that number changed in the text of its
  shaders). Error: rms out of 255 over blocks of 8 x 8 pixels.
- Cost: barrels of 3 or 4 m side by side by night, held at 900 to 1330 ms, then at 250 to 530 ms (the fire still bright). Median of 9 to 16 reads of `getGPUTimings()`.

## Results
The picture, by day:

| View | With the shadow against without | 12 steps on every ray, against 64 | As it is, against 64 |
|---|---|---|---|
| day-0 | 13.70 | not read | 0.29 |
| day-1 (low sun, thin jet) | 20.16 | 3.44 | 0.39 |
| day-2 (low sun, thin jet) | 27.83 | 3.57 | 0.38 |

By night, four views where nothing else changed: 0.11, 0.14, 0.23 and 0.41 (the shadow itself: 0.90 to 7.78). The five others hold a traffic light which was not at the same colour in
the two runs (2.7 to 3.9 rms, all of it in the lamp and its glow, seen on the picture of the difference).

What `ScenePass` takes more with the shadow than without, in ms:

| Explosions | At 1 s, all cast | At 1 s, the 8 nearest cast | At 1 s, and no light too weak (as it is) | At 250 to 530 ms (as it is) |
|---|---|---|---|---|
| 1 | 0.08 (finest cells) | 0.06 | 0.07 | 0.08 |
| 4 | 1.41 (finest cells) | 0.80 | 0.53 | 0.72 |
| 8 | 5.23 (finest cells) | 3.26 | 0.57 | 2.89 |
| 16 | 10.93 (coarser cells) | 6.37 | 0.83 | 5.48 |
| 32 | 27.21 (coarser cells) | not read | 0.85 | 8.74 |

Its own pass (`VolumetricMediaEffect/smokeShadow`): 0.01 to 0.02 ms. Memory (`getGPUMemory`, `game-logic`): `EffectTarget` 70 images and 106.44 MiB before, 72 and 107.19 after.

Leaving out the lights too weak to be seen changes the picture by 0.05 to 0.13 rms (1 to 8 explosions).

Validation layer loaded, 0 `VUID-`: ray-traced lane and screen-space lane (neighbours, a facade, 33 explosions, a motion until the removal), a wood fire alone, line lights.
ASan and UBSan: 40 explosions by night, a change of scene while they burn, 0 report.

## Observations
- ⚠️ `DeferredLights` is a zone INSIDE `ScenePass`: the two were added at first, which doubled every figure.
- An explosion is a lamp: N of them are N lights which each look through N smokes. The lamp of a dying one (0.005 cd at 1 s) cost as much as at its brightest.
- `VolumetricMediaEffect` came out at 24 to 30 ms instead of 4 to 9 in some reads, with the shadow as well as without: the known stretch of the long passes on this machine,
  not the shadow.
- One series answered from another instance which held the same console port: its figures were thrown away, the check done again.

## References
Graphics doc 52 § The shadow of the smoke; item `fire-and-explosion-volumes`, lot 6. NOT run: macOS, Windows, AMD, a machine at rest.
