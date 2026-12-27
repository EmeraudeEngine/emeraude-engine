---
id: animatable-properties-coverage
title: Make every scene object animatable — a pass over all of them
status: open
priority: low
scope: Animations
opened: unknown
tags: [animation, scene]
---

# Make every scene object animatable — a pass over all of them

## Why

**Owner intent (recorded 2026-08-26):** a pass over **all scene objects** so that each exposes
what can be animated on it. Today the coverage is partial and nothing says which object exposes
what.

The timeline sequencer (`scene-animation-sequencer.md`) can only address channels that exist. It does not wait for the
whole pass (2026-12-27): its first version uses the properties already exposed, and needs from here the discovery below.

## What remains

- [ ] Go through every animatable object, list what it exposes, and add what is missing.
- [ ] **An absolute rotation.** `LocalRotation`, `ParentRotation` and `WorldRotation` are declared on `Scenes::Node` and
  `Scenes::StaticEntity`, but their case in `playAnimation()` is empty and answers `true`: the animation does nothing, silently.
  The per-axis ones (`LocalZRotation`…) TURN the object by the value at every logic cycle: a speed, not an angle. Only the
  whole frame (`LocalCoordinates`…) sets an orientation today.
- [ ] Make the exposed set discoverable (the sequencer must be able to ask an entity for its
  animatable properties rather than carry a hard-coded table).
