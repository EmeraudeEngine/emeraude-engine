---
id: saphir-displace-function
title: Saphir — vertex displacement from a supplied displace() function
status: in-progress
priority: unranked
scope: Saphir, Graphics/Material
opened: 2026-12-23
tags: [shaders, materials, saphir-v2]
---

# Saphir — vertex displacement from a supplied displace() function

## Why

`surface()` cannot move a vertex; Unreal (World Position Offset) and Unity (Shader Graph's vertex stage) can.
Lot 5 of [`docs/saphir-v2-proposal.md`](../saphir-v2-proposal.md), § 4.3. Written and verified on Linux (2026-12-24): how it
works and what was measured is [graphics topic 46](../subsystems/graphics/46-materials-written-in-a-file.md) § *Moving the
vertices*.

## Owner decisions (2026-12-24, before the code)

- **Space: object.** `displace()` receives the object-space position (and the world position, read only, for a phase that is
  continuous between objects) and gives the displaced object-space position: Unity's vertex stage, and the engine's own chain
  (skinning, then the wind, then `displace()`). Not kept: a world-space offset applied after the model matrix (Unreal's World
  Position Offset), which every pass would have to apply after its own transform.
- **Normals: the author may write them.** `displace()` may give a normal; without it the original one stays (Unity's model;
  Unreal does not correct them either). Not kept: three calls a vertex to derive it; never corrected (the wind's state).
- **Clock: the one of `surface()`** (`i.time`, the renderer's `shaderTime()`), with its PREVIOUS value added to the view blocks
  for the motion vectors. Not kept: the wind's clock of the instance-transforms header (another clock than the fragment's, not
  folded, absent for instanced renderables and cubemap targets).
- **Bounds: a mandatory `"MaxDisplacement"`**, which grows the object's bounding volume; a material with `displace()`
  and without the key is refused at the load (Unreal's Bounds Extension / Max World Position Offset). In the units of the
  object, as the displacement itself (decision 1): metres for an object at scale 1.
- **File: a second one, key `"Displace"`**, compiled in the vertex stage only; `"Source"` stays the file of `surface()`. Not
  kept: both functions in one file (a fragment-only built-in in the text would not compile in the vertex stage).
- **Physics: the geometry's box** (after the review): the automatic collision shape does not grow by `MaxDisplacement`, only the
  visible volumes do, as in Unreal and Unity. Not kept: a grown collision box.
- **A surface drawn by a mesh shader refuses the displacement** with a message (after the review): its stage is not given the
  material's set. Below Unreal's Nanite. Not kept: drawn undisplaced; supported in this lot.
- Without an objection from the owner: the rays see the undisplaced geometry, as for the wind (owner, 2026-09-21, graphics
  topic 21).

## What remains

- [ ] Verify on Windows and macOS (MoltenVK), 0 `VUID-`: Release and Debug builds; the displaced crate against a really moved
      one, with its three kinds of shadow; the motion vectors under the temporal anti-aliasing; the bounds; the refusals; the
      live editing of the `Displace` file.
- [ ] Not run on any OS: a skinned mesh displaced (its previous pose feeds the previous call); a mesh blown by the wind AND
      displaced; an instanced renderable (per-instance model matrix); a multi-layer mesh with one displacing layer; a cubemap
      or a render-to-texture view of a displaced object.
- [ ] Minor defaults taken while coding, the owner may overrule: a variant may give its own `MaxDisplacement` but never a
      `Displace` file; a `Displace` file that does not compile draws the material in magenta and leaves the vertices in
      place; a terrain, an ocean, an imposter, a beam, a path and a sprite refuse a displacing material when their program
      is made; on the frame of the hourly fold of the clock no motion is reported; any finite `MaxDisplacement` above 0 is taken.

**Done when** there is no detached shadow and no ghosting under TAA (reached on Linux, RTX 3070 Ti, 2026-12-24).

## ⚠️ Traps

- The ray-tracing geometry and the physics do not know the displacement (topic 46 § Known gaps); the visible bounds know
  the declared maximum only.
- A generator enables the displacement BEFORE it asks for the velocity outputs, or the motion vectors are silently those of the
  undisplaced vertex (topic 46 § *Moving the vertices*).

## References

- `mesh-shader-displaced-surface`: displacement of a mesh-shader surface, a separate item.
