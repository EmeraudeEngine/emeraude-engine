---
id: absolute-rotation-animation-does-nothing
title: The absolute rotation animations of a node and a static entity do nothing, and report success
status: open
priority: high
scope: src/Scenes (Node, StaticEntity), emeraude-base Variant
opened: 2026-12-27
tags: [animation, scene, defect]
---

# The absolute rotation animations of a node and a static entity do nothing, and report success

## Why

`LocalRotation`, `ParentRotation` and `WorldRotation` are declared in `Scenes::Node::AnimationID` ("full rotation"),
`LocalRotation` and `WorldRotation` in `Scenes::StaticEntity::AnimationID` ("quaternion or euler"). Their five cases in
`playAnimation()` hold an empty comment and `return true`: the animation plays, the object does not turn, nothing is logged.

Nobody meets it today: the engine and the testbed use the per-axis identifiers only (`LocalYRotation` in `paths`, `beams`,
`offscreen-rendering`; found by reading, 2026-12-27). The scene sequencer needs it: a windmill's sails at a given time have
a given angle.

The per-axis identifiers are no substitute: they TURN the object by the value at every logic cycle (`Node::roll()` rotates the
current frame), a speed and not an angle. Their comment ("Animates yaw in local space") does not say it.

## What remains

- [ ] Write the five cases: the orientation is SET, the position and the scale are kept.
- [ ] A value type for a rotation: `Base::Variant` holds no quaternion (its closest type is a whole `CartesianFrame`). Then its
  interpolation in `Animations::Sequence` (shortest path).
- [ ] A value of the wrong type is refused: `playAnimation()` returns `false`, which `updateAnimations()` already reports.
- [ ] The comments of the per-axis identifiers say "turns by this value at every logic cycle".
- [ ] Proof: a unit test of the base part; at run time, a node and a static entity set to a known orientation, read back.

To decide with the owner: the value. Recommendation: a quaternion for the three identifiers, plus an angle about a fixed axis
for a full turn, which a quaternion cannot express between two keys (0° and 360° are the same orientation).

## ⚠️ Traps

- Do not turn the per-axis identifiers into absolute angles: `paths`, `beams` and `offscreen-rendering` rely on the increment.
- Parent and world space: a node's frame is stored relative to its parent, a static entity has no parent.
- Until it is written, the honest answer of an empty case is `false`, but `updateAnimations()` would then log an error at every
  cycle.

## References

- `src/Scenes/Node.cpp`, `src/Scenes/StaticEntity.cpp` (`playAnimation()`), `src/Animations/AnimatableInterface.cpp`,
  `src/Animations/Sequence.cpp`, emeraude-base `src/Variant.hpp`.
- Needed by `scene-animation-sequencer`; the coverage of the other properties is `animatable-properties-coverage`.
