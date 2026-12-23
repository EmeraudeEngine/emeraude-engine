---
id: 2026-12-23-rtx-3070-ti-mesh-layers-read-once-published
title: The layers of a mesh are read once it is published - no race left at the load of a scene, the same physics
date: 2026-12-23
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357. ThreadSanitizer runs: the software device, llvmpipe (LLVM 19.1.7, 256 bits)."
build: Release (the physics, the scene changes); Debug with ThreadSanitizer (the races); Debug (the debugger's count)
heads:
  projet-alpha: main@584e54a9
  emeraude-engine: develop@2a51c2d7 (before), the same + this change, uncommitted (after)
  emeraude-base: develop@02a97008
idle: false
supersedes: []
tags: [tsan, concurrency, loading, physics, rendering]
---

# The layers of a mesh are read once it is published

## Goal

The entity, the physics step (the ground) and the rendering thread (the probes) read the layers and the materials of a mesh that
a pool worker was still loading. The three now test its publication first (scenes doc 12, rule 5). Is the race gone, and is the
contact of a surface still the declared one when the mesh was loading at the moment its entity was linked?

## Setup

- The testbed, window-less, no CEF, no sound device, each instance with its own configuration and cache folders. The scenes
  and the meshes are loaded from the remote console.
- "Before" is the engine's library of the same head without this change, put in front of the new one at launch: the
  application's binary is the same.
- ThreadSanitizer: three launches per side and per scenario, several instances at once on separate cores; a report counts when one of
  its two stacks reads the layers from outside the load.
- The debugger: a breakpoint on the new `return` of the rendering thread, which counts and goes on, and a control breakpoint on
  the line after it.

## Results

**ThreadSanitizer**, reports on the layers of a mesh, launch by launch:

| Scenario | Before | After |
|---|---|---|
| `default`, then `node-relation` and `default` twice | 6, 4, 0 | 0, 0, 0 |
| `reflexion-debug` (probe at each frame), `node-relation`, `reflexion-debug` (probe once) | 0, 1, 1 | 0, 0, 0 |
| `basic-scenery` | 2, 4, 4 | 0, 0, 0 |
| `reflexion-debug`, twelve meshes added while it runs | 2, 0, 0 | 0, 0, 0 |

8 launches of 12 before, 0 of 12 after. The test of the rendering thread was then moved one level up (its function was one point
above clang-tidy's complexity threshold): `basic-scenery` three times more on that last form, 0, 0, 0.

**The rendering thread** was never reported by ThreadSanitizer. The debugger shows that its new test is met: in `basic-scenery`,
one mesh still loading, "Moon", asked for by `populateRenderLists()`, once in each of four launches, two of them on the last form
(more than 200 published ones went on to the layers each time). None in `reflexion-debug` with meshes added.

**The physics**, Release:

- `collision-debug`, 58 stations, cycles 60 to 5460: 313,200 samples compared before / after, 0 differ.
- `game-logic`, fifty balls dropped from 10 m, their mesh still loading when they are linked (the order of the log): first
  rebound from -13.692 to 11.637 m/s, a ratio of 0.8499 for the fifty, the same before and after. The ball's surface declares 0.85; a
  default body gives 0.5.

**The scene changes**, Release: six launches of seven scene changes each (`node-relation` / `default`, 4.9 to 6.4 s apart): exit 0, no
missing resource.

## Observations

- Another race came out of the same launches, before and after: a movie compares its frames while the pixels of its images are
  being released, and may be refused (`explosion002` to `explosion005`, `fire001`): 7 of the 12 launches of the first two scenarios lost
  two to five movies. Item `movie-refused-while-its-images-are-released`. The default animated texture, which should replace
  them, cannot be built: item `default-animated-texture-cannot-be-built`.
- The `basic-scenery` launches under ThreadSanitizer did not end within 120 s of `Core.shutdown()`, both sides alike: killed, their
  reports already written. The software device compiles that scene's shaders for minutes: the likely reason, not measured.
- macOS and Windows were not run with this change.

## References

- `docs/subsystems/scenes/12-frame-synchronization-double-buffering-contract.md` (rule 5),
  `docs/subsystems/physics/20-physical-material-and-contact.md`, `docs/caution-points.md`.
- Item `mesh-layers-read-while-their-loader-adds-them`, closed by this change; its first reports:
  `docs/rundb/2026-12-22-rtx-3070-ti-paused-engine-draws-on-demand.md`.
