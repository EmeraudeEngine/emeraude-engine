---
id: tyre-friction-ignores-the-road-surface
title: A wheel's tyre friction ignores the surface it rolls on
status: in-progress
priority: unranked
scope: Physics/Vehicle, Physics/SoftStepSolver (wheels)
opened: 2026-12-17
tags: [physics, vehicle, materials]
---

# A wheel's tyre friction ignores the surface it rolls on

## Why

Found by the audit of the physical properties (2026-12-17, item `physical-material-carries-the-contact`): a vehicle's
tyre friction comes from its curves alone (`VehicleSettings::longitudinalFriction`, `lateralFriction`) times the load;
the ground under the wheel plays no part. Asphalt, grass and ice grip the same. Jolt combines the tyre's friction with
the friction of the body the wheel touches (`WheeledVehicleController`'s friction combine callback).

## What remains

Done 2026-12-17 (owner decisions: a SEPARATE `ContactProperties::tyreGrip`, default 1 = dry asphalt, scaling the
curves; the traction control and the ABS follow it; a bench station as the proof): engine physics doc 20 § The tyre grip,
doc 19; run `docs/rundb/2026-12-17-rtx-3070-ti-tyre-grip-low-grip-slab.md` (the 52 older stations bit-identical, the
0.3-grip car at 0.31 of the acceleration and 0.298 g of braking). Left:
- the owner's commit, then the peers (macOS, Windows: builds, the bench with `BenchCarLowGrip`);
- projet-alpha's `city` was NOT re-run (its surfaces declare no grip: × 1 is exact); whether its grass should declare a
  grip below 1 is the owner's call.

## References

- Item `physical-material-carries-the-contact`; `docs/subsystems/physics/19-wheeled-vehicle.md`.
