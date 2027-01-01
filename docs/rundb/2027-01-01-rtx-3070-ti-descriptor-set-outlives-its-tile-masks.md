---
id: 2027-01-01-rtx-3070-ti-descriptor-set-outlives-its-tile-masks
title: "A scene with lamps replaced by a scene without one, before and after the descriptor sets follow the tile masks"
date: 2027-01-01
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "nvidia 620.70.10"
build: Release (and clang + AddressSanitizer where said)
heads:
  projet-alpha: main@631172a8
  emeraude-engine: 59b945c1 (before; `DeferredLightResolve` and `DeferredDestructor` are the same files at develop@6ef7c430); develop@6ef7c430 + local 108efb16 + the change of this run (after)
  emeraude-base: develop@2c016c5
idle: false (two instances side by side, a build or the analysers beside some runs; counts of validation messages, nothing is read from a clock)
supersedes: []
tags: [vulkan, lifetime, validation, deferred-lights, scenes]
---

# A scene with lamps replaced by a scene without one, before and after the descriptor sets follow the tile masks

## Goal

Name who destroys a storage buffer under a frame which still reads it at a scene switch, make it come at will, and prove the fix.

## Setup

- The downstream testbed, `--window-less --set-vk-layers=VK_LAYER_KHRONOS_validation`, its own configuration, caches and ports.
- The switch: `Stage.loadDemo(citadel)` (a sun, 7 lamps eligible, 4 in the picture), a wait, `Stage.loadDemo(default)` (a sun, no lamp), 2 s, a normal stop.
- The owner of the buffer: a temporary map (handle → backtrace and tick) filled by `DeferredDestructor::retireObject()` and by `CommandBuffer::begin()`, printed by `DebugMessenger`. Removed.

## Results

The probe, on the buffer and on the command buffer the message names:

```
PROBE VkBuffer … at tick 1560, now 1563
  DeferredDestructor::retireObject< ShaderStorageBufferObject >
  DeferredLightResolve::createTargetResources
  DeferredLightResolve::prepare
PROBE VkCommandBuffer … at tick 1561, now 1563
  CommandBuffer::begin
  Renderer::renderFrame
```

The command buffer began one tick AFTER the buffer was retired: a frame of the new scene still bound a set which named it.

| Series | Runs | Runs with `VUID-vkDestroyBuffer-buffer-00922` |
|---|---|---|
| Before, wait of 7 or 8 s, 4 lamps resolved before the switch (in one run, `setDeferredPunctualLights(0)` just before it) | 8 | 7 |
| After, the same, side by side with six of them | 6 | 0 |
| Before, wait of 1 s (run `2027-01-01-rtx-3070-ti-scene-deleted-while-it-loads`) | 7 | 3 |
| After, wait of 1 s | 8 | 0 |
| After, two switches in one run, lamps resolved before the last one | 1 | 0 |
| After, clang + AddressSanitizer, wait of 14 s, 4 lamps resolved | 1 | 0, and 0 AddressSanitizer report |

- Each faulty run with a long wait: 2 buffers refused, then `VUID-vkFreeMemory-memory-00677` and `VUID-vkDestroyDevice-device-05137` for the same objects.
- No other `VUID-` in any run. Exit 0 everywhere.

The lamps still light. Mean absolute difference between the program of before at its first load, and the one of after which loaded the scene, `default`, then the scene again:

| Scene | Lamps resolved | Difference (R, G, B, out of 255) |
|---|---|---|
| `citadel` | 4 | 0.101, 0.082, 0.062 |
| `labyrinth` (no sun) | 498 | 0.100, 0.092, 0.090 |

## Observations

- The defect looked rare because it was met one second after the load of `citadel`, before its lamps were resolved in most runs. With the lamps lit it is nearly certain. Why one run of eight stayed clean was not looked for.
- Breakpoints on the retirements hid it (the earlier run): the probe did not, and named the owner in the first run which failed with it.

## References

- Vulkan doc 12 § A descriptor set goes with what it names, graphics doc 38 § Tiled culling, `docs/caution-points.md`.
