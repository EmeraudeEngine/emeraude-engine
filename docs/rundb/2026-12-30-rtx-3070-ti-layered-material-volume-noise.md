---
id: 2026-12-30-rtx-3070-ti-layered-material-volume-noise
title: A noise of the layered material read over the three coordinates of the world — proof and cost
date: 2026-12-30
kind: measurement
machines:
  - hardware: "Intel Core i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@c3e4c931 + the working tree of the lot
  emeraude-engine: develop@86fc753e + the working tree of the lot
  emeraude-base: develop@a7e897b
  projet-alpha.data: main@00e8d2e + the working tree of the lot
idle: true
supersedes: []
tags: [measurement, validation, materials, layered-material, noise, terrain, cost]
---

# A noise of the layered material read over the three coordinates of the world — proof and cost

## Goal

A noise of a layered material takes the key `"Volume": true` (graphics doc `63-layered-materials.md` § The noise).
Is a noise without the key as before, does a volume agree with its C++ twin, is a wrong key refused, and what do
two volumes cost on the testbed's terrain?

## Setup

- Window-less (1280 × 720), its own configuration, cache and CEF folders, the ray-traced lane.
- Proofs, under `VK_LAYER_KHRONOS_validation`: the testbed's `terrain`
  (`day-duration=100000,start-phase=25,forest=false`) with an added data directory which holds a sphere of 20 m at
  (0, 400, 0), six layers of flat colours and four noises, seen from the side, from above and from below at 70 m:
  one point in two of the picture is classified by its strongest channel and compared with what
  `getLayeredMaterialLayersAt()` answers for the point of the sphere it shows. Once with the file of 2026-12-29,
  once with three of its four noises written `"Volume": true` (seeds 11, 12, 13; seed 14 left over X and Z).
  The refusals in `light-and-shadow-debug`.
- Pictures: `terrain`, `clouds=false` added, the exposure pinned (f/8, 1/250 s, ISO 100), four poses on its rock
  faces, the same binary with the file of before then with the noise of the slopes (scale 45 m, seed 1, read by
  two layers) and the variation (scale 220 m) written as volumes.
- Cost: WITHOUT the validation layer, `Core/Graphics/GPUProfiler/Enabled` in the settings copy, a data directory
  replacing the one file, three launches of each side alternated, the four poses and the protocol of the run
  `2026-12-29-rtx-3070-ti-layered-material-wetness`. Before the series: no other instance, no build, GPU at 6 to
  21 % (a desktop and a chat application), 0.9 GiB of its memory used.

## Results

### The proofs (every launch: exit 0, 0 `VUID-`, the journal closed)

| Sphere | From the side | From above | From below |
|---|---|---|---|
| the file of before, 2026-12-29 | 8707 of 8727 | 8714 of 8727 | 6927 of 7034 |
| the file of before, this binary | 8707 of 8727 (99.77 %) | 8715 of 8727 (99.86 %) | 6922 of 7029 (98.48 %) |
| three volumes and one plane | 8687 of 8727 (99.54 %) | 8708 of 8727 (99.78 %) | 6918 of 7031 (98.39 %) |

- Points per dominant layer answered by the C++ side, the file of before: [1031, 4146, 0, 2478, 1072, 0] from the
  side and [680, 867, 769, 5151, 0, 1260] from above, the numbers of 2026-12-29 to the unit; with the volumes
  [894, 3588, 0, 3173, 1072, 0] and [2072, 954, 1331, 3110, 0, 1260].
- No miss farther than 3 pixels from the side and from above on the three lines; 57 or 58 from below, where 1 700
  points are too dark to read. The mirrored control agrees at 55, 78 and 71 % (plane), 54, 69 and 68 % (volumes).
- Refused, each with its reason and the three lines of a refused resource: `"Volume": 3` and `"Volume": "yes"`
  ("Term 0 of the rule of layer 1 of the layered material '…' is refused: its noise has a 'Volume' which is true
  or false"). Loaded: `"Volume": false`, the two spheres' files.
- The four poses of `terrain`, plane against volumes: picture means 106.53 / 107.14, 101.32 / 103.11, 104.41 /
  104.29, 105.34 / 106.38 of 255; mean absolute difference 3.31, 4.44, 3.91, 4.17; pixels apart by more than 16:
  3.03, 5.13, 5.08, 5.03 %.

### The cost (medians of three launches; scene pass in ms, then frames per second)

| Pose | Both noises over X and Z | Both as volumes |
|---|---|---|
| shore | 1.835 / 127.0 | 1.954 / 125.0 |
| band | 0.632 / 150.4 | 0.691 / 149.2 |
| mid | 2.410 / 129.0 | 2.558 / 125.7 |
| down | 0.674 / 161.8 | 0.728 / 159.8 |

The three launches, scene pass: plane 1.814, 1.855, 1.835 / 0.624, 0.632, 0.634 / 2.410, 2.357, 2.413 / 0.674,
0.666, 0.687; volumes 1.953, 1.954, 1.975 / 0.702, 0.678, 0.691 / 2.569, 2.549, 2.558 / 0.752, 0.728, 0.725.
Frames per second: plane 127.7, 126.2, 127.0 / 151.1, 149.3, 150.4 / 129.0, 127.7, 129.7 / 161.8, 160.3, 162.2;
volumes 125.0, 124.8, 125.4 / 149.3, 148.6, 149.2 / 125.1, 125.7, 125.7 / 158.9, 160.0, 159.8.

## Observations

- Two noises of three octaves read as volumes cost 0.05 to 0.15 ms of the scene pass, 0.8 to 2.6 % of the frames.
- On the sphere the borders of the plane run straight down the sides; as volumes they are patches all around.
- On the terrain, a heightfield without a vertical face, the pictures show the borders elsewhere and no stretch
  removed: there the cost buys nothing that was seen.
- The plane side of this series is slower than the same file in the run of 2026-12-29 (1.835 against 1.802 ms at
  the shore): another binary and another hour; only the two sides of ONE series are compared.
- A file named `replay-….json` of another session's instance appeared in the captures folder during the pictures:
  not of this run, left in place.
- 1280 × 720 only. Not run on macOS, Windows, AMD.

## References

- `docs/subsystems/graphics/63-layered-materials.md` § The noise, § Proof, § Cost; the item
  `multi-layer-splat-material`.
