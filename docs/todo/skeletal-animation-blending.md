---
id: skeletal-animation-blending
title: Skeletal animation blending — cross-fade, layers under a joint mask, additive clips
status: open
priority: high
scope: src/Animations (SkeletalAnimator), src/Scenes/Component/Visual
opened: 2026-12-27
tags: [animation, humanoid, gameplay, owner-top-10, mobile-duel]
---

# Skeletal animation blending — cross-fade, layers under a joint mask, additive clips

## Why

`Animations::SkeletalAnimator` plays ONE clip: `play()` replaces `m_activeClip`, and `sampleClip()` writes that clip alone
over the bind pose. Two consequences:

- **A change of clip is a cut**: from walk to run, or from a blow to the idle, the pose jumps within one logic cycle.
- **One action at a time for the whole body**: a character cannot reload, aim or be hurt while it walks.

Unreal Engine 5 (Animation Blueprint: blend nodes, blend spaces, layered blend per bone, additive, montages, inertialization)
and Unity (Animator: transitions, blend trees, avatar masks, additive layers) both have all of it. The engine is BELOW them.

## What remains

Three steps, each useful alone:

1. **Cross-fade**: `play()` takes a fade duration; the pose left and the pose entered are mixed (translation and scale by a
   linear mix, rotation by the shortest-path slerp of the base's `Quaternion`). A duration of 0 keeps today's cut.
2. **Layers under a joint mask**: several clips play at once, each with its weight and the joints it drives (the legs walk,
   the upper body reloads).
3. **Additive clips and a blend by a parameter**: a clip stored as a difference from a reference pose (breathing, a recoil,
   a hurt reaction over any gait); idle / walk / run mixed by the speed (a 1D blend space).

To decide with the owner before the code:

- The cross-fade's method: both clips keep playing, or **inertialization** (D. Bollo, "Inertialization: High-Performance
  Animation Transitions in Gears of War", GDC 2018): the old clip stops at once and its offset decays, so one clip only is
  sampled during the transition.
- Whether a state machine / controller belongs to the engine, or stays each actor's own code over these primitives. If it
  does, it is an item of its own.

## ⚠️ Traps

- The mix is done on the LOCAL poses (`m_localPoses`), before `computeWorldMatrices()`; never on world or skinning matrices.
- `play()` restarts its clip: a fade must accept being interrupted by another one without a jump.
- Two gaits mixed out of phase make the feet slide: walk and run need a common normalized phase.
- `PlaybackWrap::Once` stops the animator at the clip's end, and the testbed's walkers read `isPlaying()` to know a one-shot
  clip is finished. With layers, the end belongs to a layer, not to the animator.
- A character may own several animators driven in lockstep (one per mesh): a fade starts on all of them in the same cycle.
- `NodeAnimation` mirrors `SkeletalAnimator`'s playback surface on purpose: decide whether it follows.
- The mixed pose allocates nothing per cycle: its buffers are sized with the skeleton.

## References

- `src/Animations/SkeletalAnimator.hpp`, `docs/subsystems/animations/02-animations-specific-rules.md` § Remaining Work.
- Neighbours: `root-motion-mode` (the root's motion is mixed too), `skeletal-animation-retargeting`,
  `inverse-kinematics` and `ragdoll` (both act on the pose this item produces).
