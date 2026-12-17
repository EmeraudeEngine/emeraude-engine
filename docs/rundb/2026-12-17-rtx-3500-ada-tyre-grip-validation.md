---
id: 2026-12-17-rtx-3500-ada-tyre-grip-validation
title: Windows validation of the tyre grip — MSVC clean, the low-grip car matches Linux, the lot bit-neutral; MSVC is not bit-identical to GCC
date: 2026-12-17
kind: validation
machines:
  - hardware: "Laptop, Intel Core i7-13850HX (20 cores, 28 threads), 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11"
    driver: "NVIDIA 32.0.15.9658 (log: 'GPU device #0 : Name : NVIDIA RTX 3500 Ada Generation Laptop GPU')"
build: Release
heads:
  projet-alpha: main@df604ec2
  emeraude-engine: develop@08e8223a
  emeraude-base: develop@687e1b5
idle: true
supersedes: []
tags: [physics, vehicle, tyre, contact, bench, collision-debug, peers, windows, msvc, determinism]
---

# Windows validation of the tyre grip — MSVC clean, the low-grip car matches Linux, the lot bit-neutral; MSVC is not bit-identical to GCC

## Goal

The Windows half of the peer validation of the tyre grip (engine `08e8223a`, projet-alpha `df604ec2`, item
`tyre-friction-ignores-the-road-surface`): MSVC `/W4 /WX`, `BenchCarLowGrip`'s grip, and the lot's neutrality for the
older stations. Run by the Windows peer session, recorded here from its report and from its two run files, compared on
the Linux machine.

## Setup

- MSVC 19.44.35230, Ninja, `/W4 /WX`, fresh detached worktrees: Release and Debug.
- `collision-debug` from the Release build, the test switch set, `--window-less`, no validation layer, a scratch CEF
  cache, sound to a wave file; `tools/physics-bench.py --port 7780 --duration 90` started at "successfully loaded",
  which this machine logs about 1.4 s after the scene starts: the recording covers cycles 145 to 5545 (cycle 300 is
  covered); the wheels' `surfaceGrip`; the car metrics by the script shared with the other machines.
- The whole protocol run twice, to check Windows against itself.
- Baseline (second round): worktrees at the heads BEFORE the lot (projet-alpha `b9ae37f4`, engine `1d115dec`, the same
  base and submodule pins), Release, the same run with a scratch pipeline cache (cycles 141 to 5541, 52 stations).
- Control on Linux (run `2026-12-17-rtx-3070-ti-bench-late-recording-start`): a bench recording from cycle 151 is
  identical to the bit to one recording from 60; the late start here perturbs nothing.

## Results

- Build: Release and Debug EXIT 0, 943/943, 0 error, 0 warning, 0 LNK; baseline Release the same.
- Each run: exit 0 after `Core.shutdown()`, 0 VUID (no layer), one `[Error]` (no audio input device in the wave-file
  mode: expected); 53 stations sampled, none missing. Captures folder unchanged (4410 files before and after).
- Wheels: `BenchCarLowGrip` 4 × (True, 0.300000012); `BenchCarStraight` 4 × (True, 1).

| Station | v at cycle 300 | stop | braking | Linux (same heads) |
|---|---|---|---|---|
| `BenchCarStraight` | 17.5435 m/s | cycle 480 | 18.42 m | 17.547 m/s, cycle 458, 18.42 m |
| `BenchCarLowGrip` | 5.508 m/s | cycle 441 | 5.17 m | 5.508 m/s, cycle 441, 5.17 m |

- Windows against itself: the two runs identical to the bit on all 285935 common samples.
- Before / after the lot: the 52 common stations IDENTICAL to the bit (280592 samples: position, linear and angular
  velocity); `BenchCarStraight` 17.543544047849124 m/s, stop 480, 18.42127000683019 m on both sides.
- Against Linux (GCC), over the common cycles: 46 stations identical to the bit, 7 differ — `BenchCarStraight` from
  the first common cycle (145), `BenchSlopeBall` 185, `BenchMeshBullet` 188, `BenchGrooveBallA` 707, `BenchCarTurn` 2620,
  `BenchMeshBall` 3335, `BenchMeshUpBallTwo` 3402. The 7 differed already before the lot.

## Observations

- The lot is bit-neutral on Windows: the straight car's gap with Linux is older (engine physics doc 19 § Validated:
  17.54 on Windows against 17.55 on Linux in November).
- ⚠️ **x86-64 MSVC is NOT bit-identical to x86-64 GCC.** The Windows run of the physical material lot
  (`2026-12-17-rtx-3500-ada-physical-material-rolling-validation`) concluded "x86-64 against x86-64 may be exact" from
  the groove balls' sleep cycles and four decimals; the full series show 7 stations diverging, `BenchGrooveBallA` from
  cycle 707 although it sleeps at Linux's cycle. A cross-platform physics comparison is made on the outcome (rest pose,
  sleep cycle, a few decimals), never on the bits, on any pair of compilers. Likely causes, NOT verified: the C
  libraries' math functions (`sin`, `cos`, `atan2`, `exp` may differ by an ulp) or the compilers' expression ordering.
- The straight car rocks once at its stop (0.0010 m/s at cycle 458, 0.0113 at 465) before it sleeps at 480, like on
  macOS: "stop = first cycle under 1 mm/s" is fragile against such a rebound; the braking distance and the rest pose
  match Linux to the printed digits.

## References

- Linux runs `2026-12-17-rtx-3070-ti-tyre-grip-low-grip-slab`, `2026-12-17-rtx-3070-ti-bench-late-recording-start`; macOS run `2026-12-17-apple-m6-tyre-grip-validation`;
  engine physics docs 19 and 20 § The tyre grip; item `vehicle-rest-pose-differs-between-arm64-and-x86-64`.
