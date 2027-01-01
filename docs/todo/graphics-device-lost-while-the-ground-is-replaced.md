---
id: graphics-device-lost-while-the-ground-is-replaced
title: The graphics device was lost while the ground of the active scene was replaced again and again
status: open
priority: high
scope: Scenes/Scene.hpp (setGroundLevel), Scenes/SceneMetaData, Graphics/Material (retirement of what a frame reads)
opened: 2027-01-01
tags: [device-lost, ray-tracing, ground, console, defect]
needs: [ray-tracing]
---

# The graphics device was lost while the ground of the active scene was replaced again and again

## Why

Seen ONCE, on 2027-01-01 (RTX 3070 Ti, driver 620.70.10, Release, engine 59b945c1, window-less, the validation layer loaded, lighting lane of the settings): six `setGround()` 0.25 s apart on the active scene, then
two `createScene()`. The engine stopped by itself with the exit code 98, 0 `VUID-` before.

- The materials, in order: an unknown name (the default one was drawn), `Grounds/Pavement003`, `Debug/ParticleRing` (a file material), `Grounds/TerrainLayers` (layered: its images were still loading when it was
  replaced), `default` twice.
- Kernel log: `Xid 13 … Graphics SM Warp Exception … MMU Fault` on several units at the same program address, then `Xid 109 … CTX SWITCH TIMEOUT` 3 s later: a SHADER of the graphics queue read an address which was
  no longer mapped.
- The last marker of the graphics queue: `frame:scene`, begun and ended. The loss was reported by `Queue::submit` while the next ground built its acceleration structure.
- The corrected binary ran the same materials 3 s apart on the `ScreenSpace` lane, then four `createScene()`: no loss. Neither the pace nor the lane is proven to be the cause: both changed.

Known neighbours: the retirement contract (`docs/subsystems/vulkan/12-critical-deferred-destruction-contract.md`), items `rt-device-lost-game-logic` and `crash-exit-code-98-after-stopping-80d5c2`.

## What remains

- Reproduce it: the same series, 0.25 s apart, ray-traced lane, one instance alone; then with the `ScreenSpace` lane; then without the layered material.
- Find what is freed too early: a buffer read through its address (the vertices and indices of a hit surface), or a texture of the layered material released during its loading.
- Proof: 200 replacements in a row on each lane, 0 loss, 0 `VUID-`.

## ⚠️ Traps

- Each loss freezes the screen of the machine for about 3 s when it is the card which draws the desktop: tell the person in front of it first.
- `Scenes` commands which prepare a resource wait for nothing: a script goes much faster than a person.
