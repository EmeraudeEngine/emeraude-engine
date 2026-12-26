---
id: node-notification-walks-every-sibling
title: A parent node walks all its children at each notification of one of them
status: open
priority: unranked
scope: Scenes/Node.cpp (onUnhandledNotification())
opened: 2026-12-26
tags: [performance, scenes, nodes, observer, measured]
---

# A parent node walks all its children at each notification of one of them

## Why

`Node::onUnhandledNotification()` asks `std::ranges::any_of` over `m_children`, a `std::map`, whether the emitter is one of them. With 10 000 nodes under the root:
- **each impact pays it**: `Node::onCollision()` emits `NodeCollision`, and the root walks its 10 000 children to recognize the emitter. 38.8 % of the logic thread near
  the cycle 900 of `balls-of-steel` with 10 000 balls, about 43 ms per cycle: the first cost of the cycle since the octree and the pairs were corrected (run
  `2026-12-26-rtx-3070-ti-physics-octree-index-and-pair-boxes`);
- destroying the scene keeps the main thread there for more than 1.4 s (run `2026-12-26-rtx-3070-ti-logic-cycle-breakdown`).

## What remains

- [ ] Ask the emitter for its parent instead of searching it among the children (the emitter's class is already checked), with the same answer for a node that is
  leaving the tree.
- [ ] Prove: the duration of a cycle past the 900th and the time to destroy the scene, `balls-of-steel` with 10 000 balls, before and after; ThreadSanitizer on a scene that creates and destroys nodes.

## ⚠️ Traps

- `false` detaches the observer: a child being removed from `m_children` before its last notification is answered `false` today.
