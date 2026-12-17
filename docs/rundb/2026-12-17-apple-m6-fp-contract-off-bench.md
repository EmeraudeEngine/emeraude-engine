---
id: 2026-12-17-apple-m6-fp-contract-off-bench
title: arm64 without floating-point contraction — the bench drifts from x86-64 on 13 stations instead of 42
date: 2026-12-17
kind: ab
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
tags: [physics, determinism, floating-point, fma, arm64, bench, collision-debug, peers, macos]
---

# arm64 without floating-point contraction — the bench drifts from x86-64 on 13 stations instead of 42

## Goal

AppleClang contracts `a * b + c` into one fused multiply-add on arm64 by default (`-ffp-contract=on`); Linux GCC and
MSVC build for baseline x86-64 (no `-march`), which has no FMA instruction, so they never fuse (checked on the Linux
machine by compiling `return a * b + c;`: clang for arm64 → `fmadd`, for x86-64 → `mulss` + `addss`; GCC with FMA
available → `vfmadd`, across statements too). Is the contraction what drives the macOS physics away from Linux?
Run by the macOS peer session, compared on the Linux machine.

## Setup

- The same heads as the tyre-grip validation round (`2026-12-17-apple-m6-tyre-grip-validation`, contraction ON).
- A second Release tree configured with `-DCMAKE_CXX_FLAGS=-ffp-contract=off -DCMAKE_C_FLAGS=-ffp-contract=off`:
  942 of 947 TUs carry it (every engine and base source; the five not carrying it are glfw's Objective-C files). The
  prebuilt ext-deps libraries are not rebuilt (no physics there).
- `collision-debug`, the test switch set, `--window-less`, no layer, sound to a wave file;
  `tools/physics-bench.py --port 7780 --duration 90` (cycles 60 to 5460).
- Compared with the Linux reference `2026-12-17-rtx-3070-ti-tyre-grip-low-grip-slab` (RTX 3070 Ti machine, GCC) cycle by
  cycle, on the position and the linear and angular velocity.

## Results

- Build: EXIT 0, 0 error, 0 warning. Run: exit 0, one `[Error]` (no audio input device in the wave-file mode: expected).

| Against Linux (GCC, x86-64) | stations differing at the bit level (of 53) |
|---|---|
| macOS, contraction ON (the default) | 42, most from the first recorded cycles |
| macOS, `-ffp-contract=off` | 13 |
| Windows, MSVC (same heads) | 8 |

- `BenchCarStraight`: bit-identical to Linux over the 5400 cycles (17.546606935736595 m/s at cycle 300, stop 458,
  18.423 m; contraction ON: 17.600, 480, 18.537).
- The 13 still differing, first cycle: BulletPairA and B 60, LowGrip 94, MeshBullet 102, CarTurn 103, DynTopCube 125,
  BoxEdge 140, SlopeBall 156, TipCube 212, GrooveBallA 308, GrooveBallC 584, MeshBall 2520, MeshUpBallTwo 3401.
- `BenchGrooveBallA` rests at z 1.164 (Linux 1.485; contraction ON: −1.042).

## Observations

- The contraction is the main source of the arm64 drift: without it two thirds of the differing stations are gone.
- The remainder overlaps the MSVC list (SlopeBall, MeshBullet, MeshBall, MeshUpBallTwo, CarTurn, GrooveBallA): a cause
  shared by two different C libraries against glibc — likely the math functions (`sin`, `cos`, `atan2`, `exp`… may
  differ by an ulp per library), NOT verified.

## References

- Runs `2026-12-17-rtx-3070-ti-tyre-grip-low-grip-slab`, `2026-12-17-apple-m6-tyre-grip-validation`,
  `2026-12-17-rtx-3500-ada-tyre-grip-validation`, `2026-12-17-rtx-3070-ti-fp-contract-off-bench`; item
  `vehicle-rest-pose-differs-between-arm64-and-x86-64`; engine `docs/physics-overhaul.md` decision 3.
