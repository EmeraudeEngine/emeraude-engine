---
id: 2026-12-20-rtx-3070-ti-material-and-saphir-order-pixel-ab
title: A stable order for the material components and the Saphir structures — the picture before and after
date: 2026-12-20
kind: ab
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "'GA102 [GeForce RTX 3070 Ti]' (vendor 0x10de, device 0x2207, driver nvidia 620.70.10)"
build: Release
heads:
  projet-alpha: main@41676069 + the uncommitted lot of the day (the light ring option, the inverse trigonometry in a demo)
  emeraude-engine: develop@acc5102a + the uncommitted tie-order lot (light order and link ordinal, scene modifiers; the "after" side adds the material and Saphir orders)
  emeraude-base: develop@b76acf0 + the uncommitted exponentials, logarithms and powers
idle: true
supersedes: []
tags: [determinism, materials, saphir, glsl, pixel-ab]
---

# A stable order for the material components and the Saphir structures — the picture before and after

## Goal

`StandardResource::m_components` (an `unordered_map` keyed by `ComponentType`) and Saphir's
`BlockInterface::m_structureDeclarations` (an `unordered_map` keyed by `const char *`) became a `std::map` and a vector
in declaration order (owner decisions 2026-12-20). Both walks write the generated GLSL; the first also decides which
component keeps its UVW transform past the four slots and which animated map `frameCount()` answers. Does the picture
change on Linux?

## Setup

- GCC 14.2 Release, `EMERAUDE_PORTABLE_FLOATING_POINT` On (the testbed's default), `--window-less` (1280×720), the
  validation layer `--set-vk-layers=VK_LAYER_KHRONOS_validation` proven loaded (`VK_LOADER_DEBUG=layer`:
  `Insert instance layer "VK_LAYER_KHRONOS_validation"`), the sound to a file, the owner's settings read and never
  written, a CEF cache of the run's own.
- Two binaries of one lane: "before" (the tie-order lot without the two changes), then the same tree rebuilt with them
  ("after"). Per binary and per scene: two launches; per launch, the scene loaded, 20 s, then three
  `Core.RendererService.screenshot()` 1 s apart, copied out.
- Scenes: the testbed's `asset-loader` with `asset=Models/DamagedHelmet/glTF-Binary/DamagedHelmet.glb`,
  `…/IridescentDishWithOlives/glTF-Binary/IridescentDishWithOlives.glb`, `…/ChronographWatch/glTF-Binary/ChronographWatch.glb`,
  and `sponza`. No exposure pinned (the same for both sides).
- Comparison: for two launches, the closest pair of their captures (9 pairs), the count of pixels whose largest
  channel difference is above 0, above 16, the largest difference and the mean. The noise floor: the same between two
  launches of ONE binary, and inside one launch.

## Results

16 launches: 0 `VUID-`, 0 "Unable to compile shader", exit 0, layer loaded in each.

| Scene | Pair | Changed pixels | > 16 | Max | Mean |
|---|---|---|---|---|---|
| DamagedHelmet | inside "before" launch 1 | 1 692 | 1 | 31 | 0.0025 |
| | before 1 / before 2 | 1 278 | 2 | 31 | 0.0019 |
| | after 1 / after 2 | 4 320 | 0 | 11 | 0.0053 |
| | **before 1 / after 1** | 1 229 | 3 | 31 | 0.0018 |
| | **before 2 / after 2** | 4 118 | 0 | 11 | 0.0050 |
| IridescentDishWithOlives | inside "before" launch 1 | 52 663 | 5 | 24 | 0.0779 |
| | before 1 / before 2 | 33 823 | 5 | 32 | 0.0460 |
| | after 1 / after 2 | 53 023 | 13 | 24 | 0.0794 |
| | **before 1 / after 1** | 53 289 | 7 | 21 | 0.0796 |
| | **before 2 / after 2** | 28 882 | 4 | 33 | 0.0395 |
| ChronographWatch | inside "before" launch 1 | 33 074 | 21 | 48 | 0.0477 |
| | before 1 / before 2 | 921 383 | 395 077 | 238 | 25.8337 |
| | after 1 / after 2 | 34 159 | 16 | 37 | 0.0497 |
| | **before 1 / after 1** | 33 842 | 20 | 33 | 0.0486 |
| | **before 2 / after 2** | 921 384 | 395 091 | 238 | 25.8320 |
| sponza | inside "before" launch 1 | 596 568 | 1 091 | 78 | 1.1382 |
| | before 1 / before 2 | 535 447 | 902 | 79 | 1.0013 |
| | after 1 / after 2 | 535 244 | 844 | 85 | 1.0038 |
| | **before 1 / after 1** | 529 651 | 900 | 81 | 1.0044 |
| | **before 2 / after 2** | 534 690 | 883 | 84 | 1.0153 |

The "before" launch 2 of ChronographWatch: mean luminance 109.25 on its three captures, against 101.37 on every
capture of the three other launches; the watch's box 57 pixels higher (y 160-486 against 217-541, the same size) and
the horizon moved with it — another aim of the locked view, stable over the launch.

## Observations

- Before / after stays at the noise of one binary in the four scenes: the two orders do not change the picture of these
  assets (none carries a second UVW transform past the slots or a second animated map).
- ChronographWatch's outlier is a launch's own variance of the asset viewer's first framing, not the change (the two
  "after" launches and the first "before" agree). The testbed aims its locked view at the subject once the subject
  reports an extent; a subject made of many meshes may report a partial one first. A point of attention for any
  pixel A/B on that viewer: several launches per side, never one.
- The text of the generated GLSL is the cross-OS part of the question (MSVC's hash of an enumeration is not the
  identity): measured on Windows separately (the DamagedHelmet dump, 37 shaders on Linux).

## References

- Item `results-that-depend-on-a-tie-order`; `caution-points.md` § An `unordered_map` keyed by an ENUM walks in another
  order on Windows; `subsystems/graphics/05-5-material-ubo-system.md`; `saphir-shader-system.md` § Declaration order.
