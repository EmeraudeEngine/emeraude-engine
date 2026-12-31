---
id: ground-commands-accept-an-unknown-material
title: The ground commands accept a material that does not exist
status: open
priority: high
scope: Scenes/Manager.console.cpp (groundMaterial)
opened: 2026-12-31
tags: [console, ground, materials, defect]
---

# The ground commands accept a material that does not exist

## Why

`setGround(NoSuchMaterial)` answers "Ground set with material 'NoSuchMaterial'." (2026-12-31): the container gives its default material for an unknown name, so the "not found" of the command is never reached. The same
function serves `createScene()`. A wrong name is taken for a success, as the sky of `createScene()` was until the owner decided on 2026-09-27 that an unknown one is an error.

## What remains

- Refuse the unknown name in `groundMaterial()`, before anything is built, as `createScene()` does for its sky (`isResourceExists()`), for every class of material of the store; the answer says how to list them.
- Look at the other commands that take a material name (`addMesh`, `addTexturedShape`).
- Proof: the refusal, and a known name of each class.
