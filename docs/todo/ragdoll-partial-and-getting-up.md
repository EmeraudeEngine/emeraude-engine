---
id: ragdoll-partial-and-getting-up
title: Partial ragdoll, motors that follow a clip, getting up again
status: open
priority: unranked
scope: src/Scenes/Ragdoll, src/Animations/SkeletalAnimator, src/Physics/Joint
opened: 2026-12-31
tags: [physics, animation, humanoid, gameplay]
---

# Partial ragdoll, motors that follow a clip, getting up again

## Why

`Node::letFall()` gives the WHOLE character to the physics, for good (`docs/subsystems/scenes/33-ragdolls.md`). Three things the
references do are missing. They were set aside from the first lot, told to the owner on 2026-12-30 and not contested.

- **Unreal Engine 5**: *Physical Animation Component* (motors that pull the bodies toward the clip), *Set All Bodies Below Simulate
  Physics* with a blend weight (a part of the body only), a pose snapshot blended to a getting-up clip.
- **Unity**: the same by hand (`ConfigurableJoint` drives, a blend from the ragdoll to the animator written in a script).

The engine is BELOW them on these three points.

## What remains

1. **A partial ragdoll**: an arm struck while the character walks. The bodies below a joint are free, the joint they hang from follows
   the clip (a body the scene moves).
2. **Motors that follow the clip**: each joint pulls its body toward the orientation of the clip, with a strength that can fade. It
   gives the reaction to a blow that is neither a clip nor a puppet, and a fall that still tries to keep its balance.
3. **Getting up again**: a fade from the pose of the bodies to a clip that begins on the back or on the belly, the character's node
   put back under it, its capsule given back.

## ⚠️ Traps

- The ball joint has no motor yet: `docs/subsystems/physics/24-joints.md` says which kinds have one.
- `Ragdoll` moves the node of the character to the ground under the pelvis: a character that gets up starts from there, not from the
  place where it was struck.
- The least inertia given to the bodies (`LeastGyration`) slows a hand: a motor must be tuned with it.
- No clip of the testbed gets up from the ground: an asset is needed first.

## References

- `docs/subsystems/scenes/33-ragdolls.md`, `docs/subsystems/animations/14-ragdoll-bodies.md`, `08-skeletal-cross-fade.md`.
