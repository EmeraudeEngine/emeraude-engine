---
id: 2026-12-22-rtx-3500-ada-vma-empty-blocks-after-scene-deletion
title: On Windows too, the usage left after a scene deletion is VMA's emptied blocks — and more of them
date: 2026-12-22
kind: measurement
machines:
  - hardware: "Lenovo laptop, Intel Core i7-13850HX (20 cores, 28 threads), 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 (26H2), MSVC 19.44.35230.0"
    driver: "Graphics capable physical device selected: NVIDIA RTX 3500 Ada Generation Laptop GPU (Performance mode), driver 32.0.15.9734"
build: Release
heads:
  emeraude-engine: develop@5b8055192874aaca4ee22002369db22ffe8743fb
  emeraude-base: develop@5eec24e6ede123657611be83f81fddf63d306a4f
  projet-alpha (the testbed driving it): main@18ccdfe445e9b54a7371dddc47160136072093ea
idle: true
supersedes: []
tags: [vulkan, vma, gpu-memory, scene-deletion, windows]
---

# On Windows too, the usage left after a scene deletion is VMA's emptied blocks — and more of them

## Goal
Complete [`2026-12-22-multi-vma-empty-blocks-after-scene-deletion`](2026-12-22-multi-vma-empty-blocks-after-scene-deletion.md)
(Linux and macOS) for Windows. The testbed's validation run of the same session (its
`docs/rundb/2026-12-22-rtx-3500-ada-demo-unload-fix-validation.md`) says `reservedMiB` "was not read on Windows": it
was read, in the same `getGPUMemory(3)` answers, and was only missing from the first report. No new launch.

## Setup
The Windows peer's validation run: one `--window-less` instance (1280×720), validation layer loaded, the steps below
through the console; heap 0 (device-local, 12015 MiB, budget 11247 MiB) of `Core.RendererService.getGPUMemory(3)`.

## Results

| Step | usage | reserved | allocated | usage − reserved |
|---|---|---|---|---|
| start | 154.3 | 101.5 | 68.1 | 52.8 |
| forest loaded | 1660.2 | 1573.6 | 1308.8 | 86.6 |
| forest deleted | 764.0 | 677.5 | 97.3 | 86.5 |
| forest loaded | 1532.2 | 1445.6 | 1294.1 | 86.6 |
| water-world loaded (forest deleted) | 1174.9 | 1088.3 | 681.3 | 86.6 |
| water-world deleted | 524.0 | 421.5 | 97.3 | 102.5 |
| global-illumination loaded | 676.3 | 573.8 | 348.2 | 102.5 |
| global-illumination kept (scene disabled) | 646.3 | 543.8 | 317.2 | 102.5 |
| sponza loaded | 4175.0 | 4073.2 | 3889.1 | 101.8 |
| sponza deleted (global-illumination kept) | 1669.5 | 1567.8 | 303.2 | 101.7 |

## Observations
- `usageMiB` follows `reservedMiB` within a flat 53-102 MiB (the driver's own share, one step of ~16 MiB): the gap
  between usage and allocated is VMA's emptied blocks, as on Linux and macOS.
- After the last deletion, reserved − allocated = 1264.6 MiB of emptied blocks, against ~640 MiB on Linux and ~780 MiB
  on the M6 at a comparable point: Windows keeps more. Why (block sizes, the heap layout of this card) is not
  established.
- `allocatedMiB` returns to 97.3 MiB after each deletion with nothing kept (start 68.1).

## References
- `docs/subsystems/graphics/37-gpu-memory-budget-and-report.md` § Reading a report.
