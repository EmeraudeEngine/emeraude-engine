---
id: skeletal-pose-misses-the-application-logic
title: A clip started or a pose evaluated by the application's logic is drawn one logic cycle late
status: open
priority: high
scope: src/Core.cpp (logicsTask), src/Scenes/Component/Visual.cpp, src/Animations/SkeletalAnimator
opened: 2026-12-29
tags: [animation, latency, gameplay, defect, mobile-duel]
---

# A clip started or a pose evaluated by the application's logic is drawn one logic cycle late

## Why

One logic cycle runs in this order (`Core::logicsTask()`):

1. `Scene::processLogics()`: every `Component::Visual` advances its animator and hands its skinning matrices to the renderable
   instance (`src/Scenes/Component/Visual.cpp:82-91`);
2. `onCoreProcessLogics()`: the application's own rules;
3. `Scene::publishStateForRendering()`.

The comment above step 2 states the contract: what the application changes in this cycle is rendered from the same render state
slot. The skeletal pose breaks it: a `play()` or an `evaluate()` called in step 2 changes the animator after its matrices were
handed over. They leave at the next cycle, 16.7 ms later. For a fighting game whose parry window is 100 ms, that is one sixth
of it.

Unreal Engine 5 (the mesh evaluates its pose after the actor's tick, by a tick prerequisite) and Unity (the Animator runs between
`Update` and `LateUpdate`) both draw the pose decided in the same frame. The engine is BELOW them.

Found by reading the code (2026-12-29), not measured.

## What remains

- Measure it: a pose changed in `onCoreProcessLogics()` at a known cycle, and the cycle whose published state shows it.
- Hand the pose over after the application's logic, just before the publication, and only when the animator changed.
- Check `Component::NodeAnimation`, which moves its target nodes in the same step 1.

To decide with the owner: move the evaluation of ALL the animators after the application's logic, or keep it where it is and hand
over again only the animators the application touched (cheaper to change, two evaluations for those).

## ⚠️ Traps

- `Visual::updateAnimatedBoundingBox()` follows the pose: the culling volume moves with it.
- `SkeletalAnimator::evaluate()` does not stop the internal clock: on an animator that is playing, the next `update()` replaces
  the pose it computed.
- A game that replays several of its own steps in one cycle (a network rollback) must pay for one evaluation, not one per step.

## References

- `docs/subsystems/scenes/12-frame-synchronization-double-buffering-contract.md`,
  `docs/subsystems/animations/02-animations-specific-rules.md`; item `skeletal-animation-blending`.
