---
id: audit-loads-while-a-scene-runs
title: Audit — an object loaded while the scene runs must block neither the main, the logic nor the render thread
status: open
priority: unranked
scope: src/Resources, src/Scenes, src/Graphics (RenderableInstance, geometries), src/Vulkan (uploads, acceleration structures)
opened: 2026-12-27
tags: [loading, threading, frame-pacing, audit]
needs: [ray-tracing, quiet-machine]
---

# Audit — an object loaded while the scene runs must block neither the main, the logic nor the render thread

## Why

Owner, 2026-12-27: when a scene is running and an object is loaded, verify that it really does not block the main thread.
The loading of a whole act is settled (`act-load-blocks-main-thread`); this is the other case: a mesh, a character or an
effect that arrives while the player is playing. A game that streams its world depends on it.

Unreal Engine 5 (async loading thread, time-sliced post-load, PSO precaching) and Unity (async upload pipeline with a time
slice, `LoadSceneAsync`, shader warm-up) both address it, and both are known to hitch when a pipeline is not ready.

## What the code says (read on 2026-12-27, nothing measured)

- **Reading and decoding: off the frame threads by default.** `Resources::Container::pushInLoadingQueue()` submits the load to the
  thread pool. Exceptions: `getResource(name, false)` and `getOrCreateResourceSync()` run on the CALLING thread. Callers that
  can run during a scene: `Component::Beam` and `Component::Path` (small resources built in code), `Scenes::Toolkit` (materials,
  textures, imposters), the glTF / FBX / USD / WAD loaders when they are called without a worker.
- **The first draw: on the render thread.** `Scene::populateRenderLists()` → `getReadyForRender()` compiles the missing pipelines
  there (`logic-stalls-on-runtime-pipeline-compile`: under 1 ms each on NVIDIA Linux, 50 to 311 ms measured on the Apple M6 cold).
- **The main thread is reached indirectly.** The frame is drawn under the active scene's SHARED lock, compiles included; a
  console command, a scene switch or a removal that takes it EXCLUSIVELY waits for all of them
  (`cold-pipeline-cache-starves-the-console`).
- **The ray-tracing structure**: `AccelerationStructureBuilder::buildBLAS()` waits for the transfer queues to be idle, holding the
  device lock each time (`blas-build-waits-transfer-queues-under-device-lock`: 0.9 ms at most each, measured during a load
  only, never while a scene renders).

So the expected answer is: the pool does its part, the stalls come AFTER it. The audit proves or refutes that.

## What remains

1. **List** every step from the request to the first drawn frame, with the thread that runs it and the locks it holds: read,
   decode, compression, `onDependenciesLoaded()`, uploads, BLAS, LODs, descriptor sets, pipelines, entity insertion. Mark every
   synchronous call reachable from the logic or the main thread while a scene runs.
2. **Measure**, scene at rest then objects spawned one by one: the longest iteration of the main, logic and render threads during
   the 5 s after each spawn, against the same scene without a spawn. Cases:
   - a mesh whose material family is already drawn (no new pipeline), and one that needs new pipelines;
   - a large textured glTF, cold then warm texture cache;
   - a skinned character; an effect (explosion, beam);
   - ray-traced lane and screen-space lane; pipeline cache warm, then cold.
3. **Repeat** on macOS (the slow compiles, 16 GB) and Windows.
4. **Report** in `docs/rundb/`; each blocking step found joins the item that already covers it, or gets its own.

**The threshold** (owner, 2026-12-27: it simply checks the game loop, against the timing set for the game loop): no cycle of
`Core::logicsTask()` goes over `WorldPhysicsUpdateCycleDurationMS` (`src/Constants.hpp`, 60 Hz) because of a load. The engine
already reports such a cycle (`logicsTask`, `src/Core.cpp`). The main and render threads are measured for information: they
name the cause and the missed frames, they do not decide the verdict.

## ⚠️ Traps

- Release build, quiet machine. For a cold run, two caches exist: the engine's pipeline cache and the driver's own.
- "The main thread" is not the one that draws: a missed frame comes from the RENDER thread, a frozen game from the LOGIC thread,
  a window that does not answer from the MAIN thread. Report the three apart.
- Only the logic loop reports its slow cycles today; the main and render loops need a measure of their own.
- A pipeline compiled on the render thread can miss frames while the game loop stays on time: the audit passes, the player still
  sees a hitch. Report it to `logic-stalls-on-runtime-pipeline-compile`.
- A spawn through the console runs on the main thread under the exclusive lock: it measures the command as well. Spawn from the
  logic, as a game does.
- An average hides the defect: keep the maximum and the number of late iterations.

## References

- `docs/subsystems/resources/02-architecture.md`, `06-async-lambda-capture-safety.md`; `src/Resources/Container.hpp`,
  `src/Resources/ResourceTrait.cpp`, `src/Scenes/Scene.rendering.cpp`.
- Related: `imposter-bake-lit-rig-compiles-on-render-thread`, `sky-body-surfaces-non-blocking`, `texture-streaming`,
  `terrain-beyond-memory`.
