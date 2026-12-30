---
id: ragdoll
title: Ragdoll — a skinned character handed over to the physics
status: parked
priority: unranked
scope: src/Animations, src/Physics, src/Scenes/Component
opened: 2026-12-27
tags: [physics, animation, humanoid, gameplay]
---

# Ragdoll — a skinned character handed over to the physics

**Parked by the owner, 2026-12-27**: an idea, not a defect and not urgent; set aside so that the board shows the work in progress. Taken up on their word.

## Why

A character that dies plays a clip and keeps its last pose, whatever is around it: the same fall every time, a body flat over
a stair or half inside a wall, no answer to the blast that killed it. In the testbed, `AbstractCombatant` reduces a corpse to
a 15 cm sphere at its feet.

Unreal Engine 5 (Physics Asset, physical animation, blend of the simulated bodies over the animation) and Unity (Ragdoll
Wizard over its character joints) both have it. The engine is BELOW them.

## What remains

1. **The description**: which joints of the skeleton carry a body, with which capsule or box, mass and joint limits (about
   fifteen for a human, never one per joint: no fingers). Written in a file, with an automatic first proposal from the bones'
   lengths.
2. **The hand-over**: the bodies take the current animated pose AND its speed, then the blow's or the blast's impulse is
   applied to the body it reached.
3. **The way back**: the bodies' poses drive the skeleton; the joints without a body keep their last local pose.
4. **At rest** the island sleeps and the pose is frozen, at no further cost.
5. **Later, separately decided**: a partial ragdoll (a hit arm while the character walks), getting up again (a fade from
   the pose of the bodies to a clip: `docs/subsystems/animations/08-skeletal-cross-fade.md`), active motors that follow the clip.

To decide with the owner: how the description is authored, and what becomes of the bodies in number (a maximum count, or a
corpse frozen after a delay).

## ⚠️ Traps

- `SkeletalAnimator` has no entry for a pose that comes from outside: it samples a clip, then computes the world matrices.
  That entry is to be created, and shared with `inverse-kinematics`.
- The animator works in MODEL space, the physics in WORLD space, with a scale between them: convert at one place.
- The character's own kinematic capsule must leave the physics at the hand-over, or it pushes its own ragdoll away.
- A death may be raised inside an octree walk, under the physics lock: the hand-over is DEFERRED to the logic cycle.
- The culling volume follows the joints box (`Visual::updateAnimatedBoundingBox()`); the entity's position must follow the
  body too, or the corpse disappears once its old place leaves the view.
- An awake ragdoll still pays its skinning and its acceleration structure
  (`skinned-instances-pay-their-acceleration-structure-every-frame`).

## References

- The joints it needs (ball and hinge with limits) exist since 2026-12-30: `docs/subsystems/physics/24-joints.md`. `inverse-kinematics`.
- `src/Animations/SkeletalAnimator.hpp`, `docs/subsystems/animations/02-animations-specific-rules.md`.
