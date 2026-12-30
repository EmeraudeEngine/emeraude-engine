---
id: 2026-12-31-multi-layered-parallax-shares-of-the-march
title: The share of a layer in the march of the parallax, five forms against the geometry
date: 2026-12-31
kind: ab
machines:
  - hardware: "Desktop, Intel Core i9-14900K 24 cores / 32 threads, 128 GB, its Intel UHD Graphics 770 forced (no mesh shader)"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'Intel(R) Graphics (RPL-S)' (Integrated GPU device, vendor 0x8086, device 0xa780), driver 'Intel open-source Mesa driver' (Mesa 25.0.7-2+deb13u1), driver version 25.0.7, Vulkan 1.4.305."
  - hardware: "the same desktop, NVIDIA GeForce RTX 3070 Ti 8 GB (mesh shader: the relief of the near ground is geometry)"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@15dbd83c (the binary of before); the final binary: main@c3a3faa5
  emeraude-engine: develop@8ad709f8 (the binary of before); the variants: the same with LayeredResource.cpp edited; the final binary: the commit which carries this file
  emeraude-base: develop@dc95e04 (the binary of before); the final binary: develop@7ec5635 with one line of CMake which concerns MSVC alone
  projet-alpha.data: main@35623a5
idle: false
supersedes: []
tags: [ab, validation, materials, layered-material, parallax, terrain, intel-igpu, mesh-shader, defect]
---

# The share of a layer in the march of the parallax, five forms against the geometry

## Goal

The parallax of a layered material drew curtains where a grass thins out over a sand (item
`layered-parallax-curtains-where-a-thin-layer-covers`, seen on an Apple M6 on 2026-12-30). Which share of a layer in
the march removes them WITHOUT moving the relief away from the one the geometry draws? The pictures of a device
without mesh shader (the whole relief by the parallax) are compared with the pictures of a device whose near ground
is geometry, at the same poses.

## Setup

- The testbed's `terrain`, options `forest=false,start-phase=25,day-duration=100000`, window-less 1280 × 720,
  the exposure pinned (`setExposure` 11, 0.008, 100), the validation layer on (proven inserted in each launch), each
  launch with its own configuration and cache folders, 20 s after the load before the first picture, one picture per
  pose about 1 s after the pose is set.
- Intel launches: `Core/Video/VulkanDevice/ForceGPU = "Intel(R) Graphics (RPL-S)"`,
  `Core/Graphics/Texture/POMIterations` 4 (16 where said). RTX launches: no forced device, the default steps.
- Twelve poses, body (x, z, height over the ground) looking at (x, z) on the ground:

  | Pose | Body | Looks at |
  |---|---|---|
  | `shore` | (794.29, 1763.57, 1.645) | (803.5, 1762.8) |
  | `shore-low` | (794.29, 1763.57, 0.8) | (800, 1763) |
  | `shore-side` | (794.29, 1763.57, 1.645) | (797, 1770) |
  | `mud` | (70, −25, 1.2) | (80, −30) |
  | `mud-border` | (52, −12, 1.2) | (62, −14) |
  | `bed` | (−17, 52, 1.5) | (−17, 62) |
  | `rock` | (22, −45, 1.5) | (32, −55) |
  | `mud-down` | (85, −30, 2) | (85.3, −30.2) |
  | `grass` | (0, 0, 0.7) | (6, 2) |
  | `rock-far` | (−8, −15, 4) | (32, −55) |
  | `mud-far` | (30, −5, 3) | (80, −30) |
  | `grass-far` | (0, 0, 1.645) | (60, 20) |

- The forms of the share, each one build of `marchCoverGLSL()` (`Graphics/Material/LayeredResource.cpp`):
  - **before**: `emCover(mask, fine height of the layer, fine height below, blend depth)`, the binary of the heads
    above, built in a separate tree;
  - **A**: the mask alone (`mix(relief below, relief of the layer, min(mask, 1))`);
  - **E**: `emCover(mask, 0.5, 0.5, blend depth)`, the cover of two layers of one height, computed once per pixel;
  - **F**: `emCover()` on the two heights read through gradients widened to `reach` × the deepest relief at the
    pixel, where a mask of the pixel is partial; `reach` 1, 2, 4;
  - **G**: `emCover(mask, the height of the layer through the widened gradients, the FINE height below, blend
    depth)` where the mask is below 1, the layer whole where it is 1; `reach` 1 and 2. The final binary is G at
    `reach` 1 with the two other lots of the day (console commands of the physics joints, MIDI music), which do not
    touch the materials.
- The measure: mean absolute difference of the LOWER HALF of the two pictures, 8 bits per channel (the sky and its
  clouds are in the upper half). At the shore the lower half holds the sea, which moves: there the crop
  (0, 330)–(320, 570) of `shore-low`, grass and sand alone, is compared and looked at.
- The machine was not at rest: a desktop in use, other sessions building and running instances between the launches
  (each launch waited for the others to end). Pictures, not costs.

## Results

Every launch: exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, the journal closed properly; 0 `[Error]` but one launch (G,
`reach` 2, 16 steps: one screenshot refused, "the file … already exists", another session's instance took a picture
in the same second; its pose `mud-border` is missing and nothing is read from it).

Distance of the Intel picture, 4 steps, to the RTX picture of the binary of before (lower half):

| Pose | before | A | E | F 1 | F 2 | F 4 | G 1 | G 2 | final (G 1) | final, 16 steps |
|---|---|---|---|---|---|---|---|---|---|---|
| `bed` | 7.08 | 7.07 | 7.08 | 7.08 | 7.08 | 7.08 | 7.08 | 7.07 | 7.07 | 7.06 |
| `grass-far` | 7.41 | 7.43 | 7.42 | 7.42 | 7.40 | 7.40 | 7.42 | 7.40 | 7.41 | 7.60 |
| `grass` | 9.40 | 9.39 | 9.38 | 9.39 | 9.40 | 9.40 | 9.37 | 9.38 | 9.39 | 9.48 |
| `mud-border` | 3.89 | 3.86 | 3.89 | 3.86 | 3.86 | 3.86 | 3.86 | 3.84 | 3.87 | 3.91 |
| `mud-down` | 3.38 | 3.37 | 3.37 | 3.37 | 3.37 | 3.38 | 3.38 | 3.37 | 3.38 | 3.38 |
| `mud-far` | 4.02 | 4.03 | 4.04 | 4.01 | 4.06 | 4.04 | 4.04 | 4.04 | 4.06 | 4.16 |
| `mud` | 4.24 | 4.24 | 4.22 | 4.21 | 4.22 | 4.23 | 4.23 | 4.23 | 4.23 | 4.21 |
| `rock-far` | 3.66 | 3.64 | 3.66 | 3.67 | 3.66 | 3.66 | 3.64 | 3.65 | 3.64 | 3.78 |
| **`rock`** | **7.54** | **14.46** | 10.94 | 8.74 | 9.82 | 10.95 | **8.41** | 8.47 | **8.40** | 8.41 |

Controls, same measure:

| Pair | Range over the nine poses |
|---|---|
| two launches of the binary of before (Intel) | 0.09 to 0.36 |
| two launches of A (Intel) | 0.08 to 0.32 |
| two RTX launches of the binary of before | 0.13 to 0.27 |
| before against A (Intel), `rock` excepted | 0.08 to 0.86 (`mud-border`) |
| before against A (Intel), `rock` | 12.85 |
| RTX of the final binary against RTX of the binary of before | 0.27 to 0.82 |

The shore, crop of grass and sand of `shore-low`, Intel:

| Form | Looked at | Distance to the RTX crop of the final binary |
|---|---|---|
| before, 4 steps | curtains under every tuft | 7.56 |
| before, 16 steps | stacked slices | not computed |
| A, 4 and 16 steps | clean | 8.54 (4 steps) |
| E, 4 and 16 steps | clean | not computed |
| F 1 / 2 / 4, 4 steps | clean | not computed |
| G 1 and G 2, 4 steps; G 2, 16 steps | clean | not computed |
| final (G 1), 4 steps | clean | 6.86 |
| final (G 1), 16 steps | clean; 0.89 from its 4 steps | not computed |

The final binary against the build of G at `reach` 1 it comes from: 0.23 on that crop, 0.18 to 0.23 on `rock`,
`mud-border` and `grass` (the floor of two launches).

Sheets kept outside the repository: the rock slope and the shore, each form beside the geometry.

## Observations

- **One pose out of nine sees the share**: `rock`, a slope where the rock lies in part over the grass on a wide
  area. Everywhere else the masks are 0 or 1 over most of the picture and every form reads the same relief. A, the
  form chosen and verified at the shore the day before, doubles the distance to the geometry there (a carpet of
  small bumps where the geometry draws crests); it was found only because the nine poses were measured again with
  the binary of before on the same day.
- The earlier figures of graphics doc 63 for these poses (5.89 on `rock`) were taken at other moments of the scene's
  clouds and with another protocol of exposure; they are not comparable with this table. Inside this run the
  binary of before gives 7.54 twice.
- G is the form of before wherever a mask is 0 or 1; it keeps 0.9 of distance on `rock` (8.4 against 7.5), the price
  of the averaged height in the partial areas.
- On the RTX the final binary differs from the binary of before by up to 0.82 (0.13 to 0.27 between two launches of
  one binary): the parallax still draws the relief beyond the detail window and in the band it hands over, so the
  share moves a mesh-shading device too, by less.
- Not measured: the cost of the one more height read per step and per layer in part; motion; any AMD device.
- The captures folder of the user held 32 files more at the end than before the series, none of this run's (each
  launch deleted its own, proven by their hashes): pictures and physics recordings of other sessions, left alone.

## References

- Item `layered-parallax-curtains-where-a-thin-layer-covers`; graphics doc 63 § The parallax of the layers, "The
  shares of the march", § Proof, § Known gaps; `docs/caution-points.md` § Materials — a share which compares two fine
  height maps cuts walls a parallax cannot draw.
- Earlier runs: `2026-12-30-multi-layered-parallax-of-the-layers`,
  `2026-12-30-multi-layered-parallax-on-macos-and-windows`.
