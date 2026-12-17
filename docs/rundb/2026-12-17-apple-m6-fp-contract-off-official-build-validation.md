---
id: 2026-12-17-apple-m6-fp-contract-off-official-build-validation
title: arm64 built with the cascade's own -ffp-contract=off reproduces the hand-flagged run to the bit
date: 2026-12-17
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6"
    os: "macOS 27.2.1"
    driver: "bundled MoltenVK (log: 'Name : Apple M6 / Driver : com.apple.AGXG18G 362.5.1')"
build: Release
heads:
  projet-alpha: main@b180b227
  emeraude-engine: develop@c8e58c5c
  emeraude-base: develop@f9f20c5
idle: true
supersedes: []
tags: [physics, determinism, floating-point, fma, arm64, bench, collision-debug, peers, macos, cmake]
---

# arm64 built with the cascade's own -ffp-contract=off reproduces the hand-flagged run to the bit

## Goal

emeraude-base `f9f20c5` put `-ffp-contract=off` in `EMERAUDE_COMPILE_OPTIONS` (Linux and macOS branches). Does the
official build carry it where it must, and does it reproduce the physics of the run made with the flag passed by hand
(`2026-12-17-apple-m6-fp-contract-off-bench`)? Run by the macOS peer session, compared on the Linux machine.

## Setup

- The peer's usual Release arm64 tree, reconfigured at the heads above, `CMAKE_CXX_FLAGS` and `CMAKE_C_FLAGS` empty.
  At these heads the flag is on whenever `EMERAUDE_ENABLE_FP_OPTIMIZATION` is Off (the default); emeraude-base made it
  an opt-in option the same day (see Observations): the downstream testbed turns it On, so its build carries the same
  flags either way.
- `collision-debug`, the test switch set, `--window-less`, no layer, sound to a wave file, scratch CEF cache and
  pipeline cache; `tools/physics-bench.py --port 7780 --duration 90` (cycles 60 to 5460).
- Compared cycle by cycle with the hand-flagged run and with the Linux reference
  `2026-12-17-rtx-3070-ti-tyre-grip-low-grip-slab` (RTX 3070 Ti machine, GCC).

## Results

- Configure EXIT 0; build EXIT 0, 720/720, 0 `error:`, 0 `warning:`.
- Flag coverage in `compile_commands.json`: 812 of 1050 TUs carry `-ffp-contract=off`: emeraude-base 162/162,
  emeraude-engine 513/513, the testbed 129/129, imgui 7/7, volk 1/1; not the CEF wrapper (0/213), glfw (0/21),
  googletest (0/4). Objective-C++: 23 of 25 `.mm` files carry it, the two without are CEF's
  `cef_scoped_library_loader_mac.mm` and `cef_scoped_sandbox_context_mac.mm`.
  `src/Physics/SoftStepSolver.cpp`: `… -O3 -fno-fast-math -ffp-contract=off -fdata-sections …`.
- Run: "Scene 'collision-debug' loaded !" after 2 s; bench exit 0, 53 stations, none missing; application exit 0 after
  `Core.shutdown()`. One `[Error]`, the expected one: `[Error][AudioExternalInputService] There is no audio input device
  on the system!`
- Recording: startCycle 60, endCycle 5460, 135147730 bytes, sha256 `cf036ffd…5d15`. It differs from the hand-flagged
  run's file (`75608a88…e848`, same size) only by the `recordingFile` path: every series is identical, all 53 stations,
  every cycle.
- Against the Linux reference: 13 stations differ on the position or the linear velocity (first differing cycle:
  BenchBulletPairA 60, BenchBulletPairB 60, BenchCarLowGrip 94, BenchMeshBullet 102, BenchCarTurn 103, DynTopCube 125,
  BenchBoxEdge 140, BenchSlopeBall 163, BenchTipCube 212, BenchGrooveBallA 308, BenchGrooveBallC 588, BenchMeshBall 2520,
  BenchMeshUpBallTwo 3401); 14 counting the angular velocity (BenchGrooveBallB too). `BenchCarStraight` is
  bit-identical to Linux.
- `BenchCarStraight` (v at cycle 300, stop cycle, braking distance): 17.546606935736595 m/s, 458, 18.423311002298274 m;
  `BenchCarLowGrip`: 5.5084817826694366 m/s, 441, 5.174381596279325 m — both equal to the hand-flagged run.

## Observations

- The official build and the hand-flagged one compute the same physics: the third-party code the hand flag also reached
  (prebuilt libraries aside) plays no part in it.
- The flag reaches every target that applies `${EMERAUDE_COMPILE_OPTIONS}`, a consumer's own targets included. That is
  why emeraude-base made it opt-in the same day (`EMERAUDE_DISABLE_FP_CONTRACTION`, default Off; owner: a downstream
  application must build exactly as before); the testbed turns it On.

## References

- emeraude-base `docs/integration.md` § No floating-point contraction.
- Runs: `2026-12-17-apple-m6-fp-contract-off-bench`, `2026-12-17-apple-m6-fp-contract-off-cpu-cost`,
  `2026-12-17-rtx-3070-ti-fp-contract-off-bench`, `2026-12-17-rtx-3070-ti-tyre-grip-low-grip-slab`.
- Item `docs/todo/vehicle-rest-pose-differs-between-arm64-and-x86-64.md`.
