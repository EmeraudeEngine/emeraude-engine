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

`Node::onUnhandledNotification()` asks `std::ranges::any_of` over `m_children` whether the emitter is one of them. With 10 000 nodes under the root, destroying the scene
keeps the main thread there for more than 1.4 s (run `2026-12-26-rtx-3070-ti-logic-cycle-breakdown`): each node notifies when its components leave, and each notification
walks the 10 000 siblings. A content notification during the game pays the same walk.

## What remains

- [ ] Ask the emitter for its parent instead of searching it among the children (the emitter's class is already checked), with the same answer for a node that is
  leaving the tree.
- [ ] Prove: the time to destroy `balls-of-steel` with 10 000 balls, before and after; ThreadSanitizer on a scene that creates and destroys nodes.

## ⚠️ Traps

- `false` detaches the observer: a child being removed from `m_children` before its last notification is answered `false` today.
