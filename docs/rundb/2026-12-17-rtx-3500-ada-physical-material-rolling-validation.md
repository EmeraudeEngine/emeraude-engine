---
id: 2026-12-17-rtx-3500-ada-physical-material-rolling-validation
title: Windows validation of the physical material refactor and the rolling resistance — MSVC clean, the groove balls sleep at Linux's cycles
date: 2026-12-17
kind: validation
machines:
  - hardware: "Laptop, Intel Core i7-13850HX (20 cores, 28 threads), 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11"
    driver: "NVIDIA (log: 'NVIDIA RTX 3500 Ada Generation Laptop GPU')"
build: Release
heads:
  projet-alpha: main@4590e5e2
  emeraude-engine: develop@3f762c77
  emeraude-base: develop@687e1b5
idle: true
supersedes: []
tags: [physics, contact, physical-material, rolling-resistance, sleep, groove, census, balls-of-steel, peers, windows, determinism]
---

# Windows validation of the physical material refactor and the rolling resistance — MSVC clean, the groove balls sleep at Linux's cycles

## Goal

The Windows half of the peer validation of engine `3f762c77` / projet-alpha `4590e5e2`: MSVC on the removed / renamed
symbols and the Windows-only files, then the groove stations and the census against the Linux outcome. Run by the
Windows peer session, recorded here from its report.

## Setup

- Reconfigured (two engine sources renamed), MSVC 19.44.35230, Ninja, `/W4 /WX`, Release and Debug.
- `collision-debug`, Release, the test switch set, `--set-vk-layers=`, sound to a wave file;
  `tools/physics-bench.py --duration 90` (the recorder covered cycles 453 to 5853: it started after a 4.4 s load).
- `balls-of-steel balls=1000`, same switches; census through `getNodePhysics()` of every `ACTOR_` node (the player left
  out) at 90 s and 240 s.

## Results

- Release 235 / 235 and Debug 235 / 235, exit 0; 0 `warning C`, 0 error, 0 LNK, 0 CMake warning in the configure and
  build logs; nothing on `PhysicalMaterial.cpp` or `SoftStepSolver.cpp` (no C4305 / C4244). No `.windows.cpp` uses a
  removed symbol.

| Ball | first paused | final worldPosition | grounded | Linux (RTX 3070 Ti) |
|---|---|---|---|---|
| A (60°) | cycle 1258 | (99.3469, 0.4997, 1.4848) | yes | cycle 1258, (99.35, 0.5, 1.48) |
| B (75°) | the first recorded cycle (453; 60 to 452 not recorded) | (99.5062, 7.8458, 2.0114) | no (held) | cycle 60, (99.51, 7.85, 2.01) |
| C (85°) | cycle 943 | (99.4851, 0.4997, 24.5473) | yes | cycle 943, (99.49, 0.5, 24.55) |

No ball woke again after its first sleep.

- Census, 1000 balls: at 90 s (sceneCycle 5911) 1000 paused, 0 awake; at 240 s (sceneCycle 15735) 1000 paused,
  0 awake.
- Each run: exit 0, 0 VUID (no layer), one `[Error]` (no audio input device in the wave-file mode: expected). Captures
  folder unchanged.

## Observations

- Windows (MSVC, x86-64) reproduces Linux (GCC, x86-64) to the cycle and to four decimals on the three groove balls,
  ball A's long roll included. The macOS run (`2026-12-17-apple-m6-physical-material-rolling-validation`, AppleClang,
  arm64) sleeps ball A 55 cycles later and 2.5 m further down. The divergence follows the architecture, not the
  compiler family; the likely cause, NOT verified, is floating-point contraction (AppleClang contracts a · b + c into
  fused multiply-adds on arm64 by default; no `-ffp-contract` is set anywhere in the cascade). Point of attention for
  any cross-platform physics comparison: x86-64 against x86-64 may be exact, arm64 is not.

## References

- Linux runs `2026-12-17-rtx-3070-ti-groove-balls-rolling-resistance-and-light-angular-drag`,
  `2026-12-17-rtx-3070-ti-balls-of-steel-rolling-resistance-sleep`; macOS run
  `2026-12-17-apple-m6-physical-material-rolling-validation`; engine physics doc 20.
