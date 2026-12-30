---
id: looping-clip-with-a-gap
title: A clip that loops and does not end where it starts makes the character jump at every turn
status: open
priority: high
scope: src/Scenes/Loaders (FBX, glTF), or emeraude-base Animation (AnimationClip); or the data alone
opened: 2026-12-30
tags: [animation, data]
---

# A clip that loops and does not end where it starts makes the character jump at every turn

## Why

The rest clip of the testbed's paladin (`idle_1.fbx`, 3.667 s) ends 6.2° away from its start at the head, 3.6° at the pelvis, 4.9° at the right hand. Played in a loop, the
head turns by 7.8° and moves by 5.7 cm in ONE cycle, every 3.667 s. A head that watches something at its limit goes with the back: 12.8° in that cycle.

It is in the file, not in the reading: the keys go from 0 to 3.6667 s and all are read. The other eleven clips compared that day end within 0.9° of their start.

Unity closes the gap at the import (*Loop Pose*: the difference is spread over the clip). What Unreal Engine 5 does was not looked up. The engine is BELOW Unity.

## What remains

The owner's choice:

1. **Spread the difference over the clip**, at the load, asked for by the one who plays it in a loop. As Unity.
2. **Another clip**, or this one corrected in the data: nothing to write, and the next file has the same defect.
3. **A trace at the load** of a clip played in a loop with a gap over some angle: it goes with either of the two.

## ⚠️ Traps

- A clip that turns or moves the pelvis on purpose (a turn, a root motion) has a gap that must stay.
- The rotations go by the shortest way, on every joint: the difference of the first and the last keys, as an overlay that adds (base `Animation/PoseDifference.hpp`).

## References

- Read with `ufbx_evaluate_scene()` at both ends of the clip; seen in `animation-debug model=gaze`, the yellow rod.
- `src/Scenes/Loaders/FBXParser.cpp` (`sampleAnimStack()`), base `Animation/PlaybackWrap.hpp`.
