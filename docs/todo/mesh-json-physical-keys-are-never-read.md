---
id: mesh-json-physical-keys-are-never-read
title: The physical keys of the mesh JSON files are never read (Mass, Surface, Bounciness, Stickiness)
status: open
priority: unranked
scope: Physics (BodyPhysicalProperties::setProperties(const Json::Value &)), mesh resource loading; projet-alpha.data mesh JSON (35 files)
opened: 2026-12-17
tags: [physics, data, json, dead-code, materials]
---

# The physical keys of the mesh JSON files are never read (Mass, Surface, Bounciness, Stickiness)

## Why

Found during the item `physical-material-carries-the-contact` (2026-12-17): `BodyPhysicalProperties::setProperties(const
Json::Value &)` has NO caller in the engine, the testbed or any downstream consumer. The 35 mesh JSON files of the
testbed's data repository carry `Mass`, `Surface`, `Bounciness` and `Stickiness` that nothing reads: whoever tunes them
changes nothing. Since 2026-12-17 the contact (friction, restitution, rolling resistance) is the physical MATERIAL's
and `Surface` is `FrontalArea`: even a reader would read keys of the former model. Owner decision (2026-12-17): a
separate item, the data untouched in the refactor.

## What remains

- Owner decision: either WIRE a reader (the mesh resource reads `Mass` / `FrontalArea` into its body properties, the
  contact keys move to the mesh material's `"PhysicalMaterial"` block — `Friction`, `Restitution`, `RollingResistance`),
  or DELETE the keys from the 35 files and the dead `setProperties(const Json::Value &)` overload with its key table.
- Either way: a projet-alpha.data commit beside the code (both repositories, or a fresh clone is inconsistent).

## ⚠️ Traps

- A wired reader changes the bodies of every mesh that carries the keys: `physics-bench` and the demos that use those
  meshes must be measured before / after (today their values are ignored).
- `Bounciness` / `Stickiness` are not friction / restitution one-to-one in name only: restitution = bounciness,
  friction = stickiness (the 2026-12-17 mapping), but a contact on a SHARED store material changes every demo using it.

## References

- Engine `docs/subsystems/physics/20-physical-material-and-contact.md` § Traps (the keys never read).
- Item `physical-material-carries-the-contact`.
