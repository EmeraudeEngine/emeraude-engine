---
id: 2026-12-31-multi-layered-parallax-share-on-windows
title: The averaged share of the march under Windows, its picture and what it costs on two devices
date: 2026-12-31
kind: validation
machines:
  - hardware: "Laptop, Intel Core i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB (mesh shader: the detail window up to 48 m)"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357."
  - hardware: "the same laptop, its Intel integrated GPU forced (no mesh shader)"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'Intel(R) RaptorLake-S Mobile Graphics Controller' (Integrated GPU device, vendor 0x8086, device 0xa788), driver 'Intel Corporation' (101.7095), driver version 101.7095, Vulkan 1.4.323."
build: Release
heads:
  projet-alpha: main@adf95710
  emeraude-engine: develop@72558673
  emeraude-base: develop@48ac427
  projet-alpha.data: main@35623a5
idle: true
supersedes: []
tags: [validation, measurement, materials, layered-material, parallax, terrain, windows, msvc, intel-igpu, mesh-shader, cost]
---

# The averaged share of the march under Windows, its picture and what it costs on two devices

## Goal

The same questions as the run `2026-12-31-apple-m6-layered-parallax-share-picture-and-cost`, on the third OS and on
two devices: are the curtains gone where the parallax draws the whole relief (the Intel GPU), are the crests kept, is
the band the geometry hands over clean (the RTX), are the notches of 2026-12-30 still there, and what does the
parallax cost now?

## Setup

A peer session ran it; these are its lines, scrubbed. Release, MSVC 14.44.35207, Ninja, configured normally with
`/W4 /WX`.

⚠️ **The tree did not build as configured**: the first pass stopped on a warning of the base, fatal under `/WX`
("src\WaveFactory\DrumSynthesizer.cpp(378) : warning C4723: potential divide by 0", from a lot of the same day which
does not touch the materials; fixed since). The rest was built with the environment variable `_CL_=/WX-`, which the
compiler appends to its own command line: the warning stays printed and is not fatal. No source, CMake flag or cache
entry was changed, the optimization options are the same. It is the only code warning of the base and of the cascade.

Demo `terrain`, the options and the poses of the run of the shares (`shore-low`, `rock`), plus `rock-1230`, the exact
rock pose of the run `2026-12-30-multi-layered-parallax-on-macos-and-windows`, the only one comparable with that day.

- **Round 2 of the request, the pictures**: 4 launches (Intel at 0 / 4 / 16 steps, RTX at 4), the validation layer
  proven inserted, the exposure pinned (f/11, 0.008 s, ISO 100).
- **Round 3, the cost**: no layer, the GPU profiler on in a settings copy, 5 launches per count of steps and per device,
  the counts alternated; each reading is the profiler's average of `ScenePass` over at least 14 s after a reset. 30
  launches.

Machine: on mains, otherwise idle. Sampled over 3 s before each launch: a few background processes at 0.06 to 0.25 s of
processor, and once an IDE's toolbox at 1.69 s (before the third RTX launch at 0 steps, whose readings match the second).
During the RTX readings the card was at 100 %, about 130 W, 2265 to 2430 MHz, 77 to 85 °C. The process of the web
interface on, as on 2026-12-30.

## Results

**The pictures.** Each launch: exit 0, 0 `VUID-` in both streams, 0 `[Error]`, 0 `[Fatal]`, the journal closed
properly. The Intel GPU logs "no detail window, the device has no mesh shader"; the RTX has the detail window up to
48 m.

- `shore-low`, Intel: no curtain under the tufts at 4 steps, no stacked slice at 16.
- `rock`, Intel, 4 steps: crests at the grass edges, following the RTX; no carpet of small bumps over the grass. The
  rock itself shows rounded bumps, coarser than on the RTX.
- ⚠️ **The notches are still there**: stepped, on the edges of the rock's bumps at 4 steps, milder at 16.
- RTX, both poses: no seam seen in the band the geometry hands over.
- Mean absolute difference to the RTX picture, levels of 255 (lower half of `rock` / the crop (0,330)-(320,570) of
  `shore-low`): Intel at 0 steps 17.29 / 14.93, at 4 steps 7.06 / 6.88, at 16 steps 6.92 / 6.85.
- Beside the subject: white foam stripes along the waterline, strong on the Intel GPU at every count of steps, 0
  included, slight on the RTX: not the parallax (taken for the item `taa-smears-the-swell-on-a-shore`).

**The cost**, `ScenePass` in ms. 30 launches: all exit 0, 0 `[Error]`, the journal closed.

Intel GPU, median of 5 (the spread of each series at most 0.15 ms):

| Pose | 0 steps | 4 steps | 16 steps |
|---|---|---|---|
| rock | 28.470 | 37.157 (+8.69) | 41.397 (+12.93) |
| shore-low | 40.153 | 44.811 (+4.66) | 46.887 (+6.73) |
| rock-1230 | 27.212 | 35.095 (+7.88) | 39.408 (+12.20) |

Whole frame at `rock`: 95.41 / 104.09 / 108.23 ms.

RTX 3500 Ada. The two regimes of the scene pass are there, 0.27 to 0.34 ms apart; a launch keeps its regime at the
three poses (its cause: run `2026-12-31-rtx-3070-ti-ground-and-detail-window-draw-order`; these heads are before its
fix). Inside a regime:

| Pose | Regime | 0 steps | 4 steps | 16 steps |
|---|---|---|---|---|
| rock | low | 1.647 | 2.166 (+0.52) | 2.323 (+0.68) |
| rock | high | 1.968 | 2.489 (+0.52) | 2.652 (+0.68) |
| shore-low | low | 2.141 | 2.177 (+0.04) | 2.182 (+0.04) |
| shore-low | high | 2.413 | 2.452 (+0.04) | 2.462 (+0.05) |
| rock-1230 | low | 1.645 | 2.035 (+0.39) | 2.177 (+0.53) |
| rock-1230 | high | 1.981 | 2.369 (+0.39) | 2.513 (+0.53) |

Launches in the low / high regime: 2 / 3 at 0 steps, 4 / 1 at 4 steps, 3 / 2 at 16 steps: the high regime at 4 steps is
ONE launch, whose differences agree with the low one. Raw readings, launches 1 to 5:

| Pose | 0 steps | 4 steps | 16 steps |
|---|---|---|---|
| rock | 1.655 1.968 1.960 1.640 2.021 | 2.489 2.166 2.161 2.167 2.166 | 2.260 2.659 2.645 2.323 2.349 |
| shore-low | 2.151 2.413 2.404 2.132 2.462 | 2.452 2.173 2.176 2.190 2.178 | 2.146 2.468 2.457 2.182 2.216 |
| rock-1230 | 1.656 1.981 1.966 1.635 2.045 | 2.369 2.027 2.043 2.044 2.028 | 2.140 2.518 2.509 2.177 2.203 |

The plain medians of 5 mix the regimes and mislead (`shore-low`: 2.404 / 2.178 / 2.216, the parallax "cheaper" than
none).

**Against 2026-12-30, at `rock-1230`**, the parallax over 0 steps:

| Device | 4 steps | 16 steps |
|---|---|---|
| Intel GPU | +4.98 → +7.88 ms | +7.75 → +12.20 ms |
| RTX 3500 Ada | +0.23 to +0.27 → +0.39 ms | about +0.32 to +0.36 → +0.53 ms |

At 0 steps the pass itself went from 26.73 to 27.21 ms on the Intel GPU.

## Observations

- **The picture is right on the third OS**, on the device which draws the whole relief by its parallax and in the band
  of the one which hands it over.
- **The parallax costs 1.5 to 1.6 times what it cost the day before on a rock slope**, on both devices. Two sets of
  heads are compared, the averaged read is not isolated here; the Apple M6 run isolates it with the two binaries side
  by side and finds the same order. The mud was not measured again.
- The notches on the edges of the rock's bumps do not come from the share: there before, there after.
- At the shore on the RTX the parallax is nearly free (+0.04 ms): the geometry draws nearly everything there.

## References

- Item `layered-parallax-curtains-where-a-thin-layer-covers`; graphics doc 63 § The parallax of the layers, § Cost,
  § Known gaps.
- Earlier runs: `2026-12-31-apple-m6-layered-parallax-share-picture-and-cost`,
  `2026-12-31-multi-layered-parallax-shares-of-the-march`, `2026-12-30-multi-layered-parallax-on-macos-and-windows`.
