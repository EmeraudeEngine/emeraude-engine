---
id: 2026-12-17-apple-m6-physical-material-rolling-validation
title: macOS validation of the physical material refactor and the rolling resistance — builds clean, the groove balls sleep, 0 of 1000 awake
date: 2026-12-17
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6"
    os: "macOS 27.2.1"
    driver: "bundled MoltenVK (log: 'Apple M6' (vendor 0x106b, device 0x0, driver com.apple.AGXG18G 362.5.1))"
build: Release
heads:
  projet-alpha: main@4590e5e2
  emeraude-engine: develop@3f762c77
  emeraude-base: develop@687e1b5
idle: true
supersedes: []
tags: [physics, contact, physical-material, rolling-resistance, sleep, groove, census, balls-of-steel, peers, macos]
---

# macOS validation of the physical material refactor and the rolling resistance — builds clean, the groove balls sleep, 0 of 1000 awake

## Goal

The macOS half of the peer validation of engine `3f762c77` / projet-alpha `4590e5e2` (items
`physical-material-carries-the-contact`, `ball-against-a-wall-keeps-spinning-and-never-sleeps`): do the macOS-only
files still compile after the removed / renamed symbols, and do the groove stations and the census reach the Linux
outcome? Run by the macOS peer session, recorded here from its report.

## Setup

- Reconfigured (two engine sources renamed), whole cascade Release; `clang++ -fsyntax-only -Wdocumentation -Werror`
  (flags from the compile database) on `src/Physics/PhysicalMaterial.cpp`, `src/Physics/SoftStepSolver.cpp`,
  `src/Scenes/Scene.physics.cpp`, `src/Scenes/AbstractEntity.cpp`.
- `collision-debug` with the test switch set and a scratch CEF cache, the validation layer ON (proven loaded);
  `tools/physics-bench.py --port 7780 --duration 90`.
- `balls-of-steel balls=1000`, no layer, sound to a wave file; no `systemd-run` on macOS, so no hard memory cap: the
  RSS sampled every 5 s instead. Census through `getNodePhysics()` on every `ACTOR_` node at 90 s and 240 s.

## Results

- Build: 239 / 239 steps, exit 0, 0 error, 0 warning, the two `.mm` TUs included. No `.mm` / `.mac.cpp` / `.mac.hpp`
  uses a removed or renamed symbol.
- `-Wdocumentation -Werror`: exit 0 on the four TUs, no diagnostic.
- `physics-bench`: startCycle 60, endCycle 5460, missingStations []; 0 VUID.

| Ball | first paused | final worldPosition | grounded | Linux (RTX 3070 Ti) |
|---|---|---|---|---|
| A (60°) | cycle 1313, never re-woken | [99.4900589, 0.49972403, −1.04230034] | Ground | cycle 1258, (99.35, 0.5, 1.48) |
| B (75°) | cycle 60, never re-woken | [99.5062408, 7.84581995, 2.01138496] | no | cycle 60, (99.51, 7.85, 2.01) |
| C (85°) | cycle 943, never re-woken | [99.4851456, 0.49972403, 24.5473213] | Ground | cycle 943, (99.49, 0.5, 24.55) |

- Census, 1000 balls: at 90 s (sceneCycle 5422) 1001 nodes, 1000 paused, 1 awake — the player (its character block,
  flying, at [0, 11.654, 0], v 0); 0 balls awake, 0 at a wall. At 240 s (sceneCycle 15103): the same, 0 of 1000 awake.
  Peak RSS 0.77 GB, system-wide free memory at least 72 %.
- One `[Error]` per run (`[AudioExternalInputService] There is no audio input device on the system!`, wave-file mode:
  expected); exit 0 after `Core.shutdown()`. Captures folder unchanged.

## Observations

- The outcome matches Linux (all three asleep, A and C on the ground, B held). B and C match Linux's numbers; C sleeps
  at the same cycle.
- Point of attention: ball A, a long roll (≈ 1200 cycles down a 10 m groove), sleeps 55 cycles later and 2.5 m further
  down than on Linux — the cross-platform float divergence the soft solver amplifies on a long chaotic roll. The
  acceptance (cross-OS bit identity not required) holds; a station whose exact position matters must not be a long roll.

## References

- Linux runs `2026-12-17-rtx-3070-ti-groove-balls-rolling-resistance-and-light-angular-drag`,
  `2026-12-17-rtx-3070-ti-balls-of-steel-rolling-resistance-sleep`; engine physics doc 20.
