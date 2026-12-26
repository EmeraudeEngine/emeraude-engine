---
id: 2026-12-26-rtx-3070-ti-saturated-logic-thread-lock
title: How long a saturated logic thread keeps the main thread out, before and after the cycle gives way
date: 2026-12-26
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@d9fcc0d6
  emeraude-engine: before = develop@fa4c4439; after = develop@fa4c4439 + the cycle that gives way (uncommitted when measured)
  emeraude-base: develop@d47426b
idle: true for the series "one instance at a time"; the series "four instances at once" loads the machine on purpose
supersedes: []
tags: [scenes, threads, starvation, console, logic-cycle]
---

# How long a saturated logic thread keeps the main thread out

## Goal

Whether an access that waits for the logic-cycle lock passes within one cycle once the logic thread gives way to the announced ones
(`Scenes::Manager::withLogicCycle()`, scenes doc 08).

## Setup

- `balls-of-steel` with `balls=10000,lighting=false`, `--window-less`, no validation layer: a logic cycle lasts about 180 ms, eleven times its budget.
- Per launch: the time between `Scene 'balls-of-steel' loaded` and `Player control registered` (a `betweenLogicCycles()` at the end of the
  load), then, 4 s later, 15 `Camera.getActive()` (an exclusive access of the scene) 0.13 s apart, each given 12 s to answer, then `SIGTERM`.
- Two series: one instance at a time on an idle machine; four instances at once, two of each version.

## Results

One instance at a time, machine idle:

| Launch | End of the load | Commands | Median answer | Worst answer | Logic cycle, median / worst | Exit after `SIGTERM` |
|---|---|---|---|---|---|---|
| before 1 | 0.00 s | 10, the last without an answer | 2093 ms | over 12 s | 212 / 303 ms | 5.2 s |
| before 2 | 0.00 s | 3, the last without an answer | 8002 ms | over 12 s | 182 / 347 ms | 12.5 s |
| before 3 | 2.23 s | 6, the last without an answer | 3978 ms | over 12 s | 198 / 288 ms | not served in 15 s, killed |
| before 4 | 0.22 s | 15 | 98 ms | 9212 ms | 181 / 282 ms | 10.4 s |
| before 5 | 0.00 s | 15 | 244 ms | 1666 ms | 182 / 339 ms | 1.7 s |
| before 6 | 0.00 s | 2, the last without an answer | 9740 ms | over 12 s | 188 / 326 ms | 2.8 s |
| after 1 | 0.00 s | 15 | 52 ms | 57 ms | 179 / 306 ms | 1.7 s |
| after 2 | 0.00 s | 15 | 54 ms | 89 ms | 180 / 325 ms | 1.7 s |
| after 3 | 0.00 s | 15 | 57 ms | 135 ms | 183 / 310 ms | 1.7 s |
| after 4 | 0.00 s | 15 | 56 ms | 105 ms | 182 / 317 ms | 1.5 s |
| after 5 | 0.00 s | 15 | 52 ms | 181 ms | 176 / 328 ms | 1.8 s |
| after 6 | 0.00 s | 15 | 55 ms | 67 ms | 179 / 346 ms | 1.5 s |
| after 7 | 0.00 s | 15 | 61 ms | 159 ms | 185 / 306 ms | 1.6 s |
| after 8 | 0.00 s | 15 | 49 ms | 53 ms | 176 / 319 ms | 1.8 s |
| after 9 | 0.00 s | 15 | 53 ms | 79 ms | 179 / 337 ms | 1.8 s |
| after 10 | 0.00 s | 15 | 56 ms | 99 ms | 182 / 304 ms | 1.6 s |

Before: 4 launches of 6 stopped on a command without an answer after 12 s, one of them did not serve `SIGTERM`. After: 150 commands of 150 answered,
the worst in 181 ms.

Four instances at once (two of each version), another session's application on the same GPU for a part of it:

| Launch | End of the load | Commands | Median answer | Worst answer | Logic cycle, median / worst | Exit after `SIGTERM` |
|---|---|---|---|---|---|---|
| before 1 | 0.00 s | 15 | 91 ms | 3924 ms | 209 / 347 ms | 2.0 s |
| before 2 | 0.28 s | 15 | 104 ms | 1910 ms | 203 / 381 ms | 2.4 s |
| before 3 | 0.00 s | 15 | 101 ms | 2855 ms | 209 / 426 ms | 2.1 s |
| before 4 | 0.00 s | 15 | 82 ms | 2264 ms | 208 / 466 ms | 2.4 s |
| before 5 | 0.00 s | 15 | 117 ms | 4049 ms | 188 / 346 ms | 3.1 s |
| before 6 | 0.00 s | 15 | 129 ms | 1242 ms | 205 / 388 ms | 1.8 s |
| before 7 | 0.23 s | 15 | 85 ms | 1529 ms | 209 / 487 ms | 2.3 s |
| before 8 | 0.45 s | 15 | 89 ms | 1690 ms | 205 / 359 ms | 2.3 s |
| before 9 | 0.00 s | 15 | 92 ms | 4874 ms | 206 / 381 ms | 1.8 s |
| before 10 | 0.00 s | 15 | 76 ms | 267 ms | 203 / 347 ms | 1.8 s |
| after 1 | 0.01 s | 15 | 82 ms | 191 ms | 214 / 420 ms | 2.2 s |
| after 2 | 0.23 s | 15 | 83 ms | 123 ms | 210 / 339 ms | 2.3 s |
| after 3 | 0.00 s | 15 | 74 ms | 221 ms | 194 / 462 ms | 2.0 s |
| after 4 | 0.00 s | 15 | 90 ms | 126 ms | 214 / 372 ms | 2.1 s |
| after 5 | 0.24 s | 15 | 154 ms | 257 ms | 229 / 384 ms | 1.9 s |
| after 6 | 0.00 s | 15 | 86 ms | 163 ms | 208 / 450 ms | 2.1 s |
| after 7 | 0.01 s | 15 | 89 ms | 175 ms | 218 / 440 ms | 2.2 s |
| after 8 | 0.00 s | 15 | 85 ms | 246 ms | 211 / 432 ms | 2.0 s |
| after 9 | 0.00 s | 15 | 84 ms | 174 ms | 211 / 390 ms | 2.3 s |
| after 10 | 0.01 s | 15 | 72 ms | 188 ms | 203 / 391 ms | 2.1 s |

The logic cycles counted are the ones the log reports over budget (`logicsTask : N ms`).

## Observations

- After the fix an answer waits for the cycle in flight, then for the frame in flight.
- Before the fix, the wait is a lottery, and an idle machine is the WORST case, probably because nothing takes the processor from the logic thread between its release of the
  lock and its next acquisition. Under load the worst answers were 0.3 to 4.9 s, none over 12 s.
- The end of `SIGTERM` includes the unload of the 10 000 balls.
- Not run: macOS, Windows, AMD.

## References

- `docs/caution-points.md` § *a saturated logic thread kept the main thread out*; item `saturated-logic-thread-starves-the-main-thread`.
