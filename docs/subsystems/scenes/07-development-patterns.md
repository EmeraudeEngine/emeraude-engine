## Development Patterns

### Creating a Dynamic Object (Node)
```cpp
// Create as child of existing Node
auto player = scene->root()->createChild("player", initialPos);

// Add Components
player->newVisual(meshResource, castShadows, receiveShadows, "body");
player->newCamera(90.0f, 16.0f/9.0f, 0.1f, 1000.0f, "player_cam");

// Configure physics
player->bodyPhysicalProperties().setMass(80.0f);
player->enableSphereCollision(true);
```

### Creating Static Geometry (StaticEntity)
```cpp
// Create via Scene
auto building = scene->createStaticEntity("building_01");
building->setPosition(worldPos);

// Add Visual and Light
building->newVisual(buildingMesh, true, true, "main");
building->newPointLight(Color::Warm, 100.0f, 20.0f, "lamp");
```

### Hierarchy (vehicle with wheels)
```cpp
// Parent vehicle
auto vehicle = scene->root()->createChild("vehicle", vehiclePos);
vehicle->newVisual(carBodyMesh, true, true, "body");

// Child wheels (automatically follow parent)
auto wheelFL = vehicle->createChild("wheel_FL", localPos_FL);
wheelFL->newVisual(wheelMesh, true, true, "wheel");

// Move vehicle → wheels automatically follow
vehicle->applyForce(forwardVector * thrust);
```

### Toolkit — Entity Generation & Node Hierarchies

The `Toolkit` class (`Scenes/Toolkit.hpp`) provides high-level entity construction helpers. It manages a cursor position, generation policies, and material/geometry creation.

**Core workflow:**
1. `setCursor(x, y, z)` — Position for the next entity
2. `generateCuboidInstance<entity_t>(name, size, material)` — Creates geometry + material + renderable + visual component
3. Returns `BuiltEntity<entity_t, Component::Visual>` with `.entity()` and `.component()` accessors
4. Lights: `generateDirectionalLight` / `generatePointLight` / `generateSpotLight`, and since 2026-09-13
   `generateCelestialClock(name, CelestialClock::Options, DirectionalShadowOptions)` — the sky's bodies on a
   calendar, since 2026-10-24 (see `CelestialClock` in `02-scenes-specific-rules.md` and
   [`docs/toolkit-system.md`](../../toolkit-system.md) § Lights)
5. Clouds (2026-09-24): `generateCloud<entity_t>(name, CloudShapeResource::Parameters, width, look)` —
   a non-collidable entity at the cursor + a `CloudVolume`; `width` is the unscaled box along local
   X in metres, the height and depth follow `CloudShapeResource::proportionsOf(parameters)` (computed
   from the parameters, since the shape may still be growing). Vary the SEED to vary the cloud.
6. Flames (2026-12-25): `generateFlame<entity_t>(name, size, emission, look, lightRadius)` — the FOOT of the fire at the
   cursor, a non-collidable entity, a `FlameVolume` and its companion `PointLight` (`<name>Light`). The size (`FlameVolume::Size`) in metres, the power in lumens.
7. Explosions (2026-12-25): `generateBlast<entity_t>(name, preset, firing)` — the cursor is the ground under it (its centre for a burst in
   the air), a non-collidable entity, a `BlastVolume` and its companion `PointLight`. The preset comes from a `BlastPresetResource`, or is
   written in code; on an entity which exists already, `BlastVolume::build()`.

**Generation policies (`GenPolicy`):**

| Policy | Behavior |
|--------|----------|
| `Simple` (default) | Creates a standalone entity under the scene root |
| `Parent` | Creates the next Node as a **child** of a previously set parent node |
| `Reusable` | Reuses an existing entity for the next component attachment |

**Node hierarchy creation:**
```cpp
// Create parent node at world position
const auto parent = toolkit
    .setCursor(0.0F, -1.0F, 0.0F)
    .generateCuboidInstance< Node >("Parent", 2.0F, material);

// Create child — cursor is now in parent's local space
const auto child = toolkit
    .setParentNode(parent.entity())
    .setCursor(6.0F, 0.0F, 0.0F)
    .generateCuboidInstance< Node >("Child", 2.0F, material);

// Create grandchild — cursor in child's local space
const auto grandchild = toolkit
    .setParentNode(child.entity())
    .setCursor(6.0F, 0.0F, 0.0F)
    .generateCuboidInstance< Node >("GrandChild", 2.0F, material);

// IMPORTANT: Reset to default after building hierarchy
toolkit.clearGenerationParameters();
```

**Key methods:**
- `setParentNode(shared_ptr<Node>)` — Next generated Node becomes a child of this parent
- `setReusableNode(shared_ptr<Node>)` — Attaches next component to an existing Node (no new entity)
- `setReusableStaticEntity(shared_ptr<StaticEntity>)` — Same for static entities
- `clearGenerationParameters()` — Resets policy to `Simple`, clears parent/reusable refs, resets cursor

⚠️ **The toolkit does not register an entity under the name it is given** (found 2026-12-31): `Toolkit::generateNode()`
and `Toolkit::generateStaticEntity()` append a counter of the process to it (`"Cell3x7"` becomes `"Cell3x7412"`), so
that two calls with one name never collide. The name to keep is the one the returned entity answers (`name()`). An
entity which must be found again by an exact name (`Scene::removeStaticEntity(name)`) is created by the scene itself:
`Scene::createStaticEntity(name, frame)`. Met by a forest which removes and plants again the entities of a cell: the
removal found none of them (one warning per entity) and each cell planted again was drawn twice.

**Available generators:**
- `generateCuboidInstance<T>(name, size, material)` / `generateCuboidInstance<T>(name, {w,h,d}, material)`
- `generateSphereInstance<T>(name, radius, material)`
- `generateRenderableInstance<T>(name, renderable)` — Generic, from pre-built renderable
- `generateEntity<T>(name)` — Empty entity (no visual)
- `generateDirectionalLight<T>(name, color, intensity, shadowRes, range)`
- `generatePointLight<T>(name, color, range, intensity, shadowRes)`
- `generateSpotLight<T>(name, color, range, intensity, angle, shadowRes)`
- `generateCelestialClock(name, CelestialClock::Options, DirectionalShadowOptions)` — Node only: the sky's bodies
  (the sun's pivot + `DirectionalLight`, one per moon, `Component::CelestialClock`), 2026-10-24 (it replaced
  `generateSunCourse()`; the former course is `CelestialClock::simpleCourse()`)
- `generatePerspectiveCamera<T>(name, focalLengthMM, lookAt, primary, showModel, preset)` — ⚠️ the
  framing is a LENS in millimetres, never an angle (13.096 mm = the historical 85° default;
  12 mm = 90°, 20.8 = 60°, 25.7 = 50°, 50 = 27°). See `Component/Camera.hpp`.
- `generateOrthographicCamera<T>(name, size, ...)` — unaffected: no lens under an orthographic
  projection.
- `generateCubemapCamera<T>(name, ...)` / `generateEnvironmentCubemapRenderer<T>(...)` — go through
  `setTechnicalFieldOfView(90)`, a cube face being a geometric constraint rather than a lens choice.

All generators support `<Node>` or `<StaticEntity>` as template parameter (default: `StaticEntity`).

### Exposing a Component to the Console / MCP (`Component/ConsoleAdapter.hpp`, 2026-09-27)

A component type becomes drivable from the console and the MCP server through an ADAPTER — never by
making the component itself a `ControllableTrait` (the thousands of components never driven must pay
nothing). Every type that has something to drive is covered since 2026-09-27; one file per family:
`LightConsoleAdapters.cpp` (Point/Spot/DirectionalLight), `CameraConsoleAdapter.cpp`,
`EnvironmentConsoleAdapters.cpp` (CelestialClock, SkyFollowsSun, CloudVolume, FlameVolume, BlastVolume), `AnimationConsoleAdapters.cpp`
(NodeAnimation, ParticlesEmitter), `PhysicsConsoleAdapters.cpp` (Directional/SphericalPushModifier,
Weight), `AudioConsoleAdapters.cpp` (SoundEmitter), `VisualConsoleAdapters.cpp` (Visual,
MultipleVisuals — one template). `Microphone` has nothing to drive. Operator view (every command, what is
refused and why): `docs/ai-runtime-control.md` § "Driving an entity's components". Pattern:

- Derive `ConsoleAdapter< YourComponent >` (its console identifier is `YourComponent::ClassId`) and bind
  typed commands whose first two parameters are `entityParameter("the …")` and
  `componentParameter(ClassId)`; do the work through `this->act(entity, component, [&] (YourComponent & c)
  { … })`, which resolves the entity in the ACTIVE scene, checks the type, and runs under
  `withExclusiveActiveScene()`. `sceneManager()` serves a command that addresses no component
  (`Camera.getActive()`).
- ⚠️ **The same rule for a command of the scene SERVICE** (`Scenes/Manager.console.cpp`, applied to the whole file on
  2026-11-17, owner decisions): whatever reads or writes the RUNNING scene does it inside `withExclusiveActiveScene()`,
  never on a mere `activeSceneSnapshot()` — the snapshot keeps the scene alive, it orders nothing against the logic
  cycle and the rendering frame. Three helpers at the top of `onRegisterToConsole()` carry it:
  - `inActiveScene(body)` — the whole body under the access: the node commands (create, destroy, move, look at, attach
    a camera or a microphone, the character and the vehicle), the compass, and the READS of what the logic or the
    rendering thread writes (`getNode`, `getNodePhysics`, `getGroundLevel`, `getRenderStatistics`,
    `getStateSyncStatistics`, `getWorldSoundCount`);
  - `inSameActiveScene(preparedFor, body)` — a command that PREPARES something first (a material, a geometry, a mesh,
    a ground, a glTF file read from disk) does it with NO access held, then writes the scene under the access, if the
    scene it prepared for is still the active one: `setGround`, `addMesh`, `addTexturedShape`, `setBackground`,
    `loadGLTF` (the file is loaded outside, its entities are built inside);
  - `inTargetedScene(body)` — the legacy target family reads its targeted scene under the access when that scene is
    the running one (item `console-explicit-addressing` decides whether the family stays).
  `setHighlightStyle` changes the renderer's outline style under the access too (the frame reads it), with or without
  an active scene.
  **Where a snapshot IS enough, and the code says why**: an object that guards itself — the physics recorder (its own
  mutex against the logic thread's `sample()`), the imposter bake target and its atlas list, the physical sky's
  material and atmosphere (`propertiesAccess()`, the lock of the materials' family level; `m_groundAlbedoAccess`) — and what never changes (the scene's name).
  ⚠️ Inside the access: never a scene-manager access again (`activeSceneSnapshot()` under the write lock waits for
  itself), nothing long, no file. A NEW command of this service starts from one of the three helpers — or says why
  its object guards itself.
- **Addressing** (owner decision 2026-09-27): `entity` is an ADDRESS — the shortest suffix of the node
  path that is unique in the scene (`Head`, else `ACTOR_…06/Head`), or a static entity's name.
  `resolveEntity()` REFUSES an ambiguous address with its candidates (every projet-alpha actor carries a
  `Head`; the former `Scene::findNode()` lookup acted on the first one found); `entityAddresses()` gives
  every entity's address (`listEntities()` prints it). Suffixes are built on node boundaries, so a node
  name containing `/` still resolves. Sibling names are unique (`Node::children()` is a map), so the full
  path always resolves — except a static entity named like a ROOT node, which stays ambiguous.
- A setter answers `changedState(message, stateOf(component))`: the confirmation, then the component's
  NEW state as a JSON output (the same function `getState` answers), which MCP clients read as
  `structuredContent`.
- Validate ranges BEFORE `act()` (no exclusive lock taken for a refused call); describe every parameter
  with its unit; hints `ReadOnly` for getters, `Idempotent` for setters.
- ⚠️ **Refuse, never apply halfway**: a switch decided at creation (a light's shadow map, a visual's
  lighting/shadow/RT flags) is not exposed, and a value the engine would CLAMP or IGNORE is refused with
  the reason (ISO outside the camera range, spawn rate above the particle limit, a shadow setting on a
  light without shadow map, a pause on an emitter without source). Check the setter's body: a
  `std::clamp`/early `return` there means the command must check first.
- ⚠️ **Name nothing `near`/`far`**: windef.h defines both as macros (MSVC).
- An optional parameter in the middle (`std::optional`) is reachable by NAME (MCP) only: the console's
  positional syntax has no hole.
- Add an `appendXxxConsoleAdapters()` next to the component and call it from
  `Manager::onRegisterToConsole()` (the manager owns the adapters, `m_componentConsoleAdapters`, and
  registers them as its sub-objects: `Core.SceneManagerService.<Type>.*`, MCP `<Type>_*`).
- Keep `<Type>_<command>` within the MCP tool-name budget of the applications that expose it (64 − 7 − the
  client name's length: 46 for `ProjetAlpha`; a longer name is DROPPED from `tools/list` and the bench fails —
  console doc 08-7b § Names). The object-command rule (2026-12-10) leaves `DirectionalPushModifier` about 20
  characters for its commands. A command name shared by two types is fine (`PointLight_setEnabled`,
  `SpotLight_setEnabled`); a TYPE named like another console object is a collision.
- Engine fixes found while writing them: `DirectionalPushModifier::setCustomDirection()` /
  `disableCustomDirection()` had their flag calls INVERTED (a custom direction was overwritten by the
  next `move()`), fixed 2026-09-27; the shadow of one light switched at runtime → `docs/shadow-mapping.md` (2026-12-27);
  `ParticlesEmitter::start(duration)` armed a MICROSECOND timer documented in milliseconds, on its own thread with a raw
  `this` capture: since 2026-10-12 the duration is milliseconds counted down in LOGIC CYCLES by `processLogics()`
  (an atomic, compare-exchanged against a concurrent start()/stop(); `millisecondsToLogicCycles()` (Constants.hpp) rounds up, 1000 ms = 60
  cycles, `static_assert`ed), exposed as `start(durationMS?)` and `getState().emissionCyclesLeft`; measured on
  `particles`: 1000 ms → stopped after 0.98 s of client wall clock, 0 VUID. Entity positions in
  `listEntities()` → item `list-entities-positions`.

### Creating a New Component
0. ⚠️ **A component MAY move or query its own entity from `processLogics()`** (`Node::setPosition()`,
   `getComponent()`, `forEachComponent()`…): since 2026-10-17 (Ave Robustus II P-W) the components run on a COPY of
   the list, WITHOUT `m_componentsMutex` (a plain annotated `Base::Mutex` again; it was recursive from 2026-09-13 for
   this re-entry — `SunCourse` had deadlocked the logic thread: black frame, live console). A move requested during the
   dispatch is still DEFERRED by `onContainerMove()` to its end (same cycle), so the siblings are not moved
   mid-cycle — same family as the deferred `ComponentBoundariesModified` refresh. A structural change stays FORBIDDEN
   from the dispatching thread: `linkComponent()`, `removeComponent()`, `clearComponents()` trace an error and do
   nothing — a component leaves by returning `true` from `shouldBeRemoved()`; ANOTHER thread doing it waits for the
   dispatch to end. ⚠️ `forEachComponent()`'s callback still runs UNDER the lock (the render gathers): it must not call
   the entity's component API (a deadlock) — collect, then act.
1. Inherit from `Component::Abstract` (Abstract.hpp), as a `final` class with `static constexpr auto ClassId{"…"}`
   (unique), `getClassUID()` = `Base::Hash::FNV1a(ClassId)` and `classUID()` returning it (2026-12-15, RTTI
   removal): that integer is the component's type witness. `isComponent< T >()`, `as< T >()`,
   `AbstractEntity::getComponent< T >()` / `getComponentsOfType< T >()` and the console adapters compare it —
   EXACT type, `T` final (a request for an abstract class does not compile). `is(id)` also answers the family id
   `Component::Abstract::getClassUID()` (FNV1a("Component")), which `Node` / `AbstractEntity::onNotification()` use
   to recognise any component.
2. Implement `processLogics()` if per-frame logic needed
3. Implement `move()` if reaction to entity movement needed
4. Implement `onSuspend()`/`onWakeup()` (pure virtual, mandatory)
5. Register with Scene if automatic observation needed

### Suspend/Wakeup System (Scene Manager Level)
When Scene Manager changes active scene, entities and their components are suspended/woken up to release pooled resources (e.g., OpenAL audio sources).

**Architecture (Template Method Pattern):**

1. **AbstractEntity** (`AbstractEntity.hpp/.cpp`):
   - `suspend()` / `wakeup()` - Public non-virtual methods
   - Call entity's `onSuspend()`/`onWakeup()` then iterate components
   - `onSuspend()`/`onWakeup()` - Protected virtual hooks (default empty)

2. **Component::Abstract** (`Component/Abstract.hpp`):
   - `onSuspend()` / `onWakeup()` - Pure virtual protected (mandatory contract)
   - Called by `AbstractEntity` (friend class)
   - Each component must implement (even if empty)

**Call flow:**
```
Scene::disable() → entity->suspend() → entity->onSuspend()
                                     → component->onSuspend() (for each)

Scene::enable()  → entity->wakeup()  → entity->onWakeup()
                                     → component->onWakeup() (for each)
```

**Existing implementations:**
- `SoundEmitter`: Releases/reacquires audio source, remembers playing state
- Other components: Empty implementation (no pooled resources)

See `Scene.cpp:enable()`, `Scene.cpp:disable()`, `AbstractEntity.cpp:suspend()`, `AbstractEntity.cpp:wakeup()`
