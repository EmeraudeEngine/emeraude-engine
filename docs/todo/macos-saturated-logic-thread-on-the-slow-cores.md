---
id: macos-saturated-logic-thread-on-the-slow-cores
title: macOS moves the application off the fast cores when the simulation is saturated - cycles five to six times longer
status: in-progress
priority: high
scope: PlatformSpecific/CyclePacer.cpp, Core.cpp (renderingTask, the time-constraint policy)
opened: 2026-12-26
needs: [macos]
tags: [threads, macos, scheduler, simulation, measured]
---

# macOS moves the application off the fast cores when the simulation is saturated

## Why

Measured on an Apple M6 (`balls-of-steel` with `balls=10000,lighting=false`, Release, window-less;
`docs/rundb/2026-12-26-apple-m6-draw-table-of-the-nodes.md`): with the nodes in the draw table (`fa4c4439`), about four seconds after the launch
the process does not run on the fast cores any more (0 % of its CPU cycles, against 90 % before), and a logic cycle lasts 700 to 900 ms
instead of 135 to 140. It does not recover in 60 s. The version before (`d843b17a`) stayed on the fast cores in the 3 launches traced.

The nine Release scenes of today hold their 60 cycles per second. `game-logic` in Debug is concerned too.

**The cause** (`docs/rundb/2026-12-26-apple-m6-logic-thread-policies.md`): the Mach time constraint on the logic thread (a period of 16.7 ms, half of it as
budget), which a saturated cycle overruns many times. With it, 3 launches of 3 leave the fast cores; without it, none. `game-logic` in Debug
goes from 13 to 47 cycles per second without it. Still a guess: how the kernel decides, and why the version before escapes.

**Reference.** Apple, Tech Talk 110147, *Tune CPU job scheduling for Apple silicon games*: a QoS class by default; a fixed priority only for periodic
work inside a frame ("never use SCHED_RR for a long duration work, extending multiple frames. Rely on QoS in those cases"); a thread that leaves
QoS cannot come back to it. The talk does not name the time-constraint policy. How Unreal Engine 5 and Unity set their game thread on macOS: no
public documentation found (2026-12-26).

## What remains

The owner chose on 2026-12-26: the QoS class "user interactive" for the logic thread, and a small separate thread under the time constraint that
only wakes it at each deadline (`PlatformSpecific::CyclePacer`; mechanism in `docs/caution-points.md` § *macOS took the fast cores from the whole
process when a time-constraint thread overran its budget*). Set aside: the QoS class alone (0.763 ms of deviation, 14.7 to 18.7 ms between two
cycles).

Verified on macOS, without a window (run `2026-12-26-apple-m6-cycle-pacer`) and with one (run `2026-12-26-apple-m6-cycle-pacer-with-a-window`): with 10 000 balls, 90 % on the fast cores and cycles of 151 ms instead of 850.

- [ ] The rendering thread takes the same constraint when a frame limit is set (`Core::renderingTask()`). `terrain` with a limit of 60 stays on the
  fast cores, but its frames wait for the GPU: a frame that COMPUTES for longer than its budget is still to be measured, and no scene of today has
  one.

## ⚠️ Traps

- A profiler or `footprint` brings the process back to the fast cores: the numbers taken under them are not what a user gets. Trace
  `proc_pid_rusage` instead.
- Fewer `logicsTask :` lines in a window do not mean a faster simulation: the cycles are longer.
- The time constraint is there for a reason: without it a wait of 16.7 ms overshoots by 5 to 8 ms (`docs/caution-points.md` § *macOS coalesces
  every non-real-time timed wait*).

## References

- Why the simulation was saturated with 10 000 balls: runs `2026-12-26-rtx-3070-ti-logic-cycle-breakdown` and
  `2026-12-26-rtx-3070-ti-physics-octree-index-and-pair-boxes` and `2026-12-26-rtx-3070-ti-node-notification-lookup` (what is left: item `physics-pairs-against-the-straddlers`); `docs/caution-points.md` § *a saturated logic thread kept
  the main thread out* (closed on the three OS).
