---
id: toolkit-reads-the-density-of-a-material-still-loading
title: The toolkit takes the density of a material that may still be loading, so the mass depends on the timing
status: open
priority: high
scope: Scenes/Toolkit.hpp (generateCuboidInstance(), generateSphereInstance())
opened: 2026-12-23
tags: [physics, concurrency, loading, determinism]
---

# The toolkit takes the density of a material that may still be loading

## Why

`Scenes::Toolkit::generateCuboidInstance()` and `generateSphereInstance()` compute the mass once, volume × density, from
`materialResource->physicalMaterial().density()`. A store material is asked with `getResource()`, which answers at once while a
pool worker loads it, and it is that worker which reads `"Density"` (`StandardResource::load()` →
`Physics::PhysicalMaterial::load()`). So, for a material used for the first time:

- the mass is computed with the default density (1000 kg/m³), and nothing computes it again;
- the same scene loaded a second time, the material being ready, takes the declared density: another mass, another physics;
- the read and the write are a data race on a plain `float`.

Found by reading (2026-12-23), beside the layers of a mesh read while they were added (scenes doc 12, rule 5). Not reported by
ThreadSanitizer, not measured. No material of the testbed's store was found with a `"PhysicalMaterial"` or a `"Density"`: nothing
shows there today. A material whose density is set by the code that creates it, on the thread that builds the scene, is not
concerned.

## What remains

- Decide what the mass follows (an intent, the owner's):
  - the component's mass derived from the material when the load ends, as the contact is (`ComponentContentModified` →
    `AbstractEntity::updateEntityProperties()`): the body has a provisional mass until then;
  - or the generator waits for the material: a scene build that blocks.
- Reproduce first: a store material with a `"Density"`, a sphere built on it at the first load and at the second one, and its
  mass at each (the console answers the mass of a `Weight` component only: a debugger, or a typed read to propose).
- How Unreal Engine 5 and Unity order the two (the mass, the asset's load) is to look up before the decision.

## References

- `docs/subsystems/physics/20-physical-material-and-contact.md` (who holds the density),
  `docs/subsystems/scenes/12-frame-synchronization-double-buffering-contract.md` (rule 5).
