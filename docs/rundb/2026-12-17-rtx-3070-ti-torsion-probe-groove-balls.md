---
id: 2026-12-17-rtx-3070-ti-torsion-probe-groove-balls
title: A throwaway torsion probe — the spin about the contact normal bounded like the roll puts the third groove ball to sleep
date: 2026-12-17
kind: ab
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "NVIDIA 620.70.10 (log: 'GA102 [GeForce RTX 3070 Ti]', driver nvidia 620.70.10)"
build: Release
heads:
  projet-alpha: main@531c99a4 (+ the uncommitted contact refactor and the 0.05 rolling resistance of the groove balls)
  emeraude-engine: develop@b1c1f060 (+ the uncommitted contact refactor and rolling resistance; + the PROBE below, removed after the run)
  emeraude-base: develop@687e1b5
idle: false
supersedes: []
tags: [physics, rolling-resistance, torsional-friction, spinning-friction, probe, sleep, groove, physics-bench, collision-debug]
---

# A throwaway torsion probe — the spin about the contact normal bounded like the roll puts the third groove ball to sleep

## Goal

Run `2026-12-17-rtx-3070-ti-rolling-resistance-groove-balls` left ball A (60° slope) awake: ~96 % of its rotation is a
spin about the contact normals, which a tangent-plane rolling resistance does not resist. Would resisting that spin
stop it? A measurement to inform the owner's decision, NOT a design: the probe was removed after the run.

The probe: in `SoftStepSolver::solveContacts()`, after the rolling constraint, a third angular axis — the contact
normal — driven to 0 with its own accumulated impulse, clamped to the SAME bound (± rollingResistance × max rolling
radius × Σ normal impulses), warm-started within the step, not cached between steps.

## Setup

Same as the rolling run: one launch, `collision-debug`, test switch set, `--window-less`, `--set-vk-layers=`, sound
into a wave file, `tools/physics-bench.py --port 7780 --duration 60`, compared with the rolling run (B side there).
The probe build: 0 error, 0 warning. Load average 10-13 (not idle; the comparison is per cycle).

## Results

| | Stations | Identical to the cycle | Diverging |
|---|---|---|---|
| probe vs rolling | 52 | **49** | the three groove balls |

| Ball (slope) | Rolling resistance only | Rolling resistance + probe |
|---|---|---|
| A (60°) | awake to the end, \|v\| 0.0120 m/s | **asleep at cycle 104** (0.7 s into the recording), y 5.71 on the slope |
| B (75°) | asleep from cycle 60 | asleep from cycle 60 |
| C (85°) | asleep on the ground at cycle 793 | asleep on the ground at cycle 820 |

One `[Error]` in the log (no audio input device in the wave-file mode: expected). Captures folder unchanged.

## Observations

- Bounding the spin about the normal is what stops ball A: the missing piece is a torsional ("spinning") friction.
- The probe's bound reused the rolling coefficient and the ball's radius as its lever: a modelling shortcut, not a
  physical law (a real contact's torsion is bounded by μ · N times a contact patch radius). The design is the owner's.

## References

- Run `2026-12-17-rtx-3070-ti-rolling-resistance-groove-balls`; engine item
  `docs/todo/ball-against-a-wall-keeps-spinning-and-never-sleeps.md`.
- The state of the art for torsion: Bullet `btCollisionObject::setSpinningFriction()`; MuJoCo `condim` 4 (torsional
  friction, a length); PhysX `PxShape::setTorsionalPatchRadius()` (torsion = μ × N × patch radius).
