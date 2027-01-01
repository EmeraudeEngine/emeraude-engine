---
id: 2027-01-01-rtx-3070-ti-dependencies-asked-for-after-a-purge
title: "What stays of the dependencies a deleted scene asks for after its purge, before and after"
date: 2027-01-01
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "nvidia 620.70.10"
build: Release (and clang + AddressSanitizer where said)
heads:
  projet-alpha: main@631172a8
  emeraude-engine: local f2489a39 (before, replayed since as 108efb16); develop@6ef7c430 + local 108efb16, aa1adb9d and the change of this run (after)
  emeraude-base: develop@2c016c5d
idle: false (up to four instances side by side; memory counts, nothing is read from a clock)
supersedes: []
tags: [resources, scenes, gpu-memory, lifetime]
---

# What stays of the dependencies a deleted scene asks for after its purge, before and after

## Goal

A loading still in the queue when a scene is deleted runs after the purge, and asks for its dependencies then. Prove that they go with it, and that what the next scene asks for stays.

## Setup

- The downstream testbed, `--window-less --set-vk-layers=VK_LAYER_KHRONOS_validation`, its own configuration, caches and ports.
- A viewer scene; 479 textured materials asked for through `Core.ResourcesManagerService.loadResource()`, in packets of 24 commands; the scene deleted at once; the loaded resources counted afterwards, twice, 4 s apart.
- The cores are limited with `taskset`: with fewer workers, more loadings are still in the queue at the purge. "Begun after": the resources whose creation begins in the journal after the deletion.
- At rest, without a scene: 4 resources, 64.8 MiB.

## Results

Images / textures left, held by nobody:

| Version | All cores | One core | Two cores |
|---|---|---|---|
| Before | 289 / 288, 96.7 MiB | 318 / 312, 97.0 MiB | 3 / 0 (239 materials) |
| First version: the mark passes from the parent to its dependency | 117 / 0 | 311 / 0 | 1 / 0, the image also asked for |
| Second version: a request which ends in `addDependency()` does not count | 0 / 0 | 240 / 0 | 1 / 0, the image also asked for |
| Final: what a loading thread asks for is not a request | 0 / 0, 74.6 MiB, four runs | 0 / 0, 74.1 MiB, 1191 begun after | 1 / 0, the image also asked for, `Loaded`; 1278 begun after |

- "The image also asked for": one of the 479 images, asked for by its name right after the deletion, as the next scene would.
- AddressSanitizer, all cores: 4 resources left, 0 report; `animation-debug` replaced at once by `default`: 0 report.

The series of `2027-01-01-rtx-3070-ti-scene-deleted-while-it-loads`, on the final version:

| Series | Result |
|---|---|
| An OBJ viewed, its scene deleted at once, after 1 s, after 4 s | 73.7 MiB, 4 resources |
| 14 files viewed, deleted at once, after 1 s | 73.8 MiB, 4 |
| The OBJ replaced at once by a JSON scene | 93.7 MiB, 5 |
| The OBJ replaced at once by `default`; `default` alone | 326.7 MiB, 404 |
| `default`, `animation-debug`, `default` without a wait; `citadel` replaced after 1 s by `default` | 312.1 MiB, 334 |
| A cubemap asked for just after the deletion | `Loaded` |
| `default`, then `citadel`: resources created after the switch | 2100, as with the engine 59b945c1, which has no second purge |

- Console conformance 6962 checks, 0 failed; MCP conformance 2582 checks, 0 failed.
- `VUID-`: 0 in every run. Exit 0 everywhere.

## Observations

- The demos take 3.8 MiB more than in the earlier run. Not this change: two images of the family `FrameTarget` grew by 1.875 MiB each (322.9 MiB with the engine 59b945c1 the same day), the reactive mask of the temporal anti-aliasing, `R8G8B8A8_UNORM` since 51d409bd.
- First version, why 311 stayed: a texture starts to load on a worker, and asks for its image, before its material declares it as a dependency.
- Second version, why 240 stayed: a material with one image asks for it to pack it with others, has nothing to pack, and drops it without a declaration (`readPackSource()`, `TexturePacker::pack()`).
- On all cores, 35 to 200 resources only begin to load after the deletion: one core and two cores carry the proof.
- Not run: Debug, macOS, Windows, AMD.

## References

- `docs/subsystems/resources/04-development-patterns.md` § Garbage Collection, `docs/rundb/2027-01-01-rtx-3070-ti-scene-deleted-while-it-loads.md`.
