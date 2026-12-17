---
id: 2026-12-17-rtx-3500-ada-fp-contract-off-msvc-unchanged
title: MSVC is untouched by the cascade's -ffp-contract=off — the bench identical to the run before it
date: 2026-12-17
kind: validation
machines:
  - hardware: "Lenovo laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 (26H2)"
    driver: "Nvidia 32.0.15.9658 (log: 'GPU device #0 : Nvidia (4318), NVIDIA RTX 3500 Ada Generation Laptop GPU')"
build: Release
heads:
  projet-alpha: main@b180b227
  emeraude-engine: develop@c8e58c5c
  emeraude-base: develop@f9f20c5
idle: true
supersedes: []
tags: [physics, determinism, floating-point, fma, msvc, bench, collision-debug, peers, windows, cmake]
---

# MSVC is untouched by the cascade's -ffp-contract=off — the bench identical to the run before it

## Goal

emeraude-base `f9f20c5` put `-ffp-contract=off` in the GCC / Clang branches of `EMERAUDE_COMPILE_OPTIONS`; MSVC x64
without `/arch` has no FMA and should not change at all. Prove it: no flag on the command lines, the same physics as
before. Run by the Windows peer session, compared on the Linux machine.

## Setup

- Detached worktrees at the heads above, fresh Ninja trees, MSVC 19.44, `/W4 /WX`, Release and Debug.
- `collision-debug`, the test switch set (`--window-less`, `--disable-settings-autosave`, `--enable-log`,
  `--enable-remote-console=7780`, `--enable-mcp=17779`, `--set-vk-layers=`), scratch CEF cache and pipeline cache, sound
  to a wave file; `tools/physics-bench.py --port 7780 --duration 90`.
- Compared cycle by cycle with the same peer's tyre-grip round-1 run (`2026-12-17-rtx-3500-ada-tyre-grip-validation`,
  heads projet-alpha `df604ec2`, engine `08e8223a`, base `687e1b5`: same physics code, no flag) on every recorded field,
  and with the Linux reference `2026-12-17-rtx-3070-ti-tyre-grip-low-grip-slab`.

## Results

- Release: EXIT 0, 0 warnings, 0 errors, 943/943. Debug: the same.
- `ffp-contract` in the Release and Debug `build.ninja` and `compile_commands.json`: 0 (the Release `build.ninja` carries
  `/fp:precise` 704 times).
- Run: physics-bench started after "The scene 'collision-debug' successfully loaded" (6.1 s); bench exit 0, 53
  stations, none missing, 286200 samples, startCycle 140, endCycle 5540; application exit 0 after `Core.shutdown()`.
  0 VUID; one `[Error]`, the expected one: `[Error][AudioExternalInputService] There is no audio input device on the
  system!`
- Recording: 144291465 bytes, sha256 `862f183d…a54d`.
- Against round 1 (startCycle 145): all 53 stations identical on every field over the 285935 common samples.
- Against the Linux reference, position or linear velocity: the same 7 stations as before the flag (first differing
  cycle: BenchCarStraight 140 — the first common cycle —, BenchSlopeBall 185, BenchMeshBullet 188, BenchGrooveBallA 707,
  BenchCarTurn 2620, BenchMeshBall 3335, BenchMeshUpBallTwo 3402); 9 counting the angular velocity (BenchGrooveBallB,
  BenchCarLowGrip too).
- `BenchCarStraight` (v at cycle 300, stop cycle, braking distance): 17.543544047849124 m/s, 480, 18.42127000683019 m;
  `BenchCarLowGrip`: 5.508441743733156 m/s, 441, 5.174213634229776 m — the same values as rounds 1 and 2.

## Observations

- As expected, the flag never reaches MSVC and changes nothing there. The Windows drift from Linux (7 stations) is not
  contraction: the C runtime's math functions are the next suspect (item
  `vehicle-rest-pose-differs-between-arm64-and-x86-64`).
- The same day emeraude-base made the flag opt-in (`EMERAUDE_DISABLE_FP_CONTRACTION`, default Off); on MSVC the option
  adds nothing either way.

## References

- emeraude-base `docs/integration.md` § No floating-point contraction.
- Runs: `2026-12-17-rtx-3500-ada-tyre-grip-validation`, `2026-12-17-apple-m6-fp-contract-off-official-build-validation`,
  `2026-12-17-rtx-3070-ti-tyre-grip-low-grip-slab`.
