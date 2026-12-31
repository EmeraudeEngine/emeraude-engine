---
id: console-ground-covers-a-quarter-of-the-scene
title: The ground set by the console covers a quarter of the scene
status: open
priority: high
scope: Scenes/Manager.console.cpp (setGround)
opened: 2026-12-31
tags: [console, ground, defect]
---

# The ground set by the console covers a quarter of the scene

## Why

`setGround()` says "a flat ground spanning the active scene boundary". It gives `Scene::boundary()`, half of the width of the scene, as the WIDTH of the ground: a scene of 200 m gets a ground of 100 m, and
everything beyond 50 m from the centre has none. Seen on 2026-12-31 in `collision-debug` (`projet-alpha`), boundary 100 m: `getGroundLevel(49, 16.17)` answers a `surface` of 0, `getGroundLevel(51, 16.17)` null,
where it was 0 before the command; a box that lay at x 73.6 falls out of the world.

## What remains

- Give `Scene::size()` to `BasicGroundResource::load()`, for the size and for the multiplier of the texture coordinates (the texture is stretched twice as much today: check what it looks like).
- Proof: `getGroundLevel()` near the four edges, and the bodies of the bench still on the ground after the command.

## References

- `Scene::boundary()`, `Scene::size()`; `BasicGroundResource::load(float gridSize, …)`.
