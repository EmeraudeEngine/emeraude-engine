# Scene Graph Architecture

This document provides detailed architecture for the Scene Graph system, the organizational backbone for all spatial entities in the engine. The scene graph manages transformations, hierarchy, components, and synchronization between simulation and rendering.

## Quick Reference: Key Terminology

- **Node**: Dynamic entity in the scene graph tree with physics, hierarchy, and triple-buffered published state. Supports MovableTrait for full physics simulation.
- **StaticEntity**: Immovable entity stored in a flat map (not a tree). Optimized for static geometry like buildings. No physics overhead, but supports components.
- **AbstractEntity**: Common base class for Node and StaticEntity. Manages component attachment and lifecycle.
- **CartesianFrame**: Transformation representation storing position + 3 orthonormal basis vectors (X, Y, Z axes). One axis computed via cross product of the other two.
- **Component**: Modular behavior/data attached to entities. Examples: Visual, Light, Camera, SoundEmitter. A component's name is NOT checked for uniqueness in its entity (two components may share one); its stable identity is (the entity's `creationNumber()`, its `linkOrdinal()`): [`component-builder-pattern.md`](component-builder-pattern.md) § The link ordinal.
- **LocatableInterface**: Interface providing position/rotation/scale access. Implemented by both StaticEntity (directly) and MovableTrait (which Node uses).
- **MovableTrait**: Physics-enabled trait adding velocity, forces, mass, and integration. Inherits from LocatableInterface. Used by Nodes for dynamic behavior.
- **Double Buffering**: Technique where each Node/StaticEntity maintains two CartesianFrame states (active + render) for thread-safe rendering.
- **AVConsole**: Per-scene manager that detects Camera and Microphone components, linking them to render targets and audio outputs.
- **LightSet**: Per-scene structure tracking all Light components, synchronizing lighting state with GPU via Uniform Buffer Objects (UBO).

## The Scene Class: Central Orchestrator

The `Scene` class (`src/Scenes/Scene.hpp`) is the main container that manages all aspects of a 3D environment. It orchestrates entities, rendering, physics, and audio-visual connections.

### Source File Organization

Due to its size (~2260 lines in the header), the Scene class implementation is split across multiple files organized by concept:

| File | Purpose | Size |
|------|---------|------|
| `Scene.hpp` | Complete class declaration, organized by concept sections | ~2260 lines |
| `Scene.cpp` | Core lifecycle, audio management, octree building | ~750 lines |
| `Scene.entities.cpp` | Node tree, static entities, modifiers, observer notifications | ~480 lines |
| `Scene.physics.cpp` | Collision detection, boundary clipping | ~300 lines |
| `Scene.rendering.cpp` | Render targets, shadow casting, rendering pipeline | ~1300 lines |

Each file uses section markers for navigation:
```cpp
/* ============================================================
 * [CONCEPT: NAME]
 * Description.
 * ============================================================ */
```

Use search for `[CONCEPT: RENDERING]`, `[CONCEPT: PHYSICS]`, etc. to navigate quickly.

### Scene Responsibilities

```
┌─────────────────────────────────────────────────────────────────────┐
│                           Scene                                      │
├─────────────────────────────────────────────────────────────────────┤
│ Entity Management:                                                   │
│   • Root Node (immutable, world origin)                             │
│   • Node tree (dynamic hierarchical entities)                       │
│   • StaticEntity map (optimized static geometry)                    │
├─────────────────────────────────────────────────────────────────────┤
│ Spatial Partitioning:                                               │
│   • Rendering Octree (frustum culling, 256 entities/sector default) │
│   • Physics Octree (collision broad-phase, 32 entities/sector)      │
├─────────────────────────────────────────────────────────────────────┤
│ Render Targets:                                                     │
│   • RenderToView (the main view: the swap chain)                    │
│   • RenderToTexture (RTT for effects, 2D or cubemap)               │
│   • RenderToShadowMap (shadow casting, 2D or cubemap)              │
├─────────────────────────────────────────────────────────────────────┤
│ Rendering Pipeline:                                                 │
│   • Opaque objects (front-to-back, early-Z optimization)           │
│   • Opaque lighted objects (per-light passes)                      │
│   • Translucent objects (back-to-front, correct blending)          │
│   • Translucent lighted objects                                     │
│   • TranslucentGB objects (back-to-front, requires grab pass)      │
│   • TranslucentGB lighted objects                                   │
│   • Shadow casting pass                                             │
├─────────────────────────────────────────────────────────────────────┤
│ Physics Integration:                                                │
│   • Collision detection via octree broad-phase                      │
│   • Legacy position-correction OR impulse-based solver              │
│   • Scene boundary clipping (world cube limits)                     │
│   • Ground ground collision                                      │
│   • SoftStepSolver for rigid body physics (physics overhaul P2)     │
├─────────────────────────────────────────────────────────────────────┤
│ Audio-Visual Management:                                            │
│   • AVConsole::Manager for Camera↔RenderTarget routing             │
│   • AVConsole::Manager for Microphone↔AudioOutput routing          │
│   • LightSet for GPU light data synchronization                    │
├─────────────────────────────────────────────────────────────────────┤
│ Scene Resources:                                                    │
│   • Background (skybox, procedural sky)                            │
│   • Ground (ground/terrain with collision)                       │
│   • SeaLevel (water plane with buoyancy)                           │
│   • Environment effects (Saphir post-processing)                    │
└─────────────────────────────────────────────────────────────────────┘
```

### Scene Construction

```cpp
Scene scene(
    graphicsRenderer,           // Reference to Graphics::Renderer
    audioManager,               // Reference to Audio::Manager
    "MyScene",                  // Unique scene name
    1000.0f,                    // Boundary (half-size of world cube)
    backgroundResource,         // Optional skybox (nullptr for none)
    groundResource,          // Optional terrain (nullptr for none)
    seaLevelResource,           // Optional water (nullptr for none)
    SceneOctreeOptions{         // Optional octree configuration
        .renderingOctreeAutoExpandAt = 256,
        .renderingOctreeReserve = 0,
        .physicsOctreeAutoExpandAt = 32,
        .physicsOctreeReserve = 3
    }
);
```

### Scene Lifecycle

```
┌──────────────┐    ┌─────────────────┐    ┌──────────────────┐
│ Construction │───►│ enable()        │───►│ processLogics()  │
│              │    │ (initialization)│    │ (per frame)      │
└──────────────┘    └─────────────────┘    └────────┬─────────┘
                                                    │
                    ┌─────────────────┐             │
                    │ disable()       │◄────────────┘
                    │ (cleanup)       │
                    └─────────────────┘
```

**enable()**: Called when scene becomes active
- Registers scene visual components (background, terrain, water)
- Creates default Camera if none exists
- Creates default Microphone if none exists
- Connects SwapChain as primary video output
- Connects default speaker as primary audio output
- Initializes LightSet
- Wakes up Ambience (reacquires audio sources from pool)
- Wakes up all entities (StaticEntities + Nodes) via `wakeup()`

**processLogics()**: Called every logic frame (60 Hz default)
- Updates scene lifetime counters
- Processes StaticEntity and Node logic
- Updates entity positions in octrees
- Runs physics collision detection
- Resolves collisions (position-based or impulse-based)
- Cleans dead nodes from tree

**publishStateForRendering()**: Called after processLogics()
- Copies all entity states into the logic thread's write slot
- Exchanges it with the published (middle) slot — never the slot the render thread latched
- Enables lock-free rendering

**disable()**: Called when scene becomes inactive
- Releases the node controllers' nodes (the family `AbstractNodeController`: `NodeController`, `OrbitController`)
- Disconnects input listeners
- Suspends Ambience (releases audio sources back to pool)
- Suspends all entities (StaticEntities + Nodes) via `suspend()`

### Render Target Creation

```cpp
// NOTE: The main view is the renderer's swap chain, registered by the scene itself. There is no secondary view:
// the unused RenderTarget::View class and createRenderToView() / createRenderToCubicView() were removed on
// 2026-11-14 (nothing rendered them; item `secondary-views`).

// Create render-to-texture (for effects like mirrors, portals)
auto texture = scene.createRenderToTexture2D(
    "Mirror",
    512, 512,
    4,                // Color channel count
    500.0f,
    false
);

// Create shadow map (for directional/spot lights)
auto shadowMap = scene.createRenderToShadowMap(
    "SunShadow",
    2048,             // Resolution
    200.0f,           // View distance
    true              // Orthographic (for directional light)
);

// Create cubemap variants for point lights
auto cubicShadowMap = scene.createRenderToCubicShadowMap(...);
auto cubemap = scene.createRenderToCubemap(...);
```

### Thread Safety

The Scene class is designed for multi-threaded operation:

| Resource | Protection | Access Pattern |
|----------|------------|----------------|
| Node tree | `m_sceneNodesAccess` mutex | Logic thread writes, render thread reads a published slot (triple buffer) |
| Static entities | `m_staticEntitiesAccess` mutex | Same as nodes |
| Rendering octree (nodes only) | `m_renderingOctreeAccess` mutex | Logic thread updates; the render lists do not read it (2026-12-26) |
| What the entities draw (`m_drawTable`) | Rows of a render state slot, written by the logic thread; settled rows owned by the render thread, announced in a mailbox (`docs/subsystems/scenes/30-draw-table.md`) | Published with the slot; the mailbox applied once per frame |
| Physics octree | `m_physicsOctreeAccess` mutex | Logic thread only |
| Render targets | Per-type mutexes | Creation thread-safe, rendering lock-free |
| Render state | `m_publishedSlot` atomic (+ `m_writeSlot`, `m_frameReadStateIndex`) | Lock-free triple buffer: both threads EXCHANGE slots, so neither reaches the other's (`RenderStateSlotCount`) |

## Design Philosophy: Generic Containers + Modular Components

### Core Principle: Entities Are Generic Until Components Define Them

The scene graph distinguishes between two fundamental container types:
- **Node**: Dynamic, hierarchical, physics-enabled
- **StaticEntity**: Immovable, flat, performance-optimized

Both are **generic containers** that gain meaning through attached **components**:
- Without components → just a position in space
- With Visual component → something to render
- With Light component → illuminates the scene
- With Camera component → defines a viewport
- With SoundEmitter component → plays audio

### Why This Design?

Traditional approaches create specialized classes:
```
BAD: class Player : public Node { ... }
BAD: class Lamp : public Node { ... }
BAD: class Tree : public StaticEntity { ... }
```

**Problems:**
- Rigid inheritance hierarchies
- Code duplication across similar entities
- Hard to compose behaviors (what if Player needs light?)
- Difficult to add features dynamically

### Emeraude's Solution: Composition Over Inheritance

```cpp
Node playerNode = scene->createChild("player", position);
playerNode->newVisual(meshResource, ...);       // Can be rendered
playerNode->newCamera(...);                     // Has viewpoint
playerNode->newSoundEmitter(...);              // Emits audio

StaticEntity lamp = scene->createStaticEntity("lamp");
lamp->newVisual(lampMesh, ...);                // Can be rendered
lamp->newPointLight(...);                      // Emits light
// Static → never moves, but still functional
```

**Benefits:**
- ✅ **Flexible**: Any entity can have any combination of components
- ✅ **Composable**: Add/remove behaviors at runtime
- ✅ **No code duplication**: Component logic exists once
- ✅ **Performance**: Pay only for what you use (StaticEntity skips physics)

## Architecture: The Two Entity Types

### Hierarchy Overview

```
LocatableInterface (position/rotation/scale interface)
├── MovableTrait (physics: velocity, forces, mass)
│   └── Node (dynamic entity in tree hierarchy)
│
└── StaticEntity (immovable entity in flat map)

AbstractEntity (component management)
├── Node (inherits AbstractEntity + MovableTrait)
└── StaticEntity (inherits AbstractEntity + LocatableInterface)
```

### Entity Type 1: Node (Dynamic Hierarchy)

**Purpose:** Dynamic game objects that move, interact with physics, and form parent-child relationships.

**Characteristics:**
- ✅ **Hierarchical**: Forms tree structure with parent-child relationships
- ✅ **Physics-enabled**: MovableTrait provides velocity, forces, mass
- ✅ **Triple-buffered**: Active state (logic) + `RenderStateSlotCount` published states (rendering)
- ✅ **Movable**: Position changes via physics or direct manipulation
- ✅ **Recursive updates**: Parent update propagates to children

**Storage:** Tree structure starting from root node (world origin)

**Creation:**
```cpp
// Create as child of existing node (usual case)
auto childNode = parentNode->createChild("objectName", initialPosition);

// Access root (immutable, represents world origin)
auto root = scene->root();
```

**Use Cases:**
- Player characters
- Projectiles
- Vehicles
- Movable objects (crates, barrels)
- Animated characters
- Cameras that follow players

### Entity Type 2: StaticEntity (Performance-Optimized)

**Purpose:** Immovable world objects that don't need physics simulation overhead.

**Characteristics:**
- ✅ **Flat storage**: No hierarchy, stored in map keyed by name
- ❌ **No physics**: No MovableTrait (no velocity, forces, integration)
- ✅ **Triple-buffered**: Same as Nodes for thread-safety consistency
- ✅ **Technically mutable**: Can change position via LocatableInterface, but intended to stay static
- ✅ **Fast access**: Direct lookup by name (no tree traversal)

**Storage:** `std::map<std::string, std::shared_ptr<StaticEntity>>` in Scene

**Creation:**
```cpp
auto building = scene->createStaticEntity("building_23");
building->setPosition(worldPos);  // Set once during scene setup
```

**Use Cases:**
- Buildings and architecture
- Terrain decorations (rocks, trees)
- Static lights (street lamps, ceiling lights)
- Skybox
- Static cameras (security cameras)
- Background geometry

### Comparison Table

| Feature | Node | StaticEntity |
|---------|------|--------------|
| **Storage** | Tree hierarchy | Flat map |
| **Physics** | Full (MovableTrait) | None |
| **Hierarchy** | Parent-child | Independent |
| **Performance** | Moderate overhead | Minimal overhead |
| **Use Case** | Dynamic objects | Static world |
| **Access** | Tree traversal | Direct by name |
| **Position** | Changes frequently | Set once |
| **Double Buffering** | Yes | Yes (for consistency) |

## Component System: Modular Behaviors

### How Components Work

Components attach to entities (Node or StaticEntity) via AbstractEntity interface:

```cpp
// AbstractEntity manages components uniformly
class AbstractEntity {
    std::map<std::string, std::unique_ptr<Component>> m_components;

    // Generic component creation
    template<typename ComponentType>
    ComponentType* newComponent(const std::string& name, ...args);

    // Query
    Component* getComponent(const std::string& name);
    bool containsComponent(const std::string& name);
};
```

### Available Component Types

**Rendering Components:**
1. **Visual** - Renders a mesh with material
   - Single mesh + material combination
   - Shadow casting/receiving flags
   - Attached to rendering pipeline

2. **MultipleVisuals** - Renders multiple meshes from one entity
   - For complex objects (character = body + clothing + accessories)
   - Each visual has independent mesh/material

**Lighting Components:**
3. **DirectionalLight** - Sun-like infinite light
   - Direction, color, intensity
   - Affects entire scene uniformly

4. **PointLight** - Omnidirectional light with falloff
   - Position, color, intensity, range
   - Spherical attenuation

5. **SpotLight** - Cone-shaped light (flashlight)
   - Position, direction, color, intensity, cone angle, falloff
   - Directional attenuation

   **LineLight** - A tube of light along a polyline (neon, fluorescent tube, electric arc; LTC, no shadow yet)
   - Points (2-9), colour, luminance (nits), tube radius, reach — graphics doc 36

**Audio Components:**
6. **SoundEmitter** - 3D positional audio source
   - Audio buffer, volume, pitch, loop
   - Position automatically synced from entity

7. **Microphone** - Audio listener (usually attached to camera)
   - Receives audio from scene
   - Position/orientation affect audio perception

**Physics Modifiers:**
8. **DirectionalPushModifier** - Applies constant directional force
   - Wind, current, conveyor belt effect
   - Affects entities in volume

9. **SphericalPushModifier** - Radial force (explosion, gravity well)
   - Center, strength, radius
   - Push away or pull toward center

**Utility Components:**
10. **Weight** - Mass/weight representation
    - Used for gameplay logic (weighted buttons, scales)
    - Separate from physics mass

11. **ParticlesEmitter** - Software particle system
    - Each particle has its own LocatableInterface
    - CPU-based particle simulation

12. **Camera** - Viewport and projection
    - Defines rendering perspective
    - Connected to render targets via AVConsole

### Component Lifecycle Methods

```cpp
class Component {
    // Called every logic frame (60 Hz)
    virtual void processLogics();

    // Called when parent entity moves (event callback)
    virtual void move(const CartesianFrame& newParentLocation);

protected:
    // Called when scene is suspended (disabled by Scene Manager)
    // PURE VIRTUAL - must be implemented by all components
    virtual void onSuspend() = 0;

    // Called when scene wakes up (re-enabled by Scene Manager)
    // PURE VIRTUAL - must be implemented by all components
    virtual void onWakeup() = 0;
};
```

**Usage Notes:**
- **Multiple components allowed**: Same entity can have multiple Visuals, Lights, etc. (each with unique name)
- **processLogics()**: Override for per-frame logic (most components don't need it)
- **move()**: Override if component needs to react to entity movement (most don't need it)
- **onSuspend()/onWakeup()**: MUST be implemented (pure virtual). Release pooled resources in onSuspend(), reacquire in onWakeup(). Empty implementation is valid if no pooled resources.

### Entity Suspend/Wakeup System

When Scene Manager switches scenes, entities are suspended/woken to release pooled resources (e.g., OpenAL audio sources).

**Architecture (Template Method Pattern):**

```cpp
class AbstractEntity {
public:
    void suspend();  // Non-virtual, calls hooks + iterates components
    void wakeup();   // Non-virtual, calls hooks + iterates components

protected:
    virtual void onSuspend() {}  // Override for entity-specific cleanup
    virtual void onWakeup() {}   // Override for entity-specific restoration
};
```

**Call Flow:**
```
Scene::disable() → entity->suspend() → entity->onSuspend()
                                     → component->onSuspend() (for each)

Scene::enable()  → entity->wakeup()  → entity->onWakeup()
                                     → component->onWakeup() (for each)
```

**Key Implementation: SoundEmitter**
- `onSuspend()`: Remembers if playing, releases OpenAL source back to pool
- `onWakeup()`: Reacquires source from pool, restarts playback if was playing

**Note:** AbstractEntity is `friend class` of Component::Abstract to access protected `onSuspend()`/`onWakeup()` methods.

## Transformations: CartesianFrame System

### CartesianFrame Structure

```cpp
struct CartesianFrame {
    Vector3 position;          // Origin point in space
    Vector3 rightVector;       // +X axis (normalized)
    Vector3 downwardVector;    // +Y axis (normalized)
    Vector3 forwardVector;     // One of these is computed
    Vector3 backwardVector;    // via cross product of other two

    // Quaternion representation also stored for rotations
};
```

**Key Points:**
- **Orthonormal basis**: All axis vectors are unit length and perpendicular
- **Computed axis**: One axis derived from cross product (redundancy elimination)
- **Y-up convention**: `+Y` is up throughout the engine (the Vulkan NDC Y flip is confined to the projection matrix)
- **Efficient representation**: Avoids matrix storage, computed when needed

### Transformation Hierarchy

```
Root (world origin - immutable)
  └─ Node "vehicle" (local pos: 10, 0, 5)
      ├─ Node "wheel_FL" (local pos: 1, 1, 1)
      ├─ Node "wheel_FR" (local pos: -1, 1, 1)
      └─ Node "camera" (local pos: 0, -2, -3)
```

**World Position Calculation:**
- Each Node stores **local** CartesianFrame (relative to parent)
- **World** CartesianFrame computed on-demand by traversing parent chain
- Recursive: `worldFrame = parent.worldFrame * localFrame`
- Root has identity transform (world origin)

**StaticEntity Transformations:**
- No parent → **local = world** always
- Direct position setting
- Still uses CartesianFrame for consistency

## Double Buffering: Thread-Safe Simulation and Rendering

### The Problem: Two Threads, One Scene

```
Thread 1 (Logic - 60 Hz):     Thread 2 (Rendering - Variable FPS):
- Update physics               - Read positions
- Move entities                - Build draw calls
- Modify transforms            - Submit to GPU
```

**Without synchronization:**
- Renderer reads positions **while** physics is writing them
- Results: Torn reads, visual artifacts, flickering, objects "jumping"

### Emeraude's Solution: Double Buffering

Each Node and StaticEntity maintains **TWO CartesianFrame states**:

```cpp
class Node {
    CartesianFrame m_activeFrame;   // Written by logic thread (60 Hz)
    CartesianFrame m_renderFrame;   // Read by render thread (variable)
};
```

### Update Flow: Logic Thread (60 Hz)

```
┌─────────────────────────────────────────┐
│ Logic Thread - 60 Hz Fixed Timestep    │
└─────────────────────────────────────────┘

1. Physics Integration (before collisions)
   - Apply forces to Nodes
   - Integrate velocities: position += velocity * dt
   - Apply gravity, drag, user forces

2. Collision Detection & Resolution
   - Broad phase (octree queries)
   - Narrow phase (precise intersection tests)
   - Constraint solver (impulse-based resolution)

3. Scene Graph Update (root-to-leaves traversal)
   For each Node (depth-first):
     a. Update CartesianFrame (combine parent + local)
     b. Call processLogics() on all components
     c. Recurse to children

4. StaticEntity Update (map iteration)
   For each StaticEntity:
     - Call processLogics() on all components

5. Finalization & Swap
   - ATOMIC SWAP: m_renderFrame = m_activeFrame
   - All Nodes and StaticEntities swapped
   - Scene now ready for next render frame
```

## Physics Systems: Legacy vs New

The Scene class supports two collision resolution systems, controlled by the `ENABLE_NEW_PHYSICS_SYSTEM` preprocessor flag in `Scene.hpp`.

### Legacy System (ENABLE_NEW_PHYSICS_SYSTEM = 0)

Position-based collision correction:

```cpp
// In processLogics():
1. Detect collisions via octree
2. Store collision data in Collider
3. At frame end: collider.resolveCollisions() applies position corrections
```

**Characteristics:**
- Simple and stable
- Direct position manipulation
- No momentum transfer between objects
- Objects "slide" against each other

### New Impulse-Based System (ENABLE_NEW_PHYSICS_SYSTEM = 1)

Sequential Impulse Solver for realistic physics:

```cpp
// In processLogics():
1. Detect collisions → generate base contact manifolds (NarrowPhase)
2. Collect all manifolds (entity-entity + boundary collisions)
3. SoftStepSolver::step() integrates and applies the contact impulses
4. Positions naturally correct via integration
```

**Characteristics:**
- Physically accurate momentum transfer
- Bounce and restitution support
- Multi-body constraint solving (8 iterations, 3 position corrections by default)
- More complex but more realistic

### Boundary Collision Handling

Both systems handle scene boundary clipping:

```cpp
// clipWithBoundingSphere() / clipWithBoundingBox()
- Hard clipping: Prevents entities from leaving world cube
- Ground collision: Integration with Ground terrain
- New system: Generates manifolds for boundary bounces
- Old system: Direct position correction + collision record
```

## AVConsole and LightSet: Automatic Management

### AVConsole (AudioVideoConsole)

**Purpose:** Automatically detect and link Camera and Microphone components to render targets and audio outputs.

```cpp
class AVConsole::Manager {
    std::vector<Camera*> m_cameras;
    std::vector<Microphone*> m_microphones;
    std::vector<RenderTarget*> m_renderTargets;

    // Automatically called when Camera/Microphone created
    void registerCamera(Camera* cam);
    void registerMicrophone(Microphone* mic);
};
```

### LightSet - Per Scene Lighting State

**Purpose:** Track all Light components, synchronize with GPU via Uniform Buffer Objects (UBO).

```cpp
class LightSet {
    std::vector<DirectionalLight*> m_directionalLights;
    std::vector<PointLight*> m_pointLights;
    std::vector<SpotLight*> m_spotLights;

    VkBuffer m_lightingUBO;  // GPU buffer

    // Called before rendering
    void updateGPUBuffer();
};
```

## Common Usage Patterns

### Pattern 1: Creating a Dynamic Object (Node)

```cpp
// Player character
auto player = scene->root()->createChild("player", initialPos);

// Visual representation
auto mesh = resources.container<MeshResource>()->getResource("character");
player->newVisual(mesh, castShadows, receiveShadows, "body");

// First-person camera
player->newCamera(90.0f, 16.0f/9.0f, 0.1f, 1000.0f, "player_cam");

// Physics configuration
player->bodyPhysicalProperties().setMass(80.0f);  // 80 kg
player->enableSphereCollision(true);
```

### Pattern 2: Creating Static Geometry (StaticEntity)

```cpp
// Building
auto building = scene->createStaticEntity("building_downtown_01");
building->setPosition(worldPos);

// Visual
auto buildingMesh = resources.container<MeshResource>()->getResource("building_01");
building->newVisual(buildingMesh, castShadows, receiveShadows, "main_visual");

// Street lamp attached to building
building->newPointLight(Color::Warm, 100.0f, 20.0f, "street_light");
```

### Pattern 3: Hierarchical Objects (Vehicle with Wheels)

```cpp
// Vehicle body
auto vehicle = scene->root()->createChild("vehicle", vehiclePos);
vehicle->newVisual(carBodyMesh, true, true, "body");

// Wheels (children of vehicle)
auto wheelFL = vehicle->createChild("wheel_FL", localPos_FL);
wheelFL->newVisual(wheelMesh, true, true, "wheel");

// Moving vehicle → wheels move automatically (hierarchy)
vehicle->applyForce(forwardVector * thrust);
```

## Design Principles Summary

| Principle | Description | Benefit |
|-----------|-------------|---------|
| **Generic Containers** | Entities gain meaning through components, not inheritance | Flexibility, composability, no code duplication |
| **Two Entity Types** | Node (dynamic) vs StaticEntity (optimized) | Performance for static world, full features for dynamic |
| **Composition Over Inheritance** | Attach components instead of subclassing | Easy to add/remove behaviors, no rigid hierarchies |
| **Double Buffering** | Separate active and render states | Thread-safe, no visual artifacts, smooth rendering |
| **RAII Hierarchy** | Smart pointers manage lifetime, parent destruction cascades | No memory leaks, no dangling pointers, safe cleanup |
| **Automatic Registration** | Components auto-register with AVConsole and LightSet | No manual tracking, dynamic discovery, zero boilerplate |

### Core Philosophy
> "Entities are positions in space. Components give them meaning. Hierarchy gives them relationships. Double buffering keeps them safe across threads."

---

## Related Documentation

- **[Component Builder Pattern](component-builder-pattern.md)** - Modern API for creating and attaching components to entities
- [Graphics System](graphics-system.md) - Visual rendering details
- [Physics System](physics-system.md) - MovableTrait and physics simulation
- [Coordinate System](coordinate-system.md) - CartesianFrame representation
- [Resource Management](resource-management.md) - Managing component resources