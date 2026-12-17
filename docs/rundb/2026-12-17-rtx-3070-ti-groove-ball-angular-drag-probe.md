---
id: 2026-12-17-rtx-3070-ti-groove-ball-angular-drag-probe
title: Groove balls at angular drag 0.05 instead of 0.5 — the creep is the angular drag's terminal speed (probe)
date: 2026-12-17
kind: ab
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "NVIDIA 620.70.10 (log: 'GA102 [GeForce RTX 3070 Ti]', driver nvidia 620.70.10)"
build: Release
heads:
  projet-alpha: main@531c99a4 (+ the uncommitted contact refactor and the groove balls' 0.05 rolling resistance; + the PROBE below, removed after the run)
  emeraude-engine: develop@b1c1f060 (+ the uncommitted contact refactor and rolling resistance; no torsion)
  emeraude-base: develop@687e1b5
idle: false
supersedes: []
tags: [physics, rolling-resistance, angular-drag, probe, sleep, groove, physics-bench, collision-debug]
---

# Groove balls at angular drag 0.05 instead of 0.5 — the creep is the angular drag's terminal speed (probe)

## Goal

Runs `2026-12-17-rtx-3070-ti-rolling-resistance-groove-balls` and `2026-12-17-rtx-3070-ti-torsion-probe-groove-balls`
left a question: is ball A's constant creep (60° slope) a missing torsional friction, or the terminal speed of its
angular drag? The probe changes ONE value in projet-alpha's `collision-debug`: the groove balls' angular drag 0.5 →
0.05 (rolling resistance 0.05 kept, no torsion). Removed after the run.

## Setup

Same as the rolling run: one launch, `collision-debug`, the test switch set, `--window-less`, `--set-vk-layers=`, sound
into a wave file, `tools/physics-bench.py --port 7780 --duration 60`, compared with the rolling run. Build 0 error,
0 warning. Load average 10-13 (not idle; the comparison is per cycle).

## Results

52 stations: **49 identical to the cycle** to the rolling run, the three groove balls diverge.

| Ball (slope) | Angular drag 0.5 (rolling run) | Angular drag 0.05 (probe) |
|---|---|---|
| A (60°) | constant \|v\| 0.0120 m/s, \|ω\| 0.087 rad/s, awake | constant \|v\| 0.144 m/s, \|ω\| 1.04 rad/s from cycle 360; rolls down the groove (y 6.09 → 0.64, z −12.6 → −3.7 at cycle 3660), awake, on its way off the slope |
| B (75°) | asleep from cycle 60 | asleep from cycle 60 (the same position) |
| C (85°) | asleep on the ground at cycle 793 | asleep on the ground at cycle 783 |

One `[Error]` in the log (no audio input device in the wave-file mode: expected). Captures folder unchanged.

## Observations

- The angular drag is applied PER CYCLE: `ω ← ω · (1 − c)` at 60 Hz (`Physics::getAngularDragFactor()`, called by
  `MovableTrait`), a viscous rate of −ln(1 − c) × 60: **41.6 /s for c = 0.5**, 3.1 /s for c = 0.05. The ratio of the
  two rates (13.5) is the ratio of ball A's speeds (12, the rolling resistance's constant part aside): its creep IS the
  angular drag's terminal speed. Ball A rolls about the line through its two contacts (the item's v / ω ≈ r · sin
  15°); in a 30° groove that line lies near both normals, which is why the earlier decomposition saw a "spin about the
  normal" — the same motion seen from each contact.
- A real hard ball has almost no torsional friction (μ · N times a contact patch of a millimetre) and a groove
  grade of 20° (tan = 0.36) is far above a rolling resistance of 0.05: it rolls down and leaves. With a small angular
  drag the engine does that. The torsion probe stopped the ball only because its lever (μr · r = 2.5 cm) is not a
  physical patch radius.
- Point of attention: an angular drag of 0.5 removes half of the spin at every cycle — it is not a drag but a brake;
  `Actor::Ball` carries it as a stand-in for the rolling resistance that now exists.

## References

- Runs `2026-12-17-rtx-3070-ti-rolling-resistance-groove-balls`, `2026-12-17-rtx-3070-ti-torsion-probe-groove-balls`.
- Engine item `docs/todo/ball-against-a-wall-keeps-spinning-and-never-sleeps.md`.
