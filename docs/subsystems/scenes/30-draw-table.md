# The draw table — what the entities of a scene draw, in rows (2026-12-26)

The render lists (the view, the ray-traced range, each shadow cascade) used to visit every entity a volume touched, at every
frame: take the lock of its components, copy its instances, read each one, and leave nearly all of them. `Scenes::DrawTable`
keeps a small row per entity and per instance instead, that answers "is it for this list?" without touching the entity. The
static entities first (`64e1a160`, under the name `StaticDrawTable`), then the nodes. It replaced the rendering octree, removed the same
day (scenes doc 24 § *The rendering octree is gone*).

Measured (RTX 3070 Ti, i9-14900K, Release; runs `2026-12-26-rtx-3070-ti-static-draw-table` and
`2026-12-26-rtx-3070-ti-draw-table-of-the-nodes`):

| Scene | The lists, per image | Images per second |
|---|---|---|
| `terrain`, 14 000 static entities | 4.39 → 0.82 ms | limited by the GPU (on slower cores: 57 → 69) |
| 10 000 moving balls, unlit | 3.00 → 1.16 ms | 270 → 476 |
| 10 000 moving balls, lit | not profiled | 233 → 405 |
| `city`, `game-logic` | small in both | unchanged, limited by the GPU |

On a laptop (i7-13850HX, RTX 3500 Ada, Windows) the unlit balls go from 117 to 260 images per second, `terrain` does not change (limited by the GPU; run
`2026-12-26-rtx-3500-ada-draw-table-of-the-nodes`). Apple M6: run `2026-12-26-apple-m6-draw-table-of-the-nodes`.

What remains of the 1.16 ms is no longer the search: it is making each drawn instance ready and building its batch
(item `render-lists-rebuilt-every-frame-cpu-cost`).

**Reference.** Unreal Engine 5 keeps the primitives of a scene in flat arrays, moving ones included, culls them by packets, and
caches the draw commands of static meshes; Unity's Batch Renderer Group keeps its instances the same way. Both can also select on
the GPU (GPU Scene, GPU Resident Drawer): this engine still selects on the CPU, a stated gap (item
`render-lists-rebuilt-every-frame-cpu-cost`). The layout follows D. Collin, "Culling the Battlefield" (GDC 2011): flat arrays tested
in blocks beat a tree of pointers.

## The two kinds of rows

| Row | Which entity | Where it lives | Who writes it |
|---|---|---|---|
| **Settled** | a static entity whose three render state slots hold the same state, and that draws nothing that changes by itself | once, among its neighbours in space, from one frame to the next | the render thread, from a mailbox |
| **Published** | any other entity that draws: every node, a static entity that loads, moves, is animated, is culled on its collision model or emits particles | in ONE render state slot, written again at each publication like the rest of the slot | the logic thread, which owns the slot |

`StaticEntity::publishAndRest()` decides for a static entity, on the logic thread. Settled is not "at rest" (scenes doc 29): an
entity that holds a light works at every cycle, the lamp it draws is settled all the same.

A node never settles, even at rest: it has no contract that announces its changes. Its row costs a copy per logic cycle, never per
frame.

## Who writes what

| Piece | Thread |
|---|---|
| `beginPublication()`, `publish()`, `endPublication()`: the published rows of the slot in progress (`Scene::publishStateForRendering()`) | logic, no lock: the exchange of the slots hands them over |
| `settle()`: the announcement of a settled entity, in a mailbox under a mutex, BEFORE the slot is handed over | logic |
| `forget()`: a settled entity left the scene (`Scene::removeStaticEntity()`, under the lock of the static entities) | any |
| `applyChanges()`: takes the mailbox, once per frame, AFTER the slot is latched (`Scene::beginRenderFrame()`) | render |
| The settled rows, their blocks, `preparedInstances()` | render only, no lock |
| `releaseRetired()`: the settled records no frame reads any more are destroyed here, never by the rendering thread | logic |

- ⚠️ **A slot that holds a published row for a static entity hides its settled row** (`Publication::replacedEntities`, applied by
  `applyChanges()`). The mailbox and the slots do not change at the same instant: without it, a frame that latched the slot of before
  the announcement would draw the entity twice, or not at all. A static entity records its number even when it draws nothing in that
  state.
- ⚠️ A static entity goes to rest only once its drawing has settled: at rest without a settled row, no publication would give it
  a row either, and it would vanish.
- The mailbox is never applied in the middle of a frame: the render lists hold raw pointers to the coordinates of the table.
- **What a list points to outlives the frame**: the published rows because the logic thread never writes the slot a frame latched, the
  settled ones because they change only between two frames. The particles emitters alone are still read in their entity: an entity removed
  while a frame is in progress is kept until that frame is over (`Scene::keepRemovedEntity()`), then destroyed by the logic thread
  (`releaseRemovedEntities()`). Before 2026-12-26 the lists kept the address of the coordinates and let go of the node: AddressSanitizer
  caught `renderLightedSelection()` reading an exploded barrel (`game-logic`, action `spawn-explosion`).

## What an entity draws

`AbstractEntity::drawing()` (logic thread) answers an `EntityDrawing`: the instances of the components and what the lists select each
one on (`InstanceSelection`: distances, casts, traced). It is shared by the slots and the settled rows, never written once built,
and built again only when a component came, went or changed its content (`updateEntityProperties()`) or when a setting of an instance
changed (`RenderableInstance::Abstract::selectionVersion()`). An entity that only moves costs a pointer.

## The rows

- One `EntityRow` (48 bytes: box, position, number of instances) per entity. The frames and the instances are read only for what is
  kept.
- They are tested 64 at a time against the box of the block. ⚠️ That box holds the POSITIONS too: the distances are measured from them,
  and a position can lie outside of what the entity draws.
- ⚠️ `AACuboid::merge()` skips a flat box, and `Space3D::isColliding()` refuses one: a block of flat neighbours (lawns, tiles)
  would vanish. Hence the corners merged one by one, and `isWithinReach()` in `Scene.rendering.cpp`.
- The settled rows are sorted along a Morton curve. An entity that leaves makes a hole, one that comes goes to the end; sorted again when
  both exceed an eighth of the table.
- The published rows are in the creation order, not in space: entities created together but far apart make a large block, read whole.
  Sorting them in space was not tried.
- The lists take both kinds together in the creation order: they are the ones of before, in the same order (scenes doc 15 § Tie
  order).

## Instances not drawn yet

An instance in view but outside of its draw range is still made ready (its programs generated), so that nothing stalls when
the camera reaches it. For a settled entity, checked once per target, then remembered (`PreparedInstances`), until the target's render
pass, the material files or the shadow maps switch change. An instance that is drawn, or that belongs to a published entity, is
checked at every frame, as before.

## Changing what a list selects on

`setDrawDistanceRange()`, `setShadowCastingDistance()`, `disableShadowCasting()`, `disableRayTracing()` and `setBakeOnly()` are
copied in the drawing. A node, or a static entity that has not settled, shows the change at the next publication. ⚠️ On an instance
of a static entity already in a scene, call `requestLogics()` on its entity AFTER the change (the console commands do): the instance
does not know its entity. Without it, `Scene::patrolStaticEntities()` notices the change about a second later. A new setting the lists
select on goes in `InstanceSelection::of()` and calls `markSelectionChanged()`.

## Checking it

- `getStateSyncStatistics()` prints the settled entities, their instances, the blocks, the sorts, and the entities published at every
  cycle.
- The proof used on 2026-12-26: a temporary copy of `Scene.rendering.cpp` that selects every entity again, one by one, after each list, and
  compares the instances, their order, distances, boxes and coordinates. 38 scenes, about 230 000 lists on the final code: the only
  difference is an entity removed after the publication the frame draws. Do the same after a change here: a picture does not show an
  instance wrongly left out behind the camera, nor one drawn twice.
- Until 2026-12-26, a console command on a scene with thousands of moving bodies could stay without an answer for minutes, and spoil
  the measurements (`docs/caution-points.md` § *a saturated logic thread kept the main thread out*).
