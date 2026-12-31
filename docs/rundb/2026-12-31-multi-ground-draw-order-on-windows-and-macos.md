---
id: 2026-12-31-multi-ground-draw-order-on-windows-and-macos
title: The ground drawn after its detail window, at rest under Windows and on a device without window
date: 2026-12-31
kind: validation
machines:
  - hardware: "Laptop, Intel Core i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB (mesh shader: the detail window up to 48 m)"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357."
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4), no mesh shader"
    os: "macOS 27.2.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@cf34e525
  emeraude-engine: develop@3887fe6f
  emeraude-base: develop@2d20473
  projet-alpha.data: main@35623a5
idle: true
supersedes: []
tags: [validation, measurement, scenes, render-lists, terrain, mesh-shader, windows, msvc, macos, moltenvk, cost]
---

# The ground drawn after its detail window, at rest under Windows and on a device without window

## Goal

The run `2026-12-31-rtx-3070-ti-ground-and-detail-window-draw-order` found why the scene pass of a layered terrain had
two costs from one launch to the next, and measured the fix on a machine which was not at rest. On a machine at rest,
where the same two costs had been measured the same morning (run `2026-12-31-multi-layered-parallax-share-on-windows`:
6 launches of 15 in the high one): is every launch in the low one? And does the fix change anything on a device
which has no detail window?

## Setup

Two peer sessions ran it; these are their lines, scrubbed. Both reconfigured and built in Release at the heads above.

- **Windows**: MSVC 14.44.35207, `/W4 /WX` as configured. Demo `terrain` and the three poses of that morning's run
  (`rock`, `shore-low`, `rock-1230`), `Core/Graphics/Texture/POMIterations` 0, no validation layer, the GPU profiler
  on, 10 launches, one reading of `ScenePass` per pose (the profiler's average over at least 14 s after a reset). Then
  one launch under the validation layer (proven inserted), 4 steps, the exposure pinned (f/11, 0.008 s, ISO 100).
  Machine on mains, otherwise idle: over the 3 s before each launch, a shell and an IDE's toolbox at 0.11 s of
  processor at most; during the readings the card at 100 %, about 130 W, 76 to 85 °C; the process of the web interface
  on, as in the morning.
- **macOS**: one launch under the validation layer at `rock` and `shore-low`, 4 steps, the exposure pinned; two
  launches without the layer for the cost. Processor 98 % idle before each launch, nothing else built or ran.

## Results

**Windows, the build**: the cascade exit 0, 0 warning, 0 error (170 steps, the three touched sources compiled); the
base alone, cleaned, in Release, Debug and under AddressSanitizer: exit 0, 0 warning. Base suite: 3486 passed, 0
failed, 6 skipped (3492 ran), the same under AddressSanitizer with 0 report.

**Windows, the regime**, `ScenePass` in ms, launches 1 to 10:

| Pose | Readings | Median | The high regime that morning |
|---|---|---|---|
| rock | 1.593 1.609 1.627 1.626 1.614 1.674 1.616 1.612 1.623 1.651 | 1.619 | 1.96 to 2.02 |
| shore-low | 2.101 2.111 2.123 2.127 2.129 2.182 2.127 2.118 2.144 2.150 | 2.127 | 2.40 to 2.46 |
| rock-1230 | 1.615 1.615 1.639 1.633 1.623 1.679 1.619 1.619 1.621 1.656 | 1.622 | 1.97 to 2.05 |

10 launches of 10 in the low regime at the three poses. Whole frame, medians: 5.28 / 5.67 / 5.33 ms. Each launch:
exit 0, 0 `[Error]`, 0 `[Fatal]`, the journal closed properly, the detail window enabled up to 48 m.

**Windows, under the validation layer**: exit 0, 0 `VUID-` in both streams, 0 `[Error]`, the journal closed. Against
the picture of the morning (the heads of before the fix), mean absolute difference in levels of 255: `rock` 0.108 over
the whole picture (largest 9); `shore-low` 0.448 on the crop (0,330)-(320,570), no structure on the sand, the grass or
the mountains (the whole picture, 13.5, holds the sea at another moment of its movement).

**macOS**: Release build exit 0, 0 error, 0 warning (Apple clang 21.0.0, 173 steps, the three touched sources
compiled). Journal: "Terrain 'TerrainSceneFloor': no detail window, the device has no mesh shader. The CDLOD draws
the whole ground, its relief is the parallax of the material." Under the layer: exit 0, 0 `ID:VUID-`, 0 `UNASSIGNED-`,
0 `[Error]`, the journal closed. Against the picture of the morning's binary: `rock`, lower half, 0.13 (two pictures
of one launch: 0.41); `shore-low`, the crop, 0.24 (0.24). `ScenePass` at 4 steps, two launches: `rock` 4.462 and
4.466 (the morning: 4.441 to 4.460), `shore-low` 4.782 and 4.765 (4.762 to 4.777).

Captures: 2 added and 2 deleted under Windows, 4 and 4 on macOS, each proven by its sha256.

## Observations

- **The high regime is gone on the machine at rest which showed it**: at the rate of the morning (6 launches of 15),
  ten low launches in a row had about one chance in 165.
- The low regime itself did not move (1.62 for 1.65 at `rock`, 2.13 for 2.14 at `shore-low`): the fix only chooses it.
- **Nothing changes on a device without detail window**, picture and cost: its ground stays sorted at distance 0.
- Not measured anywhere: a camera on the border of its window or outside the grid, where the ground's distance is 0
  again.

## References

- Scenes doc 15 § The ground and its detail window; graphics doc 63 § Cost.
- Earlier runs: `2026-12-31-rtx-3070-ti-ground-and-detail-window-draw-order`,
  `2026-12-31-multi-layered-parallax-share-on-windows`.
