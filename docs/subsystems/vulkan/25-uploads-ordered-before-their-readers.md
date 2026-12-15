## Critical: an upload is ordered before its readers and after its previous writes, on the GPU (Nov 2026)

> [!CRITICAL]
> **An upload returns as soon as it is SUBMITTED.** It runs on a queue picked round-robin
> (`Device::getPrimaryTransferQueue()` / `getPrimaryQueue()` rotate over a family: 16 graphics queues on NVIDIA), while
> the renderer submits on ONE fixed graphics queue (`Renderer::m_graphicsQueue`). A fence wait or a timeline value read
> on the host orders the HOST only: it never makes a write visible to another queue, nor orders two queues. The only
> orderings that count are on the GPU: a barrier on the same queue, or a semaphore wait.

### What was wrong (fixed 2026-11-11)

Until then, nothing ordered an upload before the first draw that read it, nor two uploads of the same object:

- **Read after write.** `BufferTransferOperation` (single-family path) and `ImageTransferOperation` submitted the copy
  with a fence only; `Image::recordPendingSubmission()` / `Buffer::recordPendingSubmission()` only deferred the
  object's DESTRUCTION. On a device with one queue (Intel iGPU, Apple M-series through MoltenVK), the copy and the draw
  share the queue but no barrier makes the transfer write visible to the index fetch. Measured on Linux, Intel RPL-S
  (one family, one queue), `sponza --demo-options sun=animated`, window-less, Synchronization Validation on: **3 runs out of 3**
  report `SYNC-HAZARD-READ-AFTER-WRITE` — `vkCmdDrawIndexed` reads an index buffer of 10 016 880 bytes written by
  `vkCmdCopyBuffer` on the same queue — the layer rejects the submit (`VK_ERROR_VALIDATION_FAILED_EXT`), then the
  process dies (SIGSEGV, exit 139: a null window surface in the headless recreation, fixed: `26-swap-chain-failure-paths.md`). The same hazard was seen on the Apple M2
  (2026-09-03, 2026-10-04) and on the Windows Intel iGPU (2026-10-25). Across queues (NVIDIA) there was not even an
  execution order: it only held because the copy usually finished first.
- **Write after write.** Two uploads of one image on two queues were unordered: the older one could land last. A
  downstream application showed a stale band of a web view (the full-versus-region race, fixed in `b3745cc1` by keeping
  every re-upload of a resident overlay image on the region path). The region path still rotated over the graphics
  queues: **10 `SYNC-HAZARD-WRITE-RACING-WRITE`** between two region uploads of a web-view surface (Linux, RTX 3070 Ti,
  2026-11-10), and the layer's rejection made 4 of them fall back to the full upload.

### The mechanism

1. **`SynchInfo::waitsFor(points)`** — a submission waits, on the GPU, for completion points (`SubmissionPoint`: a
   queue and a value of its timeline, from `SynchInfo::tracksCompletion()`). `Queue::submit()` merges them with the
   binary waits in one `VkSubmitInfo` (`VkTimelineSemaphoreSubmitInfo` carries a value for every wait, 0 for a binary
   one), at `VK_PIPELINE_STAGE_ALL_COMMANDS_BIT`, two points on one queue keeping the highest value. A semaphore wait is
   also a memory dependency: the writes become visible to the batch, from any queue — the submitting queue included.
   Waiting a reached value costs the GPU nothing; there is no CPU wait.
2. **Every write of a buffer or an image waits for the previous writes of that object** (`Buffer::pendingWrites()`,
   `Image::pendingWrites()`, read from its `PendingSubmissions` without consuming them): the full, compressed and region
   image uploads, the buffer uploads (both paths), and `TransferManager`'s layout transitions and clears.
3. **Every such write publishes its completion point** (`Device::publishUploadPoint()`): the device keeps the latest
   value per queue (`Device::uploadFrontier()`, at most `Device::MaxQueues` = 32 points). For a two-step upload, the
   point published is the last step (the graphics-family finalize or acquire, which itself waits for the transfer step).
4. **Every batch that may read uploaded data waits for the frontier**, taken AFTER recording, right before the submit
   (a resource found ready while recording published its point before it became ready, so the batch covers it): the
   renderer's sky atmosphere, shadow-map and render-to-texture submissions and the frame itself
   (`Renderer.cpp`), and the acceleration-structure builds (`AccelerationStructureBuilder::submitOneShot()`). A point is
   never dropped once reached: only a GPU wait makes a write visible to another queue.

### Measured (2026-11-11, engine 21081ebe + this lot)

| Device | Scenario | Before | After |
|---|---|---|---|
| Intel RPL-S, Linux (one queue) | `sponza --demo-options sun=animated`, window-less, Synchronization Validation | 3/3 runs: 2 `SYNC-HAZARD-READ-AFTER-WRITE`, rejected submit, SIGSEGV | 4/4 runs: 0 `SYNC-HAZARD`, 0 VUID, 0 `[Error]`, exit 0 |
| Intel RPL-S, Linux | `animation-debug`, `labyrinth`, `reflexion-debug`, `sky-lab` | 9 runs: 0 hazard (Linux's iGPU did not reproduce the Windows iGPU's intermittent ones) | 4 runs: 0 hazard, 0 VUID, 0 `[Error]`, exit 0 |
| RTX 3070 Ti, Linux | `light-and-shadow-debug 0,1` (the overlay notifier), `animation-debug`, `sponza 1` | — | 0 `SYNC-HAZARD`, 0 VUID, 0 `[Error]` |
| RTX 3070 Ti, Linux | a downstream application's web views (login modal, backdrop fade, menus) | 10 `SYNC-HAZARD-WRITE-RACING-WRITE`, 4 fallbacks to the full upload | 0 `SYNC-HAZARD`, 0 fallback, 0 VUID, no stale band |

Synchronization Validation was proven on in every run (the layer's `Current Validation Enabled` list includes
`Synchronization`; `VK_KHRONOS_VALIDATION_VALIDATE_SYNC=true`).

**The three OSes (engine bba9ce95, 2026-11-11):** macOS-PA (Apple M6, MoltenVK, one queue): AppleClang 460/460 with
0 warning, `-Wdocumentation -Werror` clean on 9 TUs; `sponza --demo-options sun=animated` ×3, `animation-debug` ×2,
`light-and-shadow-debug --demo-options 0,1`: 0 `SYNC-HAZARD`, 0 VUID, 0 `[Error]`, exit 0. Windows-PA: MSVC 14.44
Release and Debug 458/458 with 0 warning; Intel RaptorLake-S iGPU (one family, one queue — 1/5 then 3/11 runs with the
hazard on 2026-10-25) `sky-lab` ×4, `reflexion-debug` ×4, `labyrinth` ×3, `sponza --demo-options sun=animated` ×2, and the RTX 3500
Ada `sponza --demo-options sun=animated`, `light-and-shadow-debug --demo-options 0,1`: 15 runs, 0 `SYNC-HAZARD`, 0 VUID,
0 `[Error]`, exit 0.

**Cost (frame-time A/B, Linux, RTX 3070 Ti, no validation layer, vsync off, X11, idle machine):** engine 21081ebe
against bba9ce95, 5 alternated runs each, the median of 5 `getStatus()` averages per run, ~15 s after the load:
`sponza --demo-options sun=animated` 31.90 ms → 31.60 ms, `animation-debug` 4.03 ms → 4.00 ms, with a run-to-run spread of 0.26 ms
and 0.05 ms: no measurable cost in steady state (waiting reached timeline values is free). The load phase, where a frame
may wait for an upload still running, was not measured.

### ⚠️ Traps

- **A new writer of GPU data publishes its point** (`Device::publishUploadPoint()`) and waits for the previous writes of
  its object; **a new reader submission waits for the frontier** (`waitsFor(m_device->uploadFrontier())`). Forgetting
  either reopens the race silently: no validation message without Synchronization Validation.
- **Take the frontier after recording**, never at the start of the frame: an upload finishing during the recording
  would be drawn without its wait.
- **A semaphore wait covers its own batch only**, not the later batches on the same queue: each reader batch of the
  frame waits for the frontier, not only the first one.
- **Not covered yet:** the compute submissions that wait their own queue on the host (`IBLBaker`, `OceanWaves`,
  `SkyAtmosphere`, `VideoFrameConverter`, `XRayAnalyzer`, `VideoEncoderH265`): a host wait orders nothing on another
  queue. They read data they produced themselves on the same queue, or textures uploaded long before; move them to
  `waitsFor()` when one of them reads a fresh upload.
- **Write after READ** (2026-12-15, owner decision, consolidation lot B2): a REGION re-upload of a resident image
  (`ImageTransferOperation::transferRegion()`, the overlay surfaces' bands through `Overlay::Surface::uploadActiveBuffer()`
  → `Image::writeDataRegion()` → `TransferManager::uploadImageRegion()`) is submitted on the READER's queue, given by
  the caller (`Renderer::graphicsQueue()`), never on `getPrimaryQueue()`, which ROTATES over the family (16 graphics
  queues on an NVIDIA RTX). Its first barrier (`FRAGMENT_SHADER` → `TRANSFER`, `SHADER_READ` → `TRANSFER_WRITE`) only
  orders against work submitted EARLIER ON THE SAME QUEUE: on another queue nothing ordered the write after the
  pending frames that still sampled the image. Synchronization Validation reported nothing on Linux either way (not
  measured as a visible defect). A surface with no renderer queue falls back to a full upload. A full re-upload creates
  a NEW image (the old one retired by the deferred destructor): no write after read.

### Code references

- `src/Vulkan/Queue.hpp` (`SynchInfo::waitsFor()`, `Queue::timelineHandle()`, `MaxWaitSemaphores`), `Queue.cpp`
  (`submit()`, the merge).
- `src/Vulkan/Device.hpp` / `.cpp` (`publishUploadPoint()`, `uploadFrontier()`).
- `src/Vulkan/PendingSubmissions.hpp` (`points()`), `Buffer.hpp` / `Image.hpp` (`pendingWrites()`).
- `src/Vulkan/BufferTransferOperation.cpp`, `ImageTransferOperation.cpp`, `TransferManager.cpp` (the writers).
- `src/Graphics/Renderer.cpp`, `src/Vulkan/AccelerationStructureBuilder.cpp` (the readers).

### The read-back of a render target goes on the queue which renders it (2026-11-15)

The same law, read the other way round: a READ of an image another queue writes is ordered by nothing either.
`TransferManager::downloadImage()` — the console's `dumpRenderTarget`, the render targets' `capture()` — submitted its
copy on `getPrimaryQueue()`, a queue of the family taken in rotation, while the renderer draws on its fixed one. The
two barriers of the copy (the layout the caller names, to `TRANSFER_SRC_OPTIMAL` and back) synchronised with no pass,
and the `Device::waitIdle()` the console command called first ("brutal, but correct") did not help: the render thread
submits its next pass the moment the wait returns.

- **What it looked like.** In 3 launches of 24 (Linux, RTX 3070 Ti, Release; both kinds of launches in Debug too),
  faces 4 and 5 of a point light's shadow cube — one multiview pass for six views — were read ENTIRELY at the far
  plane at every read, faces 0 to 3 right: the copy landed between the two groups of views the driver draws. A
  shadow map with two faces missing, to all appearances. The Windows peer read face 2 empty once.
- **How it was told from a real hole** (it took three wrong readings; item
  `render-target-read-back-races-the-render-pass`, closed): with the light switched off its map is suspended, nobody
  writes the image, and the same command reads the six faces right; switched on again, two faces read empty again.
  A RenderDoc capture of a frame of such a launch replays six right faces, with right matrices and a right vertex
  output for the six views. Screenshots do not differ: the frame samples the map after its semaphore.
- **The fix (owner decision: the same queue).** The renderer names its queue to its transfer manager
  (`TransferManager::setReadBackQueue()`, right after it acquires `m_graphicsQueue`); the copy is submitted on it, and
  the queue's own order places it after the last pass which wrote the image and the next pass after the copy — "a
  barrier on the same queue". Without a read-back queue `downloadImage()` refuses, with an error: it never falls back
  on "a" queue. `dumpRenderTarget` no longer calls `Device::waitIdle()`.
- **Measured after** (2026-11-15, the three lights on, `dumpRenderTarget(BulbShadowMap, 5)` in each launch, validation
  layer loaded): 32 launches of 32 right in Release, 12 of 12 in Debug, 8 of 8 under RenderDoc on X11 (where the one
  launch tried before was wrong); 0 `VUID-`, exit 0. The other targets read as before: an 8-bit target, the HDR probe
  (exposure 2.75921 EV on layer 0, as before the fix), a cascade of the sun, the spot's map, the six faces of the
  cube (566 073, 631 244, 844 734, 0, 631 244 and 542 859 pixels at the far plane), every refusal.
- **Peers (2026-11-15, engine `db48a911`, the same three reads in each launch, validation layer loaded):** Windows
  (RTX 3500 Ada, where face 2 had read empty once) 12 launches of 12 right — 845 099, 631 244 and 542 859 pixels at the
  far plane on faces 2, 4 and 5; macOS (Apple M6) 6 of 6 — 845 117, 631 244, 542 859. 0 `VUID-`, exit 0. Faces 4
  and 5 equal Linux to the pixel; face 2 (the palm, which sways) differs by a few hundred.
- ⚠️ **A read which changes after the scene changed says nothing about the content**: switching the two OTHER lights
  off made the faces read right, and was taken for a cure of the map — it had only moved the race. To check an
  instrument, read an image nobody is drawing.
