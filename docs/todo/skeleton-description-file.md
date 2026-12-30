---
id: skeleton-description-file
title: A file that describes a skeleton — its limbs, its spine, its head, and how far its joints turn
status: in-progress
priority: unranked
scope: src/Animations (a resource and its store), src/Scenes/Loaders, emeraude-base Animation (the limits)
opened: 2026-12-30
tags: [animation, humanoid, data]
---

# A file that describes a skeleton — its limbs, its spine, its head, and how far its joints turn

## Why

Nothing says which joint of a skeleton is the thigh, the knee, the hand or the head. The gaits get the names of the feet and of the legs from
the application's code, one character at a time. Inverse kinematics, the ragdoll and the retargeting need the same names, and the limits
of the joints with them: without a limit a correction can bend a leg in a way no leg bends.

Unreal Engine 5 has the IK Rig and the Physics Asset, Unity the Avatar. The engine is BELOW them.

**Owner decision, 2026-12-30**: a file per skeleton in the data, read by the engine, shared by every character of that skeleton and edited
without a build. Not in the application's code, not guessed from the names.

## What remains

**Done, 2026-12-30** (animations doc 11): the resource, the store `Skeletons`, `Pelvis` and `Legs` with the fold of the knees, the gaits that read
them, three descriptions in the testbed's data (Mixamo, Soma, a fox).

**Done, 2026-12-30**: `Gaze`, the joints of the back, the neck and the head with their limits (animations doc 12).

1. The arms, with the hands: a key joins with the step that reads it.
2. The ragdoll and the retargeting read the same file.

## ⚠️ Traps

- A name means different joints in different skeletons: `LeftLeg` is the shin of a Mixamo skeleton and the thigh of a Soma one.
- A file is a trust boundary: an unknown joint, a limb whose joints do not hang from one another, a limit that is not finite are refused, with
  the name of the file and of the joint.
- A limit applies to the correction, never to the clip: a clip that goes beyond it is left as it was authored.

## References

- Needed by `inverse-kinematics`, `ragdoll`, `skeletal-animation-retargeting`.
- `src/Animations/GaitBlendMaker.hpp`, base `Animation/LimbReach.hpp` (`LimbNames`), graphics doc 50 (`BlastPresetResource`).
