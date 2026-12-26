---
id: 2026-12-26-apple-m6-draw-table-of-the-nodes
title: The nodes in the draw table on Apple M6 - scenes clean, lists cheaper, a saturated simulation leaves the fast cores
date: 2026-12-26
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "Apple M6, com.apple.AGXG18G 363.5.5, MoltenVK 1.4.2"
build: Release (the measurement); Release and Debug (the scenes)
heads:
  projet-alpha: main@d9fcc0d6
  emeraude-engine: after = develop@fa4c4439; before = develop@d843b17a
  emeraude-base: develop@d47426b
  projet-alpha.data: main@d4ec38c
idle: true
supersedes: []
tags: [validation, scenes, render-lists, rendering-thread, logic-thread, scheduler, performance]
---

# The nodes in the draw table on Apple M6

## Goal

Whether the draw table of the nodes (scenes doc 30) builds, draws the same scenes and costs less on macOS.

## Setup

- Release and Debug; clang-tidy on the touched files; screen-space lane, `--window-less`.
- Scenes: `VK_LAYER_KHRONOS_validation` proven loaded in each, 14 launches; `game-logic` with 6 explosions, 3 launches, `MallocScribble=1`.
- Measurement: `balls-of-steel` with `balls=10000,lighting=false`, no layer, one window of 6 s starting 6 s after `Player control registered !`,
  before and after alternated.

## Results

Builds: Release 207/207, Debug 213/213, 0 error, 0 warning. clang-tidy: 16 TUs, 0 finding on the changed lines.

Scenes: exit 0, 0 `VUID-`, 0 `[Error]`, 0 "changed without asking for its publication", 0 overwritten frame, no crash. Draw table (settled entities /
instances / blocks / sorts; entities published at every cycle):

| Scene | Settled | Published |
|---|---|---|
| `city` | 232 / 428 / 4 / 0 | 149 |
| `citadel` | 722 / 2082 / 12 / 1 | 121 |
| `sponza` | 137 / 137 / 3 / 0 | 1 |
| `terrain` | 13970 / 79638 / 219 / 1 | 0 |
| `balls-of-steel` (1000 balls) | 0 / 0 / 0 / 0 | 1000 |
| `particles` | 1 / 1 / 1 / 0 | 3 |
| `beams` | 0 / 0 / 0 / 0 | 5 |
| `animation-debug` | 1 / 2 / 1 / 0 | 8 |
| `collision-debug` | 27 / 46 / 1 / 0 | 117 |
| `game-logic`, three runs | 141 / 141 / 3 / 0, the same, 152 / 152 / 3 / 0 | 122, 125, 118 |
| `game-logic`, Debug | 153 / 153 / 3 / 0 | 159 |
| `labyrinth`, Debug | 117 / 117 / 2 / 0 | 0 |

Measurement (threads in % of one core; "late" = the `logicsTask :` lines of the window):

| Launch | Images/s | Rendering thread | Logic thread | Late | Footprint |
|---|---|---|---|---|---|
| before 1 | 349.3 | 24.8 | 99.3 | 42 | 709 MB |
| after 1 | 354.3 | 68.8 | 99.7 | 8 | 708 MB |
| before 2 | 350.4 | 24.3 | 99.2 | 41 | 706 MB |
| after 2 | 356.9 | 66.9 | 99.7 | 7 | 708 MB |
| before 3 | 351.0 | 24.4 | 99.3 | 41 | 709 MB |
| after 3 | 356.7 | 66.9 | 99.7 | 7 | 710 MB |

`populateRenderLists()` (`sample`, 5 s, in every launch): 0.30 to 0.32 ms per image before, 0.05 to 0.08 after.

Extra launches, `proc_pid_rusage` read every second, for the whole process:

| | CPU cycles on the fast cores | CPU cycles per second | A logic cycle |
|---|---|---|---|
| before, 3 launches | about 90 % all along | 6.1 G | 135 to 140 ms (140 to 220 in a launch of 60 s) |
| after, 6 launches | about 90 %, then 0 % from the 4th second or so | 2.6 G, a third of the instructions | 700 to 900 ms (570 to 850 in a launch of 60 s) |

## Observations

- ⚠️ With 10 000 balls, the new version leaves the fast cores and the simulation runs five to six times slower. Cause not proven: item
  `macos-saturated-logic-thread-on-the-slow-cores`.
- `footprint` then `sample` bring the process back to the fast cores: the cost of the lists after the change was read on fast cores, not in the state
  a user gets. The larger share of the rendering thread is slow cores, not more work.
- The images per second hardly move: the rendering thread waits 68 to 78 % of its time for the GPU.
- The nine Release scenes of the table hold 59.9 to 60.2 cycles per second (`game-logic` in Release not reported). `game-logic` in Debug runs 7.0 cycles per second (19.4 at `64e1a160`, 30.9 at
  `b5b12a2e`), the cores not traced there.
- 0 launch stuck out of 17, but no command took the scene: that says nothing of the item `saturated-logic-thread-starves-the-main-thread`.
- The pictures were looked at without a picture of the version before beside them.
- Not tested: a window, the logic thread without the time-constraint policy.

## References

- `docs/subsystems/scenes/30-draw-table.md`, `docs/rundb/2026-12-26-rtx-3070-ti-draw-table-of-the-nodes.md`.
