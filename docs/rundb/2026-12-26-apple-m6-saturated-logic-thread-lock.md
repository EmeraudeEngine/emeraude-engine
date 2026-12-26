---
id: 2026-12-26-apple-m6-saturated-logic-thread-lock
title: The logic cycle that gives way, on Apple M6 - every command answered within about one cycle
date: 2026-12-26
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "Apple M6, MoltenVK 1.4.2"
build: Release (Debug compiled only)
heads:
  projet-alpha: main@d9fcc0d6
  emeraude-engine: develop@a7e7ca1c
  emeraude-base: develop@bff6350
  projet-alpha.data: main@4972705
idle: true
supersedes: []
tags: [validation, scenes, threads, starvation, console, logic-cycle]
---

# The logic cycle that gives way, on Apple M6

## Goal

Whether an access that waits for the logic-cycle lock passes within one cycle on macOS too, once the logic thread gives way to the announced ones (scenes
doc 08), and whether pauses, explosions and a scene change stay clean.

## Setup

- `balls-of-steel` with `balls=10000,lighting=false`, `--window-less`, no layer: 5 launches of 15 `Camera.getActive()` 0.13 s apart, the first one 6 s after
  `Player control registered !`, each given 12 s.
- `VK_LAYER_KHRONOS_validation` proven loaded: `game-logic`, 3 `spawn-explosion`, a pause and its end, `Stage.loadDemo("city")`, a pause and its end. 2 launches.

## Results

Builds: Release 130/130, Debug 132/132, 0 error, 0 warning.

Commands: 75 of 75 answered, every exit 0, 0 `[Error]`.

| Launch | Median answer | Worst answer | First four answers (length of the cycle in flight), ms |
|---|---|---|---|
| 1 | 132 ms | 710 ms | 420 (769), 710 (850), 203 (353), 132 (134) |
| 2 | 133 ms | 749 ms | 535 (819), 749 (888), 80 (235), 131 (133) |
| 3 | 133 ms | 681 ms | 450 (808), 681 (820), 351 (498), 134 (133) |
| 4 | 121 ms | 663 ms | 593 (793), 663 (798), 94 (239), 121 (128) |
| 5 | 139 ms | 710 ms | 568 (798), 710 (849), 670 (812), 351 (505) |

Before (`develop@fa4c4439`, run `2026-12-26-apple-m6-logic-thread-policies.md`): 5 launches of 15 answers, medians 133 to 148 ms, worst 717 to 839 ms.

Scenes under the validation layer: exit 0, 0 `VUID-`, 0 `[Error]`, 0 "contract violation", 0 overwritten frame. Cycles per second: 60.0 and 60.2 running, 0.0
paused, 60.3 and 60.0 after the end of the pause; `city` 60.0, 0.0, then 60.0 and 60.2. `Camera.getActive()` during a pause: 11 to 12 ms.

## Observations

- 72 commands were answered at the end of the cycle in flight, plus about 20 ms at most. The 3 others came 1 ms before the end of a cycle and waited for the next
  one too (139, 142, 149 ms).
- The defect was never reproduced on macOS: this run shows that the fix does no harm there and gives the expected wait, not that it cures a freeze.
- The process is on the slow cores when the commands start (0 to 10 % of its CPU cycles on the fast ones) and back on the fast ones two to four commands later: that
  is the other defect (`docs/caution-points.md` § *macOS took the fast cores from the whole process when a time-constraint thread overran its budget*).

## References

- The same check on Linux, before and after: `2026-12-26-rtx-3070-ti-saturated-logic-thread-lock.md`.
