---
id: 2026-12-29-multi-layered-material-noise-validation-on-windows
title: The layered material's noise, far scale and variation verified on Windows, on two GPUs, with their cost
date: 2026-12-29
kind: validation
machines:
  - hardware: "Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB + Intel UHD (Raptor Lake-S)"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357; 'Intel(R) RaptorLake-S Mobile Graphics Controller', driver 101.7095, Vulkan 1.4.323"
build: Release
heads:
  projet-alpha: main@0a1e5998
  emeraude-engine: develop@83b13e6c
  emeraude-base: develop@cde7bc58
  projet-alpha.data: main@28c3089a
idle: true (on mains power; CPU at 1 to 10 % and GPU at 0 to 3 % before each launch, desktop applications only; no build, gate or other instance)
supersedes: []
tags: [validation, measurement, windows, materials, layered-material, noise, terrain, cost, clang-tidy]
---

# The layered material's noise, far scale and variation verified on Windows, on two GPUs, with their cost

## Goal

The layered material gained a noise in its rule, a far scale per layer, a variation of the tint and the `ViewSize`
requirement (engine `83b13e6c`, graphics doc `63-layered-materials.md`), written and measured on Linux. Do they
build under MSVC `/W4 /WX`, pass the gate there, draw without a validation error on an NVIDIA and on an Intel
device, and what does the terrain's layered ground cost on the laptop NVIDIA device?

## Setup

The heads above, the four trees clean before and after. Run by the Windows peer session from a written request;
nothing committed or pushed there, no repository file edited. This file is written from the lines it reported.

- Round 1: MSVC 14.44, Ninja, `/W4 /WX`, no reconfigure, Release and Debug;
  `GATE_SINCE=HEAD~1 python3 tools/gate/gate.py commit` (`HEAD~1`: engine `1b126fa3`, testbed `dd874d7`, base
  `abb0387`).
- Round 2 (Release, window-less, own ports, log, cache and CEF folders, settings autosave off; no own configuration
  folder: the NVIDIA launches read the user's settings, the Intel one a settings copy; the validation layer proven
  inserted in each of the five): the testbed's `terrain` with `ground=layers` twice on the NVIDIA device and once
  on the Intel one, `terrain` with its default ground, `light-and-shadow-debug` with `particles=cutout`. The lane
  read back on the NVIDIA device: RayTracing.
- Round 3, cost (NVIDIA device, Release, no validation layer, 1280 × 720 window-less, a settings copy with the GPU
  profiler on, the lighting lane on `Auto`, no frame rate limit): six launches in the order default, layered,
  layered, default, default, layered; at each of three poses three windows of 8 s, then the averages of the GPU
  zones.

## Results

Round 1:

- Release: 0 error, 0 warning. Debug: 0 error, 0 warning.
- The gate: exit 0.

```
 N/A  include-what-you-use (touched files) (0 s)
 OK   clang-tidy (changed lines) (776 s)
 N/A  build (clang) (0 s)
 OK   build (GCC Release) (84 s)      [the step's label; it is MSVC there]
 OK   touched (0 s)
 OK   template guard (every header listed) (0 s)
 OK   no direct stream access (6 s)
 OK   no direct trigonometric call (12 s)
 OK   no local hides a name at namespace scope (10 s)
 OK   cppcheck (touched TUs) (350 s)
 OK   base tests (Release, sharded) (24 s)
```

- clang-tidy 21.1.6: 6 units, 0 finding on the changed lines (the two `modernize-use-designated-initializers` of
  the terrain demo, reported on the previous lot, are gone). cppcheck: 1 + 3 + 2 units, 0 finding. Base suite: 3133
  passed, 0 failed, 6 skipped. Review list: 343 findings on unchanged lines, not triaged.

Round 2:

| Launch | Exit | `VUID-` | `UNASSIGNED-` | `[Error]` | Journal closed | "Compressed" lines |
|---|---|---|---|---|---|---|
| a. terrain, `ground=layers`, NVIDIA | 0 | 0 | 0 | 0 | yes | 0 |
| a2. the same again, NVIDIA | 0 | 0 | 0 | 0 | yes | 0 |
| a3. the same, Intel | 0 | 0 | 0 | 0 | yes | 0 |
| b. terrain, default ground, NVIDIA | 0 | 0 | 0 | 0 | yes | 0 |
| c. `particles=cutout`, NVIDIA | 0 | 0 | 0 | 0 | yes | 0 |

- 0 "Compressed" in a: the two caches already held the slices of the previous request, so this says nothing about
  a cold cache.
- In a, a2 and a3: "The layered material 'Grounds/TerrainLayers' holds 5 layer(s) in three array textures of 1024
  texels a side.", plus the two known "does not take from its material: Reflection." lines (layers 3 and 4). No
  "Unable to" line in any journal.
- Texture report unchanged: three arrays of 6.6797 MiB on the NVIDIA device, 7.75 MiB on the Intel one; totals
  242.91 (a), 226.21 (b), 281.48 MiB (Intel).
- Pictures, looked at beside the previous ones of the same pose. a: the borders of grass, rock and shore sand are
  irregular instead of smooth level lines; brown earth patches inside the grass; pale sand along the shores, wider
  and broken up in places, none seen inland; no repetition visible far away on the ground. From a second pose
  ((0, 760, 0) towards (900, 150, 300)) the grid of the previous picture is gone too, on grass, earth and rock.
  The regular pattern on the water is still there with both grounds.
- a against the previous a: 5.95 levels of mean difference. a against a2: 2.04, and 2.1 to 3.0 between captures of
  one launch. a against the Intel device: 3.53, the same placement of the layers by eye.
- b: the brown ground, unchanged: 0.24 to 0.27 level at the second pose, 1.29 and 2.26 at the request's (2.5
  between two captures of one launch there). c: the rings with their holes; 1.02 to 1.30 levels against the
  previous ones, for 1.33 to 1.36 within the launch (they move).

Round 3, frames per second, three windows of 8 s:

```
pose  ground   launch 1            launch 2            launch 3
low   default  187.2 186.9 186.5   185.4 185.2 185.4   186.4 186.5 186.4
low   layered  173.0 173.1 173.0   173.3 173.2 173.0   172.9 172.7 172.6
mid   default  178.7 178.4 178.2   178.9 178.8 178.9   179.0 178.8 179.0
mid   layered  155.6 155.6 155.7   154.9 155.0 154.6   154.4 154.5 154.4
down  default  183.5 183.7 183.8   183.9 184.1 183.9   184.6 184.5 184.7
down  layered  179.4 179.7 179.6   180.0 180.3 180.3   178.4 178.5 178.5
```

GPU averages in ms, launches 1 / 2 / 3:

```
pose  ground   ScenePass               Frame                   DeferredLights
low   default  0.678 / 0.669 / 0.671   3.362 / 3.374 / 3.359   0.222 / 0.225 / 0.224
low   layered  1.042 / 1.022 / 1.028   3.749 / 3.765 / 3.766   0.227 / 0.227 / 0.228
mid   default  0.878 / 0.862 / 0.862   3.718 / 3.704 / 3.702   0.265 / 0.268 / 0.268
mid   layered  1.672 / 1.682 / 1.668   4.553 / 4.610 / 4.588   0.266 / 0.272 / 0.270
down  default  0.508 / 0.485 / 0.484   3.386 / 3.375 / 3.363   0.238 / 0.238 / 0.239
down  layered  0.638 / 0.623 / 0.625   3.497 / 3.519 / 3.545   0.242 / 0.244 / 0.245
```

| Pose | Frames per second, default ground (median of three launches) | Layered | Scene pass, default ground | Layered |
|---|---|---|---|---|
| low | 186.4 | 173.0 | 0.671 ms | 1.028 ms (+0.36) |
| mid | 178.9 | 154.9 | 0.862 ms | 1.672 ms (+0.81) |
| down | 183.9 | 179.6 | 0.485 ms | 0.625 ms (+0.14) |

All six cost launches: exit 0, 0 `[Error]`, the journal closed.

Captures: 21 added, 21 deleted (each proven by its sha256), the folder back to its listing of before. The user's
settings file has the same sha256 before and after the cost series.

## Observations

- The cost on the laptop NVIDIA device equals the Linux desktop one (+0.35 / +0.90 / +0.16 ms of scene pass there,
  `2026-12-29-rtx-3070-ti-layered-material-noise-and-far-scale`).
- The frame rate is usable there: the scene does not run near 900 frames per second, the GPU was at 100 % after
  every pose.
- The averages are a rolling value of about 60 frames: they describe the end of the third window, not the 24 s.
- The shadow map zone is listed outside `Frame`: 1.833 ms at "mid", layered. Frame + shadow map = 6.44 ms, which
  matches 155 frames per second.
- The GPU ran at about 130 W and 81 to 86 °C, 2295 to 2370 MHz, the lower clocks mostly in the layered launches: a
  few percent of the gap may be the clock.
- Not run: a cold texture cache; the malformed files and their refusals; a material written in GLSL which asks for
  `ViewSize` (so its cutout shadow pass is not covered there); cutout and the default ground on the Intel device;
  the cost on the Intel device; the Debug binary at run time; AMD.

## References

- `docs/subsystems/graphics/63-layered-materials.md` (§ Cost, § Known gaps).
- `docs/todo/multi-layer-splat-material.md`.
- `docs/rundb/2026-12-29-rtx-3070-ti-layered-material-noise-and-far-scale.md` (the Linux measurement of the same
  heads), `docs/rundb/2026-12-29-multi-layered-material-validation-on-windows.md` (the previous lot on these
  devices).
