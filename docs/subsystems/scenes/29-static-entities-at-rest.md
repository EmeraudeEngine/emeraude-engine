# Static entities at rest — the logic cycle visits only what has something to do (2026-12-25)

A static entity with nothing to do is left out of `Scene::processLogics()` and of `Scene::publishStateForRendering()`
until something changes. Before, both walked every static entity at every cycle, changed or not: on the testbed's
`terrain` (13 950 static entities, forest cells that never move) the logic thread was full and the world ran in slow
motion on a slower processor. After: 32 of 14 002 visited, the logic thread from 95 to 99 % of a core to 1.3 to 1.5 % on an
i9-14900K, the picture unchanged (run `docs/rundb/2026-12-26-rtx-3070-ti-static-entities-at-rest-again.md`, which corrects
the one of 2026-12-25); from 77 to 78 % to 1.1 % on an Apple M6 (run `2026-12-26-apple-m6-static-entities-at-rest-validation`). On an i7-13850HX the
world ran at half speed, 30 cycles per second: it is back at 60, and the images per second rise by 16 to 24 %
(run `2026-12-26-rtx-3500-ada-static-entities-at-rest-validation`).

**Owner decision (2026-12-25): each object signals its own change.** The alternative weighed was to copy the whole
previous state of the scene into the slot at every cycle: simpler, but it keeps a cost at every cycle. The equivalent
elsewhere: Unreal Engine 5 updates a component's render state only when it is marked dirty and ticks only what asks
for it; Unity re-uploads the transforms that changed.

## The mechanism

| Piece | Where |
|---|---|
| The active list: the static entities the cycle visits and publishes, in the order of the whole map | `Scene::m_activeStaticEntities` |
| "Visit me again": sets what is left to do, and queues the entity when it was at rest | `StaticEntity::requestLogics()`, `Scene::requestStaticEntityLogics()` |
| The requests join the active list, before the logic walk and again before the publication | `Scene::collectRequestedStaticEntities()` |
| One logic cycle, one publication, then the decision to rest | `StaticEntity::runLogicCycle()`, `StaticEntity::publishAndRest()` |
| Does this component have work at EVERY cycle? | `Component::Abstract::needsLogics()`, true by default |
| The safety net: every static entity at rest is checked about once per second | `Scene::patrolStaticEntities()` |

An entity goes to rest when, at the end of a publication:

1. its last change has been seen by a logic cycle and written into the THREE render state slots
   (`StaticEntity::m_pendingWork`, one bit per slot and one for the logic). ⚠️ A count of three publications would be
   wrong: the slots do not come round in turn, the logic alternates between two of them while the renderer keeps the third;
2. it has no animation, playing or paused (whoever holds a paused animation can resume it without telling the entity);
3. its culling extent does not come from its collision model (its shape changes without notice);
4. none of its components needs a visit at every cycle.

A node is still visited at every cycle: its world frame depends on its parents.

## Writing a component, or changing one

- `needsLogics()` answers true unless overridden: a component is visited as before, nothing to do.
- Answer false only when each change made outside of `processLogics()` reaches the entity: `ComponentContentModified`,
  `ComponentBoundariesModified`, an animation added (`Component::Abstract::onAnimationAdded()`), or
  `parentEntity().requestLogics()`. `Visual` and `MultipleVisuals` do; the lights, the volumes, the emitters, the
  cameras and the modifiers do not (few of them, and most change at every cycle).
- ⚠️ **A loading thread never asks for a visit**: the entity may be going away while it notifies. A component built on a
  renderable still loading stays active until `onResourceLoaded()` (`m_awaitingRenderable`).
- A setting the render lists select an instance on (its draw or shadow distance…), changed on an instance already in a scene,
  also needs `requestLogics()`: the lists read a copy (scenes doc 30).
- A new setter of `StaticEntity` ends with `onLocationDataUpdate()`, which asks for the visit.
- The request comes AFTER the change is written; the logic thread clears each bit BEFORE the work it stands for.

## Checking it

- `getStateSyncStatistics()` gives the number of static entities and how many are active.
- A Debug build compares the published coordinates of each entity at rest with its own during the patrol, and logs
  `changed without asking for its publication` with the entity's name. That line is a defect.
- What the patrol catches in every build: an instance the rendering thread found broken (it does not know its entity),
  a material that became animated, instances rewritten straight through `RenderableInstance::Multiple`. The entity is
  visited again within 64 cycles.
