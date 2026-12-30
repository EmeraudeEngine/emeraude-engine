---
id: inverse-kinematics
title: Inverse kinematics — feet on the ground, hands on the weapon, the head toward a target
status: in-progress
priority: unranked
scope: src/Animations (SkeletalAnimator and a new stage after the clip)
opened: 2026-12-27
tags: [animation, humanoid, gameplay]
blocked-by: [skeleton-description-file]
---

# Inverse kinematics — feet on the ground, hands on the weapon, the head toward a target

**Taken up on the owner's word, 2026-12-30** (parked on 2026-12-27). Their decisions:

- The three uses, one after the other, each accepted on the screen before the next: the FEET, then the gaze, then the hands on the weapon.
- A foot takes the height and the slope of the ground, the pelvis is lowered, and a planted foot is HELD in place until it lifts; stretched
  too far it is let go smoothly. The level of Unreal Engine 5's Foot Placement; Unity's humanoid IK does not hold the foot.
- The limbs and their limits come from a file per skeleton: item `skeleton-description-file`.
- Every correction has a weight. When a foot is down is read from the clip, as the gaits do.

## Why

A clip knows nothing of the world: on a slope or a stair one foot floats and the other sinks, a hand misses the grip of a
weapon it was not animated with, and nobody looks at what it aims at. The skeleton is posed by its clip alone.

Unreal Engine 5 (Two Bone IK, Look At, FABRIK, Control Rig, Full-Body IK) and Unity (Animator humanoid IK, Animation Rigging:
two-bone, multi-aim, chain) both have it. The engine is BELOW them.

## What remains

**Ready since 2026-12-30**: the pose is evaluated after the physics and the application (animations doc 02 § *The moment of the pose*), so the body is where it will be drawn when
a foot looks for the ground; a joint can be read (`SkeletalAnimator::findJoint()`, `jointMatrix()`).

**Done, 2026-12-29** (the owner took this part out of the pause for the gaits in every direction): the two-bone solution itself,
base `Animation/LimbReach.hpp` (`reachWithLimb()`, base doc 46), used inside the gait blend to put the feet back in place. Nothing
else of the item was.

**Done, 2026-12-30: the FEET** (animations doc 11, base doc 48), accepted by the owner on the screen (slope, stair, tilted tiles).

**Done, 2026-12-30: the GAZE** (animations doc 12, base doc 49), accepted by the owner on the screen. Their choices: a list of joints with a limit each; a target out of reach is let go
smoothly; a character strikes with its eyes on its target, and the blow it receives shakes its head.

**Done, 2026-12-30: the HANDS** (animations doc 13, base doc 51), accepted by the owner on the screen: a sword held with both hands, a rifle, a lever of the world. Their choices: the game
says when a hand holds and when it lets go, with a fade; out of reach it is let go smoothly; the back does not help. What is still missing is not a correction: a clip per family of things
to hold, and a skeleton with fingers.

1. The owner's choice: a distance beyond which the feet are left to the clip, or none. Measured on 2026-12-30 (animations doc 11 § Cost):
   0.6 ms per cycle for 64 characters; sharing the ground between the meshes of one character would save 20 µs per paladin.
2. **Later, only if a need appears**: chains of any length (FABRIK: A. Aristidou, J. Lasenby, Graphical Models 73, 2011).

Every correction has a WEIGHT, so it can appear and vanish without a jump.

## ⚠️ Traps

- A target out of reach: the limb stops just short of fully stretched, or the knee snaps.
- The joints' names differ between skeletons (`LeftLeg` is the thigh in one and the shin in another): the chain is declared,
  never guessed from a name.
- Targets are in WORLD space, the animator works in MODEL space.
- The trigonometry goes through the base's portable functions (`Math::arcCosine`…).

## References

- `SkeletalAnimator::placeFeet()`: where a correction acts, between the clips and the skinning matrices.
- The mixed pose IK corrects: `docs/subsystems/animations/08-skeletal-cross-fade.md`, `09-skeletal-overlays.md`, `10-gait-blend.md`. Items `ragdoll` (the same entry for an outside pose), `root-motion-mode`.
