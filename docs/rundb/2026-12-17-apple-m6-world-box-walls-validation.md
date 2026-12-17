---
id: 2026-12-17-apple-m6-world-box-walls-validation
title: The world box's walls as solver contacts, validated on macOS (Apple M6, MoltenVK)
date: 2026-12-17
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores (2 Super, 4 Performance, 6 Efficiency), 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.2.1"
    driver: "Graphics adapters (operating system): 1 | 'Apple M6' (vendor 0x106b, device 0x0, driver com.apple.AGXG18G 362.5.1), bundled MoltenVK ICD"
build: Release
heads:
  projet-alpha: main@6e6cec0
  emeraude-engine: develop@9513680a
  emeraude-base: develop@8caac8d
idle: true
supersedes: []
tags: [physics, sleep, boundary, world-box, half-space, continuous-collision, balls-of-steel, physics-bench, peer, macos]
---

# The world box's walls as solver contacts, validated on macOS (Apple M6, MoltenVK)

## Goal

Verify engine 9513680a / base 8caac8d (the six walls of the world box as solver contacts and continuous-collision
obstacles) on macOS: builds, base suite, the bounce of the three bullets of `collision-debug`, the `balls-of-steel`
census. Linux reference: run `2026-12-16-rtx-3070-ti-world-box-walls-sleep`. Run by the macOS peer session, reported
verbatim, recorded here by the owning session.

## Setup

- `.claude-build-release` reconfigured, whole cascade built.
- `clang++ -fsyntax-only -Wdocumentation -Werror` (flags from `compile_commands.json`) on `src/Physics/NarrowPhase.cpp`
  and `src/Scenes/Scene.physics.cpp`.
- Base suite (Release); the test list compared against a binary built at e2597dc.
- `collision-debug` with the test switch set (validation layer on, `--window-less`, other ports, a CEF cache of its
  own, no settings copy), then `tools/physics-bench.py --port 7780` right after "loaded".
- `balls-of-steel --demo-options balls=1000`, same switches without the layer, sound to a wave file, census 240 s after
  "loaded" (`getNodePhysics` of every `ACTOR_\d+` node).

## Results

| Check | Result |
|---|---|
| Build | EXIT 0, 0 error, 0 warning |
| `-Wdocumentation -Werror` | both TUs EXIT 0, no diagnostic |
| Base suite | 2955 listed (2951 + the 4 `MathSpace3DContacts.*HalfSpace*`); "2949 tests from 165 test suites ran", 2942 passed, 7 skipped, 6 disabled, 0 failed, EXIT 0 |
| `collision-debug` | 0 `VUID-`; layer loaded ("Insert instance layer "VK_LAYER_KHRONOS_validation""); 1 `[Error]` (no audio input device, the wave writer); exit 0 |
| `balls-of-steel` | 0 `VUID-`, the same single `[Error]`, exit 0 |
| Captures folder | nothing added, nothing removed |

`physics-bench` (startCycle 60, 1800 samples per station, no missing station), the three bullets:

| Station | Cycle | x | v | ω |
|---|---|---|---|---|
| BenchBulletBall | 216 | -99.5382462 | (-40, 0, 0) | 0 |
| BenchBulletBall | 217 | -99.8950043 | (12, 0, 0) | 0 |
| BenchBulletBall | 218 | -99.6950073 | (12, 0, 0) | 0 |
| BenchBulletBall | 220 | -99.2950134 | (12, 0, 0) | 0 |
| BenchBulletBox | 216 | -99.5387497 | (-40, 0, 0) | 0 |
| BenchBulletBox | 217 | -99.8950043 | (12, 0, 0) | 0 |
| BenchBulletBox | 218 | -99.6950073 | (12, 0, 0) | 0 |
| BenchBulletBox | 220 | -99.2950134 | (12, 0, 0) | 0 |
| BenchBulletTurnedBox | 216 | -99.5801697 | (-40, 0, 0) | 0 |
| BenchBulletTurnedBox | 217 | -99.8535843 | (12, 0, 0) | 0 |
| BenchBulletTurnedBox | 218 | -99.6535873 | (12, 0, 0) | 0 |
| BenchBulletTurnedBox | 220 | -99.2535934 | (12, 0, 0) | 0 |

Identical to Linux to the printed digits: the bounce at cycle 217, no spin.

Census at scene cycle 15089 (≈ 251 s of physics at 60 Hz, no throttling): 1001 `ACTOR_` nodes, 1000 asleep
(`simulationPaused` true), 1 awake — the player (`worldPosition` (0, 11.654, 0), zero velocities, `flying` true), not a
ball. Every ball asleep, none at a wall.

## Observations

- Linux kept one ball awake in a groove between a wall and a steep slope (spinning about the wall's normal); macOS has
  none. The pile is chaotic: compiler and CPU floating-point differences diverge it long before 240 s, so the groove
  case did not form. Its absence here proves nothing about its cause: engine item
  `ball-against-a-wall-keeps-spinning-and-never-sleeps`.
- The deterministic part (the bench's isolated stations) matches Linux to the printed digits.

## References

- Run `2026-12-16-rtx-3070-ti-world-box-walls-sleep` (Linux, the A/B).
- Item `physics-body-pinned-on-the-boundary-never-sleeps`, item `ball-against-a-wall-keeps-spinning-and-never-sleeps`.
- Commits: emeraude-engine develop@9513680a, emeraude-base develop@8caac8d.
