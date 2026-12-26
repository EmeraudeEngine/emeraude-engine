---
id: 2026-12-26-apple-m6-static-draw-table-validation
title: The static draw table on Apple M6 - build, scenes, rendering thread before and after
date: 2026-12-26
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "Apple M6, driver com.apple.AGXG18G 363.5.5, MoltenVK 1.4.2, Vulkan 1.3.357"
build: Release (the measurement); Release and Debug (the scenes)
heads:
  projet-alpha: main@ce23f51
  emeraude-engine: after = develop@64e1a160; before = develop@80d3432d
  emeraude-base: develop@1dc471f
  projet-alpha.data: main@d4ec38c
idle: true (load average 1.6 to 2.5 before each launch, nothing above 2 % of a core, the swap did not move)
supersedes: []
tags: [validation, scenes, render-lists, rendering-thread, performance, memory]
---

# The static draw table on Apple M6

## Goal

Is a static object missing, wrongly selected or frozen on macOS once the lists are selected in the table (scenes doc 30), what does the table gain there, and does an exploding barrel still go wrong.

## Setup

- Scenes: `--window-less`, screen-space lane, `VK_LAYER_KHRONOS_validation` proven loaded. One capture looked at per scene; no "before" capture of `city`, `citadel`, `sponza` and `labyrinth`.
- Explosions: `game-logic`, action `spawn-explosion` 6 times 0.4 s apart, 3 launches per version, no layer, `MallocScribble=1` (the freed memory is overwritten).
- Measurement: `terrain`, `day-duration=100000,start-phase=25`, no layer, `--window-less`, 460.3 m, camera still, perceptual quality factor held at 1. One discarded warm-up launch per version, then before, after, before,
  after; two windows of 6 s per launch, the first one 40 s after the launch. Then `sample` for 5 s.

## Results

Builds, after a reconfiguration: Release and Debug 0 error, 0 warning.

| Scene | Static entities / active | Settled / instances / blocks / live / sorts | Frames | Latch-to-end, mean (ms) |
|---|---|---|---|---|
| `terrain` | 14002 / 32 | 13970 / 79638 / 219 / 0 / 1 | 159 | 44.19 |
| `city` | 745 / 501 | 232 / 428 / 4 / 48 / 0 | 202 | 20.20 |
| `citadel` | 754 / 32 | 722 / 2082 / 12 / 19 / 1 | 298 | 11.97 |
| `sponza` | 165 / 27 | 137 / 137 / 3 / 1 / 0 | 908 | 3.39 |
| `game-logic` | 147 / 2 | 145 / 145 / 3 / 0 / 0 | 324 | 5.95 |
| `game-logic` (Debug) | 146 / 2 | 144 / 144 / 3 / 0 / 0 | 523 | 13.19 |
| `labyrinth` (Debug) | 665 / 548 | 117 / 117 / 2 / 0 / 0 | 1574 | 6.15 |

All seven: 0 `VUID-`, 0 `[Error]`, exit 0, 0 overwritten frame, no line `changed without asking for its publication`. The captures show nothing missing.

Explosions: 3 launches of each version, no crash, exit 0.

| Launch | Images/s | Rendering thread, % of a core | Logic thread | Footprint, MB |
|---|---|---|---|---|
| before 1 | 42.1, 42.1 | 43.3, 43.0 | 1.1, 1.1 | 5225, 5223 |
| after 1 | 42.2, 42.3 | 35.7, 36.3 | 1.1, 1.1 | 5265, 5265 |
| before 2 | 42.3, 42.1 | 44.2, 43.7 | 1.1, 1.2 | 5222, 5221 |
| after 2 | 42.2, 42.4 | 35.9, 36.3 | 1.1, 1.1 | 5272, 5274 |

Share of the wall time of the rendering thread, and what it makes per image at 42.2 images/s:

| Launch | `populateRenderLists()` | `populateShadowCastingRenderList()` | Both, per image |
|---|---|---|---|
| before 1 | 11.2 % | 9.7 % | 5.0 ms |
| after 1 | 1.9 % | 3.0 % | 1.2 ms |
| before 2 | 10.8 % | 9.8 % | 4.9 ms |
| after 2 | 2.1 % | 3.1 % | 1.2 ms |

The memory, one more launch of each version, `footprint` 60 s after the launch (dirty size):

| | Before | After |
|---|---|---|
| Physical footprint | 5220 MB | 5265 MB |
| Its peak | 6242 MB | 6019 MB |
| `App-Specific Tag 14` (27491, then 27961 regions) | 2130 MB | 2174 MB |
| Owned unmapped, graphics | 2495 MB | 2495 MB |
| Owned unmapped | 275 MB | 275 MB |
| `IOAccelerator`, graphics | 281 MB | 283 MB |
| Allocated in `DefaultMallocZone` | 5780 KB | 5828 KB |

Pictures at the same pose, mean difference per channel on 255: 0.43 to 0.72 between the versions, 0.52 to 0.69 between two launches of one version.

Static analysis: clang-tidy 0 on the changed lines (24 TUs); cppcheck 2.23.0 (the project pins 2.22.0) 0 on 10 engine TUs, not a clean verdict: it gave up a TU of emeraude-base (`ContactManifold.hpp`, `internalAstError`), as
before. Include-what-you-use asks for changes in four engine files (`RenderableInstance/Abstract.hpp`, `StaticEntity.hpp`, `Scene.hpp`, `Scene.rendering.cpp`), none in `StaticDrawTable`; whether they predate the change was not checked.

## Observations

- The images per second do not move: the GPU is the limit there.
- ⚠️ **The correction of the removed node is NOT proven here**: the version of before does not crash either, its freed memory overwritten. The proof is AddressSanitizer's, on Linux.
- The rendering thread loses 7.5 points of a core (1.8 ms per image), the two functions 16 points of wall time (3.7 ms). Not explained; two guesses not tested: a part of the old time was spent waiting for locks, or the core runs
  slower now that it has less to do.
- The footprint grows by about 45 MB, in both pairs; its peak does not. All of it is in one kind of region, very likely the heap of the allocator the web framework brings (PartitionAlloc): neither the GPU memory nor the system's own
  allocator. The tools do not tell the live blocks from the free ones it keeps. By reading, the table weighs 10 to 12 MB, and the same scene does not grow on Linux: the cause is not proven.
- `game-logic` in Debug, with the layer: 19.4 logic cycles per second, one reading (30.9 at b5b12a2e, 60 in Release). No Debug version of before was run: not attributed.
- Not run: ThreadSanitizer, AddressSanitizer, a moving camera, a draw distance changed live.

## References

- Scenes doc 30. Runs `2026-12-26-rtx-3070-ti-static-draw-table`, `2026-12-26-rtx-3070-ti-static-draw-table-memory`, `2026-12-26-apple-m6-static-entities-at-rest-validation`.
