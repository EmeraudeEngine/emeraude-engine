---
id: physical-material-carries-the-contact
title: The physical material carries the contact (friction, restitution, rolling resistance); the body keeps only the body
status: in-progress
priority: high
scope: Physics (BodyPhysicalProperties, SurfacePhysicalProperties → PhysicalMaterial, SoftStepSolver), Scenes (AbstractEntity, Scene.physics.cpp, Toolkit, components), Graphics/Material, TileWorld; projet-alpha actors and demos; projet-alpha.data mesh JSON
opened: 2026-12-17
tags: [physics, architecture, materials, refactor, contact, rolling]
---

# The physical material carries the contact (friction, restitution, rolling resistance); the body keeps only the body

## Why

The audit of 2026-12-17 (owner: "on rétablit les propriétés de surface au premier plan et on refactorise ça correctement
[…] voir aussi si toutes les propriétés physiques sont aux bons endroits"):

| Property | Where it lived | Verdict |
|---|---|---|
| mass, inertia, centre of mass, drags | `BodyPhysicalProperties` | the BODY's, stays |
| `Surface` (the frontal area of the drag) | `BodyPhysicalProperties` | the body's, renamed `FrontalArea` (the word "surface" now means the contact) |
| `bounciness`, `stickiness` | `BodyPhysicalProperties` | the SURFACE's: they move to the material |
| density | `SurfacePhysicalProperties` on every graphics material, contact never read | the MATTER's: kept on the material |
| the ground's and the walls' friction and restitution | constants `GroundFriction` 1.0 and `GroundRestitution` 0 in `Scene.physics.cpp` | the ground's material was never read |
| a static solid's contact | `BodyPhysicalProperties::contactMaterial()`, a massless body used as a material | a workaround for the missing surface |
| TileWorld's surfaces | `SurfaceSlot { material, bounciness, stickiness }` | a duplicate beside the material |
| the mesh JSON's `Bounciness` / `Stickiness` (35 files of projet-alpha.data) | the mesh | the material's (a crate's friction is its wood's) |

The state of the art separates the body (mass, inertia, drag) from the surface material, combined per contact: Box2D v3
`b2SurfaceMaterial` (friction, restitution, rollingResistance), PhysX `PxMaterial`, Jolt `PhysicsMaterial`, Bullet
(friction, restitution, rollingFriction, spinningFriction per object). It is also where the rolling resistance belongs
(item `ball-against-a-wall-keeps-spinning-and-never-sleeps`): sand brakes a ball more than concrete.

## Owner decisions (2026-12-17, "Go pour toutes tes recommandations")

1. `SurfacePhysicalProperties` is renamed **`PhysicalMaterial`**: the density (the matter) and the contact (friction,
   restitution, rolling resistance). It stays on every graphics material.
2. An entity's contact is its own override if set, else the physical material of its FIRST component that shapes the
   collider. A surface per triangle / per terrain zone is a later item.
3. **Neutral defaults reproducing today's behaviour**: a body whose material declares no contact gets 0.5 / 0.5 (/ 0
   rolling); the ground and the walls, whose material declares none, 1.0 / 0 (/ 0). `physics-bench` must stay identical
   to the cycle: that is the proof of the refactor. Real materials (pavement, wood, steel) are tuned afterwards, one by
   one, measured.
4. The lot: the material, the body trimmed, the contacts, the ground, the walls, TileWorld, the JSON (the 35 data files: see below),
   then the rolling resistance on top (in the material: `rollingResistance`, combined as the larger of the two, only for
   the rolling shapes — sphere, capsule — with their radius; `Actor::Ball` and the groove stations at 0.05). `Surface` →
   `FrontalArea`. Separate items: the tyres × the road's surface (`tyre-friction-ignores-the-road-surface`), the audio
   settings out of `EnvironmentPhysicalProperties` (`environment-physical-properties-carries-audio-settings`).

Later decisions (2026-12-17): the priority is **high** (it blocks the ball item and the tyre item); TileWorld keeps
`SurfaceSlot::contact` as an OPTIONAL per-world override (the store materials are shared by every demo); the 35 mesh
JSONs' physical keys, never read by any code, are a separate item (`mesh-json-physical-keys-are-never-read`) and stay
untouched in this lot.

## What remains

- Done in a worktree (uncommitted, 2026-12-17): the refactor compiles (GCC, clang 0 warning), `gate.py commit` all OK,
  `physics-bench` identical to the cycle (run `2026-12-17-rtx-3070-ti-physical-material-refactor-bench`); the docs
  (physics doc 20, 12, 09, caution points, the static-analysis ledger).
- The rolling resistance on top, then the groove stations and the census (item `ball-against-a-wall-keeps-spinning-and-never-sleeps`).
- The owner's commit decision, then the peers (macOS, Windows).

## ⚠️ Traps

- A graphics material is a SHARED resource (the toolkit's coloured materials, a store material): declaring a contact on
  it changes every body drawn with it. A per-body feel is the entity's override.
- The bench sets per-station values on shared materials: they become overrides with the SAME values, or the bench moves.
