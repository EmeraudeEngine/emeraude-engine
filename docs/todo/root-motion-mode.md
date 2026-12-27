---
id: root-motion-mode
title: Root-motion mode for skeletal animation
status: parked
priority: medium
scope: Animations
opened: unknown
tags: [animation, humanoid]
---

# Root-motion mode for skeletal animation

**Parked by the owner, 2026-12-27**: an idea, not a defect and not urgent; set aside so that the board shows the work in progress. Taken up on their word.

## Why

Industry-standard locomotion, and a requirement for production-grade runtime quality on humanoid
characters: extract the root delta per frame from skeletal clips and feed it back to the actor as
actual displacement (foot planting, no foot sliding, animation-driven speed).

## What remains

- [ ] Companion mode to `LoaderOptions::stripRootMotion` (which kills horizontal root translation
  at load): the new mode KEEPS it and routes it through `MovableTrait`.

## State (2026-10-13)

- `stripRootMotion` acts only in `FBXLoader::loadAnimationClipsOnly()` (moved: the root joints' translation is zeroed in
  `FBX::analyseClipsOnly()`, `src/Scenes/Loaders/FBXParser.cpp`, which `loadAnimationClipsOnly()` calls since engine 5332a95e). The glTF loader ignores it and warns
  (`GLTFLoader::load()`, `src/Scenes/Loaders/GLTFLoader.cpp`): a glTF clip always keeps its root motion today, so the new mode must
  cover glTF clips too.

## Origin

Inherited from the historical root `TODO.md`.
