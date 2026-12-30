---
id: inverse-kinematics
title: Inverse kinematics — feet on the ground, hands on the weapon, the head toward a target
status: parked
priority: unranked
scope: src/Animations (SkeletalAnimator and a new stage after the clip)
opened: 2026-12-27
tags: [animation, humanoid, gameplay]
---

# Inverse kinematics — feet on the ground, hands on the weapon, the head toward a target

**Parked by the owner, 2026-12-27**: an idea, not a defect and not urgent; set aside so that the board shows the work in progress. Taken up on their word.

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

1. **A stage after the clip**: the sampled (or blended) pose may be corrected before the skinning matrices are computed.
2. **Aim** (look-at): one joint, or a chain sharing the angle (spine, neck, head), with a maximum angle.
3. **Two bones, as a stage** (thigh-shin-foot, arm-forearm-hand): `reachWithLimb()` behind a target set by the game, with a weight.
4. **Feet on the ground**, built on it: a ray under each foot (`Scene::castRay()`), the pelvis lowered to the lower foot, the
   foot turned to the ground's normal, everything smoothed over time.
5. **Later, only if a need appears**: chains of any length (FABRIK: A. Aristidou, J. Lasenby, Graphical Models 73, 2011).

Every correction has a WEIGHT, so it can appear and vanish without a jump.

To decide with the owner: the order of the uses (recommendation: the feet first, visible on every walking character), and how
the chains are named per skeleton.

## ⚠️ Traps

- `castRay()` runs on the logic thread, OUTSIDE the physics step, and takes the physics octree's lock: two rays per character
  per cycle is a cost to measure on a crowd, and to skip far from the camera.
- The ray must ignore the character itself (`ignored`).
- A foot is corrected only while it is planted: applied through the whole stride, the correction flattens the step. The clip
  needs a contact information (a curve, or the foot's height in the clip).
- A target out of reach: the limb stops just short of fully stretched, or the knee snaps.
- The joints' names differ between skeletons (`LeftLeg` is the thigh in one and the shin in another): the chain is declared,
  never guessed from a name.
- Targets are in WORLD space, the animator works in MODEL space.
- The trigonometry goes through the base's portable functions (`Math::arcCosine`…).

## References

- `src/Animations/SkeletalAnimator.hpp`: the correction acts between `sampleClip()` and `computeSkinningMatrices()`.
- The mixed pose IK corrects: `docs/subsystems/animations/08-skeletal-cross-fade.md`, `09-skeletal-overlays.md`, `10-gait-blend.md`. Items `ragdoll` (the same entry for an outside pose), `root-motion-mode`.
