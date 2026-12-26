---
id: 2026-12-26-apple-m6-logic-thread-policies
title: The scheduling policy of the logic thread on Apple M6 - five policies, a saturated and a light simulation
date: 2026-12-26
kind: ab
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "Apple M6, com.apple.AGXG18G 363.5.5, MoltenVK 1.4.2"
build: Release (Debug for the runs of game-logic)
heads:
  projet-alpha: main@d9fcc0d6
  emeraude-engine: develop@fa4c4439 + the policy chosen at launch (src/Core.cpp, trial code, not committed); before = develop@d843b17a
  emeraude-base: develop@d47426b
idle: true (no profiler, no footprint in any launch)
supersedes: []
tags: [macos, scheduler, threads, logic-thread, time-constraint, qos, performance]
---

# The scheduling policy of the logic thread on Apple M6

## Goal

Why a saturated simulation leaves the fast cores (`2026-12-26-apple-m6-draw-table-of-the-nodes`), and which policy of the logic thread avoids it
without losing the regular pace the time constraint was chosen for.

## Setup

`--window-less`, no validation layer. The policies:

- **RT**: today's, the Mach time constraint (period 16.7 ms, computation half of it).
- **NONE**: no call.
- **UI**: `pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0)`, no time constraint.
- **SWITCH**: RT, then the QoS class at the first debt given up.
- **TICK**: UI for the logic thread; a small separate thread under the time constraint waits for each deadline the logic thread hands it, and wakes it.

"Fast" is the share of the whole process's CPU cycles on the fast cores once settled (`proc_pid_rusage`, every second).

## Results

Return codes: RT accepted. UI 0, class read back 33. TICK 0 / 33, its small thread accepted. SWITCH: time constraint accepted, `THREAD_STANDARD_POLICY` 0, then
the QoS call refused, `EPERM`.

`balls-of-steel` with `balls=10000,lighting=false`, 20 s per launch, alternated:

| Launch | Fast | Instructions, G/s | Late cycles, median / worst | Images/s |
|---|---|---|---|---|
| RT 1 | 0-4 % | 5.7-7.0 | 756 / 812 ms | 354.7 |
| RT 2 | 0-6 % | 5.6-6.5 | 829 / 898 ms | 357.7 |
| RT 3 | 0-6 % | 5.7-7.3 | 813 / 884 ms | 355.1 |
| NONE 1 | 89-92 % | 15.7-17.7 | 153 / 229 ms | 344.1 |
| NONE 2 | 89-92 % | 15.5-17.3 | 156 / 225 ms | 344.2 |
| NONE 3 | 89-92 % | 15.0-17.0 | 164 / 235 ms | 344.4 |
| UI 1 | 89-91 % | 16.0-18.2 | 150 / 230 ms | 341.0 |
| UI 2 | 89-91 % | 15.5-17.4 | 164 / 233 ms | 343.7 |
| UI 3 | 88-91 % | 15.0-16.8 | 156 / 240 ms | 344.5 |
| TICK 1 | 89-91 % | 15.3-17.5 | 155 / 235 ms | 342.7 |
| TICK 2 | 88-91 % | 15.0-17.3 | 156 / 235 ms | 343.5 |
| TICK 3 | 88-91 % | 15.2-17.1 | 159 / 238 ms | 344.2 |
| SWITCH 1 | 88-92 % | 15.0-16.8 | 167 / 236 ms | 346.4 |

`city`, one launch per policy, no late cycle in any:

| Policy | Cycles/s | Images/s | Gap between two cycle starts, 719 gaps: deviation / smallest / largest |
|---|---|---|---|
| RT | 60.04 | 72.2 | 0.004 / 16.65 / 16.68 ms |
| NONE | 59.94 | 72.4 | 3.119 / 8.97 / 24.37 ms (115 gaps over 20 ms) |
| UI | 59.98 | 72.0 | 0.763 / 14.69 / 18.65 ms |
| TICK | 60.04 | 72.0 | 0.007 / 16.64 / 16.70 ms |

`game-logic` in Debug, two launches per policy: RT 14.08 and 12.52 cycles/s (worst cycle 628 and 670 ms), UI 47.00 and 47.50 (89 and 86 ms); images/s 44.4 and
44.8 against 43.1 and 43.1.

The version before (`d843b17a`, RT), 10 000 balls, two launches of 60 s: 89 to 95 % fast to the end.

`Camera.getActive()` on `fa4c4439` (RT), 10 000 balls, 5 launches of 15 commands: all answered, median 133 to 148 ms, worst 717 to 839 ms.

## Observations

- With the time constraint on the logic thread the process loses the fast cores in every launch of the new version; without it, never.
- TICK keeps the pace of RT to a few microseconds, and the fast cores.
- Images per second are about 3 % lower without the constraint in the saturated scene, in every launch: not explained (the simulation then takes its
  share of the fast cores back).
- `city` settles on the slow cores with every policy and holds its 60 cycles per second: normal for a light load.
- `game-logic` in Debug depends on the same policy.
- Still a guess: that the kernel punishes a thread that overruns its declared 8.3 ms, and why the version before escapes.
- The lock that kept the main thread out on Linux was not reproduced on macOS in 5 launches; they do not prove it cannot happen.
- Two launches discarded, cold caches in a new folder, no answer within 15 s: item `cold-pipeline-cache-starves-the-console`.
- Not tested: a window, TICK in Debug, a long run, the rendering thread, which takes the same constraint when a frame limit is set.

## References

- Item `macos-saturated-logic-thread-on-the-slow-cores`. Apple, Tech Talk 110147, *Tune CPU job scheduling for Apple silicon games*.
