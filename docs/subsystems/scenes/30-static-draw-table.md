# The static draw table — what the static entities draw, kept from one frame to the next (2026-12-26)

The render lists (the view, the ray-traced range, each shadow cascade) used to visit every static entity of the octree sectors
a volume touched, at every frame: take the lock of its components, copy its instances, read each one, and leave nearly all
of them. `Scenes::StaticDrawTable` keeps a small row per entity and per instance instead, that answers "is it for this
list?" without touching the entity.

On the testbed's `terrain` (13 970 entities, 79 638 instances), the two list functions go from 4.39 to 0.81 ms per image on an
i9-14900K, the lists and the picture unchanged. Images per second: nothing on that machine, whose GPU is the limit there; 57.5 to
68.6 with the process held on the efficiency cores (run `docs/rundb/2026-12-26-rtx-3070-ti-static-draw-table.md`).

**Reference.** Unreal Engine 5 keeps the primitives of a scene in flat arrays and caches the draw commands of static meshes;
Unity's Batch Renderer Group keeps its instances the same way. Both can also select on the GPU (GPU Scene, GPU Resident
Drawer): this engine still selects on the CPU, a stated gap (item `render-lists-rebuilt-every-frame-cpu-cost`). The layout
follows D. Collin, "Culling the Battlefield" (GDC 2011): flat arrays tested in blocks beat a tree of pointers.

## The two states of an entity

| State | When | What a frame reads |
|---|---|---|
| **Settled** | its three render state slots hold the same state, and nothing it draws changes by itself | the copy in the table (`SettledEntity`), never the entity |
| **Live** | anything else: loading, moving, animated, culled on its collision model, an emitter of particles | the entity, in the slot the frame latched, as before |

`StaticEntity::publishAndRest()` decides, on the logic thread. Settled is not "at rest" (scenes doc 29): an entity that
holds a light works at every cycle, the lamp it draws is settled all the same (501 of the 745 static entities of the testbed's
`city` are active, 48 are live).

## Who writes what

| Piece | Thread |
|---|---|
| `follow()`, `settle()`: the announcements, in a mailbox under a mutex. ⚠️ `follow()` comes BEFORE the slot is written | logic |
| `forget()`: the entity left the scene (`Scene::removeStaticEntity()`, under the lock of the static entities) | any |
| `applyChanges()`: takes the mailbox, once per frame, AFTER the slot is latched (`Scene::beginRenderFrame()`) | render |
| The rows, the blocks, `liveEntities()`, `preparedInstances()` | render only, no lock |
| `releaseForgotten()`: the removed entities are destroyed here, never by the rendering thread | logic |

- ⚠️ Never applied in the middle of a frame: the render lists hold raw pointers to the coordinates of the table.
- An announcement applied one frame early is harmless: the latched slot still holds the previous state.
- The coordinates a list points to are the table's own copy, or belong to an entity the frame holds (`liveEntities()`):
  an entity removed in the middle of a frame is safe.
- ⚠️ The nodes follow the same rule outside of the table: a node removed while a frame is in progress is kept until that frame is
  over (`Scene::keepRemovedNode()`, `beginRenderFrame()` / `endRenderFrame()`), then destroyed by the logic thread
  (`releaseRemovedNodes()`). Before 2026-12-26 the lists kept the address of the coordinates and let go of the node: AddressSanitizer
  caught `renderLightedSelection()` reading an exploded barrel (`game-logic`, action `spawn-explosion`).

## The table

- One `EntityRow` (48 bytes: box, position, range of instances) per entity, one `InstanceRow` (16 bytes: distances, casts,
  traced) per instance. The names, the frames and the instances are in `SettledEntity`, read only for what is kept.
- The rows are sorted along a Morton curve, and tested 64 at a time against the box of the block. ⚠️ That box holds the
  POSITIONS too: the distances are measured from them, and a position can lie outside of what the entity draws.
- ⚠️ `AACuboid::merge()` skips a flat box, and `Space3D::isColliding()` refuses one: a block of flat neighbours (lawns, tiles)
  would vanish. Hence the corners merged one by one, and `isWithinReach()` in `Scene.rendering.cpp`.
- An entity that leaves makes a hole, one that comes goes to the end; sorted again when both exceed an eighth of the table.
- The rendering octree holds the nodes only. The candidates of the table, of the live entities and of the octree are put
  in the creation order together: the lists are the ones of before, in the same order (scenes doc 15 § Tie order).

## Instances not drawn yet

An instance in view but outside of its draw range is still made ready (its programs generated), so that nothing stalls when
the camera reaches it. Checked once per target, then remembered (`PreparedInstances`), until the target's render pass, the
material files or the shadow maps switch change. An instance that is drawn is checked at every frame, as before.

## Changing what a list selects on

`setDrawDistanceRange()`, `setShadowCastingDistance()`, `disableShadowCasting()`, `disableRayTracing()` and `setBakeOnly()` are
copied in the table. ⚠️ On an instance already in a scene, call `requestLogics()` on its entity AFTER the change (the console
commands do): the instance does not know its entity. Without it, `Scene::patrolStaticEntities()` notices the change about a
second later (`RenderableInstance::Abstract::selectionVersion()`). A new setting the lists select on goes in `InstanceRow::of()`
and calls `markSelectionChanged()`.

A change shows with the publication that follows it, not in the frame in progress.

## Checking it

- `getStateSyncStatistics()` prints the settled entities, their instances, the live ones, the blocks and the sorts.
- How it was proven: a temporary probe selected every entity again in every list of every frame, without the table, and compared
  entity, instance, order, distances, box and coordinates. 33 scenes, more than 200 000 lists: no difference, except for an
  entity whose setting had just been changed (one or two frames, by design).
