---
id: tyre-friction-ignores-the-road-surface
title: A wheel's tyre friction ignores the surface it rolls on
status: open
priority: unranked
scope: Physics/Vehicle, Physics/SoftStepSolver (wheels)
opened: 2026-12-17
blocked-by: [physical-material-carries-the-contact]
tags: [physics, vehicle, materials]
---

# A wheel's tyre friction ignores the surface it rolls on

## Why

Found by the audit of the physical properties (2026-12-17, item `physical-material-carries-the-contact`): a vehicle's
tyre friction comes from its curves alone (`VehicleSettings::longitudinalFriction`, `lateralFriction`) times the load;
the ground under the wheel plays no part. Asphalt, grass and ice grip the same. Jolt combines the tyre's friction with
the friction of the body the wheel touches (`WheeledVehicleController`'s friction combine callback).

## What remains

- Once the physical material carries the contact: scale the tyre's friction by the friction of the surface under the
  wheel (the rule to decide with the owner: Jolt's product, a geometric mean, …), with a neutral default so the bench's
  cars do not move until a road declares its surface.
- Measure on `collision-debug`'s car stations and on `city`.

## References

- Item `physical-material-carries-the-contact`; `docs/subsystems/physics/19-wheeled-vehicle.md`.
