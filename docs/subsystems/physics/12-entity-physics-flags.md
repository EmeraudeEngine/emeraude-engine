## Entity Physics Flags

AbstractEntity uses minimal flags for physics control:

| Flag | Purpose | Check Method |
|------|---------|--------------|
| `IsCollisionDisabled` | Skip collision detection | `isCollidable()` (inverted) |
| `IsSimulationPaused` | Skip gravity/drag | `isSimulationPaused()` |
| `IsCollisionAuthored` | `setCollidable()` decided the collision state | (internal) |
| `IsPassedByCharacters` | The characters and the entity go through each other: neither an obstacle, nor pushed, nor a ground for their feet. The rest of the scene meets it (2026-12-31, [`../scenes/33-ragdolls.md`](../scenes/33-ragdolls.md)) | `isPassedByCharacters()` |
| `IsLeavingUnnoticed` | What sleeps against it goes on sleeping when it leaves its place: removed, moved, no longer solid (2026-12-31, [`02-physics-specific-rules.md`](02-physics-specific-rules.md) § The places solids leave) | `isLeavingUnnoticed()` |

### Who decides `isCollidable()` (2026-09-28)

- **The author, when they say so.** `setCollidable(bool)` is FINAL: it raises `IsCollisionAuthored` and
  `onComponentsUpdated()` never derives the state again. A change notifies the scene
  (`onContentModified()`), which inserts the entity in the physics octree or ERASES it from it
  (`Scene::onEntityContentModified()`).
- **Otherwise, the mass.** Without an authored decision, `onComponentsUpdated()` derives it: collidable
  when at least one component declares a non-null mass.
- ⚠️ **A static solid needs NO mass — it needs `setCollidable(true)`.** The constraint solver reads an
  inverse mass of 0 for every static and non-movable body (`SoftStepSolver`, physics overhaul P2), so a wall is infinitely heavy
  whatever it declares. Before 2026-09-28 the only way in was a FICTITIOUS mass (`GameLogic`'s
  buildings, `Liminal`'s `solidStone()`), and `onComponentsUpdated()` overwrote `setCollidable()` both
  ways on every component update: `citadel` was entirely walk-through, and a cloud made non-solid
  would have turned solid the moment a component with a mass joined it.
- ⚠️ The erasure happens on the content notification ONLY, never in
  `checkEntityLocationInPhysicsOctree()`: that one runs on every cycle for every moving node (`erase()` walked the whole
  octree when this was decided; it is a lookup since 2026-12-26, scenes doc 24).
- ⚠️ `setCollidable()` notifies through `shared_from_this()`: call it on an entity already owned by a
  shared pointer (after the Toolkit or the scene created it).
- **The contact of a massless solid**: since 2026-12-17 the contact is the SURFACE's, massive or not —
  `AbstractEntity::contactProperties()`, from the entity's override or its first shaping component's physical
  material ([`20-physical-material-and-contact.md`](20-physical-material-and-contact.md)). From 2026-09-28 to
  2026-12-17 a massless solid declared it with `BodyPhysicalProperties::contactMaterial(bounciness, stickiness)`
  (removed). A mass of 0 has an inverse of 0 in the constructor and in `setMass()` (it was +inf).

**Removed flags** (now derived from actual state):
- ~~`HasBodyPhysicalProperties`~~ → Use `bodyPhysicalProperties().mass() > 0`

**Physics participation conditions:**
```cpp
hasMovableAbility()                    // Node (not StaticEntity)
&& !isSimulationPaused()               // Simulation active
&& getMovableTrait()->isMovable()      // Movement enabled
&& hasCollisionModel()                 // Has collision primitive
&& isCollidable()                      // Collision not disabled
```

See: `AbstractEntity.hpp:IsCollisionDisabled`, `AbstractEntity.hpp:IsSimulationPaused`
