---
id: skeletal-animation-blending
title: Skeletal animation blending — layers under a joint mask, additive clips, blend by a parameter
status: open
priority: high
scope: src/Animations (SkeletalAnimator), src/Scenes/Component/Visual
opened: 2026-12-27
tags: [animation, humanoid, gameplay, owner-top-10, mobile-duel]
---

# Skeletal animation blending — layers under a joint mask, additive clips, blend by a parameter

## Why

The cross-fade from one clip to the next is done (2026-12-29,
[`docs/subsystems/animations/08-skeletal-cross-fade.md`](../subsystems/animations/08-skeletal-cross-fade.md)). A character still
does **one action at a time with its whole body**: it cannot reload, aim or be hurt while it walks.

Unreal Engine 5 (Animation Blueprint: blend spaces, layered blend per bone, additive, montages) and Unity (Animator: blend
trees, avatar masks, additive layers) both have it. The engine is BELOW them.

## What remains

Two steps, each useful alone:

1. **Layers under a joint mask**: several clips play at once, each with its weight and the joints it drives (the legs walk,
   the upper body reloads). The layer's own changes of clip fade like the body's: one `ClipCrossFader` per layer.
2. **Additive clips and a blend by a parameter**: a clip stored as a difference from a reference pose (breathing, a recoil,
   a hurt reaction over any gait); idle / walk / run mixed by the speed (a 1D blend space).

To decide with the owner before the code:

- Whether a gait is aligned by MARKERS on the foot contacts (Unreal's sync groups) or by its phase alone, as
  `ClipStart::InPhase` does today: with the phase alone, the clips must start on the same foot.
- Whether a state machine / controller belongs to the engine, or stays each actor's own code over these primitives (owner,
  2026-12-29: the actors, for now). If it does, it is an item of its own.
- Whether `Scenes::Component::NodeAnimation` gets the cross-fade (owner, 2026-12-29: not with the skeletal one).

## ⚠️ Traps

- The mix is done on the LOCAL poses, before `computeWorldMatrices()`; never on world or skinning matrices.
- `isPlaying()` tells the testbed's walkers that a one-shot clip is finished. With layers, the end belongs to a layer, not to
  the animator.
- A character may own several animators driven in lockstep (one per mesh): a layer starts on all of them in the same cycle.
- The mixed pose allocates nothing per cycle: its buffers are sized with the skeleton.
- The pose stays a function of its inputs alone (owner, 2026-12-29): a rollback or a sequencer recomputes it at any instant.

## References

- base `src/Animation/ClipCrossFader.hpp`, `JointPose.hpp`; `src/Animations/SkeletalAnimator.hpp`.
- Neighbours: `root-motion-mode` (the root's motion is mixed too), `skeletal-animation-retargeting`,
  `inverse-kinematics` and `ragdoll` (both act on the pose this item produces).
