---
id: 2027-01-01-rtx-3070-ti-viewer-scene-memory-released
title: "The GPU memory of a viewer scene after it was replaced, before and after"
date: 2027-01-01
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "nvidia 620.70.10"
build: Release
heads:
  projet-alpha: main@81bb6fc2 + local 0a4a629f
  emeraude-engine: develop@17a21ac1 + local d7b804f1 (before); the same + the change of this run (after)
  emeraude-base: develop@913009a7
idle: false (three instances side by side; memory counts, nothing is read from a clock)
supersedes: []
tags: [scenes, viewers, gpu-memory, lifetime]
---

# The GPU memory of a viewer scene after it was replaced, before and after

## Goal

Know what the error "The scene '+ModelViewer' is still held 1 time(s) after its deletion !" costs, and prove its correction.

## Setup

- The downstream testbed, `--window-less --set-vk-layers=VK_LAYER_KHRONOS_validation`, no demo at launch, its own configuration, caches and ports.
- Memory: the sum of `allocatedMiB` over the device-local heaps of `Core.RendererService.getGPUMemory()`; resources: the sum of the loaded ones of `Core.ResourcesManagerService.listContainers()`. Read 2 to 3 s after each opening.
- Files opened by `Core.openFiles()`: `FlightHelmet.gltf` and `Sponza.gltf` of glTF-Sample-Assets, a small PNG, a small OBJ, a scene JSON with one object, and unreadable GLB, FBX and OBJ.

## Results

| Series | Before | After | The same scene, no file viewed |
|---|---|---|---|
| FlightHelmet (300.6 MiB, 62 resources), then the JSON scene | 300.2 MiB, 63 | 93.8 MiB, 5 | 93.7 MiB, 5 |
| FlightHelmet, then the demo `default` | 529.3 MiB, 461 | 322.9 MiB, 404 | 322.9 MiB, 404 |
| The PNG, then the JSON scene | 93.8 MiB, 10 | 93.7 MiB, 5 | 93.7 MiB, 5 |
| Three unreadable files, Sponza (343.8 MiB, 194), then the JSON scene | 343.4 MiB, 195 | 93.8 MiB, 5 | 93.7 MiB, 5 |

- "still held": one line per viewer scene replaced and per unreadable GLB, FBX or OBJ before; none after.
- Late failures of the two viewers (the camera node refused, by a temporary probe of this run): FlightHelmet, the PNG and the OBJ are refused, no "still held" line. Taken before the model viewer's function was split by stage, not taken again after.
- The column "after" and the lines below: the final program.
- The viewer scene deleted some time after the last file was opened (the OBJ), the memory read 1 to 2 s later:

| Files viewed | Time before the deletion | Memory, resources |
|---|---|---|
| 1 | none | 201.8 MiB, 9 |
| 1 | 1 s | 201.8 MiB, 9 |
| 1 | 2 s, then 4 s | 73.7 MiB, 4 (both) |
| 5, each deleted | 1 s | 73.7 MiB, 4 |
| 14 (fox, helmet, PNG, OBJ, the clips of the fox walked) | 1 s, three runs | 201.8 MiB, 9 (two runs); 73.8 MiB, 4 (one) |
| 14 | 4 s, two runs | 73.8 MiB, 4 (both) |

- The picture of the viewer (FlightHelmet, the fox; 1280 × 720), an engine of the day before (`59b945c1`) against the one of after: 0 pixel of difference.
- Every run: 0 `VUID-`, exit 0.

## Observations

- Before, 206 MiB (FlightHelmet) and 250 MiB (Sponza) stayed on the device for as long as the next scene lived.
- A scene deleted while its resources still load leaves them behind: 128 MiB, the sky of the viewer. At 1 s, the same series gives one value or the other, according to the end of the loading. The next deletion releases them. Item `a-resource-still-loading-outlives-its-scene`.
- From 64.8 MiB at the start to 73.7 MiB after the first viewer scene: 9 MiB stay, and do not grow with the number of files viewed. Not looked into.

## References

- `docs/subsystems/scenes/08-multi-scene-lifecycle.md` (the manager must hold the last reference), `docs/subsystems/scenes/02-scenes-specific-rules.md` § Viewer Scenes.
