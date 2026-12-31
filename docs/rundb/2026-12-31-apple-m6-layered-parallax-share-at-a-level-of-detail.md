---
id: 2026-12-31-apple-m6-layered-parallax-share-at-a-level-of-detail
title: The averaged share of the march read at one level of detail, on an Apple M6
date: 2026-12-31
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4), no mesh shader"
    os: "macOS 27.2.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@cf34e525 (new); main@15dbd83c (the binary of before the share, kept beside)
  emeraude-engine: develop@01fdb409 (new); develop@8ad709f8 (before the share)
  emeraude-base: develop@d3092f6 (new); develop@dc95e04 (before the share)
  projet-alpha.data: main@35623a5
idle: true
supersedes: []
tags: [validation, measurement, ab, materials, layered-material, parallax, terrain, macos, moltenvk, cost]
---

# The averaged share of the march read at one level of detail, on an Apple M6

## Goal

The averaged height a layer in part is compared by became one `textureLod` at the level of detail of its width
(engine 01fdb409, run `2026-12-31-multi-layered-parallax-share-read-at-a-level-of-detail`, judged on an Intel
integrated GPU under Linux). On the device where the anisotropic read cost +0.66 ms at `rock` (run
`2026-12-31-apple-m6-layered-parallax-share-picture-and-cost`): is the picture the same, and what is left of that
cost? The item `layered-parallax-curtains-where-a-thin-layer-covers` waited for it.

## Setup

A peer session ran it; these are its lines, scrubbed of paths. Reconfigured (exit 0, 0 warning), Release build exit
0, 14 steps (incremental), 0 error, 0 warning; `LayeredResource.cpp` compiled in it. The binary of before the share
is the one kept from the earlier run, with a cache folder of its own.

Demo `terrain`, the poses `rock` and `shore-low` and the method of the earlier run (same file, § Setup), the count of
steps set by `Core/Graphics/Texture/POMIterations` (0, 4, 16).

- **Round 1, the picture**: the new binary at 4 and 16 steps, the validation layer inserted, the exposure pinned.
- **Round 2, the cost**: 25 launches, no layer, the GPU profiler on, 5 per configuration, the order reversed every
  other round, the zone `ScenePass` averaged over 7 s. The anisotropic form (72558673) was not run again: its
  figures are the earlier run's; the two binaries common to both series repeat within 0.01 ms.

Machine: nothing else built or ran; the processor 99 % idle and 77 % of the memory free before four rounds of five.
Before the second round a system speech maintenance process used 62 % of one core (processor 93 % idle); no outlier
in that round, which was kept.

## Results

**Round 1**: both launches exit 0, 0 `ID:VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`, the journal closed properly.

Mean absolute difference in levels of 255 (`rock`: the lower half; `shore-low`: the crop (0,330)-(320,570)):

| Pose | Steps | Against the anisotropic form (72558673) | Against before the share | Floor, two pictures of this launch |
|---|---|---|---|---|
| `rock` | 4 | 0.53 | 2.82 | 0.38 |
| `rock` | 16 | 0.48 | 2.74 | 0.41 |
| `shore-low` | 4 | 0.99 | 4.30 | 0.20 |
| `shore-low` | 16 | 1.04 | 4.57 | 0.25 |

Seen on enlargements beside the two older binaries:

- `shore-low`, 4 steps: separate tufts, no curtain. 16 steps: no stacked slice. Not told from the anisotropic form
  without the numbers.
- `rock`, 4 and 16 steps: the crests and the ledges are there, no carpet. The short vertical streaks under some
  tufts remain, as in the two older binaries.

**Round 2**: every launch exit 0, 0 `[Error]`. `ScenePass` in milliseconds, median [minimum - maximum], and frames
per second:

| Pose | Steps | Before the share | fps | One level of detail | fps | The share now | The share, anisotropic form |
|---|---|---|---|---|---|---|---|
| `rock` | 0 | - | - | 3.089 [3.057 - 3.092] | 68.6 | - | - |
| `rock` | 4 | 3.791 [3.784 - 3.814] | 65.5 | 4.029 [4.025 - 4.050] | 64.7 | +0.24 | +0.66 |
| `rock` | 16 | 4.166 [4.162 - 4.170] | 64.1 | 4.483 [4.476 - 4.510] | 62.9 | +0.32 | +0.93 |
| `shore-low` | 0 | - | - | 4.046 [4.040 - 4.050] | 59.2 | - | - |
| `shore-low` | 4 | 4.516 [4.508 - 4.522] | 57.9 | 4.586 [4.578 - 4.592] | 57.4 | +0.07 | +0.26 |
| `shore-low` | 16 | 4.742 [4.737 - 4.750] | 57.0 | 4.832 [4.823 - 4.843] | 56.6 | +0.09 | +0.33 |

Against the anisotropic read: -0.43 / -0.62 ms at `rock` (4 / 16 steps), -0.19 / -0.24 ms at `shore-low`. The whole
parallax against 0 steps: `rock` 0.94 / 1.39 ms, `shore-low` 0.54 / 0.79 ms.

Captures: 8 added, 8 deleted, each proven by its SHA-256.

## Observations

- The picture is the anisotropic form's: near the floor at `rock`, a little off at the shore (as on the Intel
  device), and as far from the curtains as before.
- The read at one level of detail gives back about two thirds of what the share cost: +0.24 ms is left at `rock`,
  4 steps, a third more than the parallax of before the share (0.70 ms); the ranges do not overlap. At the shore
  the share is within 0.1 ms of the binary of before.
- The short vertical streaks under some tufts are in the three binaries: not the share's doing.

## References

- Item `layered-parallax-curtains-where-a-thin-layer-covers`; graphics doc `63-layered-materials.md` § The parallax
  of the layers, § Cost.
- Runs `2026-12-31-apple-m6-layered-parallax-share-picture-and-cost` (the anisotropic form on this device) and
  `2026-12-31-multi-layered-parallax-share-read-at-a-level-of-detail` (the three forms on an Intel integrated GPU).
