# GPU memory — the budget warning and the allocation report (2026-10-04)

Before this, a scene that outgrew the GPU looked like a GPU hang with nothing in the log (item
`vram-budget-observability`, the 2026-09-25 terrain hang; then JungleRuins' Xid 109 on 2026-10-04).

## What exists

| Piece | Where | What it gives |
|---|---|---|
| `Vulkan::Device::memoryBudgets()` | VMA `vmaGetHeapBudgets` (VK_EXT_memory_budget; without it VMA estimates 80 % of the heap) | Per heap: budget, usage, VMA's allocated / reserved bytes, size, device-local |
| `Vulkan::Device::memoryDetailedStatisticsJSON()` | VMA `vmaBuildStatsString(detailed)` | Every block and allocation: type, size, usage flags (megabytes on a large scene: on demand only) |
| `Renderer::checkMemoryBudget()` | every 2 s after a frame fence | A WARNING when a device-local heap reaches **98 %** of its budget, with the 12 largest allocation groups; an info when it is back under 90 % |
| `Core.RendererService.getGPUMemory(top)` | console / MCP | Heaps (budget, usage, `atBudget`), the allocations grouped by heap, kind (BUFFER / IMAGE) and usage flags, largest first, then `families` (2026-12-01): per memory family, the live allocations and the movement since start (§ Memory families) |
| `Vulkan::MemoryLedger` (`Vulkan/MemoryFamily.hpp`, 2026-12-01) | `Device::memoryLedger()`, fed by `Buffer` / `Image` at their real creation and destruction and by `TransferManager` at each staging upload | Per family: created, destroyed, live (count and bytes), uploaded (count and bytes) |
| `Core.RendererService.writeGPUMemoryReport()` | console / MCP | VMA's full JSON into the captures directory; answers its path |
| `Vulkan::Image::deviceMemoryBytes()` | VMA `VmaAllocationInfo::size` (or the memory requirement on the manual path), kept at creation | The real footprint of one image, mips and alignment included (0 for a swap-chain or imported image) |
| `Core.RendererService.getTextureMemory(top)` (2026-10-20) | console / MCP | Every LOADED texture resource (name, class, format, extent, layers, mips, MiB, largest first), the total counting each image once; per loaded `StandardResource`: texture components, distinct textures, bindings, MiB of its distinct images, and each component's texture / channel / binding (graphics § 39) |

## ⚠️ "At the budget", not "over it"

VMA stops a device-local heap AT its budget and places the next allocations in a system-memory heap. JungleRuins:
heap 0 usage 7154 MiB = budget 7154 MiB, 22 GB in heap 1. A test `usage > budget` never fires in exactly the case that
matters; the warning fires at 98 %. Those system-memory allocations stay there: the GPU reads them over PCIe, a frame
can take seconds, an NVIDIA GPU loses the device (Xid 109, CTX SWITCH TIMEOUT).

## Reading a report

The usage flags name the resource: `VERTEX|…|DEVICE_ADDRESS|AS_INPUT` is mesh geometry (or a per-instance buffer, small
and numerous), `INDEX|…` its indices, `IMAGE SAMPLED|TRANSFER_DST` a texture, `IMAGE SAMPLED|COLOR_ATTACHMENT` a render
target. In Release the Vulkan identifiers are compiled out, but since 2026-12-01 every allocation carries the VMA name
`"<Family>/<ClassId>"` (§ Memory families): the family says what it is for, the class who owns it; kind, usage and
SIZE remain the evidence inside a family. Many allocations of the SAME size are copies — that is how JungleRuins' 6 trees × 65 were found
(`docs/scene-loaders-usd.md`, item `geometry-content-dedup`).

**A release is read on `allocatedMiB`, never on `usageMiB`** (measured 2026-12-22, RTX 3070 Ti, Apple M6, RTX 3500 Ada Laptop). A heap's
`usageMiB` is the driver's view (VK_EXT_memory_budget) and follows VMA's RESERVED blocks (`reservedMiB` ≈ `usageMiB`
− 10 to 30 MiB on every reading), not its live allocations. After a scene is deleted, `allocatedMiB` comes back to the
start level (68 → 97-99 MiB on Linux, 59 → 87-88 MiB on macOS) while `reservedMiB` stays at ~230-740 MiB on Linux and
~360-870 MiB on macOS: VMA keeps emptied device-memory blocks and reuses them for the next allocations. It is bounded
(a plateau, ~640 MiB on Linux, ~780 MiB on the M6, no growth over four scenes loaded and deleted in turn) and the same
on the three OS — not a leak, and not a driver or MoltenVK retention. Windows (RTX 3500 Ada Laptop) keeps MORE:
`usageMiB` − `reservedMiB` is a flat 53-102 MiB there, and 1265 MiB of emptied blocks were left after sponza was
deleted (why — block sizes, the heap layout — is not established).
Runs: [`docs/rundb/2026-12-22-multi-vma-empty-blocks-after-scene-deletion.md`](../../rundb/2026-12-22-multi-vma-empty-blocks-after-scene-deletion.md)
(Linux, macOS), [`docs/rundb/2026-12-22-rtx-3500-ada-vma-empty-blocks-after-scene-deletion.md`](../../rundb/2026-12-22-rtx-3500-ada-vma-empty-blocks-after-scene-deletion.md) (Windows).
Known gap: nothing hands those empty blocks back to the system — another process on the GPU cannot use them, and on
unified memory (Apple M6, 16 GB) they are taken from the system RAM too.

The console answers after the frame: a scene that loses its device right after loading cannot be asked. A demo can
write the report itself at the end of its load (`device()->memoryDetailedStatisticsJSON()`).

## Memory families — where the memory goes, and where it moves (2026-12-01)

Former item `gpu-memory-families-and-movement`, closed 2026-12-01 when the plan was approved (owner decisions 2026-12-01: a closed enum + the owner's `ClassId`; an
untagged allocation is `Unclassified` and must not exist; the movement counted in the same change). The plan for a
human reader, with the measurements of eleven scenes: [`docs/schemas/gpu-memory.html`](../../schemas/gpu-memory.html).

- **Every allocation declares its family** before its creation: `Buffer::setMemoryFamily(family, ClassId)` /
  `Image::setMemoryFamily(family, ClassId)`. VMA names it `"<Family>/<ClassId>"` (`vmaSetAllocationName`, copied once
  at creation, in Release too) and the device's `MemoryLedger` counts it. The typed buffers set theirs in their
  constructor (vertex and index → `Geometry`, uniform → `Uniform`, storage → `Storage`, indirect → `Indirect`);
  `RenderTarget::Abstract` maps its type (shadow maps → `ShadowMap`, view and selection depth → `FrameTarget`, texture
  and cubemap targets → `RenderTarget`); `IntermediateRenderTarget` defaults to `EffectTarget`, the chain's combine
  targets declare `FrameTarget`.
- **The families** (`Vulkan::MemoryFamily`): `FrameTarget` (the scene target, its G-buffer, the chain's copy and
  combine targets, the selection depth, the swap-chain's own depth / MSAA attachments), `RenderTarget` (offscreen
  views: render-to-texture, imposter bakes), `ShadowMap`, `EffectTarget` (an effect's own images and storage
  textures), `Texture` (sampled by materials: loaded, generated, look-up tables, imposter atlases, dummies), `Geometry`
  (vertices, indices, displacement images of the terrain and the ocean), `Uniform`, `Storage`, `Indirect`,
  `RayTracing` (acceleration structures, their scratch, instance and skinned-mirror buffers), `Probe` (irradiance
  volumes, IBL and convolution images), `Staging` (uploads), `Readback` (captures, statistics, downloads), `Video`,
  `Overlay`, and `Unclassified`.
- **An allocation without a family is a defect**: `Buffer` / `Image` WARN at its creation (`An unclassified GPU buffer
  of N bytes was allocated (usage 0x…)`), and a demo sweep must find none.
- **The counters**: one relaxed atomic update per creation, destruction (where VMA REALLY frees it, the deferred
  destruction included), staging upload and direct CPU write. `liveBytes` = created − destroyed. Not counted: the
  swap-chain images (the presentation engine's) and imported images (external memory).
- **Direct CPU writes** (`hostWriteCount` / `hostWriteMiB`, owner decision 2026-12-01: worth one atomic update per
  write, per frame for the uniforms and the per-frame storage): `Buffer::writeData()` counts itself; every site that
  writes through `mapMemory()` reports the bytes it REALLY wrote with `noteHostWritten()` after the write (the view
  UBOs, the deferred lights and their projections, the RT lights, the scene metadata, the instance transforms and
  paths, the MDI per-draw and indirect buffers, the post-process uniform blocks, the irradiance volume's parameters,
  the X-ray analyzer's inputs, the path overlay, the overlay's mapped clear). A read through a mapping (readbacks,
  downloads) is not reported. A NEW mapped write must report its bytes, or the movement it causes is invisible.
  The `Staging` family's writes are the CPU side of the uploads (sponza: 2535.9 MiB written into staging for
  1870.0 + 661.6 MiB uploaded).
- **Proof (2026-12-01, Release, RTX 3070 Ti, sponza, window-less 1280 × 720, validation on, 0 `VUID-`)**: 0 allocation
  unclassified; the sum of the live families, 3704.59 MiB, equals VMA's allocated bytes over both heaps
  (3377.40 + 327.23 MiB). The same sweep over ten more demos (global-illumination, water-world, terrain,
  offscreen-rendering, reflexion-debug, light-and-shadow-debug, sky-lab, post-processor-effect-debug, city, forest):
  0 unclassified, 0 `VUID-`, the live families within 0.02 MiB of VMA's total in each. macOS (Apple M6, MoltenVK
  1.4.2, 16 GB unified memory, engine `2a5fa47c`): the same — sponza 0 unclassified, 0 `VUID-`, 2870.4 MiB live in
  the single device-local heap (budget 12124 MiB of 16384, usage 3116 MiB); there the load went through 106 staging
  buffers (1496 MiB) against 62 (794 MiB) on Linux, and the effects' own images take 136 MiB against 103. Windows not
  yet run. Sponza on Linux, read 10 s after the load:

| Family | Live | Created / destroyed since start | Uploaded |
|---|---|---|---|
| Texture | 108 allocations, 1886.8 MiB | 108 / 0 | 104 uploads, 1870.0 MiB |
| RayTracing | 155, 856.5 MiB | 1688 (1324.4 MiB) / 1533 (468.0 MiB) | — |
| Geometry | 302, 661.6 MiB | 302 / 0 | 302, 661.6 MiB |
| FrameTarget | 24, 113.3 MiB | 30 / 6 | — |
| EffectTarget | 61, 103.1 MiB | 61 / 0 | — |
| ShadowMap | 1, 64.0 MiB | 1 / 0 | — |
| Staging | 0 | 62 (794.3 MiB) / 62 | — |
| Storage, Probe, Overlay, Uniform, Readback | 7.5, 7.1, 4.1, 0.6, < 0.1 MiB | — | — |

  The movement is in the ray-tracing family (1533 allocations freed, 468 MiB, during the load of a static scene — the
  build scratch buffers among them, not yet split) and the staging buffers (794 MiB through 62 buffers), not in the
  textures.

**The movement of a static scene, 5 s after the load** (2026-12-01, Release, RTX 3070 Ti, window-less, two
`getGPUMemory` 5 s apart):

| Demo | RayTracing created / destroyed in 5 s | Storage written by the CPU | Uniform written |
|---|---|---|---|
| sponza | 714 / 717 allocations (15.6 MiB) | 7.7 MiB (1668 writes) | 0.42 MiB (2628) |
| terrain | 273 / 273 (6.6 MiB) | 1.0 MiB (546) | 1.0 MiB (2014) |
| city | 840 / 840 (50.9 MiB) | 24.3 MiB (3640) | 0.9 MiB (5040) |

⚠️ The ray-tracing family allocates and frees about three allocations per frame in a scene where nothing moves: the
only steady allocation churn the ledger shows (item `rt-allocations-every-frame`). Everything else, once loaded, is
rewritten in place.

## Staging buffers — released after the upload (2026-10-12)

Former item `staging-buffers-retained-after-load` (engine `68413b05`, closed 2026-10-13). Every upload goes through a `Vulkan::TransferManager` transfer operation:
a host-visible staging buffer (`BUFFER TRANSFER_SRC` for buffers, `BUFFER TRANSFER_SRC|TRANSFER_DST` for images in
the report), a command buffer and a fence. An operation is reusable once its fence has signalled. Uploads are
asynchronous, so a load with many uploads in flight creates many operations, and an operation is enlarged to the
largest upload it serves. Before this change nothing released them until the service terminated.

**The policy (owner decision 2026-10-12)** — `TransferManager::releaseIdleStagingBuffers()`, called by
`Renderer::beginFrame()` after the frame fence, next to `checkMemoryBudget()`:

| Constant | Value | Rule |
|---|---|---|
| `StagingLargeBytes` | 16 MiB | an idle operation larger than this is released at the first frame after its fence signalled |
| `StagingIdleDelay` | 5 s | an operation no upload reserved for this long is released, whatever its size |
| `StagingReleaseInterval` | 1 s | the idle rule runs at most this often; one log line per interval at most |

The pass never waits (`try_to_lock`: skipped while an upload holds the lock) and releases only an operation whose
fence has signalled. Log: `N staging buffers released (X MiB), B buffer and I image transfer operations kept.`

**Measured** (Apple M6, MoltenVK, sponza, 416-417 staging reservations per load, 3 runs each; a temporary probe traced
the pools at each reservation; "in flight" = bytes of operations whose fence had not signalled, the floor of any
policy; "after" = `getGPUMemory()` 15 s after the load):

| Policy | Peak during the load | In flight (floor) | Staging after the load | Upload span |
|---|---|---|---|---|
| none (before) | 418 / 457 / 453 MiB | 269-317 MiB | 418 / 457 / 453 MiB | 4.2 s |
| (a) idle 5 s only | 419-479 MiB | 269-317 MiB | 0 | 4.1-4.3 s |
| (b) 64 MiB cap, largest idle first | 303-322 MiB | 290 MiB | 21.3 MiB | 4.2 s |
| (c) > 16 MiB at once only | 279-281 MiB | 270 MiB | 9.8-11.7 MiB | 4.2 s |
| **(c) + (a), adopted** | **280 / 281 / 290 MiB** | 270 MiB | **0** | 4.2 s |

(b) was rejected: an arbitrary cap held for ever. (a) alone leaves the peak as it was; (c) alone keeps every small
operation for ever. Proof: citadel → sponza → citadel → sponza in one run, validation on, 0 `VUID-`, 0 `UNASSIGNED`,
the pools empty at the end (citadel alone uploads through one 480 MiB staging buffer).

## Swap-chain attachments are NOT reserved at a fixed size (owner decision 2026-11-10)

**Seen in production** (a downstream application's crash reports, 4 sessions, 3 Windows NVIDIA machines, 8 GB and
12 GB): after hours of use, another process on the same GPU (the application's web runtime GPU process) filled the
VRAM. The engine's per-frame import of an external image failed first (`VK_ERROR_OUT_OF_DEVICE_MEMORY`, 800 to 1,900
times per session), then the swap-chain recreation failed: twice on the engine's own depth buffer (VMA,
`OUT_OF_DEVICE_MEMORY`), twice in `vkCreateSwapchainKHR` itself (`VK_ERROR_INITIALIZATION_FAILED`), until
`Renderer::retryDegradedSwapChain()` gave up (exit 98). ⚠️ The budget warning above never fired in those sessions:
**an allocation refused while the engine is under 98 % of its budget means another process holds the memory**, not an
engine leak.

**Considered and rejected: reserve the swap-chain's own attachments once.** The idea: allocate the per-frame
depth/stencil (and the MSAA color / depth) memory once, sized for the largest connected monitor, and recreate the
images at their exact size INSIDE that memory at each recreation (`vmaCreateImage` on a probe image then
`vkDestroyImage` keeping the allocation, `vmaBindImageMemory` for the real image; `vmaDestroyImage` with a null
allocation destroys the image only). No consumer would have changed (exact-size images). Rejected because:

- **The cost is permanent.** D32S8 is about 8 bytes per pixel on NVIDIA, ×3 frames in flight: ≈ 47 MiB for a
  1920×1017 window, ≈ 200 MiB reserved for a 4K monitor, ≈ 350 MiB for a 5K one, × the samples with MSAA (color and
  depth) — held from the start on the machines that are already short of VRAM.
- **It moves the failure instead of removing it.** `SwapChain::recreate()` destroys the attachments
  (`resetFramebuffer()`) BEFORE `vkCreateSwapchainKHR`: today the driver finds that freed room for the presentable
  images. A reservation keeps it taken during the call, so under pressure a depth-buffer failure becomes a
  `vkCreateSwapchainKHR` failure — the other half of the reports.
- **The presentable images cannot be reserved**: the driver allocates them inside `vkCreateSwapchainKHR`, no API takes
  memory from the application.
- **The application stays broken anyway**: the external-image import (one dedicated import per frame) fails first,
  the composited view freezes whether the swap-chain survives or not.

**Where the fix lives** (owner, 2026-11-10): in the application, whose web runtime must not consume the GPU memory
without bound; the engine shares the GPU and cannot defend memory another process takes.

The only variant without extra VRAM is a grow-only reservation (kept until the window outgrows its largest size so
far): it saves the reallocations of a minimise/restore or a shrink, but still takes the room `vkCreateSwapchainKHR`
gets today. Revisit only with a measurement showing the reallocation itself (fragmentation over long sessions) failing
while the GPU is NOT full.

## To verify

- MoltenVK and the Windows drivers: does `VK_EXT_memory_budget` report a real budget, and does VMA spill the same way?
