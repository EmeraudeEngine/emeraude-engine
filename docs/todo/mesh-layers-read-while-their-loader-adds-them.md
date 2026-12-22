---
id: mesh-layers-read-while-their-loader-adds-them
title: An entity reads the layers of its mesh while a pool worker is still adding them
status: open
priority: high
scope: Scenes/AbstractEntity (surfaceMaterialOf()), Scenes/Scene.physics.cpp (groundContactProperties())
opened: 2026-12-22
tags: [tsan, concurrency, physics, loading, crash]
---

# An entity reads the layers of its mesh while a pool worker is still adding them

## Why

Since 2026-12-17 (3f762c77, the contact is the surface's) `AbstractEntity::updateEntityProperties()` asks each component
for the material it draws with: `surfaceMaterialOf()` reads `layerCount()` then `material(0)` of its renderable. It runs
as soon as a component is linked, so on a mesh whose load has just been handed to the thread pool: the worker is inside
`MultiLayerMeshResource::load()` → `setMaterial()` → `addMaterial()`, which grows the `std::vector` the entity is reading.
A reallocation between the two reads leaves the entity on freed memory: a crash, rare, at the load of a scene.

ThreadSanitizer reported it in 4 of the 5 runs that load a scene at run time (2026-12-22, Debug, llvmpipe, the testbed's
`node-relation` then `default` loaded from the console):

- write: a pool worker, `MultiLayerMeshResource::addMaterial()` (`m_layers.emplace_back()`);
- read: the thread that builds the scene, `Toolkit::generateRenderableInstance()` → `AbstractEntity::linkComponent()` →
  `updateEntityProperties()` → `surfaceMaterialOf()` → `MultiLayerMeshResource::layerCount()`.

The rule it breaks is written: scenes doc 12, "This object is built" → a publication flag stored last, which the other
thread tests before it touches the object's own members.

## What remains

- In `surfaceMaterialOf()`, answer nullptr until the renderable is published (`Renderable::Abstract::isReadyForInstantiation()`,
  an atomic). Nothing is lost: the end of the load makes the component notify `ComponentContentModified`, and
  `updateEntityProperties()` runs again on the logic thread (`Component::Visual::recordResourceLoaded()`). To check for the
  other components that draw (`MultipleVisuals`, the particles).
- `Scene::groundContactProperties()` reads `material(0)` of the ground at every physics tick, before the ground is loaded:
  its `material->isLoaded()` test comes after that read. By reading only, not reported. The same test fits.
- Prove it: the same loads under ThreadSanitizer, 0 report; a contact declared by a material still applies to an entity
  whose mesh was loading when it was linked (`docs/subsystems/physics/20-physical-material-and-contact.md`).

## References

- `docs/subsystems/scenes/12-frame-synchronization-double-buffering-contract.md` (choosing the protocol of a new datum);
  `renderable-flags-read-while-its-loader-writes-them.md`, the same family on another word.
- The recipe of a ThreadSanitizer run: `docs/caution-points.md`.
