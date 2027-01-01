---
id: rt-device-lost-game-logic
title: Ray tracing — intermittent DEVICE_LOST in the game-logic demo
status: open
priority: medium
scope: Vulkan/RayTracing
opened: 2026-07-26
tags: [ray-tracing, intermittent, measured]
needs: [ray-tracing]
---

# Ray tracing — intermittent DEVICE_LOST in the `game-logic` demo

## Why

Filed 2026-07-26 at **2/8 runs** with ray tracing on (the key was `Core/Graphics/RayTracing/Enabled`
at the time; it is now `Core/Graphics/PostProcessing/LightingLane` = `"Auto"`/`"RayTracing"`, which
also decides whether the acceleration structures are built): `device_fault` reported a
`READ_INVALID` at a low address plus an `INSTRUCTION_POINTER_FAULT`, with the last per-queue GPU
markers a MIX of `AS-build:end` and `transfer:image-layout-transition` — the signature of BLAS
builds racing uploads across the round-robined transfer queues.

**Re-tested 2026-08-04: DID NOT REPRODUCE, 0/8** (RTX 3070 Ti, Release from `develop` at
`3225123c`). Four plausible fixes landed since (`Device::waitTransferQueuesIdle()`, the
`DeferredDestructor`, the one-shot queue-family ownership fix `ebae3d4c`, the shared-UBO registry
race `e8d63525`).

**A candidate cause, fixed 2026-10-01 (triad 15):** the TLAS instance buffer had no 16-byte alignment guarantee
(`vmaCreateBuffer()` applies only the memory-requirement alignment). On AMD the Windows peer measured a 4-byte-aligned
instance address (`VUID-vkCmdBuildAccelerationStructuresKHR-pInfos-03715`), and the device was lost with the same
`READ_INVALID` signature. Not proven to be THIS loss: the 2026-07-26 runs were on NVIDIA. The shutdown after a loss is
the device-lost latch (caution-points § A lost device stops the engine at once and cleanly, 2026-10-11).

**A second candidate, fixed 2027-01-01:** a frame whose view had nothing to draw traced the structure of an earlier frame after its geometries were released (scenes doc 14 § Lifecycle; `READ_INVALID` and
`INSTRUCTION_POINTER_FAULT` too). Not proven to be THIS loss.

⚠️ **0/8 is NOT proof of a fix.** At the original 25 % rate, eight clean runs happen by chance
about 10 % of the time. Left open deliberately.

## What remains

- [ ] **16 consecutive clean runs** would put that at ~1 % and justify deleting this file.

Repro (do NOT re-derive the protocol):

```
cd .claude-build-release/Release && for i in $(seq 1 8); do timeout 40 \
  ./projet-alpha --load-demo game-logic --disable-cef > /tmp/gl_$i.log 2>&1; \
  grep -c DEVICE_LOST /tmp/gl_$i.log; done
```

⚠️ Before the runs, check that `Core/Graphics/PostProcessing/LightingLane` is `"Auto"` or `"RayTracing"` (and that
`Auto` resolves to ray tracing on that GPU): on any other lane no acceleration structure is built, and clean runs prove
nothing. The lane is a launch decision (read at startup).

## ⚠️ Traps when reading those logs

- `device_fault` also matches the startup line `VK_EXT_device_fault detected and enabled` — grep
  the FAULT REPORT, not the extension name.
- `[Error][UIManagerService] No default page found !` appears in every demo, including the ones
  that never fail.
