---
id: 2026-12-27-rtx-3070-ti-explosion-after-a-stall
title: An explosion fired just before the engine stalls is seen when it goes on, RTX 3070 Ti
date: 2026-12-27
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770)"
    os: "Debian 13"
    driver: "'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@e2059a29
  emeraude-engine: develop@9cf1c17a ("before"), develop@87e7ae92 + the correction ("after")
  emeraude-base: develop@7bc5c92
idle: false (a build and the static analysis beside it; no duration of the GPU was measured)
supersedes: []
tags: [explosion, animation-time, stall, ab]
---

# An explosion fired just before the engine stalls

## Goal
On an Apple M6 (run `2026-12-27-apple-m6-smoke-in-the-fog`), an explosion fired while the shaders were being built was never seen. Can it be provoked, and is it corrected?

## Setup
`light-and-shadow-debug`, `--window-less`, validation layer loaded, 60 images per second. A barrel of 1.2 m (life 2821 ms) is detonated, the process is stopped at once (`SIGSTOP`), resumed after the stall
(`SIGCONT`), and its state read 0.15 s later. Then 45 barrels of 0.15 m (life 998 ms), each held at 100 ms within 28 ms of its end, its state read 0.12 s later.

## Results

| | Before | After |
|---|---|---|
| No stall: age after 1517 and 1509 ms of wall clock | 1483 ms | 1487 ms |
| Stall of 4 s, twice | gone, gone | age 456, 450 ms |
| Stall of 1 s | age 1136 ms | age 466 ms |
| `hold` at the end of the life, 45 times | 39 kept, 1 already removed, **5 answered `held: true` then removed** | 45 kept |

0 `VUID-`, 0 error line, exit 0 on both sides. Looked at: the smoke and the sparks are there after the stall of 4 s, nothing before the correction.

## Observations
- A third of a second is still skipped: the flash and the first flames of an explosion fired just before a stall are not seen.
- Not run: macOS and Windows; the first launch after a build, where it was found.

## References
`docs/caution-points.md` § *Drawing while the logic stands still*, source-tree doc 02 § *Drawing during a pause*.
