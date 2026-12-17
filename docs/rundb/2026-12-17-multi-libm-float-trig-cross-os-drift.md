---
id: 2026-12-17-multi-libm-float-trig-cross-os-drift
title: The residual cross-OS physics drift is the C library's float trigonometry — through double, the three OS are bit-identical
date: 2026-12-17
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB"
    os: "Debian 13, glibc 2.41"
    driver: "NVIDIA 620.70.10 (log: 'GA102 [GeForce RTX 3070 Ti]' … driver nvidia 620.70.10)"
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6"
    os: "macOS 27.2.1, Apple clang 21.0.0 (clang-2100.5.3.3)"
    driver: "bundled MoltenVK (log: 'Apple M6' … driver com.apple.AGXG18G 362.5.1)"
  - hardware: "Laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11, MSVC 19.44.35230, static UCRT (Windows SDK 10.0.28000.0)"
    driver: "Nvidia 32.0.15.9658 (log: 'GPU device #0 : Nvidia (4318), NVIDIA RTX 3500 Ada Generation Laptop GPU')"
build: Release
heads:
  projet-alpha: main@ef43119e
  emeraude-engine: develop@00b55d2e (+ an experimental patch, not committed)
  emeraude-base: develop@d4cb3f0 (+ an experimental patch, not committed)
idle: true
supersedes: []
tags: [physics, determinism, floating-point, libm, arm64, msvc, bench, collision-debug, peers]
---

# The residual cross-OS physics drift is the C library's float trigonometry — through double, the three OS are bit-identical

## Goal

With floating-point contraction off (`EMERAUDE_DISABLE_FP_CONTRACTION` On in the downstream testbed), the physics bench
still differed from Linux (GCC, glibc) on 13 stations on arm64 (AppleClang) and 7 on Windows (MSVC). Is the C library's
math the whole cause?

## Setup

1. **A probe of the libraries**, standalone, the same source on the three machines (`-O2 -ffp-contract=off`, MSVC
   `/O2 /fp:precise`): for every float of a range, `sinf`, `cosf` (`[2^-24, 4)`), `tanf` (`[2^-24, 1.5)`), `acosf`
   (`[2^-24, 1)`), `expf` (`[2^-24, 8)`) and `atan2f(y, x)` (y over `[2^-20, 64)`, x ∈ {0.37, 1, 3.3, 17.5}) through a
   volatile function pointer (the scalar call); each result compared with `(float) f((double) x)` and hashed
   (FNV-1a 64 over the bits).
2. **Where the bench parts**: for each station of the contraction-off runs (`2026-12-17-apple-m6-fp-contract-off-official-build-validation`,
   `2026-12-17-rtx-3500-ada-fp-contract-off-msvc-unchanged`, the Linux reference `2026-12-17-rtx-3070-ti-tyre-grip-low-grip-slab`),
   the first cycle where a field differs, and which field.
3. **The experiment**: detached worktrees at the heads above, every float trigonometric call on the physics path routed
   through double and rounded back (`static_cast< float >(std::sin(static_cast< double >(x)))`), in two versions:
   - v1 (the solver): `Quaternion::setFromScaledAxis()` (sin, cos), the wheels' slip angle in `SoftStepSolver.cpp`
     (two `atan2`), the steering in `Vehicle.cpp` (`tan`, `atan2`), `rotatedAbout()` (sin, cos) and the slope limit
     (cos) in `Scene.physics.cpp`;
   - v2 = v1 + the write-back to the node: `Quaternion::toAngleAxis()` (`atan2`) and the four `Matrix` rotations
     (`rotationX/Y/Z`, `rotation(angle, axis)`: sin, cos) that `CartesianFrame::rotate()` builds.
   Release builds (Linux 706 TUs with `-ffp-contract=off`, macOS 713 of 947, Windows none: MSVC), `collision-debug`, the
   test switch set, `--window-less`, no layer, scratch caches, sound to a wave file, `tools/physics-bench.py --port 7780
   --duration 90`; 0 VUID and the one expected `[Error]` (no audio input device) on each run.

## Results

**The probe** — values that differ from the reference, and whether two libraries give the same bits:

| Function | glibc 2.41 | Apple libm (macOS 27.2.1) | MSVC static UCRT | Same bits on two OS? |
|---|---|---|---|---|
| sinf | 977906 | 1000029 | 53250 | no (three hashes) |
| cosf | 366583 | 373088 | 57581 | no |
| tanf | 0 | 823000 | 6073 | no |
| acosf | 1 | 355305 | 201978 | no |
| expf | 55798 | 670330 | 7592 | no |
| atan2f(y, 0.37 / 1 / 3.3 / 17.5) | 0 / 1 / 0 / 1 | 5.6 to 5.9 M each | 239369 / 730 / 221526 / 287448 | no |

Out of about 2.1 × 10^8 values per row. glibc's `tanf`, `acosf` and `atan2f` are correctly rounded (the 1s are the
reference's own double rounding); none of the three libraries is for `sinf` and `cosf`, and they differ in the small
angles the physics uses (`[2^-12, 2^-3)`, a half angle ω·dt/2). The macOS run took 8.2 s, Windows 21.4 s, Linux 21 s.

**Where the contraction-off bench parts**: on most stations the FIRST field to differ is the orientation (`worldUpward` /
`worldBackward`) while the position and the velocities are still bit-identical — arm64: BoxEdge, GrooveBall A/B/C,
MeshBullet, SlopeBall, TipCube; Windows: GrooveBall A/B, MeshBullet, MeshBall, SlopeBall.

**The experiment** — stations differing over the common cycles, every field:

| Pair | Contraction off only | + v1 (solver) | + v2 (solver and write-back) |
|---|---|---|---|
| arm64 vs Linux | 14 | 11 | **0** |
| Windows vs Linux | 9 | 5 | **0** |
| arm64 vs Windows | — | 10 | **0** |

Recordings (sha256): Linux v1 `run-libm` 135139955 bytes, v2 `run-libm2` 135145012 bytes; arm64 v1 `c5b423bf…c903`,
v2 `0647e539…176e`; Windows v1 `4287dd85…8452`, v2 `7c7a78a6…4b02d`. Start cycles: Linux and arm64 60, Windows 141
(compared from 141). `BenchCarStraight` on the three OS with v2: v at cycle 300 17.546606935736595 m/s, stop at cycle
458, braking 18.423311002298274 m (Windows was 17.543544047849124 / 480 / 18.42127000683019 without the patch).

Effect of each version on one OS: Linux v1 changed 2 stations against its own reference, v2 5 (exactly the stations
where unpatched Windows parted from Linux on its non-vehicle stations); Windows v1 to v2 changed nothing (MSVC already
rounded those write-back calls correctly in this run); arm64 v1 to v2 changed 10.

## Observations

- With contraction off, the C library's float trigonometry is the WHOLE remaining cross-OS drift of this bench: once
  the physics' float sin / cos / tan / atan2 are correctly rounded (through double), the three OS compute the same
  physics to the bit over 5400 cycles and 53 stations.
- Two paths call the library every substep or every cycle: the solver (the orientation integration, the wheels) and
  the write-back of the solver's rotation to the node (`toAngleAxis()` then `CartesianFrame::rotate()` →
  `Matrix::rotation()`). The second is not physics code: it is emeraude-base's general math.
- Going through double makes a float function correctly rounded except when the double result itself is off and the true
  value lies within it of a float rounding boundary (about 2^-29 per call with a library accurate to one double ulp):
  rare, not impossible over a long session. A correctly rounded float implementation would make it certain.
- Contraction must stay off for the identity: the experiment ran with `-ffp-contract=off` on GCC / Clang.

## References

- Item `docs/todo/vehicle-rest-pose-differs-between-arm64-and-x86-64.md`.
- emeraude-base `docs/integration.md` § No floating-point contraction.
- Runs: `2026-12-17-apple-m6-fp-contract-off-official-build-validation`, `2026-12-17-rtx-3500-ada-fp-contract-off-msvc-unchanged`,
  `2026-12-17-rtx-3070-ti-fp-contract-off-bench`, `2026-12-17-rtx-3070-ti-tyre-grip-low-grip-slab`.
