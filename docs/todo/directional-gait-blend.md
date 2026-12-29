---
id: directional-gait-blend
title: Mix the gaits by the direction as well as the speed — strafe, walk backwards
status: open
priority: unranked
scope: src/Animations, emeraude-base src/Animation
opened: 2026-12-29
tags: [animation, skeletal, blend]
---

# Mix the gaits by the direction as well as the speed — strafe, walk backwards

## Why

The gait blend ([`10-gait-blend.md`](../subsystems/animations/10-gait-blend.md)) knows the speed of the body, not where it goes: a
character that steps aside or backs away shows legs that walk forward. A duel is made of such steps. Unreal Engine 5 (Blend
Space, two axes) and Unity (2D blend tree, *Freeform Directional*) both do it: the engine is BELOW them. The owner put the speed
first, and this after it (2026-12-29).

## What remains

- Weights from a VELOCITY in the frame of the character instead of a speed. The rest of the blend does not depend on it: one
  stride for all the gaits, the length of a step, the layers of the cross-fader.
- `analyzeGait()` already gives the velocity of a clip with its direction.
- The testbed: the paladin's pack has `strafe_1` to `strafe_4`; no actor steps aside yet, so a behaviour that does is part of it.

To decide with the owner before the code: how the weights are found between scattered samples (triangles as Unreal, gradient
bands as Unity); what plays between a walk forward and a walk backwards, whose legs cannot be mixed.

## References

- base `src/Animation/GaitBlend.hpp` (`mixAt()`), `GaitAnalysis.hpp`.
- Neighbour: `root-motion-mode`.
