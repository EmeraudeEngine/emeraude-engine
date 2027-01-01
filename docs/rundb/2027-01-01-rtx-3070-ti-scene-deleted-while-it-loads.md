---
id: 2027-01-01-rtx-3070-ti-scene-deleted-while-it-loads
title: "The GPU memory left by a scene deleted while it loads, before and after"
date: 2027-01-01
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "nvidia 620.70.10"
build: Release (and clang + AddressSanitizer where said)
heads:
  projet-alpha: main@81bb6fc2 + local 0a4a629f
  emeraude-engine: develop@17a21ac1 + local 6a31e971 (before); the same + the change of this run (after); 59b945c1 for the demos before
  emeraude-base: develop@913009a7
idle: false (up to four instances side by side; memory counts, nothing is read from a clock)
supersedes: []
tags: [resources, scenes, viewers, gpu-memory, lifetime]
---

# The GPU memory left by a scene deleted while it loads, before and after

## Goal

Prove that what a purge had to leave (a resource still loading, or held by a background pass) is unloaded afterwards, and that nothing asked for since is.

## Setup

- The downstream testbed, `--window-less --set-vk-layers=VK_LAYER_KHRONOS_validation`, its own configuration, caches and ports.
- Memory: the sum of `allocatedMiB` over the device-local heaps of `Core.RendererService.getGPUMemory()`; resources: the sum of the loaded ones of `Core.ResourcesManagerService.listContainers()`. Read 1 to 5 s after the last command.
- The column "after": the final program. The first column of "before" comes from `2027-01-01-rtx-3070-ti-viewer-scene-memory-released`.

## Results

| Series | Before | After |
|---|---|---|
| An OBJ viewed, its scene deleted at once | 201.8 MiB, 9 resources | 73.7 MiB, 4 |
| The same after 1 s | 201.8 MiB, 9 | 73.7 MiB, 4 |
| The same after 4 s | 73.7 MiB, 4 | 73.7 MiB, 4 |
| 14 files viewed, deleted after 1 s | 201.8 MiB, 9 (two runs of three) | 73.8 MiB, 4 |
| The OBJ, deleted at once in a paused application | not run | 73.7 MiB, 4 |
| The OBJ replaced at once by a JSON scene | not run | 93.7 MiB, 5 |
| The OBJ replaced at once by the demo `default` | not run | 322.9 MiB, 404: what `default` alone gives |
| The demos `default`, `animation-debug`, `default`, without a wait | 308.3 MiB, 334 | 308.3 MiB, 334 |
| `citadel` replaced after 1 s by `default` | 308.3 MiB, 334 | 308.3 MiB, 334 |

- A cubemap asked for just after the deletion, held by nobody: still `Loaded` 4 s later.
- Viewer scenes replaced once loaded: the values of the earlier run (93.7 to 93.8 MiB, 322.9 MiB), no "still held" line.
- AddressSanitizer: the OBJ deleted at once, then six files viewed in a row; `animation-debug` replaced at once by `default`: 0 report.
- Console conformance 6962 checks, 0 failed; MCP conformance 2582 checks, 0 failed.
- `VUID-`: 0 in every run above but those of `citadel`, below. Exit 0 everywhere.

## Observations

- In one of the runs of `citadel`, the purge released no image at all, and the second purge gave back 219. The pass over the CPU copies (`releaseIdleLocalData()`) ends just after that purge in the journal: it copies the references of a whole container while it runs, so a purge at that moment misses
  all of it. Deduced from the code and from the order of the journal, not forced.
- A first version unloaded two sounds the next demo had preloaded, and which the previous one had left loading (45 sounds instead of 47). Hence the rule: a resource asked for by its name is no longer a leftover.
- `citadel` replaced after 1 s by `default` gives `VUID-vkDestroyBuffer-buffer-00922` in some runs, with the engine of before (one run of one) as with the new one (two of six). The same scene switch under a debugger, AddressSanitizer build: four of four, and none in a fifth run slowed down by
  more breakpoints. Not the purge: the stack is the deferred destructor's. Item `storage-buffer-destroyed-while-a-frame-reads-it`.

## References

- `docs/subsystems/resources/04-development-patterns.md` § Garbage Collection, `docs/subsystems/scenes/08-multi-scene-lifecycle.md`.
