---
id: 2027-01-01-rtx-3070-ti-structure-traced-after-its-geometries-were-freed
title: "The graphics device lost while a ground is replaced: reproduced, its cause, before and after"
date: 2027-01-01
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "nvidia 620.70.10"
build: Release
heads:
  projet-alpha: main@98cba0e8 + local 98822153 (an item only)
  emeraude-engine: develop@68748ef5 + local 59b945c1 (before); develop@96dc7a62 + local d22051bc + the change of this run (after)
  emeraude-base: develop@aa9602c
  projet-alpha.data: main@7838898
idle: false (a build beside the two runs of before; nothing here is read from a clock)
supersedes: []
tags: [ray-tracing, device-lost, scene, ground]
---

# The graphics device lost while a ground is replaced: reproduced, its cause, before and after

## Goal

Find why the device was lost on 2027-01-01 while the ground of the active scene was replaced again and again (run `2027-01-01-rtx-3070-ti-scenes-from-json-and-unknown-names`), and prove the correction.

## Setup

- The downstream testbed, `--window-less --set-vk-layers=VK_LAYER_KHRONOS_validation`, its own configuration, caches and ports.
- The scene "Bare", read from JSON: a boundary of 50 m, a `Basic` ground, a camera, no sky, no other object, no post-process stack. "With a sky": the same, then `setBackground(Miramar)`.
- `setGround()` every 0.25 s: `Grounds/Pavement003`, `Debug/ParticleRing`, `Grounds/TerrainLayers`, `default` twice, then the materials of the data store in alphabetical order, each one loaded for the first time.
- Lane of the settings: `Auto` (ray tracing). The runs on the `ScreenSpace` lane use a settings copy.

## Results

| Engine | Scene | Lane | Replacements | Result |
|---|---|---|---|---|
| before | Bare | `Auto` | 8 of 120 | device lost, exit code 98, 0 `VUID-` |
| before | With a sky | `Auto` | 120 | no loss, exit 0, 0 `VUID-` |
| after | Bare | `Auto` | 200 | no loss, exit 0, 0 `VUID-` |
| after | Bare | `ScreenSpace` | 200 | no loss, exit 0, 0 `VUID-` |
| after | `sky-lab` (a sky, the four traced effects) | `Auto` | 120 | no loss, exit 0, 0 `VUID-`, the four traced effects active at the end |

- The loss of before: `Xid 13 … Graphics SM Warp Exception … MMU Fault` at the program address `0xe812b60`, the one of the first loss. `device_fault`: two `INSTRUCTION_POINTER_FAULT`, one `READ_INVALID` at `0xe043fa4000`.
  Last marker of the graphics queue: `frame:scene`.
- `reflexion-debug` and `global-illumination`, before and after: the same render statistics, the same occupants. Mean difference of the pictures before / after: 1.7 to 3.7 and 0.1 to 0.5 out of 255; between two launches of after:
  4.1 to 4.9 and 0.3 to 0.4.
- `tools/console-conformance.py`: 6962 checks, 0 failed. `tools/mcp-conformance.py`: 2582 checks, 0 failed.

## Observations

- The cause: `Scene::prepareRender()` returned before `SceneMetaData::rebuild()` when the view had nothing to draw. While the new ground was loading, each frame traced the structure built with the old one, whose bottom level, vertices and indices
  were released after the frames in flight. Without a post-process stack, the only tracer of that scene is the refresh of the radiance cache.
- With a sky the view is never empty: the structure is rebuilt, found empty, and retired.
- The validation layer is silent: a top level names its bottom levels by address, and the hit shaders read the buffers by address.
- NOT run: Debug, Windows (the other machine which traces), AMD.

## References

- `docs/caution-points.md` § A frame which draws nothing traced the structure of an earlier one; `docs/subsystems/scenes/14-ray-tracing-architecture.md` § Lifecycle.
