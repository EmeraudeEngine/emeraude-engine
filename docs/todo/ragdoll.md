---
id: ragdoll
title: Ragdoll — a skinned character handed over to the physics
status: in-progress
priority: unranked
scope: src/Animations, src/Physics, src/Scenes/Component
opened: 2026-12-27
tags: [physics, animation, humanoid, gameplay]
---

# Ragdoll — a skinned character handed over to the physics

**Taken up by the owner, 2026-12-30** ("Le Ragdoll, c'est la suite après la console"): next, once the console commands of the physics joints are in. The design questions
below went to the owner before any code. It was parked on 2026-12-27, as an idea and not urgent.

**Their decisions, 2026-12-30:**

- **When the physics takes the body: according to the blow** ("Selon le coup"). A blast throws it at once. A death by the sword or by fire begins with its clip, then the physics takes
  over DURING the fall. The moment is set per clip. Never the puppet whose strings are cut, the usual look of Unreal's and Unity's.
- **Where it is seen, all four in the first lot**: a scene of its own (a stair, a wall, a blast, bodies in a heap), the paladins and the revenants of the demos, the fox (a quadruped:
  nothing is written for a human), the player.
- **The player has no body**, only a camera in an invisible capsule: at their death the CAMERA falls ("La caméra tombe"). Their head becomes a body of the physics, the view tips over,
  rolls and stops on the ground, thrown by the blast that killed them.
- **The description**, in the file of the skeleton: the parts, their share of the weight, how far they bend. The engine computes their sizes from the model, the file may correct one.
- **At rest the body sleeps**: it keeps its pose, a blast or a knock wakes it. A maximum number of bodies can be woken, the oldest ones are frozen.
- Told to them and not contested: the body starts with the pose AND the speed of the character; a corpse does not stop the living; the partial ragdoll and getting up again are not in
  this lot.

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

To decide with the owner: the maximum number of bodies that can be woken (measured first).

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
