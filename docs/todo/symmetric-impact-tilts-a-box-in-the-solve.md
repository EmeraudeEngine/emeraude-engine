---
id: symmetric-impact-tilts-a-box-in-the-solve
title: A box dropped flat tilts 0.15° although its merged manifold is symmetric — the asymmetry arises in the solve
status: open
priority: high
scope: Physics/SoftStepSolver (prepare, solveContacts, relax), Scenes/Scene.physics.cpp (the order of the points)
opened: 2026-12-19
tags: [physics, solver, contacts, determinism, defect]
---

# A box dropped flat tilts 0.15° although its merged manifold is symmetric — the asymmetry arises in the solve

## Why

The testbed's physics bench (`collision-debug`, station `BenchBoxFlat`: a 1 m, 10 kg box dropped flat from 5 m, its
centre exactly over a grid vertex, Release, 60 Hz) lands at 10 m/s, 8.9 cm inside the ground at the first contact.
Since the manifold merge (2026-12-19, `docs/subsystems/physics/23-manifold-merge.md`) the solver receives ONE manifold
for it, and at the impact step that manifold is symmetric: the box's 4 bottom corners, all at the same depth
(0.109094 m, a temporary probe). Yet the box leaves the step tilted by 0.145° with an angular velocity of 0.41 rad/s,
reaches 0.151° and rests 1.37 cm aside (asleep at cycle 105). A symmetric input that gives an asymmetric answer is a
defect: the same drop on a box would be expected to land flat and stay centred.

The result is the same bits on Linux (GCC), Windows (MSVC) and macOS (AppleClang): it is not floating-point noise but
the algorithm (run `docs/rundb/2026-12-19-multi-manifold-merge-three-os.md`).

Before the merge the tilt was 0.98° (1.38° before the internal-edge rule): most of it came from the per-triangle
manifolds. What is left is the solve's own.

## What remains

- [ ] Find where the asymmetry is born — the hypothesis, NOT verified: the sequential order of the 4 points in a deep
  impact (the first point solved takes the largest share of the impulse, its corner is pushed first, the box turns).
  Probe, per sub-step of the impact step: each point's normal impulse, the body's angular velocity after each point.
  Check that the 4 points arrive in an order that is itself symmetric or not (the merge orders by depth, ties by
  triangle then by id).
- [ ] Read how Jolt, PhysX (Unity) and Chaos (UE5) treat the order bias of a sequential solve on a symmetric impact
  (an alternating or reversed order per iteration, a block solve of a manifold's points, more iterations) — public
  sources and docs only, ideas never code — and state where the engine stands against them.
- [ ] Propose the fix to the owner with its trade-offs (cost per step, determinism on the three OS kept), then prove it
  on the bench: `BenchBoxFlat` lands flat (largest tilt, lateral drift), and the 58 stations compared before / after.

## ⚠️ Traps

- The bench is deterministic: two runs of one binary give the same bits. A change of the order of the points changes
  EVERY station with a box on the ground; compare the physics (tilt, drift, sleep cycle), not the bits.
- The tilt does not come from the contacts: the merged manifold of the impact step is symmetric (probe of
  2026-12-19). Do not look for the cause in the narrow phase again without a probe that says otherwise.

## References

- `docs/subsystems/physics/23-manifold-merge.md` § Traps (the symmetric manifold that still tilts).
- Run `docs/rundb/2026-12-19-rtx-3070-ti-manifold-merge.md` (the bench before / after the merge).
- Owner decision 2026-12-19 ("Item défaut, high"): opened as a defect when the merge was closed.
