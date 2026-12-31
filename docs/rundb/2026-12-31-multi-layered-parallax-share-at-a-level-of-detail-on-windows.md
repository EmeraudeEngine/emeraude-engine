---
id: 2026-12-31-multi-layered-parallax-share-at-a-level-of-detail-on-windows
title: The averaged share of the march read at one level of detail, under Windows on two devices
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
  projet-alpha: main@cf34e525
  emeraude-engine: develop@01fdb409
  emeraude-base: develop@d3092f6
  projet-alpha.data: main@35623a5
idle: true
supersedes: []
tags: [validation, measurement, materials, layered-material, parallax, terrain, windows, msvc, intel-igpu, mesh-shader, cost]
---

# The averaged share of the march read at one level of detail, under Windows on two devices

## Goal

The averaged height of the share became one `textureLod` at the level of detail of its width (engine 01fdb409). Under
Windows, where the anisotropic read had made the parallax 1.5 to 1.6 times its price of 2026-12-30 (run
`2026-12-31-multi-layered-parallax-share-on-windows`): is the picture kept, and is the cost back to the one of
2026-12-30?

## Setup

A peer session ran it; these are its lines, scrubbed of paths. Cascade in Release under MSVC (`/W4 /WX`): exit 0,
0 warning, incremental (11 steps, `LayeredResource.cpp` compiled).

Demo `terrain`, the poses and the method of the earlier Windows run: `rock`, `shore-low` and `rock-1230` (the rock
pose of 2026-12-30), the count of steps set by `Core/Graphics/Texture/POMIterations`.

- **The picture**: the Intel device at 4 and 16 steps, the RTX at 4, the validation layer proven inserted, the
  exposure pinned (f/11, 0.008 s, ISO 100). One capture per case, no repeat: no floor of this run.
- **The cost**: no layer, the GPU profiler on, 5 launches per count of steps and per device, the counts alternated,
  the zone `ScenePass`.

Machine: on mains, no build and no other instance; before each launch no process had used more than 0.17 s of
processor over 3 s, the NVIDIA GPU at 0 to 3 %; the instantaneous processor reading mostly under 10 %, at worst 21 %.
During the RTX launches the card was at its 130 W limit, 75 to 85 °C.

## Results

**The picture**: every launch exit 0, 0 `VUID-`, 0 `[Error]`, the journal closed.

Mean absolute difference in levels of 255 (lower half of `rock` | crop (0,330)-(320,570) of `shore-low`):

| Pair | `rock` | `shore-low` |
|---|---|---|
| Intel 4 steps, new against the anisotropic form | 1.44 | 1.38 |
| Intel 16 steps, the same | 1.93 | 0.89 |
| RTX 4 steps, the same | 0.14 | 0.56 |
| Intel 4 steps against the RTX picture of the anisotropic form | 6.95 (was 7.06) | 6.92 (was 6.88) |
| Intel 16 steps, the same | 6.75 (was 6.92) | 6.81 (was 6.85) |
| Intel 4 against 16 steps | 2.17 (was 2.09) | 2.05 (was 1.65) |

The Intel change on `rock` is spread, not local: median 1.0, 95th percentile 4.3 (4 steps) and 6.3 (16), 1.2 % and
1.6 % of the pixels above 10, the mean level unchanged (+0.03 and +0.06). On the RTX crop, the picture of the draw
order change and the one of the anisotropic form already differed by 0.45.

Seen on the Intel device: at the shore, separate tufts and no curtain at 4 steps, no slice at 16, softer and rounder
than the fine blades of the RTX, as with the anisotropic form; on the rock, crests and separate stones, not a carpet,
chunkier than the RTX's; the notches on the rock's edges unchanged (a fine staircase at 4 steps, nearly smooth at
16). Side by side at three times the size the two forms are not told apart.

**The cost**: 30 launches of 30 exit 0, 0 `[Error]`. `ScenePass` in milliseconds, medians at 0 / 4 / 16 steps, then
the parallax over 0 steps:

| Device, pose | 0 | 4 | 16 | Parallax, 4 / 16 | With the anisotropic read | On 2026-12-30 |
|---|---|---|---|---|---|---|
| Intel, `rock` | 27.975 | 35.234 | 38.881 | +7.26 / +10.91 | +8.69 / +12.93 | - |
| Intel, `shore-low` | 39.349 | 43.711 | 45.767 | +4.36 / +6.42 | +4.66 / +6.73 | - |
| Intel, `rock-1230` | 26.697 | 33.269 | 36.991 | +6.57 / +10.29 | +7.88 / +12.20 | +4.98 / +7.75 |
| RTX, `rock` | 1.660 | 2.013 | 2.110 | +0.35 / +0.45 | +0.52 / +0.68 | - |
| RTX, `shore-low` | 2.158 | 2.191 | 2.192 | +0.03 / +0.03 | +0.04 / +0.04 | - |
| RTX, `rock-1230` | 1.666 | 1.912 | 2.003 | +0.25 / +0.34 | +0.39 / +0.53 | +0.23 to 0.27 / +0.32 to 0.36 |

The launches, 1 to 5:

| Device, pose | 0 steps | 4 steps | 16 steps |
|---|---|---|---|
| Intel, `rock` | 27.909 27.955 27.975 28.009 28.001 | 35.215 35.246 35.291 35.234 35.223 | 38.878 38.881 38.897 38.854 38.896 |
| Intel, `shore-low` | 39.388 39.332 39.349 39.332 39.441 | 43.768 43.669 43.678 43.711 43.734 | 45.767 45.768 45.749 45.710 45.793 |
| Intel, `rock-1230` | 26.697 26.760 26.747 26.664 26.647 | 33.277 33.327 33.265 33.268 33.269 | 37.011 37.026 36.989 36.954 36.991 |
| RTX, `rock` | 1.617 1.679 1.663 1.660 1.637 | 2.013 1.995 1.987 2.043 2.025 | 2.059 2.110 2.132 2.106 2.170 |
| RTX, `shore-low` | 2.120 2.160 2.158 2.159 2.131 | 2.191 2.177 2.177 2.225 2.216 | 2.133 2.192 2.210 2.185 2.232 |
| RTX, `rock-1230` | 1.624 1.666 1.666 1.666 1.632 | 1.912 1.896 1.890 1.950 1.925 | 1.980 2.003 2.027 2.002 2.047 |

Captures: 6 added, 6 deleted, each proven.

## Observations

- **The RTX is back in its range of 2026-12-30** at `rock-1230` (+0.25 / +0.34 ms): the share costs nothing
  measurable there any more.
- **The Intel device gives back less than half**: at `rock-1230` the parallax stays 1.6 / 2.5 ms above 2026-12-30
  (about 45 % of what the share had added is recovered). On that device the share still costs.
- The Intel totals fell more than the parallax (0.5 to 0.8 ms at 0 steps): other changes lie between the two series
  (the draw order of the ground among them) and were not told apart; the difference to 0 steps is the figure of the
  share.
- The RTX shows one regime at 0, 4 and 16 steps (largest spread of a group 0.11 ms, 15 launches): the two-regime
  scene pass of before the draw order change is not seen.
- The Intel picture moves twice what Linux measured on its Intel device (0.70 on the rock slope), spread over the
  picture, with no repeat to subtract: not explained.

## References

- Item `layered-parallax-curtains-where-a-thin-layer-covers`; graphics doc `63-layered-materials.md` § Cost, § Known
  gaps.
- Runs `2026-12-31-multi-layered-parallax-share-on-windows` (the anisotropic form, same machine),
  `2026-12-31-apple-m6-layered-parallax-share-at-a-level-of-detail`,
  `2026-12-31-multi-layered-parallax-share-read-at-a-level-of-detail`.
