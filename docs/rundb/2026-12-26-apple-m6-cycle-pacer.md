---
id: 2026-12-26-apple-m6-cycle-pacer
title: CyclePacer on Apple M6 - the fast cores kept under a saturated simulation, the pace of the cycles, the stops and the pauses
date: 2026-12-26
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1 (26C91)"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357; system driver com.apple.AGXG18G 363.5.5"
build: Release (Debug for the runs of game-logic and one series of terrain)
heads:
  projet-alpha: main@d9fcc0d6
  emeraude-engine: before = develop@a7e7ca1c; after = a7e7ca1c + the CyclePacer change, received as a patch (the code of the local commit 1d2831e1)
  emeraude-base: develop@bff6350
  projet-alpha.data: main@4972705
idle: true (no other work on the machine)
supersedes: []
tags: [macos, scheduler, threads, logic-thread, time-constraint, qos, pace, validation]
---

# CyclePacer on Apple M6

## Goal

Whether `PlatformSpecific::CyclePacer`, as written for the engine, keeps the fast cores under a saturated simulation and the regular pace of a light one, as its trial
version did (`2026-12-26-apple-m6-logic-thread-policies`), and whether the application stops and pauses cleanly with it.

## Setup

- `--window-less`, screen-space lane, no validation layer except where said. The same executable on both sides, only `Emeraude.framework` differs (read with `lsof`).
- The pace and the five minutes: the same code plus a recorder of the start of each cycle in `Core.cpp`, on both sides (trial code, not committed).
- "Fast" is the share of the process's CPU cycles on the fast cores (`proc_pid_rusage`).

## Results

Builds: Release and Debug, 0 error, 0 warning. clang-tidy: 5 TUs, 0 finding on the changed lines. cppcheck: 0 finding on 4 TUs, then stopped on
`ContactManifold.hpp:343` (exit 2, known): not a clean pass.

`balls-of-steel` with `balls=10000,lighting=false`, alternated:

| Launch | Fast, range (median) | Instructions, G/s | Cycle, median / worst | Images/s |
|---|---|---|---|---|
| before 1 | 0-5 % (0) | 5.8 | 857 / 918 ms | 356.1 |
| after 1 | 90-91 % (91) | 17.9 | 151 / 227 ms | 342.9 |
| before 2 | 0-11 % (0) | 5.9 | 834 / 868 ms | 356.8 |
| after 2 | 90-91 % (91) | 17.3 | 151 / 232 ms | 344.4 |
| before 3 | 0-6 % (0) | 5.8 | 852 / 886 ms | 355.8 |
| after 3 | 90-91 % (91) | 17.2 | 158 / 233 ms | 342.6 |

`city`, 30 s, 1799 gaps between two cycles, mean 16.6667 ms:

| Launch | Standard deviation | Shortest | Longest |
|---|---|---|---|
| before 1 | 0.0044 ms | 16.650 ms | 16.683 ms |
| after 1 | 0.0073 ms | 16.643 ms | 16.691 ms |
| before 2 | 0.0041 ms | 16.652 ms | 16.681 ms |
| after 2 | 0.0073 ms | 16.642 ms | 16.688 ms |

`city`, five minutes, after: 30 samples of 10 s, 59.92 to 60.10 cycles/s, no drift; over 280 s, 16799 gaps, standard deviation 0.0077 ms, 16.595 to 16.738 ms.

Nine scenes, after only, cycles/s (images/s): `city` 60.00 (72.8), `citadel` 59.98 (43.8), `sponza` 60.05 (30.4), `terrain` 59.89 (26.3), `balls-of-steel` with 1000
balls 59.98 (204.8), `particles` 59.96 (219.8), `beams` 59.99 (239.2), `animation-debug` 60.06 (124.8), `collision-debug` 60.02 (184.4). No late cycle reported.

`game-logic` in Debug: before 13.74 and 11.76 cycles/s (worst cycle 722 and 681 ms), after 44.90 and 45.55 (99 and 104 ms); 44 images/s on both sides.

Stop: `beams`, `SIGTERM` 3 s after the load, 10 launches: exit 0 ten times, in 0.25 to 0.32 s, `Log file closed properly` each time. A pause of 10 s in `game-logic`:
59.79 cycles/s before it, 0.00 during, then 58.96, 59.74, 60.21, 60.13, 59.99 second by second.

`VK_LAYER_KHRONOS_validation` proven loaded, one launch: `game-logic`, 3 explosions, a pause, `city`, a pause: exit 0, 0 `VUID-`, 0 `[Error]`, 0 "contract violation",
0 overwritten frame.

The rendering thread under a frame limit, `terrain`, about 37 ms per image, images/s: Release 26.8 and 26.7 without a limit, 26.8 and 26.9 with a limit of 60; Debug
26.7 and 26.8, then 27.0 and 26.9. The fast cores: 99 % in Release, 97 % in Debug, limit or not. The constraint was taken (a third real-time thread appears).

## Observations

- 3.5 % fewer images per second with 10 000 balls after the change, as in the trial. The cause was not looked for; the simulation computes 5.6 times more cycles meanwhile.
- In each saturated "before", `ps -M` shows one thread at priority 0 and one real-time thread fewer than on `city`; "after" has neither. It fits a demotion of the
  logic thread by the kernel, but `ps` names no thread: inferred, not proven.
- The case of the rendering thread is not cleared: on `terrain` the frame waits for the GPU, so the thread does not compute for long. No scene of today has a
  rendering thread that computes for longer than its budget.
- Not run: a window (the session was locked), ThreadSanitizer on macOS, the image rate of the nine scenes before the change.

## References

- `docs/caution-points.md` § *macOS took the fast cores from the whole process when a time-constraint thread overran its budget*; platformspecific doc 06.
- Runs `2026-12-26-apple-m6-logic-thread-policies`, `2026-12-26-apple-m6-draw-table-of-the-nodes`.
