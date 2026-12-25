---
id: 2026-12-25-rtx-3070-ti-two-sided-drawn-facet
title: A two-sided surface turned by the side of its drawn facet
date: 2026-12-25
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@407e4be3 + the working tree of the lot this run verifies (not committed when it ran)
  emeraude-engine: develop@2f7cd996 + the working tree of the lot this run verifies (not committed when it ran)
  emeraude-base: develop@4dd1a6b
idle: false (no build, no gate and no other test instance during the series; the desktop of the machine was open)
supersedes: []
tags: [two-sided, normals, gltf, foliage]
---

# A two-sided surface turned by the side of its drawn facet

## Goal

The light passes, the G-buffer normal and the environment normal turned the normal of a two-sided surface by the sign of
`dot(N, V)`: black slopes along the crests of a relief. They now compare it with the facet really drawn. Do the materials which need
the turn keep their picture, and what does it cost?

## Setup

Two binaries which differ by these three sites. The testbed's glTF bench, window-less 1280×720, 19 views (`TwoSidedPlane`,
`NormalTangentTest`, `NormalTangentMirrorTest`, `SheenCloth`, `DiffuseTransmissionPlant`, `NegativeScaleTest`),
then `terrain` (near the trees, and from the sky) and `sponza` (the cypress of the court, and the arches). Each comparison is read
against two captures of the same binary.

## Results

| Picture | Former against new, pixels over 40 levels | Same binary |
|---|---|---|
| `TwoSidedPlane`, 5 views | 0, identical to the bit | 0 |
| `NormalTangentTest`, `NormalTangentMirrorTest`, front and back | 0, identical to the bit | 0 |
| The same two, from above | 0 (0.01 % at most over 8) | 0 |
| `SheenCloth`, 2 views | 0.02 %: the black pixels along its folds are gone | 0 |
| `DiffuseTransmissionPlant`, three quarters | 0.06 % (0.12 % over 8): the black specks at its foot are gone | 0 |
| `NegativeScaleTest`, back | 0.03 % | 0.05 % |
| `terrain`, near the trees | 4.77 % | 7.84 and 8.12 % (the wind) |
| `terrain`, from the sky | 4.29 % | 5.55 and 6.14 % (the wind) |
| `sponza`, the cypress | 1.14 %, mean light +0.4 % | 0.01 and 0.02 % |
| `sponza`, the arches | 0.03 % | 0 |

Mean green of the trees of `terrain`: (37.0, 52.8, 24.9) near, (58.9, 83.2, 47.9) from the sky, the same in both. `ScenePass` on
`sponza`: 5.13 → 5.23 ms and 1.58 → 1.68 ms. glTF bench: 0 `VUID-`.

## Observations

- `NegativeScaleTest`'s back view is not repeatable between two launches of one binary (the rim of a sphere sunk in a plate).
- The costs come from two launches, the pictures too: 0.1 ms is an upper bound of what this run can tell apart, not a measured
  cost.
- `AlphaBlendModeTest` (2 views, identical to the bit) was compared in an earlier series only, whose former binary kept the new
  rule for the environment normal.
- Not run: macOS, Windows, AMD, Intel.

## References

`docs/caution-points.md` § *Two-sided normals*.
