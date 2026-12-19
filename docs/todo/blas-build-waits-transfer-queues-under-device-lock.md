---
id: blas-build-waits-transfer-queues-under-device-lock
title: A BLAS build waits for every transfer queue with Queue::waitIdle(), under the device-wide lock
status: open
priority: unranked
scope: Vulkan/AccelerationStructureBuilder, Vulkan/Device
opened: 2026-12-15
tags: [vulkan, threading, lock, ray-tracing, stall]
needs: [ray-tracing]
---

# A BLAS build waits for every transfer queue with Queue::waitIdle(), under the device-wide lock

## Why

`AccelerationStructureBuilder::buildBLAS()` calls `Device::waitTransferQueuesIdle()` before reading the vertex and
index buffers, which runs `Queue::waitIdle()` on EVERY transfer queue (the graphics ones when there is no transfer
family). Each wait holds `Device::lockAccess()`, the one device-wide mutex, for the whole `vkQueueWaitIdle()`: the
rendering thread cannot submit or present meanwhile. The comment above the call says the opposite ("the graphics/present
queue keeps running so the renderer is not blocked during scene loading"): it is false since every submission takes the
same lock (`docs/subsystems/vulkan/27-one-shot-submissions-wait-for-their-own-fence.md`).

Seen on 2026-12-15 while measuring the item `queue-waitidle-holds-the-device-lock` (RTX 3070 Ti, `doom-loader`): 20 such
waits during the load, up to 0.9 ms each held. Not measured on a scene that builds BLAS while it renders (a streamed or
spawned mesh), nor on a machine without a dedicated transfer family.

## What remains

- Decide whether it matters (the owner): a load-time cost, unless BLAS are built while frames are rendered.
- If it does: wait on the GPU instead — the build's submission already waits for the upload frontier
  (`Device::uploadFrontier()`, vulkan doc 25), which may make the host wait redundant; or wait for the uploads' own
  completion points (`PendingSubmissions`) rather than for whole queues. Prove it with Synchronization Validation
  (the Xid 109 history in the call's comment: the build must never read mid-DMA vertex data).
- Fix the false comment either way.

## ⚠️ Traps

- The wait exists for a real fault: a single queue wait let a build read vertex data still being copied on a sibling
  queue (garbage triangles, Xid 109 CTX SWITCH TIMEOUT). Any replacement must keep that ordering.

## References

- `src/Vulkan/AccelerationStructureBuilder.cpp` (`AccelerationStructureBuilder::buildBLAS()`),
  `src/Vulkan/Device.hpp` (`Device::waitTransferQueuesIdle()`).
- `docs/rundb/2026-12-15-rtx-3070-ti-device-lock-wait-own-fences.md` (the 20 load-time waits).
