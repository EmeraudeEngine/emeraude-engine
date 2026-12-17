---
id: 2026-12-17-rtx-3500-ada-world-box-walls-validation
title: The world box's walls as solver contacts, validated on Windows (RTX 3500 Ada Laptop, MSVC)
date: 2026-12-17
kind: validation
machines:
  - hardware: "Lenovo laptop, Intel Core i7-13850HX (20 cores, 28 threads), 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 (26H2)"
    driver: "GPU device #0 : Name : NVIDIA RTX 3500 Ada Generation Laptop GPU, DiscreteGPU; driver Nvidia 32.0.15.9658"
build: Release (and Debug for the build check)
heads:
  projet-alpha: main@6e6cec07
  emeraude-engine: develop@9513680a
  emeraude-base: develop@8caac8d
idle: true
supersedes: []
tags: [physics, sleep, boundary, world-box, half-space, continuous-collision, balls-of-steel, physics-bench, peer, windows, msvc]
---

# The world box's walls as solver contacts, validated on Windows (RTX 3500 Ada Laptop, MSVC)

## Goal

Verify engine 9513680a / base 8caac8d (the six walls of the world box as solver contacts and continuous-collision
obstacles) on Windows with MSVC: builds, base suite, the bounce of the three bullets of `collision-debug`, the
`balls-of-steel` census. Linux reference: run `2026-12-16-rtx-3070-ti-world-box-walls-sleep`; macOS: run
`2026-12-17-apple-m6-world-box-walls-validation`. Run by the Windows peer session, reported verbatim, recorded here by
the owning session.

## Setup

- MSVC 14.44, Ninja, `/W4 /WX`: Release, Debug and the base test target, from detached worktrees at the heads above.
- Base suite (Release).
- `collision-debug` with the test switch set (validation layer on, `--window-less`, other ports, a CEF cache of its
  own), then `tools/physics-bench.py --port 7780` (30 s) after "loaded".
- `balls-of-steel --demo-options balls=1000`, same switches without the validation layer (only the driver's implicit
  layers), sound to a wave file, census 240 s after "loaded" (`getNodePhysics` of every `ACTOR_\d+` node, parsed as
  JSON).

## Results

| Check | Result |
|---|---|
| Builds | Release 943/943, Debug 943/943, base tests 104/104: exit 0, 0 `warning C`, 0 `error` |
| Base suite | "100% tests passed out of 2946" (2952 registered, 6 disabled), 0 failed; the 4 `MathSpace3DContacts.*HalfSpace*` pass |
| `collision-debug` | loaded in 6.3 s; 0 `VUID-`; layer loaded (`Insert instance layer "VK_LAYER_KHRONOS_validation"`); 1 `[Error]` (no audio input device); exit 0 |
| `balls-of-steel` | loaded in 6.1 s; 0 `VUID-`; the same single `[Error]`; exit 0 |
| Captures folder | 4410 files before and after, identical lists |

`physics-bench`, the three bullets (x; v; ω):

| Station | 216 | 217 | 218 | 220 |
|---|---|---|---|---|
| BenchBulletBall | -99.5382462; (-40, 0, 0); 0 | -99.8950043; (12, 0, 0); 0 | -99.6950073; (12, 0, 0); 0 | -99.2950134; (12, 0, 0); 0 |
| BenchBulletBox | -99.5387497; (-40, 0, 0); 0 | -99.8950043; (12, 0, 0); 0 | -99.6950073; (12, 0, 0); 0 | -99.2950134; (12, 0, 0); 0 |
| BenchBulletTurnedBox | -99.5801697; (-40, 0, 0); 0 | -99.8535843; (12, 0, 0); 0 | -99.6535873; (12, 0, 0); 0 | -99.2535934; (12, 0, 0); 0 |

Identical to Linux and macOS to the printed digits.

Census at scene cycle 14549: 1001 `ACTOR_` nodes, the player left out; 1000 balls, 999 asleep, 1 awake:
`worldPosition` (-77.1877289, -28.2613811, 127.500366) against the +Z wall, `linearVelocity` (0.018125955,
-0.0150974058, -8.93e-07) (|v| 0.0236 m/s), `angularVelocity` (-0.0295999, -0.0355248, -0.21726276) (|ω| 0.222 rad/s,
about the wall's normal), `grounded` false.

## Observations

- The awake ball is the groove case of Linux again (a ball rolling down the groove between the +Z wall and a steep
  terrain slope, spinning about the wall's normal): engine item `ball-against-a-wall-keeps-spinning-and-never-sleeps`,
  reproduced on purpose by projet-alpha's `collision-debug` stations `BenchGrooveBallA/B/C`.
- The machine reset (Kernel-Power 41, a fatal WHEA event carrying Intel Crash Log records) about two minutes into a
  first census run; the re-run of the same step went through cleanly. The peer's reading is a platform hardware fault
  (corrected PCIe AER warnings on the GPU at every boot since 2026-11-29), not the engine's load; recorded as context.

## References

- Runs `2026-12-16-rtx-3070-ti-world-box-walls-sleep` (Linux A/B), `2026-12-17-apple-m6-world-box-walls-validation` (macOS).
- Item `ball-against-a-wall-keeps-spinning-and-never-sleeps`.
- Commits: emeraude-engine develop@9513680a, emeraude-base develop@8caac8d.
