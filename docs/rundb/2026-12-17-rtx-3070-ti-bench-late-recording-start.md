---
id: 2026-12-17-rtx-3070-ti-bench-late-recording-start
title: A late start of physics-bench's recording perturbs nothing — the control for the Windows tyre-grip run
date: 2026-12-17
kind: test-series
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "'GA102 [GeForce RTX 3070 Ti]' (vendor 0x10de, device 0x2207, driver nvidia 620.70.10)"
build: Release
heads:
  projet-alpha: main@df604ec2
  emeraude-engine: develop@08e8223a
  emeraude-base: develop@687e1b58
idle: true
supersedes: []
tags: [physics, bench, collision-debug, determinism]
---

# A late start of physics-bench's recording perturbs nothing — the control for the Windows tyre-grip run

## Goal

The Windows peer's bench recording began at cycle 145 instead of 60 (that machine logs "successfully loaded" about
1.4 s after the scene starts) and 7 stations differed from Linux. Does starting the recording (and the console traffic
before it) later change the physics?

## Setup

- `collision-debug`, Release, the test switch set, `--window-less`, no validation layer, sound to a wave file; the same
  launch as the reference run `2026-12-17-rtx-3070-ti-tyre-grip-low-grip-slab` (same tree, committed since as engine
  `08e8223a` / projet-alpha `df604ec2`) but `tools/physics-bench.py --port 7780 --duration 90` started 2.5 s after
  "successfully loaded": recording from cycle 151.
- Compared with the reference run over the common cycles (position and linear velocity), station by station.

## Results

- 53 stations, 0 differing sample over the common cycles 151 to 5459.
- Car metrics identical to the reference: `BenchCarStraight` 17.547 m/s at cycle 300, stop 458, 18.42 m;
  `BenchCarLowGrip` 5.508 m/s, stop 441, 5.17 m.
- Exit 0, one `[Error]` (no audio input device in the wave-file mode: expected).

## Observations

- The recording's start and the console calls before it do not touch the simulation: a bench started late compares
  with one started on time. The Windows differences are the compiler's, not the protocol's
  (`2026-12-17-rtx-3500-ada-tyre-grip-validation`).

## References

- Runs `2026-12-17-rtx-3070-ti-tyre-grip-low-grip-slab`, `2026-12-17-rtx-3500-ada-tyre-grip-validation`.
