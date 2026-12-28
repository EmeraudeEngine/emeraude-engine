---
id: 2026-12-28-rtx-3070-ti-material-surface-level
title: The surface level of the materials compared with the binary of before, in two steps
date: 2026-12-28
kind: test-series
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB (the device of the runs) + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@9feb5710
  emeraude-engine: "develop@4a29cf5e (the binary of before), then + the uncommitted change under test (src/Graphics/Material/AbstractSurface.{hpp,cpp}, Interface.hpp, Helpers.{hpp,cpp}, StandardResource.{hpp,cpp}, ShaderResource.{hpp,cpp})"
  emeraude-base: develop@cde7bc5
  projet-alpha.data: main@f10eeb6
idle: true (no build, no gate, no other instance during the launches)
supersedes: []
tags: [test-series, materials, family-level, surface-level, picture-comparison]
---

# The surface level of the materials compared with the binary of before, in two steps

## Goal

`Material::AbstractSurface` is a move: does the binary with the level draw what the binary of before draws? Step 1: the
six answers of the vertex stage moved out of `Material::Interface`, the two dead ones and their branches removed.
Step 2: the physical material and the blending mode held by the level.

## Setup

Per step, the binary of before kept aside and the binary of after, two launches each per case, window-less 1280x720,
the validation layer proven inserted, own folders and ports, sixteen pictures per launch at a pinned exposure, then a
change made live and sixteen more. Every picture of one binary looks for its closest picture in the other binary's
pool; the same between the two launches of one binary gives the noise. Mean absolute difference on 0-255; "pixels"
is the count beyond 4 levels in the closest pair.

- Step 1, before = `develop@4a29cf5e`:
  - `light-and-shadow-debug`, two crates with materials written in a file (a data directory added for the run), then
    a tint changed live;
  - `light-and-shadow-debug`, the glTF `MultiUVTest` (two sets of coordinates) loaded, then `VertexColorTest` live;
  - `relief technique=parallax`, then a store crate added live;
  - `labyrinth`, a pose in front of a flickering panel, then the lamp switched off live.
- Step 2, before = the binary of step 1:
  - the two crates of file materials, then the glTF `AlphaBlendModeTest` loaded live (blended standard materials);
  - `light-and-shadow-debug particles=smoke` (blended sprites, moving: mean pictures only).

## Results

Every launch (16 + 8): exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`, the journal closed properly.

**Step 1**

| Case | State | After in before: farthest twin, pixels, without a twin | Between two launches of one binary: farthest, pixels |
|---|---|---|---|
| file materials | as loaded | 0.02665, 52, 0 of 32 | 0.02783 to 0.08295, 56 to 70 |
| | changed live | 0.07283, 75, 0 of 32 | 0.02743 to 0.09209, 37 to 87 |
| glTF, two sets | as loaded | 0.02495, 156, 0 of 32 | 0.02233 to 0.08773, 235 to 357 |
| glTF, vertex colours | loaded live | 0.02420, 233, 0 of 32 | 0.02641 to 0.07433, 177 to 316 |
| `relief` | as loaded | 0.54710, 4429, 0 of 32 | 0.59960 to 0.62372, 6855 to 10669 |
| | a crate added | 0.52276, 5259, 0 of 32 | 0.50883 to 0.52317, 5306 to 7464 |
| `labyrinth` | lamp flickering | 1.29219, 89738, 1 of 32 | 0.21293 to 1.33842, 9 to 95454 |
| | lamp off | 0.01258, 0, 0 of 32 | 0.01212 to 0.01529, 0 to 12 |

**Step 2**

| Case | State | After in before: farthest twin, pixels, without a twin | Between two launches of one binary: farthest, pixels |
|---|---|---|---|
| file materials | as loaded | 0.02681, 59, 0 of 32 | 0.02696 to 0.02816, 55 to 77 |
| | blended glTF loaded | 0.02923, 89, 0 of 32 | 0.02862 to 0.08583, 74 to 143 |

Smoke, mean picture of a launch against another's (mean absolute difference; pixels beyond 16): before / before
0.0568, 5; after / after 0.0537, 0; before / after 0.0568, 20; 0.0553, 362; 0.0624, 1; 0.0648, 117.

Captures: 704 added to the user's folder and deleted, each proven by its hash; the folder is back to its 2272 names.

## Observations

- The two glTF of step 1 load at the origin, inside the scene's box: mostly hidden. Their programs are generated and
  drawn without an error; the picture proves little for them. The blended glTF of step 2 shows between the crates.
- `labyrinth` with its lamp flickering: one picture of 32 without a twin, at a distance (1.29) two launches of the
  binary of after show between themselves (1.34): the flicker's phase, not the binary.
- Smoke: the mean differences are equal on every pair; the count beyond 16 levels reaches 362 and 117 on two
  before / after pairs against 5 and 0 on the two same-binary pairs. Two pairs are too few to tell the noise of
  moving sprites; not settled by this run.
- The pictures were taken before the includes of eight files were reordered by include-what-you-use; the binary of
  the gate differs by those includes only.

## References

- Graphics doc `61-the-family-level-of-the-materials.md` § The surface level; item `multi-layer-splat-material`.
