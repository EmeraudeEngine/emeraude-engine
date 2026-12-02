---
id: buffer-read-back-is-never-invalidated
title: A mapped buffer the GPU wrote is read without invalidating its memory
status: open
priority: unranked
scope: src/Vulkan/Buffer
opened: 2026-12-01
tags: [vulkan, read-back, portability]
---

# A mapped buffer the GPU wrote is read without invalidating its memory

## Why

`Buffer::mapMemory()` and `unmapMemory()` flush but never invalidate, and the allocation handle is private: a
caller reading what the GPU wrote (a read-back, a storage buffer filled by a compute shader) relies on the memory
type being host-coherent. `setHostReadable(true)` asks the allocator for host access, which does not promise
coherence. Every desktop driver measured so far gives coherent host-visible memory, so nothing has failed.

## What remains

- Either request `HOST_COHERENT` for a host-readable buffer, or give `Buffer` an invalidate of a range and call it
  where a read-back is mapped.

## ⚠️ Traps

- `mapMemory(offset, size)` ignores its offset on the allocator path and returns the base of the buffer.
