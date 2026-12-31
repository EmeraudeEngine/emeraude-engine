## Octree storage and traversal — `Scenes/OctreeSector.hpp` (2026-08-09)

**Storage invariant: one element, one sector — the deepest that FULLY CONTAINS it.**
`insertWithPrimitive()` descends only into a subsector that entirely contains the primitive
(`isFullyContaining()`); otherwise the element stays where it is. It replaces the former
*all-levels* storage, where an element was copied into every sector it touched at every depth —
the cause of the 104 GB above.

**Completed 2026-10-02 — every operation keeps it** (until then `expand()` still copied, see below):

| Operation | What it does |
|---|---|
| `insert()` | descends while a child contains the element entirely, stores it there; an element already filed, in whatever sector, is refused (until 2026-12-26 it was filed a second time) |
| `expand()` | MOVES each element into the child that contains it entirely; a straddler stays in the parent |
| `collapse()` | pulls every descendant's element back up before releasing the children (they lived in ONE sector) |
| `update()` | keeps the element in its sector while that sector still contains it whole and no child does, else takes it out and files it again from the root; an element outside the root stays AT the root |
| `updateOrInsert()` | the same for an element that may not be filed yet; an element outside the root is in NO sector, and the answer is `false` |
| `erase()` | takes the element out of its sector |
| `forEachElement()` | every element of the subtree, each ONCE — the way to list "all elements" (`elements()` is ONE sector's own set) |
| `getFirstElementNamed()` | searches the subtree, not one sector |
| auto-collapse (`isStillLeaf()`) | counts the SUBTREE (`subtreeElementCount()`), not the sector's own set |

**The sector of an element is known, never searched (2026-12-26, owner decision).** The root makes an index, element → sector, that all its
sectors share. `hold()` and `release()` are the only two functions that put an element in a sector or take it out, and they keep it; `expand()`,
`collapse()` and the destructor go through the same rule. A re-file is a lookup plus "does this sector still hold it", whatever the size of the octree.
- Why: `updateOrInsert()` erased then inserted, and `erase()` walked the whole octree to find the element. With 10 000 moving balls that was 78 ms per logic
  cycle at the start and 540 ms after 900 cycles, because the octree splits where the balls pass and does not merge (the scene leaves the automatic collapse
  off): 13 600 sectors, 2300 of them holding something. 85 to 99 % of the balls went back to the sector they came from.
- The reference engines do the same: Box2D and PhysX keep a handle per body into their broad phase.
- Proven by a random test of the old and the new header side by side (4 seeds × 12 000 operations, boxes and points, on the borders and out of the root):
  every element in the same sector at each check; ASan and UBSan silent; with the automatic collapse too, each element in one sector, the count right.
- ⚠️ The index holds raw pointers to the sectors: a sector destroyed with elements takes them out of it. Never write to `m_elements` directly.

⚠️⚠️ **What the leftover copy did (2026-10-02, citadel):** `expand()` kept a splitting sector's elements AND
inserted them in every child they touched (`insert()` tests overlap, not containment). An element filed before a
split lived in 2 to 7 sectors — about a hundred of citadel's statics (towers, merlons, stairs) were met 2 to 7 times
per physics cycle. A gate guard (a P4 kinematic character) met ITSELF: 0.91 m of penetration with its own capsule,
normal +Y, three depenetration passes pushed it 2.3 m under the one-sided ground, and it fell forever. It depended
on whether the paladin was filed before or after a split (4/4 falls polled from the first frames, 0/3 otherwise);
after: 0 duplicates and 0 falls in 4 runs, the 32-station bench bit-identical to before (no duplicate there).
`Scene::rebuildPhysicsOctree()` transferred only the ROOT's elements (the rendering rebuild had been fixed, this one
not); projet-alpha's `Act::processLogics()` walked the root of its actor octree (past 256 actors the actors added
after the split were never processed) and called `update()` inside that walk — both now use `forEachElement()`, the
Act into a reused vector before anything moves. The physics step reports a duplicated body in Debug
(`adjacent_find` after its creation-order sort). The rendering gathers' stamp
(`AbstractEntity::markCollectedByRenderingGather()`) is redundant now and stays as a cheap guard.

> [!CAUTION]
> **The invariant changes what a traversal must read, and getting that wrong is silent.**
>
> An element that straddles a boundary now sits on an INNER node. The bigger it is, the higher it
> sits: **a ground plane straddles every boundary and lives at the ROOT.** Two consequences, both
> of which shipped as bugs before being caught:
>
> 1. **Reading `sector.elements()` of leaves only misses everything large.** The physics broad
>    phase did exactly that (the former leaf-only traversal + `elements()`), so no body was ever offered the
>    ground as a collider — **you fall through the floor**, with no error anywhere.
> 2. **`m_elements.empty()` no longer proves an empty subtree.** An inner node can hold nothing
>    while its children are full, so the old early-exit prunes populated branches.
>
> **Contract (rewritten 2026-09-03):** `forEachSector()` visits EVERY sector that owns at least one
> element — inner nodes included, that is where every straddling element lives — and hands the
> callback `(sector, candidates, ownedOffset)`, where `candidates` is `elements of ALL ancestors ∪
> sector.elements()` accumulated on the way down into a single reused buffer — their ADDRESSES in the
> sectors since 2026-12-27 (`std::vector< const std::shared_ptr< element_t > * >`): copying the pointers wrote the
> count of every element, twice per walk. They hold as long as the octree is not modified. Never call
> `elements()` on a sector to build a query result.
>
> **The pairing rule — and the ONLY rule.** A caller that tests pairs tests, at each sector,
> `owned × owned` and `owned × inherited`, nothing else. Every pair whose bounds can overlap is then
> produced **exactly once**: two elements owned by the same sector meet there; an element owned by
> a descendant meets an element owned by an ancestor at the DESCENDANT, where the latter is
> inherited; two elements owned by disjoint subtrees have disjoint bounds by the storage invariant.
> **No cross-sector deduplication exists, and none must come back.** A caller acting per element
> acts on the OWNED range `[ownedOffset, size)` only — each element is owned by exactly one
> sector — and reaches the subtree of that sector with `forTouchedSector(aabb)`.
>
> ⚠️⚠️ **What the previous contract cost — measured (2026-09-03, projet-alpha `game-logic`, 121
> nodes, 138 static entities, RTX 3500 Ada, validation layers ON).** The former `forLeafSectors()`
> visited leaves only, so the physics phase 2 paired ALL candidates in EVERY leaf and deduplicated
> with a `std::unordered_set< uint64_t >` of pair keys. Every inherited × inherited pair — the
> player, the walls, the crate at the origin, anything straddling a split plane — was re-hashed
> once per leaf below it. The logic thread was **CPU-saturated at 22.8 ms per tick (p50; p90
> 28.2 ms)**, every cycle over the 16.7 ms budget, **99 % of it in `resolveCollisions()`** (hash
> insert ≈ 57 %, `createEntityPairKey` ≈ 8.5 %). The owner attributed the slowdown to the Aug 26
> two-state synchronisation commits; the measurement said otherwise — `publishStateForRendering()`
> and the node logic were under 1 % combined. After the rewrite the same thread spends
> **≈ 1.2 s of CPU over 15 s (≈ 1.3 ms per tick, 12× less)**, all of it in the narrow phase
> (`OrientedCuboid::set`, `detectCollisionMovableToMovable`), zero warnings, zero VUID.
> **Rule:** a "dedup set" that grows with the number of sectors is not an optimisation, it is the
> symptom of a traversal that produces duplicates. Fix the traversal.
>
> ⚠️ `ownedOffset` is not decoration. Candidates before it are INHERITED, and any per-sector
> predicate is unsound for them — `isTouchingRootBorder()` in particular: an inherited element may
> straddle the world edge while being met in a sector that does not touch it. Only elements the
> sector OWNS are fully inside it.
>
> ⚠️ The leaf-only version also had a **correctness hole**: `resolveCollisions()` phase 1 corrected
> a straddling body in the FIRST leaf that met it, against that leaf's candidates only — the statics
> owned by the sibling leaves it also straddled were never tested. Phase 1 now runs each movable
> once, at its owning sector, against the inherited statics plus `forTouchedSector(aabb)` over the
> sector's subtree (`Scene::accumulateStaticEntityCorrections()`).

### The rendering octree is gone (2026-12-26)

The scene keeps ONE octree, the physics one. From 2026-09-25 to 2026-12-26 the render lists queried a second one
(`Scene::gatherRenderingCandidates()`), where every entity was filed by its render box; `docs/caution-points.md` tells what it
gained over walking every entity, and its defects (an entity drawn once per sector copy, a node that stayed in its first sector, a
removed node drawn forever). The draw table replaced it (scenes doc 30): nothing read the octree any more, and re-filing 10 000 moving
balls in it cost 10 to 12 % of a logic cycle (run `2026-12-26-rtx-3070-ti-rendering-octree-removed`; 7 to 10 % on an Apple M6, run
`2026-12-26-apple-m6-rendering-octree-removed`; 12 to 14 % on Windows, run `2026-12-26-rtx-3500-ada-rendering-octree-removed`). Removed with it: `rebuildRenderingOctree()`, its overflow,
`AbstractEntity::takeRenderBoxChange()`, `SceneOctreeOptions::renderingOctreeAutoExpandAt` / `renderingOctreeReserve`, and its half of
`getSectorSystemStatistics()`.

- `OctreeSector< element_t, false >` stays: it files an element by its visual extent, or its position. An application uses it for its
  own elements (projet-alpha's `Act` files its actors in one).
- ⚠️ **What selects for a frame goes in the draw table, never in an octree again**: a moving entity costs a row to copy there, against a
  search and a filing here.

⚠️ **A scene is not drawn before its first state publication** (`Scene::hasPublishedStateForRendering()`, gated in
`Core::renderingTask()`): the render thread's triple-buffer slot 0 is never written before it, so the first frame read every entity at
the ORIGIN — `terrain` drew 817 745 LOD-0 tree instances, 55.7 G triangles, and hung the macOS/Windows GPUs (`docs/caution-points.md`
§ *NEVER-WRITTEN slot*).

⚠️⚠️ **An entity leaves the physics octree ONLY through `SubNodeDeleting`** (or `removeStaticEntity()`), and the octree holds it by
`shared_ptr`: a node removed without that notification is not freed, and it stays a body. `Node::destroyChild()` was a bare map erase and
`destroyChildren()` never announced the descendants — a retired explosion sprite stayed drawn and traced, and pushed `game-logic` from 54
to 202 ms per frame (fixed 2026-09-26: every removal path now announces every node of the subtree, `trimTree()`'s teardown). Never remove
a child from a node's map by any other route. `docs/caution-points.md` § *a node removed by `destroyChild()` stayed DRAWN and TRACED
forever*.
⚠️ **What left is never filed again** (2026-12-31): a node is declared removed BEFORE `SubNodeDeleting`, a static entity before its components are cleared, and `checkEntityLocationInPhysicsOctree()` files
nothing that is. Without it the clearing of the components, announced after the erasure, put back a node which has a shape of its own. `docs/caution-points.md` § *a removed node stayed an invisible
solid*.
⚠️ Leaving the scene is not the end of an entity: the frame in progress may point into it (its particles emitters).
`Scene::keepRemovedEntity()` holds it until that frame is over (scenes doc 30 § Who writes what).

### When the scene refiles an entity (2026-10-02)
`Scene::checkEntityLocationInPhysicsOctree()` (`checkEntityLocationInOctrees()` until 2026-12-26) files an entity where its collision
model is. It runs on a content notification (any thread; `setCollisionModel()` notifies too, so a body enters the physics step at
once), after the physics step for the bodies it moved, and in the logic cycle's node crawl for a COLLIDABLE node whose
`processLogics()` reports a move OR whose world frame changed since its last logic-thread filing (`AbstractEntity::movedSinceFiled()` /
`recordFiledFrame()`, position + upward + backward). The second test catches what a node's own `processLogics()` never reports: a child
moved by its parent, a frame set by a component, an animated hierarchy — before it, such a node stayed in its first sector.
Until 2026-12-26 that second test asked for a RENDERABLE node: a collidable child that draws nothing, moved by its parent, was not
re-filed. A node that does not collide is filed nowhere.
**A static entity too, since 2026-12-31**: it never reports a move (`StaticEntity::onProcessLogics()`), so one put elsewhere by hand or by an animation stayed filed where it was first, and nothing
far from there met it: a box put on it at its new place fell through. It passes the same second test in the loop of the static entities. The frame filed holds the scale as well.
Accepted on the three OS (engine `86a4fc38`, 2026-10-02): macOS M2 and Windows NVIDIA keep the car's four wheels
visible to x -202 in citadel (before, they vanished once the car left its first sector), the physics bench is
identical in full state, and 10 demos are clean (0 new `VUID-`).
