---
id: 2026-12-17-rtx-3070-ti-fp-contract-off-bench
title: -ffp-contract=off in the cascade changes nothing on x86-64 — the bench bit-identical, the base suite green
date: 2026-12-17
kind: validation
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "'GA102 [GeForce RTX 3070 Ti]' (vendor 0x10de, device 0x2207, driver nvidia 620.70.10)"
build: Release
heads:
  projet-alpha: main@b180b227
  emeraude-engine: develop@97771d00
  emeraude-base: develop@687e1b58 + the uncommitted -ffp-contract=off in EMERAUDE_COMPILE_OPTIONS
idle: true
supersedes: []
tags: [physics, determinism, floating-point, fma, bench, collision-debug, build]
---

# -ffp-contract=off in the cascade changes nothing on x86-64 — the bench bit-identical, the base suite green

## Goal

The owner's decision (2026-12-17: the whole cascade builds with `-ffp-contract=off`, GCC and Clang): baseline x86-64
has no FMA, so the flag must change nothing on Linux. Prove it.

## Setup

- emeraude-base's `EMERAUDE_COMPILE_OPTIONS` (Linux and macOS branches): `-ffp-contract=off` unless
  `EMERAUDE_ENABLE_FP_OPTIMIZATION`. The Release tree reconfigured and rebuilt: the flag on 706 of 942 TUs (every
  base, engine and projet-alpha source; the 236 without it are CEF's wrapper and glfw's C sources).
- `collision-debug`, the test switch set, `--window-less`, no layer, sound to a wave file;
  `tools/physics-bench.py --port 7780 --duration 90`, compared with the reference run
  `2026-12-17-rtx-3070-ti-tyre-grip-low-grip-slab` (same physics code, built without the flag).
- The gate `commit` (base touched: the base suite in Release, sharded).

## Results

- Build EXIT 0, 0 error, 0 warning (GCC Release and clang).
- Bench: 53 stations, the 286200 samples IDENTICAL to the reference (every recorded field). Exit 0, one `[Error]`
  (no audio input device in the wave-file mode: expected).
- Base suite: 2951/2951 tests ran, 2947 passed, 0 failed, 4 skipped, 0 sanitizer report, 0 bad exit.

## Observations

- On x86-64 the flag is a no-op for the physics, as expected: the only fused code was arm64's.

## References

- Run `2026-12-17-apple-m6-fp-contract-off-bench`; emeraude-base `docs/integration.md` § 2.
