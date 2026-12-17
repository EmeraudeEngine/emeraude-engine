---
id: 2026-12-17-apple-m6-tyre-grip-validation
title: macOS validation of the tyre grip — builds clean, the low-grip car matches Linux, the lot bit-neutral on arm64
date: 2026-12-17
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6"
    os: "macOS 27.2.1"
    driver: "bundled MoltenVK (log: 'Name : Apple M6 / Driver : com.apple.AGXG18G 362.5.1')"
build: Release
heads:
  projet-alpha: main@df604ec2
  emeraude-engine: develop@08e8223a
  emeraude-base: develop@687e1b5
idle: true
supersedes: []
tags: [physics, vehicle, tyre, contact, bench, collision-debug, peers, macos, arm64, determinism]
---

# macOS validation of the tyre grip — builds clean, the low-grip car matches Linux, the lot bit-neutral on arm64

## Goal

The macOS half of the peer validation of the tyre grip (engine `08e8223a`, projet-alpha `df604ec2`, item
`tyre-friction-ignores-the-road-surface`): does it build, does `BenchCarLowGrip` find its 0.3 grip, and is the lot
neutral for the older stations on arm64 too? Run by the macOS peer session, recorded here from its report and from its
two run files, compared on the Linux machine.

## Setup

- Release, Ninja, arm64, no reconfigure needed (no source added).
- `collision-debug`, the test switch set, `--window-less`, no validation layer (physics only), a scratch CEF cache,
  sound to a wave file; `tools/physics-bench.py --port 7780 --duration 90` (cycles 60 to 5460); then the wheels'
  `surfaceGrip` through `getNodePhysics()`; the car metrics (speed at cycle 300, the stop = the first cycle after 300
  under 1 mm/s, the braking distance between them) by one script shared by the three machines.
- Baseline (second round): detached worktrees at the heads BEFORE the lot (projet-alpha `b9ae37f4`, engine `1d115dec`,
  the same base and submodule pins), a fresh Release build, the same run with a scratch pipeline cache (52 stations:
  that head has no `BenchCarLowGrip`). The worktrees were removed afterwards.

## Results

- Build: EXIT 0, 0 error, 0 warning (lot and baseline).
- Each run: exit 0 after `Core.shutdown()`, 0 VUID (no layer), one `[Error]` (no audio input device in the wave-file
  mode: expected); 53 stations sampled, none missing.
- Wheels: `BenchCarLowGrip` 4 × (True, 0.300000012); `BenchCarStraight` 4 × (True, 1).

| Station | v at cycle 300 | stop | braking | Linux (same heads) |
|---|---|---|---|---|
| `BenchCarStraight` | 17.600 m/s | cycle 480 | 18.54 m | 17.547 m/s, cycle 458, 18.42 m |
| `BenchCarLowGrip` | 5.508 m/s | cycle 441 | 5.17 m | 5.508 m/s, cycle 441, 5.17 m |

- Before / after the lot on arm64: the 52 common stations IDENTICAL to the bit over all 5400 cycles;
  `BenchCarStraight` 17.600364261431665 m/s, stop 480, 18.536513443983893 m on both sides.

## Observations

- The lot is bit-neutral on arm64 as on x86-64: × 1 changes nothing even where AppleClang contracts multiply-adds.
- Against Linux, 42 of the 53 stations differ at the bit level, most from the first recorded cycles: the known
  arm64 / x86-64 divergence (engine `docs/subsystems/physics/19-wheeled-vehicle.md` § Validated: the straight car was
  already 17.60 on macOS against 17.55 on Linux in November). The straight car rocks once at the stop (speed 0.0044
  then 0.0098 m/s around cycle 458) before it sleeps at 480: its "stop" is 22 cycles later than Linux's for that
  reason, at a braking distance 0.12 m longer.
- The low-grip car matches Linux to the printed digits although its samples differ at the bit level: on a slab that
  limits everything to 0.3 g, the divergence does not grow.

## References

- Linux run `2026-12-17-rtx-3070-ti-tyre-grip-low-grip-slab`; Windows run `2026-12-17-rtx-3500-ada-tyre-grip-validation`;
  engine physics docs 19 and 20 § The tyre grip; item `vehicle-rest-pose-differs-between-arm64-and-x86-64`.
