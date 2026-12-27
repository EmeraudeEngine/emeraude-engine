---
id: flat-mesh-has-no-working-default-collider
title: A flat mesh gets a default collider that touches nothing
status: open
priority: high
scope: Scenes/AbstractEntity, Physics/NarrowPhase
opened: 2026-12-27
tags: [physics, collision]
---

# A flat mesh gets a default collider that touches nothing

## Why

`AbstractEntity` gives an entity without a collision model a `BoxCollisionModel` on the box of its component. A flat mesh (a panel, a tile, a sheet) has a box of zero thickness: `AACuboid::isValid()` refuses it, and
`NarrowPhase` then has no shape for it (`boxModel.localBox().isValid()`), so everything goes through, without a message. A second flat component does not help: `AACuboid::merge()` skips a flat box.

A static triangle mesh already has the answer for its world box: 1 mm on each side (`BoundsPadding`, physics doc 18). In Unreal and Unity a plane given a box collider gets a thin one that works.

Read in the code, 2026-12-27, not run in a scene.

## What remains

- [ ] Reproduce: a flat quad with its default collider, a ball dropped on it.
- [ ] Choose with the owner: the least thickness of a default box (which, and on which side of the surface), or no default collider and a message.
- [ ] The box of the inertia and of the mass of a flat body that moves (`BoxCollisionModel` refuses it too).
