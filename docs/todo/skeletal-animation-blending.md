---
id: skeletal-animation-blending
title: Skeletal animation blending — additive clips
status: open
priority: high
scope: src/Animations (SkeletalAnimator), src/Scenes/Component/Visual
opened: 2026-12-27
tags: [animation, humanoid, gameplay, owner-top-10, mobile-duel]
---

# Skeletal animation blending — additive clips

## Why

Done, 2026-12-29: the cross-fade from one clip to the next
([`08-skeletal-cross-fade.md`](../subsystems/animations/08-skeletal-cross-fade.md)), the clips over a part of the body
([`09-skeletal-overlays.md`](../subsystems/animations/09-skeletal-overlays.md)), the rest, the walk and the run mixed by the speed
([`10-gait-blend.md`](../subsystems/animations/10-gait-blend.md); by the direction: the item `directional-gait-blend`). One thing is
left that Unreal Engine 5 (additive animations) and Unity (additive layers) both have. The engine is BELOW them.

## What remains

**Additive clips**: a clip stored as a difference from a reference pose, added to whatever plays: breathing, a recoil, a hurt
reaction over any gait. An overlay REPLACES what its joints were doing.

To decide with the owner before the code:

- Whether a state machine / controller belongs to the engine, or stays each actor's own code over these primitives (owner,
  2026-12-29: the actors, for now). If it does, it is an item of its own.
- Whether `Scenes::Component::NodeAnimation` gets the cross-fade (owner, 2026-12-29: not with the skeletal one).

## ⚠️ Traps

- The mix is done on the LOCAL poses, before `computeWorldMatrices()`; never on world or skinning matrices.
- A character may own several animators driven in lockstep (one per mesh): a clip starts on all of them in the same cycle.
- The mixed pose allocates nothing per cycle: its buffers are sized with the skeleton.
- The pose stays a function of its inputs alone (owner, 2026-12-29): a rollback or a sequencer recomputes it at any instant.
- Test rotations around DIFFERENT axes: around one axis they commute and hide a product taken in the wrong order.

## References

- base `src/Animation/LayeredClipPlayer.hpp`, `ClipCrossFader.hpp`, `JointPose.hpp`; `src/Animations/SkeletalAnimator.hpp`.
- Neighbours: `root-motion-mode` (the root's motion is mixed too), `skeletal-animation-retargeting`,
  `inverse-kinematics` and `ragdoll` (both act on the pose this item produces).
