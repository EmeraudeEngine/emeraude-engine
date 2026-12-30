---
id: animation-constraints
title: Constraints between objects — look at, copy a position or a rotation, follow one of several parents
status: open
priority: unranked
scope: src/Scenes (Node, evaluatePoses), src/Animations
opened: 2026-12-30
tags: [animation, scenes, gameplay]
---

# Constraints between objects — look at, copy a position or a rotation, follow one of several parents

## Why

A node hangs from one parent, or follows one joint. Nothing makes a turret aim at what moves, a camera follow its subject with a delay, or a
weapon go from one hand to the other through a mix of both. Each application writes it by hand, in its own logic, after or before the poses.

Unity has them as components (Aim, Look At, Parent, Position, Rotation and Scale Constraint) and on joints (Animation Rigging); Unreal Engine 5 in
Control Rig and Sequencer. The engine is BELOW them.

**Owner decision, 2026-12-30**: wanted, after the uses of `inverse-kinematics`.

## What remains

- **Aim**: a node, or a joint, turns one of its axes toward a target, the other kept upright.
- **Position, rotation**: copied from a target, on the axes asked.
- **Parent**: a place kept relative to several targets, each with a weight. `Node::attachToJoint()` is the case of one target, a joint.
- Each with a weight, a list of targets, and an order: what is constrained by something goes after it.

To decide with the owner before the code: whether a constraint is an object the node owns or a component, and what a cycle of constraints does.

## ⚠️ Traps

- The moment: after the poses, with the followers (`Scene::evaluatePoses()`), or the aim is a frame late.
- `JointFollowers` already sorts what hangs from what and refuses a cycle: extend it, never a second order beside it.
- What a constraint places is not moved by the physics.

## References

- `docs/subsystems/scenes/31-node-following-a-joint.md`; `src/Scenes/JointAttachment.hpp`. Item `inverse-kinematics` (the gaze is an aim on joints).
