---
id: 2026-12-17-rtx-3070-ti-groove-balls-rolling-resistance-and-light-angular-drag
title: Groove balls with the rolling resistance 0.05 and an angular drag of 0.01 — all three sleep (A/B)
date: 2026-12-17
kind: ab
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "NVIDIA 620.70.10 (log: 'GA102 [GeForce RTX 3070 Ti]', driver nvidia 620.70.10)"
build: Release
heads:
  projet-alpha: main@531c99a4 (+ the uncommitted contact refactor; Actor::Ball and the groove balls at rolling resistance 0.05 and angular drag 0.01)
  emeraude-engine: develop@b1c1f060 (+ the uncommitted contact refactor and rolling resistance)
  emeraude-base: develop@687e1b5
idle: false
supersedes: []
tags: [physics, rolling-resistance, angular-drag, sleep, groove, physics-bench, collision-debug]
---

# Groove balls with the rolling resistance 0.05 and an angular drag of 0.01 — all three sleep (A/B)

## Goal

Owner decision (2026-12-17, after run `2026-12-17-rtx-3070-ti-groove-ball-angular-drag-probe`): the angular drag of
`Actor::Ball` and of the groove balls goes from 0.5 to 0.01, the rolling resistance 0.05 stays, no torsion. Do the
three groove balls come to rest or leave the slope, and do the 49 other stations stay identical to the cycle?

## Setup

Same as run `2026-12-17-rtx-3070-ti-rolling-resistance-groove-balls`: one launch, `collision-debug`, the test switch
set, `--window-less`, `--set-vk-layers=`, sound into a wave file; `tools/physics-bench.py --port 7780 --duration 90`
(cycles 60 to 5459), compared with that run (angular drag 0.5) at the 3600 common cycles. Build 0 error, 0 warning.
Not idle (other sessions unknown); the comparison is per cycle.

## Results

52 stations: **49 identical to the cycle**; the three groove balls diverge (from cycle 62, 62, 204).

| Ball (slope) | Angular drag 0.5 | Angular drag 0.01 |
|---|---|---|
| A (60°) | awake to the end, constant 0.0120 m/s | rolls down the groove (0.75 to 0.78 m/s from cycle 360, ω 5.4 to 5.6 rad/s), reaches the ground at cycle 796, **asleep at cycle 1258** on the ground (x 99.35, z 1.48) |
| B (75°) | asleep from cycle 60 | asleep from cycle 60 (the same position: y 7.85) |
| C (85°) | asleep on the ground at cycle 793 | asleep on the ground at cycle 943 (z 24.55) |

One `[Error]` in the log (no audio input device in the wave-file mode: expected). Captures folder unchanged.

## Observations

- The behaviour the station asks for ("come to rest or leave the slope's low end, never stay awake in place") holds
  for the three balls: B is held by the rolling resistance on its 75° wedge, A and C leave the slope and sleep on the
  ground. Ball A's speed in the groove (≈ 0.77 m/s) is still bounded by the angular drag (rate −ln(0.99) × 60 = 0.6 /s).
- B is held where A rolls: the steeper wedge raises the normal loads (the wedge effect), hence the rolling
  resistance's bound μr · r · ΣN, while the drive along the 20° groove is the same.

## References

- Runs `2026-12-17-rtx-3070-ti-rolling-resistance-groove-balls`, `…-torsion-probe-groove-balls`,
  `…-groove-ball-angular-drag-probe`; engine item `docs/todo/ball-against-a-wall-keeps-spinning-and-never-sleeps.md`.
