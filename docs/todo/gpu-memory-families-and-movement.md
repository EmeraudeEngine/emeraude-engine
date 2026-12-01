---
id: gpu-memory-families-and-movement
title: Every GPU allocation names its family, and the movement of memory is counted per family
status: in-progress
priority: unranked
scope: Vulkan (Buffer, Image, Device, transfers), Graphics (every allocation site), Graphics/Renderer.console (getGPUMemory)
opened: 2026-12-01
tags: [gpu-memory, vma, measurement, schemas]
---

# Every GPU allocation names its family, and the movement of memory is counted per family

## Why

The GPU memory budget plan (item `schemas-interactive-plans-programme`, plan 1) must show the owner where the memory
goes, statically and dynamically — "where memory moves the most" (owner, 2026-12-01). `getGPUMemory`
(`Renderer.console.cpp`) reports VMA's statistics by heap, kind and usage flags only: no allocation is named
(`Buffer::createWithVMA()` / `Image::createWithVMA()` leave `pUserData` commented out), and the debug identifier
(`IdentifierDebugPolicy`) is EMPTY in Release, where measurements are taken. The memory of the shadows cannot be told
from the memory of the textures.

## Owner decisions (2026-12-01)

- **A closed `enum class` of memory families + the static `ClassId` of the owning class**: the VMA name is
  `"<Family>/<ClassId>"`, set once at creation with `vmaSetAllocationName()` (VMA copies it; nothing per frame).
- **An allocation nobody tagged is `Unclassified`**, visible in the report and in the plan; a demo sweep on a test
  instance must find 0 byte unclassified — that check is part of the proof.
- **The movement is counted in the same change**: per family, the allocations and frees (count and bytes) since start
  and the bytes uploaded through staging, reported by `getGPUMemory`. One counter update per creation / destruction /
  transfer, nothing per frame.

## What remains

Done 2026-12-01 (uncommitted): the enum and the ledger (`Vulkan/MemoryFamily.hpp`), `Buffer` / `Image` naming and
counting (the deferred destruction included), the typed buffers' default families, every creation site tagged (58
image sites, 30 raw buffers, the render targets' templates), the staging uploads counted, the `families` section of
`getGPUMemory`, a warning on any unclassified allocation; documented in graphics § 37 (Memory families). Sponza:
0 unclassified, the live families equal VMA's allocated bytes.

1. Done 2026-12-01: ten more demos at 0 unclassified, 0 `VUID-`, each within 0.02 MiB of VMA's total; the gate green;
   pushed (engine `2a5fa47c`); macOS peer green (AppleClang Release + Debug 0 warning, sponza 0 unclassified, the
   families equal the heap). Windows: not run (the peer was building CEF 150).
2. Then the plan (`docs/schemas/gpu-memory.html`), with the owner's views (2026-12-01): resident by family, when it
   is allocated, the movement, the allocator, the open points.
3. Done 2026-12-01 (owner: "ça me semble une bonne idée"): the direct CPU writes are counted (`hostWrite*`), the
   mapped write sites report their bytes; graphics doc 37. It revealed the RT allocation churn (item
   `rt-allocations-every-frame`).

## ⚠️ Traps

- Measure in Release only: the debug identifier does not exist there — the family and the `ClassId` (a static
  string) do.
- A buffer or image destroyed through `destroyAfterPendingSubmissions()` is freed LATER, in a deferred lambda: the
  counters move when VMA really frees it.
- The swap-chain images are not VMA allocations (the presentation engine owns them).

## References

- `src/Vulkan/Buffer.cpp`, `src/Vulkan/Image.cpp` — `createWithVMA()`; `src/Vulkan/Device.cpp`;
  `src/Graphics/Renderer.console.cpp` — `getGPUMemory`.
- VMA 3.4 `vmaSetAllocationName()`.
