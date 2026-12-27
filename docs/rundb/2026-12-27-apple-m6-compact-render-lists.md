---
id: 2026-12-27-apple-m6-compact-render-lists
title: The render lists in contiguous arrays which own nothing, on macOS - images per second, the rendering thread, AddressSanitizer on the application, Apple M6
date: 2026-12-27
kind: ab
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@f9176aa7
  emeraude-engine: before = develop@ca76ba5e (documentation only up to c295f1a9); after = develop@9cf1c17a
  emeraude-base: before = develop@097b784; after = develop@7bc5c92
idle: false (the desktop session open; load average 1.9 to 3.1, still falling from the builds; a terminal at 9 to 18 % of a core, an animated wallpaper 4 to 12 %, the window server 6 to 10 %, a system reporter at 19 % once, before the second launch of the version of before)
supersedes: []
tags: [performance, validation, cpu, render-thread, render-lists, macos, asan]
---

# The render lists in contiguous arrays which own nothing, on Apple M6

## Goal

Is the change of `2026-12-27-rtx-3070-ti-compact-render-lists` correct on macOS, and what does it give on a machine whose memory is shared by the processor and the graphics card?

## Setup

Screen-space lane, `--window-less`, no layer, no frame limit, before and after alternated; the engine library loaded by each side proven (`lsof`). The logic cycles are true numbers. The
processor time of the rendering thread comes from `proc_pidinfo`, four windows of 3 seconds from 8 seconds after the scene is ready.

## Results

`balls-of-steel`, 10 000 balls, no lighting, three launches each:

| | before | after |
|---|---|---|
| images per second, cycles 41 to 80 | 339, 342, 344 | 337, 343, 342 |
| images per second, cycles 895 to 935 | 213, 210, 210 | 214, 211, 214 |
| images per logic cycle, cycles 895 to 935 | 6.4, 6.6, 6.8 | 6.6, 6.8, 6.9 |
| mean logic cycle there, ms | 29.9, 31.6, 32.3 | 30.7, 32.0, 32.1 |
| two launches more: rendering thread, ms of processor per image | 3.03, 3.14 | 2.65, 2.65 (-14 %) |
| the same launches: images per second | 194.0, 191.6 | 191.8, 192.2 |

The windows between (cycles 81 to 740) are equal too, within 1 to 2 %. The rendering thread is busy about 60 % of the time before, 51 % after.

`city`, the camera at rest, four windows of 3 seconds from 10 seconds after the scene is ready, two launches each: 55.6 and 56.3 images per second before, 56.0 and 55.9 after; rendering
thread 6.30 and 6.19 ms per image before, 6.18 and 6.17 after.

Correctness:
- Release 158/158, Debug 322/322: 0 error, 0 warning. Base suite, Release and ASan + UBSan each: 3129 of 3129 ran, 3124 passed, 0 failed, 5 skipped, 0 report.
- The validation layer proven loaded, 0 `VUID-`, 0 `[Error]`, exit 0: `game-logic` with three explosions, `particles`, `collision-debug`, `labyrinth`, `reflexion-debug`, `water-world`,
  and `game-logic` then `city` then `balls-of-steel` in one process. An ASan build was compiling beside most of them. The pictures are right by eye; no pixel was measured.
- **AddressSanitizer on the application runs on macOS with `--disable-cef`** (Release, `EMERAUDE_ENABLE_ASAN`, 990/990, 0 warning): six launches, `game-logic` with explosions, three of
  them followed at once by other scenes: 0 report, exit 0. There is no leak detection on Apple; UBSan was not enabled.
- The gate: clang-tidy, the three findings of the ledger; cppcheck, 0 on the touched units; include-what-you-use, 5 files, not compared with the version of before.

Not run: ThreadSanitizer, the multi-draw indirect, CEF under ASan, a pixel comparison, a windowed launch.

## Observations

- The rendering thread works less (-14 % per image with 10 000 balls, against -38 % of its cycles on the i9-14900K) and the images per second do not move: it is not the limit here, it
  waits 40 to 49 % of the time. The peer infers that the graphics card is; its utilization reading was unusable, so this is not proven.
- In `particles`, black hexagonal shapes show inside the fire column, in the version of before as well, and on Linux: they are the debris the demo throws, lit boulders in a dark
  scene, not a defect.

## References

- Scenes doc 15 § The list itself; `2026-12-27-rtx-3070-ti-compact-render-lists`.
