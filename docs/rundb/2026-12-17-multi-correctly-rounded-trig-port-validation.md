---
id: 2026-12-17-multi-correctly-rounded-trig-port-validation
title: With emeraude-base's correctly rounded trigonometry (CORE-MATH port) the physics bench is bit-identical on Linux, macOS and Windows
date: 2026-12-17
kind: validation
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB"
    os: "Debian 13, glibc 2.41, GCC 14"
    driver: "NVIDIA 620.70.10 (log: 'GA102 [GeForce RTX 3070 Ti]' (vendor 0x10de, device 0x2207, driver nvidia 620.70.10))"
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6"
    os: "macOS 27.2.1, Apple clang 21.0.0 (clang-2100.5.3.3)"
    driver: "bundled MoltenVK (log: 'Apple M6' (vendor 0x106b, device 0x0, driver com.apple.AGXG18G 362.5.1))"
  - hardware: "Laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11, MSVC 19.44.35230, static UCRT"
    driver: "Nvidia 32.0.15.9658 (log: 'GPU device #0 : Nvidia (4318), NVIDIA RTX 3500 Ada Generation Laptop GPU')"
build: Release
heads:
  projet-alpha: main@ef43119e (+ the option renamed, not committed at the time of the run)
  emeraude-engine: develop@00b55d2e (+ the physics sites through the Math wrappers, not committed at the time of the run)
  emeraude-base: develop@d4cb3f0 (+ Math/CorrectlyRounded.hpp, the wrappers, the option, not committed at the time of the run)
idle: true
supersedes: []
tags: [physics, determinism, floating-point, libm, core-math, arm64, msvc, bench, collision-debug, peers]
---

# With emeraude-base's correctly rounded trigonometry the physics bench is bit-identical on Linux, macOS and Windows

## Goal

The previous run (`2026-12-17-multi-libm-float-trig-cross-os-drift`) proved the residual cross-OS drift was the C
libraries' float `sin` / `cos` / `tan` / `atan2`, with an experiment that called them through double. The owner chose
the lasting fix (2026-12-17): port CORE-MATH's correctly rounded `sinf` / `cosf` / `tanf` / `atan2f` into emeraude-base
(`Math/CorrectlyRounded.hpp`, source-tree doc 32), route the physics through `Math::sine()` / `cosine()` / `tangent()` /
`arcTangent2()` under the opt-in option renamed `EMERAUDE_PORTABLE_FLOATING_POINT` (it also keeps `-ffp-contract=off`),
prove it by golden values and an exhaustive comparison. Does the port give the same bits on the three OS, in the
functions and in the physics, and what does it cost?

## Setup

- The same three patches on each machine, applied to detached worktrees of the heads above (sha256 checked on every
  machine): base, engine, projet-alpha. projet-alpha sets `EMERAUDE_PORTABLE_FLOATING_POINT` ON: the flag
  `-ffp-contract=off` on GCC / Clang and the define on all three (Linux 705 of 942 compile commands carry the define,
  macOS 712 of 947, Windows 703 of 938: every engine and testbed source; volk.c, a C file, takes the options only).
- Exhaustive comparison, Linux only: the port against the ORIGINAL C code (CORE-MATH commit bc3d0280, GCC 14 `-O2`).
- Port hash, three OS: FNV-1a of the port's results over every float (`sin`, `cos`, `tan`) and over 2^30 pseudo-random
  `atan2` pairs, every NaN folded into one value (Linux GCC 14 `-O2`, macOS clang++ `-O2`, Windows `cl /O2`).
- Base suite: a standalone base tree, Release, `-DEMERAUDE_ENABLE_TESTS=On -DEMERAUDE_PORTABLE_FLOATING_POINT=On`.
- Micro-benchmark: 2^22 calls per function on the physics' ranges (angles in ±3.2 rad, atan2 arguments in ±10), the
  best of 7 passes, one thread; the C library against the port.
- Physics bench: the testbed's `collision-debug` demo, `--window-less`, test ports, `--set-vk-layers=` (no layer),
  settings never written, sound to a wave file, `tools/physics-bench.py --duration 90`; compared per station, per cycle,
  per field. Captures folder listed before and after on each machine: unchanged.

## Results

**Exhaustive (Linux)**: `sin`, `cos`, `tan` on all 2^32 floats: 0 mismatch with the original. `atan2`: the 4 781
hard cases of `atan2f.wc` (four signs, both orders), an 869 × 869 grid of specials and powers of two, and 2^34 random
pairs (uniform bits, near-equal magnitudes, magnitudes 2^20 to 2^30 apart): 17 180 662 593 pairs, 0 mismatch (4 min 33 s
on 32 threads). The port built by Clang `-O2 -march=native -ffp-contract=on` (54 FMA instructions in the binary): still
0 mismatch on all 2^32 floats.

**Port hash** — the same on the three OS:

```
sin   dd3f6e2118c9dc7d
cos   bed9d62cf33045e5
tan   09e2af26c30f17ef
atan2 bad8536ae34f9077
```

**Base suite** (the new `MathCorrectlyRounded.*` 6/6 on each):

| Machine | Ran | Passed | Skipped (platform) | Failed |
|---|---|---|---|---|
| Linux (GCC) | 2957 | 2953 | 4 | 0 |
| macOS (AppleClang) | 2955 | 2948 | 7 | 0 |
| Windows (MSVC) | 2952 | 2946 | 6 | 0 |

The same suite with the option Off on Linux: 2957 / 2953 / 4 (the wrappers then call the standard library).

**Micro-benchmark** (ns per call, C library / port):

| Function | Linux i9-14900K, glibc 2.41 | macOS Apple M6, Apple libm (2 passes) | Windows i7-13850HX, static UCRT (3 passes) |
|---|---|---|---|
| sin | 4.89 / 2.58 | 3.88-4.04 / 2.41-2.44 | 6.28-7.54 / 2.77-3.38 |
| cos | 4.93 / 2.59 | 4.17-4.25 / 2.48-2.51 | 6.41-7.49 / 2.80-3.06 |
| tan | 3.75 / 3.41 | 4.16-4.29 / 2.15-2.18 | 6.06-6.71 / 3.62-4.00 |
| atan2 | 6.15 / 4.97 | 4.44-4.55 / 2.23-2.25 | 14.36-14.61 / 6.01-6.47 |

The port is faster than the C library everywhere (1.1 to 2.4 times): it is inline, the library is a call.

**Physics bench** — every station, every cycle, every field:

| Pair | Stations | Differ |
|---|---|---|
| Linux port vs macOS port | 53 | 0 |
| Linux port vs Windows port | 53 | 0 |
| macOS port vs Windows port | 53 | 0 |
| each port run vs the same machine's through-double experiment (v2) | 53 | 0 |

`BenchCarStraight` on the three: speed at cycle 300 17.546606935736595 m/s, stopped at cycle 458, braking distance
18.423311002298274 m. `BenchCarLowGrip` (Windows' report): 5.508441743733156 / 441 / 5.174213634229776. Each run: 0
`VUID-`, one `[Error]` (no audio input device in the wave mode, expected). Files: Linux 135 145 012 bytes, sha256
2257cca8…bc58; macOS 135 145 032 bytes, sha256 879a3401…3d1; Windows 144 280 769 bytes, sha256 49df120c…98e5e
(recording paths differ; Windows starts at cycle 142, its first recorded cycle, as before).

**Gate** (`gate.py commit` on the worktree): GCC Release and clang 0 error 0 warning, base suite 2957/2957, clang-tidy 0
on the changed lines (6 TUs), cppcheck 0 (6 TUs), include-what-you-use 0 (two includes added to the new test at the
first run). MSVC (Windows peer): 0 warning on 706 targets (no C4127 / C4305 / C4244 in the new header).

## Observations

- The fix is complete for the bench: with the option, nothing parts any more between GCC/glibc x86-64, AppleClang
  arm64 and MSVC x64. The four functions were the whole residual drift after the contraction.
- Correct rounding makes the result independent of the compiler's FMA contraction, as CORE-MATH states: the contraction
  half of the option is still needed for the rest of the physics, not for these functions.
- No performance cost: the opposite. MSVC's `atan2f` is the slowest of the three libraries (14.5 ns).
- What the bench does not cover: `acos`, `asin`, `exp`, `pow` (no port; the step's `pow` / `exp` did not part), and a
  scene the bench does not reach — the rest-pose item asks for the testbed car's pose on the three machines.

## References

- emeraude-base source-tree doc 32, `docs/integration.md` § Portable floating point, `test_MathCorrectlyRounded.cpp`.
- `docs/physics-overhaul.md` decision 3, `docs/physics-system.md` § Key Implementation Details,
  `docs/subsystems/physics/19-wheeled-vehicle.md` § Determinism, item `vehicle-rest-pose-differs-between-arm64-and-x86-64`.
- Earlier runs: `2026-12-17-multi-libm-float-trig-cross-os-drift`, `2026-12-17-apple-m6-fp-contract-off-bench`,
  `2026-12-17-rtx-3500-ada-fp-contract-off-msvc-unchanged`.
