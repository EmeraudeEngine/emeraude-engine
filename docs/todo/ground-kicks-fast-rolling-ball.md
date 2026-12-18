---
id: ground-kicks-fast-rolling-ball
title: A ball rolling fast on the flat ground is kicked upward — fixed on Linux, to validate on Windows and macOS
status: in-progress
priority: high
scope: Scenes/Scene.physics.cpp (ground contacts, continuous pass), Physics/NarrowPhase
opened: 2026-10-02
tags: [physics, physics-overhaul, ground]
---

# A ball rolling fast on the flat ground is kicked upward — fixed on Linux, to validate on Windows and macOS

## Why

Seen on the testbed's `collision-debug` (`BenchMeshBullet`, 2026-10-02): after its bounce off a mesh wall, a 0.5 m ball
coming back along the FLAT ground at 37 m/s was kicked upward where nothing stands (+4.69 m/s at scene cycle 102) and
drifted 3.8 m off its lane.

**The cause and the fix (2026-12-18)**: the ground is met triangle by triangle, and the triangle ahead of the ball
answered at its near edge with a normal leaning back — a ghost contact. Every site that meets a triangle of the ground
(and of a mesh) now judges the contact against the triangle's surroundings; a round body's contacts with one surface
are judged together and the ghost is dropped. The mechanism, the sites, the measurements and the traps:
[`../subsystems/physics/21-internal-edges.md`](../subsystems/physics/21-internal-edges.md); the run:
[`../rundb/2026-12-18-rtx-3070-ti-internal-edges-bench-before-after.md`](../rundb/2026-12-18-rtx-3070-ti-internal-edges-bench-before-after.md).
On Linux the ball is never kicked again and keeps its lane to the bit; a ball rolling at 5 m/s keeps its speed and its
height over 184 m; a box sliding from 8 m/s stops after 23.06 m (theory 23.07 m).

## What remains

- [ ] Windows (MSVC) and macOS (AppleClang) have not compiled this code: builds without a warning, the base suite, the
  physics bench identical BY CYCLE to the Linux run on the 58 stations, the `city` replay file recorded on Linux
  replayed to the same digests. Then delete this file.

## References

- `docs/subsystems/physics/21-internal-edges.md` holds everything that must survive this item.
