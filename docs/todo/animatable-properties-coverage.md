---
id: animatable-properties-coverage
title: Make every scene object animatable — a pass over all of them
status: parked
priority: low
scope: Animations
opened: unknown
tags: [animation, scene]
---

# Make every scene object animatable — a pass over all of them

**Parked by the owner, 2026-12-27**: an idea, not a defect and not urgent; set aside so that the board shows the work in progress. Taken up on their word.

## Why

**Owner intent (recorded 2026-08-26):** a pass over **all scene objects** so that each exposes
what can be animated on it. Today the coverage is partial and nothing says which object exposes
what.

The timeline sequencer (`scene-animation-sequencer.md`) can only address channels that exist. It does not wait for the
whole pass (2026-12-27): its first version uses the properties already exposed, and needs from here the discovery below.

## What remains

- [ ] Go through every animatable object, list what it exposes, and add what is missing.
- [ ] Make the exposed set discoverable (the sequencer must be able to ask an entity for its
  animatable properties rather than carry a hard-coded table).

The absolute rotations, declared but empty, are a defect with its own item: `absolute-rotation-animation-does-nothing`.
