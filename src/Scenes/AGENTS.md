# Scene Graph System


Context for developing the Emeraude Engine hierarchical scene graph system.


## Where the content is (router)

> ⚠️ This file is a ROUTER since 2026-09-27: its sections were moved VERBATIM to
> `docs/subsystems/scenes/`, one file per topic (a very large section is a folder, one file per
> sub-topic). **Read only the file(s) matching the task** — never the whole folder. A reference
> elsewhere to "`src/Scenes/AGENTS.md` § <Section>" means the row of that title below.

| Section | File | Size |
|---|---|---|
| Module Overview | [`docs/subsystems/scenes/01-module-overview.md`](../../docs/subsystems/scenes/01-module-overview.md) | 1 KB |
| Scenes-Specific Rules | [`docs/subsystems/scenes/02-scenes-specific-rules.md`](../../docs/subsystems/scenes/02-scenes-specific-rules.md) | 19 KB |
| Development Commands | [`docs/subsystems/scenes/03-development-commands.md`](../../docs/subsystems/scenes/03-development-commands.md) | 1 KB |
| Important Files | [`docs/subsystems/scenes/04-important-files.md`](../../docs/subsystems/scenes/04-important-files.md) | 3 KB |
| Scene Class Organization | [`docs/subsystems/scenes/05-scene-class-organization.md`](../../docs/subsystems/scenes/05-scene-class-organization.md) | 5 KB |
| Node Tree Iteration — NodeCrawler Contract | [`docs/subsystems/scenes/06-node-tree-iteration-nodecrawler-contract.md`](../../docs/subsystems/scenes/06-node-tree-iteration-nodecrawler-contract.md) | 4 KB |
| Development Patterns | [`docs/subsystems/scenes/07-development-patterns.md`](../../docs/subsystems/scenes/07-development-patterns.md) | 12 KB |
| Multi-Scene Lifecycle (Active / Dormant / Deleted) | [`docs/subsystems/scenes/08-multi-scene-lifecycle.md`](../../docs/subsystems/scenes/08-multi-scene-lifecycle.md) | 4 KB |
| Octree Depth Limit | [`docs/subsystems/scenes/09-octree-depth-limit.md`](../../docs/subsystems/scenes/09-octree-depth-limit.md) | 1 KB |
| Visual Debug System | [`docs/subsystems/scenes/10-visual-debug-system.md`](../../docs/subsystems/scenes/10-visual-debug-system.md) | 5 KB |
| Critical Points | [`docs/subsystems/scenes/11-critical-points.md`](../../docs/subsystems/scenes/11-critical-points.md) | 1 KB |
| Frame Synchronization — Double-Buffering Contract | [`docs/subsystems/scenes/12-frame-synchronization-double-buffering-contract.md`](../../docs/subsystems/scenes/12-frame-synchronization-double-buffering-contract.md) | 10 KB |
| Instance Transforms (SceneInstanceTransforms) | [`docs/subsystems/scenes/13-instance-transforms.md`](../../docs/subsystems/scenes/13-instance-transforms.md) | 7 KB |
| Ray Tracing Architecture (SceneMetaData) | [`docs/subsystems/scenes/14-ray-tracing-architecture.md`](../../docs/subsystems/scenes/14-ray-tracing-architecture.md) | 7 KB |
| Render List Categories | [`docs/subsystems/scenes/15-render-list-categories.md`](../../docs/subsystems/scenes/15-render-list-categories.md) | 5 KB |
| LightSet & Background-Derived Lighting (Jul 2026) | [`docs/subsystems/scenes/16-lightset-background-derived-lighting.md`](../../docs/subsystems/scenes/16-lightset-background-derived-lighting.md) | 9 KB |
| EffectsToolkit/FX — photometric since Aug 2026 | [`docs/subsystems/scenes/17-effectstoolkit-fx-photometric-since-aug-2026.md`](../../docs/subsystems/scenes/17-effectstoolkit-fx-photometric-since-aug-2026.md) | 1 KB |
| Shadow Mapping Integration | [`docs/subsystems/scenes/18-shadow-mapping-integration.md`](../../docs/subsystems/scenes/18-shadow-mapping-integration.md) | 2 KB |
| GLTFLoader → Scenes::Loaders (Refactored) | [`docs/subsystems/scenes/19-gltfloader-scenes-loaders.md`](../../docs/subsystems/scenes/19-gltfloader-scenes-loaders.md) | 11 KB |
| Detailed Documentation | [`docs/subsystems/scenes/20-detailed-documentation.md`](../../docs/subsystems/scenes/20-detailed-documentation.md) | 1 KB |
| Bounding volumes — render vs collision (2026-08-09) | [`docs/subsystems/scenes/21-bounding-volumes-render-vs-collision.md`](../../docs/subsystems/scenes/21-bounding-volumes-render-vs-collision.md) | 4 KB |
| Render list statistics and the shadow casting distance (2026-09-23) | [`docs/subsystems/scenes/22-render-list-statistics-and-the-shadow-casting-distance.md`](../../docs/subsystems/scenes/22-render-list-statistics-and-the-shadow-casting-distance.md) | 3 KB |
| Instance clustering — `Scenes/InstanceCluster.hpp` (2026-08-09) | [`docs/subsystems/scenes/23-instance-clustering-scenes-instancecluster-hpp.md`](../../docs/subsystems/scenes/23-instance-clustering-scenes-instancecluster-hpp.md) | 2 KB |
| Octree storage and traversal — `Scenes/OctreeSector.hpp` (2026-08-09) | [`docs/subsystems/scenes/24-octree-storage-and-traversal-scenes-octreesector-hpp.md`](../../docs/subsystems/scenes/24-octree-storage-and-traversal-scenes-octreesector-hpp.md) | 8 KB |
| Editor — selection, states, group transformation, panel (2026-09-29) | [`docs/subsystems/scenes/25-editor-selection-states-group-transform-panel.md`](../../docs/subsystems/scenes/25-editor-selection-states-group-transform-panel.md) | 5 KB |
| HLOD proxies of multi-layer static meshes — `Toolkit::generateHLODProxy()` (2026-10-29) | [`docs/subsystems/scenes/26-hlod-proxies-of-multi-layer-static-meshes.md`](../../docs/subsystems/scenes/26-hlod-proxies-of-multi-layer-static-meshes.md) | 3 KB |
| A ray through the physics world — `Scene::castRay()` (2026-11-22), `surfaceNear()`, the ground under several places `groundUnder()` (2026-12-30), how deep solids are in the walls `wallDepths()` (2026-12-31) | [`docs/subsystems/scenes/27-ray-cast-through-the-physics-world.md`](../../docs/subsystems/scenes/27-ray-cast-through-the-physics-world.md) | 4 KB |
| The per-cycle physics digest and the replay file — `Scenes/PhysicsDigest.hpp`, `Scenes/Replay.hpp` (2026-12-18) | [`docs/subsystems/scenes/28-physics-digest-and-replay.md`](../../docs/subsystems/scenes/28-physics-digest-and-replay.md) | 6 KB |
| The draw table — what the entities draw, in rows the render lists select in; settled or published, who writes what, changing a setting the lists select on (2026-12-26) | [`docs/subsystems/scenes/30-draw-table.md`](../../docs/subsystems/scenes/30-draw-table.md) | 8 KB |
| A node that follows a joint — a sword in a hand, what a file holds under its bones: `Node::attachToJoint()` / `detachFromJoint()`, the import, the known gaps (2026-12-30) | [`docs/subsystems/scenes/31-node-following-a-joint.md`](../../docs/subsystems/scenes/31-node-following-a-joint.md) | 5 KB |
| Constraints between nodes — a turret that aims, a weapon from a hand to the other, a camera that follows, gears: `Node::constrain()`, `Scenes/Constraint/` (targets, weights, order, what is refused) (2026-12-30) | [`docs/subsystems/scenes/32-constraints-between-nodes.md`](../../docs/subsystems/scenes/32-constraints-between-nodes.md) | 6 KB |
| Ragdolls: a character left to the physics — `Node::letFall()`, `Scenes/Ragdoll.hpp`, `RagdollKeeper` (when, at rest, how many, what keeps it in one piece, known gaps) (2026-12-31) | [`docs/subsystems/scenes/33-ragdolls.md`](../../docs/subsystems/scenes/33-ragdolls.md) | 6 KB |
| Static entities at rest — the logic cycle and the publication visit only what has something to do; what a component must declare (`needsLogics()`) (2026-12-25) | [`docs/subsystems/scenes/29-static-entities-at-rest.md`](../../docs/subsystems/scenes/29-static-entities-at-rest.md) | 4 KB |
