---
id: rt-allocations-every-frame
title: The TLAS build allocates and frees three GPU allocations every frame, even in a scene where nothing moves
status: open
priority: high
scope: Vulkan/AccelerationStructureBuilder, Graphics/Renderer (TLAS build)
opened: 2026-12-01
tags: [ray-tracing, gpu-memory, allocation, measurement]
needs: [ray-tracing]
---

# The TLAS build allocates and frees three GPU allocations every frame, even in a scene where nothing moves

## Why

Measured with the memory families ledger (graphics doc 37 § Memory families, 2026-12-01, Release, RTX 3070 Ti,
window-less, two `getGPUMemory` 5 s apart after the load): the `RayTracing` family created and destroyed 714
allocations in 5 s on sponza (15.6 MiB), 273 on terrain (6.6 MiB), 840 on city (50.9 MiB) — about three per frame,
in static scenes. It is the only steady allocation churn the ledger shows: everything else, once loaded, is
rewritten in place.

The code matches: each deferred TLAS build (`AccelerationStructureBuilder`, the `TLASBuildRequest` of
`docs/subsystems/vulkan/11-tlas-async-build.md`) creates a new instance buffer (`std::make_unique< Buffer >`, host
visible), a new TLAS (`AccelerationStructure`, its backing buffer) and a new scratch buffer, and frees the previous
request's once its frame is done.

The doctrine says no allocation in a hot path (Allocatus Reduxus; mission-critical § 7): a VMA allocation per frame
costs CPU time, can fragment the heaps over a long session, and moves memory for nothing when the instance count did
not change.

## What remains

Ranked HIGH by the owner on 2026-12-01: "c'est pas bon un alloc à chaque frame".


1. Confirm the three allocations per frame (one frame's trace, or the counters divided by the frame count).
2. The owner chooses — options: keep the instance, backing and scratch buffers per frame in flight and reallocate
   only when the instance count outgrows them (grow-only, recorded in the ledger); skip the rebuild when no instance
   moved (a refit or nothing at all); both.
3. Measure before / after with the same two `getGPUMemory` calls (the churn), the frame time, 0 `VUID-`.

## ⚠️ Traps

- The TLAS of frame N is read by the frame's RT passes: a buffer reused across frames must be one per frame in
  flight, never rewritten while a frame that reads it is in flight (graphics doc 06-6 § Slots rewritten while frames are in flight).
- The scratch size depends on the instance count and the build flags: a grow-only buffer must be re-queried
  (`vkGetAccelerationStructureBuildSizesKHR`) at each build.

## References

- `src/Vulkan/AccelerationStructureBuilder.cpp` — the TLAS build request (instance buffer, TLAS, scratch).
- `src/Graphics/Renderer.cpp` — the deferred TLAS build (`recordTLASBuild`).
- graphics doc 37 § Memory families (the measurement).
