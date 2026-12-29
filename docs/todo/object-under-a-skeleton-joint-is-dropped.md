---
id: object-under-a-skeleton-joint-is-dropped
title: An object parented to a skeleton joint disappears at import, and nothing can be attached to a joint
status: open
priority: high
scope: src/Scenes/SceneDataConsumer.cpp, src/Animations/SkeletalAnimator, src/Scenes/Component/Visual
opened: 2026-12-29
tags: [animation, humanoid, gltf, fbx, defect, mobile-duel]
---

# An object parented to a skeleton joint disappears at import, and nothing can be attached to a joint

## Why

A weapon, a hat or a lamp held by a character is usually authored as an ordinary mesh, child of a joint (the hand, the head).

- **At import it is lost.** `SceneDataConsumer::processNodeAsNode()` skips a joint node that carries no mesh with a `continue`
  (`src/Scenes/SceneDataConsumer.cpp:554`), before the end of the loop where the children are queued. Everything under the
  joint is dropped, without a line in the log. `processNodeAsStatic()` has no such test.
- **At run time there is no other way.** The joints' world matrices are private (`SkeletalAnimator::m_worldMatrices`); only the
  skinning matrices and the box of the joints are public. No component or node follows a joint.

Unreal Engine 5 (sockets, "attach to component") and Unity (a child of the bone's Transform) both do it. The engine is BELOW
them.

Found by reading the code (2026-12-29); not reproduced on an asset yet.

## What remains

1. Reproduce: a skinned character with a rigid mesh under a hand joint, in glTF and in FBX (both loaders fill
   `skinJointNodeIndices`).
2. A joint's transform readable from the animator (by index, by name), in the model's space.
3. A scene node that follows a joint: the import creates it for the objects found under a joint, a game creates it for a weapon
   picked up.
4. Until 3 exists, a warning at import naming what is dropped.

To decide with the owner: what follows the joint, a scene node (it can carry a light, a sound, a collider) or a visual only.

## ⚠️ Traps

- The follower must use the pose of the SAME cycle as the skinned mesh, or the weapon trails the hand by one frame
  (`skeletal-pose-misses-the-application-logic`).
- Its motion vectors need the previous joint transform, like the skin's.
- A character split into several meshes has one animator per mesh: one of them must be named as the source.
- An object under a joint must not become a joint: the skin's index list does not change.

## References

- `docs/subsystems/animations/02-animations-specific-rules.md`; items `skeletal-animation-blending`, `inverse-kinematics`,
  `ragdoll`.
