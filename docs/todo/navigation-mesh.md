---
id: navigation-mesh
title: Navigation mesh — a way for a body in any scene, not only on a tile grid
status: parked
priority: unranked
scope: src/Scenes (NavigationInterface and a new implementation), src/Physics (the static triangles)
opened: 2026-12-27
tags: [navigation, gameplay, ai]
---

# Navigation mesh — a way for a body in any scene, not only on a tile grid

**Parked by the owner, 2026-12-27**: an idea, not a defect and not urgent; set aside so that the board shows the work in progress. Taken up on their word.

## Why

The CONTRACT exists: `Scenes::NavigationInterface` (`isClear()`, `waypoint()`), consumed by the testbed's walkers. Its only
implementation is `TileWorld::Navigation`, a breadth-first wavefront over the open and closed cells of a tile layout: a flat
grid, heights ignored, a whole cell open or closed. Only the testbed's `city` has it. In every other scene (a terrain, a
loaded model, a building with floors) a character walks straight at its target and is stopped by the first wall.

Unreal Engine 5 (Recast-based NavMesh, Detour crowd, nav links, dynamic obstacles) and Unity (AI Navigation: NavMeshSurface,
NavMeshAgent, links, obstacles) both ship it. The engine is BELOW them outside a tile world.

## What remains

1. **Build** the walkable surface from the PHYSICS world, the shapes a body really collides with: the static triangle meshes
   and convex solids, and the ground (`GroundLevelInterface::visitTriangles()`), for a radius, a height, a step and a slope.
   Their defaults are those of `Physics::CharacterController` (0.35 m step, 45° slope).
2. **Answer** through a new implementation of `NavigationInterface`: a path over the polygons, then its corners (the "funnel"
   / string pulling). Heights count: a bridge and the road under it are two surfaces.
3. **Large worlds**: a mesh in tiles, built in the background, only where it is needed.
4. **Later, separately decided**: moving obstacles, avoidance between characters, links (a jump, a ladder, a door).

To decide with the owner before the code:

- **Recast / Detour** (M. Mononen, zlib licence: compatible with the LGPLv3) as a dependency through ext-deps-generator, or an
  implementation of our own. Recommendation: Recast / Detour, what Unreal's own navigation is built on; check first that it
  builds without exceptions nor RTTI on the three OS.
- Built at load, or baked to a file beside the scene.

## ⚠️ Traps

- `waypoint()` gives the NEXT point only, asked again every logic cycle. A mesh needs a per-body path kept between two calls:
  the interface has no notion of the body that asks. Change the contract rather than hide a cache keyed on positions.
- `isClear()` serves as a LINE OF SIGHT in the testbed. "Walkable in a straight line" and "visible" differ as soon as there
  is relief, a low wall or a window: visibility is `Scene::castRay()` (2026-11-22).
- The visual meshes are not the source: what has no collision model stops nobody.
- Recast works in single precision with its own axes and winding: convert at ONE place, and test the up direction.
- A background build follows the lifetime rules: its owner stops it and waits for it (`std::stop_token`).

## References

- `src/Scenes/NavigationInterface.hpp`, `src/TileWorld/Navigation.hpp`, `docs/subsystems/tileworld/01-overview.md`,
  `docs/subsystems/physics/17-kinematic-character.md`, `docs/subsystems/physics/18-triangle-mesh-statics.md`.
- Recast Navigation: https://github.com/recastnavigation/recastnavigation
