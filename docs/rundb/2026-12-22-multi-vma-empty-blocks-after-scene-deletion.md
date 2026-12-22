---
id: 2026-12-22-multi-vma-empty-blocks-after-scene-deletion
title: After a scene deletion, allocated memory returns to its start level while VMA keeps its emptied blocks
date: 2026-12-22
kind: measurement
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics capable physical device selected: NVIDIA GeForce RTX 3070 Ti (Performance mode), driver 620.70.10"
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.2.1"
    driver: "'Apple M6' (vendor 0x106b, driver com.apple.AGXG18G 362.5.1), MoltenVK"
build: Release
heads:
  emeraude-engine: develop@5b805519
  emeraude-base: develop@5eec24e
  projet-alpha (the testbed driving it): main@18ccdfe4
idle: true
supersedes: []
tags: [vulkan, vma, gpu-memory, scene-deletion]
---

# After a scene deletion, allocated memory returns to its start level while VMA keeps its emptied blocks

## Goal
After the scene-deletion fix of 2026-12-22 (`Scenes::Manager::deleteScene()` must drop the scene's last reference),
the macOS peer saw heap 0's `usageMiB` stay well above its start level after each deletion while `allocatedMiB`
returned to it. Question: what holds that memory, and does it grow?

## Setup
A downstream testbed, `--window-less` (1280×720 headless swap-chain), console on a test port, no validation layer on
Linux (on macOS the validation layer was loaded). Each scene loaded, 10 s, then deleted (the testbed's
`unloadAct(0)` → `deleteScene()`), 3 s; `Core.RendererService.getGPUMemory(3)` heap 0 read at the start, inside each
scene and after each deletion: `usageMiB` (VK_EXT_memory_budget), `allocatedMiB` (VMA allocations),
`reservedMiB` (VMA blocks).

## Results

Linux, heap 0 usage / allocated / reserved (MiB):

| Point | usage | allocated | reserved |
|---|---|---|---|
| start | 116.1 | 68.1 | 101.5 |
| in forest | 1594.1 | 1293.8 | 1558.6 |
| after forest deleted | 769.0 | 97.3 | 741.5 |
| in global-illumination | 396.1 | 333.2 | 366.8 |
| after global-illumination deleted | 256.1 | 97.3 | 229.5 |
| in sponza | 4040.1 | 3674.9 | 4000.0 |
| after sponza deleted | 768.1 | 98.7 | 741.5 |
| in water-world | 1172.1 | 667.7 | 1137.3 |
| after water-world deleted | 768.1 | 98.7 | 741.5 |

macOS (single device-local heap, 16384 MiB, budget 12124), as reported by the peer, usage / allocated / reserved:
start 87.6 / 58.7 / —; after forest deleted 367.9 / 87.0 / 357.5; after sponza deleted (sponza alone) 879.4 / 88.4 /
869.5; after sponza deleted with global-illumination kept 1095.9 / 320.7 / 1081.1.

## Observations
- `reservedMiB` ≈ `usageMiB` − 10 to 30 MiB on every reading after the start, on both OS: the gap between usage and
  allocated is VMA's emptied blocks, not a driver or MoltenVK retention.
- `allocatedMiB` returns to the start level after every deletion (+29 MiB on both OS): the scenes' resources are
  released.
- Bounded: a plateau (~640 MiB of empty blocks on Linux, ~780 MiB on the M6), no growth over four scenes in turn.
- Those blocks are never handed back to the system: on unified memory they are system RAM too.

## References
- `docs/subsystems/graphics/37-gpu-memory-budget-and-report.md` § Reading a report.
- `docs/subsystems/scenes/08-multi-scene-lifecycle.md` (the last-reference contract of `deleteScene()`).
