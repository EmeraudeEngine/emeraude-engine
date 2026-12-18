---
id: character-push-trips-the-pushed-box
title: A character's push trips the box it pushes (the impulse is applied at the sweep's hit point)
status: open
priority: high
scope: Physics/CharacterController (slide(), the push), Scenes/Scene.physics.cpp (the character world's push())
opened: 2026-12-18
tags: [physics, character, defect]
---

# A character's push trips the box it pushes (the impulse is applied at the sweep's hit point)

## Why

A walker pushing a dynamic 1 m box along the flat ground makes it hop: the box's rear lifts, it pivots over its front
bottom edge and falls back. Measured on the testbed's physics bench (the walker `BenchWalkPush` at 1 m/s into the 10 kg
box `BenchPushedBox`, 2026-12-18, Release, 60 Hz):

| Cycle | Box | Walker |
|---|---|---|
| 242 | vx 0.45 → 0.98 m/s, no rotation (ω_z −0.02 rad/s) | 1.00 m/s |
| 243 | vy **+0.47 m/s**, ω_z **−0.92 rad/s**, vx +0.06 | blocked: 0.40 m/s |
| 244 – 251 | tilts up to 2.8°, falls back (vy −0.47 m/s at cycle 250) | 1.00 m/s |

It happens again at cycles 646 (+0.35 m/s) and 695 (+0.22 m/s) of the same run.

**The ground is not the cause.** A dump of the box's ground manifolds in the narrow phase of cycle 243 shows seven
manifolds, every normal (0, −1, 0), every depth equal to the speculative margin (0.0200 m ± 0.00002): a box resting
flat.

**The push is.** `CharacterController::slide()` applies `pushForce × dt` (300 N: 5 N·s per step) at `hit.point`, the
point the capsule's sweep answers. A vertical capsule against a vertical face touches along a SEGMENT (from the lower
hemisphere's centre to the top of the face): the sweep answers one of its ends. Every push of the run is applied at
y = 0.31 m (the lower hemisphere's centre) — except the one of cycle 243, applied at **y = 1.00 m**, the box's top rear
edge (the box had turned by 0.0003 rad the step before). A horizontal push 0.5 m above the centre of mass of a box
whose friction on the ground is 0.707 tips it (a unit cube tips rather than slides when the push height exceeds
0.5 / μ = 0.707 m).

Unreal Engine 5 / Unity: `UCharacterMovementComponent` applies its push at the impact point, or, with
`bPushForceUsingZOffset`, at a height taken from the pushed body through `PushForcePointZOffsetFactor` (0 = the body's
centre, 1 = its top, −1 = its bottom) — the control this engine lacks; Unity's `CharacterController` pushes nothing by
itself (the documented script sets the body's velocity: no torque at all). The engine is BELOW both today: a pushed
crate hops on its own.

## What remains

- [ ] Owner decision — where the push is applied. Candidates: (a) the hit point brought to the height of the body's
  centre of mass along the up axis (no torque about the horizontal axes: the crate slides, a yaw from an off-centre
  push is kept); (b) a factor of the pushed body's height, as Unreal Engine 5 (`PushForcePointZOffsetFactor`), exposed
  on the controller; (c) the hit point clamped to the height range of the capsule's lower hemisphere.
- [ ] Decide whether the push should also follow the walker's speed instead of a constant force (the box is pushed in
  bursts: with a friction of 0.707 it loses 0.116 m/s per cycle, the walker catches up every 5 or 6 cycles).
- [ ] Proof: `BenchPushedBox` by cycle — max vy, max tilt, the walker never blocked — on the three OS.

## ⚠️ Traps

- The hop looks like a ground ghost contact (the box crosses a cell side around there). Dump the ground manifolds of the
  cycle before blaming the ground.
- The push is applied once per slide iteration that meets the body (four at most); in this run only the first
  iteration met it.
- A run that changes ANY contact of the box moves the cycles at which the sweep answers the top edge: compare by cycle
  and by station, never the final position.

## References

- `Physics/CharacterController.cpp`, `CharacterController::slide()`; `Scenes/Scene.physics.cpp`, the character world's
  `push()`.
- [`docs/subsystems/physics/17-kinematic-character.md`](../subsystems/physics/17-kinematic-character.md) § One step.
- Found while proving the internal-edge work
  ([`docs/subsystems/physics/21-internal-edges.md`](../subsystems/physics/21-internal-edges.md), § Measured: the
  pushed box's hop is not a ground contact).
