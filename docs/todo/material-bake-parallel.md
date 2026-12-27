---
id: material-bake-parallel
title: Bake the materials of a store in parallel
status: parked
priority: unranked
scope: tools/texture-bake/MaterialBake.cpp
opened: 2026-10-22
tags: [textures, tools]
needs: [quiet-machine]
---

# Bake the materials of a store in parallel

**Parked by the owner, 2026-12-27**: an idea, not a defect and not urgent; set aside so that the board shows the work in progress. Taken up on their word.

## Why

`EmeraudeTextureBake --materials` (graphics § 40, L3) bakes the definitions one after the other (Metals: 13 in 13.7 s).
A finished product's store (T15) holds hundreds; the glTF tool already bakes in parallel.

## What remains

- Bake the entries on a bounded pool (the encoder is already multi-threaded per texture: measure which level pays).

## References

- `docs/subsystems/graphics/40-gpu-textures-store.md` § Implementation (L3).
