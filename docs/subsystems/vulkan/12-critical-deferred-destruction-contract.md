## Critical: Deferred destruction contract (`DeferredDestructor`)

> [!CRITICAL]
> **Never destroy a GPU-visible Vulkan object in place at runtime.** With N frames in
> flight, a command buffer submitted at frame F still executes while the CPU prepares
> frame F+1: destroying a descriptor set, buffer, image or acceleration structure "as soon
> as the CPU is done with it" pulls it from under the GPU — validation errors at best,
> `VK_ERROR_DEVICE_LOST` (Xid 109) or segfaults at worst.
>
> **The contract:** route every runtime destruction through the renderer-owned queue
> `Vulkan::DeferredDestructor` (`Renderer::deferredDestructor()`, header
> `Vulkan/DeferredDestructor.hpp`):
> - `retireObject(std::unique_ptr<T> / std::shared_ptr<T>)` — keeps the object alive and
>   destroys it after `framesInFlight` render ticks.
> - `retireAction(std::function<void()>)` — for objects needing an explicit tear-down call
>   (e.g. `RenderTarget::Abstract::destroyRenderTarget()`); capture via `std::shared_ptr`.
> - `tick()` is called once per frame by `Renderer::renderFrame()` right after the frame
>   fence wait; `flush()` runs at `Renderer::onTerminate()` after the final device idle.
> - Retiring is **thread-safe** (logic or render thread); `tick()`/`flush()` belong to the
>   render thread.
>
> **Do NOT** use `vkDeviceWaitIdle()` as a destruction guard in per-frame code paths — it
> stalls the whole GPU and silently proceeds on device-loss errors.
>
> Migrated call sites (2026-07-05): `SceneMetaData` (TLAS + build requests + per-frame RT
> SSBOs — both the empty-instances path and the per-rebuild retirement), the
> `PostProcessor::configure()` grab pass + per-frame descriptor sets (previously a
> mid-frame `waitIdle`), `Renderer::recreateSceneTarget()` (previous target retired — its
> in-place destruction freed the view-matrices descriptor set/UBO under in-flight frames),
> and the renderer scene-target disable path (previously a local vector + countdown).
> **Any new runtime destruction path MUST use this service.**
>
> Migrated 2026-08-05 (VUID `vkDestroyAccelerationStructureKHR`/`vkDestroyBuffer` "in use"
> seen live on scene switches): `Geometry::Interface` destructor (per-geometry BLAS — a
> geometry resource can unload while ray queries reference it) and
> `RenderableInstance::Abstract` destructor (the whole per-instance skinned GPU set: refit
> BLAS, skinned mirror + scratch buffers, skinning SSBO, descriptor sets then their pool —
> an instance dies at runtime on actor death). Both keep the destructor pointer from their
> creation site (`serviceProvider().graphicsRenderer()` / `prepareSkinningResources()`).
>
>
> Migrated 2026-10-24 (`VUID-vkDestroyBuffer-buffer-00922` + the same buffer leaked at `vkDestroyDevice`, item
> `default-mesh-instance-destroyed-while-in-use`, closed): `RenderableInstance::Multiple`'s per-instance VBO (a
> particles emitter going with its actor — projet-alpha's missile) and the VBO / IBO of the simple geometries
> (`IndexedVertexResource`, `RawIndexedVertexResource`, `RawVertexResource`, `VertexGridResource`, `VertexResource`:
> a ground replaced, `setGround()`), the ocean's and the CDLOD terrain's rule. ⚠️ **An instance that owns GPU objects
> gets the destructor AT CONSTRUCTION** (`Abstract::setDeferredDestructor()`; `Multiple` takes the `Renderer`): the
> readiness path (`prepareSkinningResources()`) does NOT reach every drawn instance — measured, 1 615 of 1 647
> destroyed `Multiple` never had it.
> **`DeferredDestructor::close()`** (the renderer's termination, after its final `flush()`): from then on a
> retirement is destroyed at once. Why: `Core::terminate()` unloads the resources AFTER the renderer terminated, and
> the renderer object is destroyed after the device — a retirement that waited for `~DeferredDestructor()` destroyed
> its object with no device (a latent hazard of every retiring destructor, the BLAS of `Geometry::Interface`
> included). `setFramesInFlight()` (the renderer's initialization) reopens it.
>
> ⚠️ **A dropped frame does not tick** (2026-11-19). `tick()` runs only in a frame that acquired an image. A window
> resized faster than the swap-chain is recreated (a resize storm, a drag on a slow machine) makes EVERY frame find the
> swap-chain out of date: each one recreates it — retiring a whole generation of render targets — and drops, so nothing
> was ever released. Measured (Linux, RTX 3070 Ti, projet-alpha `--load-demo default --disable-cef`, resizes every
> 50 ms): 100 % of the frames dropped, 1 776 pending entries and 5.5 GiB of device-local memory after 48 s, then the
> spill into system memory (OOM at a 16 GiB cap; uncapped, `VK_ERROR_OUT_OF_DEVICE_MEMORY` and the exit-95 stop after
> ~4 min). **`Renderer::recreateRenderingSubSystem()` releases what was retired before its device-idle wait**:
> `retirementMark()` BEFORE `waitIdle()`, `releaseRetiredUpTo(mark)` right after (a conditional entry still waits for
> its condition). The mark must precede the wait: an object retired during it may belong to work submitted meanwhile.
> Any other device-idle wait on the render thread may do the same.
>
> **History — the Intel iGPU hard hang of a resize storm (reported 2026-10-14, closed 2026-12-19 as not
> reproducible).** Windows, Intel RaptorLake-S iGPU forced, driver 101.7088. Recipe: no demo, `Stage.openMenu()`, then
> bursts of 20 back-to-back `Core.WindowService.resize` calls (1280×720 / 1440×810 / 1600×900 / 1366×768, ending at
> 1280×720), 3 s apart. The application froze for good within the first 1-3 bursts in 11 of 11 launches, with or without
> the validation layer; NVIDIA on the same machine never hanged. The symbolized stacks were the same in every capture:
> - the render thread: `Renderer::renderFrame()` → `DeferredDestructor::tick()` → `GrabPass::destroy()` (once
>   `~LTCTexture`) → `vmaDestroyImage` → `VmaDeviceMemoryBlock::Destroy` → `vkFreeMemory`, waiting on a condition
>   variable inside the driver;
> - the driver's present thread: `DrvSwapBuffers` → `DrvPresentBuffers`, `RtlAcquireSRWLockShared`;
> - the main thread: inside whatever driver entry it had reached (`glfwSetWindowSizeWin32` → `NtUserSetWindowPos` → a
>   window hook of the driver, or `Overlay::Manager::onWindowResized()` → … → `vkQueueSubmit`).
>
> The reading was a driver deadlock between `vkFreeMemory` (the VMA block emptied by the old-size images a recreation
> retired) and the asynchronous present of a window being resized, with the bare menu presenting unpaced at ~4 800 FPS.
> It was never proven: keeping VMA's empty blocks for one run was the planned experiment.
>
> What the 2026-12-19 series established (Windows peer, same machine, same driver, runs
> `docs/rundb/2026-12-19-uhd-raptor-lake-resize-storm-*`):
> - at the current heads, 0 hang in 10 launches, 380 bursts, 2 564 recreations, the menu unpaced;
> - at the heads BEFORE the change above (engine 1c01630f), 0 hang in 200 bursts;
> - at the report's own heads (engine 900846fe, projet-alpha of that date, its own web engine), 0 hang in 200 bursts.
>   There the menu presents at 263-451 FPS, against ~4 800 FPS in the report. The code does not explain that gap. Windows
>   kept its base build (26H2, 26300, installed 2026-10-09) but took cumulative updates since (KB5121794 on 2026-10-14
>   itself, then KB5135565, KB5137299 and KB5143579, the last two in December; the revision of the report's day is
>   unknown: run `2026-12-20-uhd-raptor-lake-resize-storm-windows-build`), and the display conditions may have changed.
>
> So the defect cannot be reproduced at all, and the change above is not proven to be its cure. **A new hang on Intel
> during a resize is a new finding**: take the stacks first (`windows-build-and-run` skill § 4 in the testbed), then try
> the VMA empty-block experiment. ⚠️ To reproduce a no-scene storm at a high present rate, set
> `Core/Video/FrameRateLimit` very high (100 000) in a settings copy: the software limiter replaces the 60 Hz no-scene
> pacing, which otherwise hides any rate-dependent defect.
>
> ⚠️ **The delay covers the frames in flight, not an address kept longer** (2027-01-01). A structure on the device which names
> others by address (a TLAS its BLAS, a table of buffer addresses) is rebuilt or dropped by EVERY frame: kept by a frame which
> skipped its rebuild, it was read after the delay had released what it names, and the device was lost without a validation error
> (scenes doc 14 § Lifecycle).
>
> ⚠️ **A descriptor set goes with what it names** (2027-01-01). The delay runs from the retirement: a set kept for later and
> bound again still names the retired buffer, and the delay ends under the frames which bind it
> (`VUID-vkDestroyBuffer-buffer-00922`, without the layer a freed buffer named by a live set). Two rules are right, nothing
> between them:
> - the set is written in EVERY frame which binds it, all its bindings (`StarField`, `LightGlints`);
> - or it is retired with the object it names, and a new one is made (`SceneInstanceTransforms::replaceDescriptorSet()`,
>   `DeferredLightResolve::createTargetResources()`).
>
> A binding written only under a condition breaks the first rule: `DeferredLightResolve` wrote the tile masks only for a frame
> which had a lamp to resolve, while the sun bound the same set (graphics doc 38 § Tiled culling).
>
> Known candidates NOT yet migrated: `Overlay::Surface` framebuffer recreation,
> material/shared-UBO teardown paths, `LightSet::terminate()` (scene teardown — currently
> in-place).

## Critical: an object released while its UPLOAD runs (queue timelines, 2026-10-07)

> [!CRITICAL]
> The frame delay above does not cover uploads. `TransferManager` returns as soon as a copy is **submitted**; the
> operation's fence is read only when the pool next looks for a free operation. A buffer or image released in
> between (a loader that refuses its file after creating its textures, a LOD level dropped right after its
> upload) was destroyed under the copy: `VUID-vkDestroyBuffer-buffer-00922` / `VUID-vkDestroyImage-image-01000`,
> and since the validation layer then SKIPS the destroy, as many `VUID-vkDestroyDevice-device-05137` at shutdown.
>
> **The mechanism (owner's choice, 2026-10-07: timeline + deferred retirement):**
> - Every `Vulkan::Queue` owns a **timeline semaphore** (Vulkan 1.2 core; the device requires `timelineSemaphore`).
>   `SynchInfo::tracksCompletion(value)` makes a submission also signal it, with a value taken under the device
>   lock that serializes `vkQueueSubmit()` — increasing per queue. `Queue::isReached(value)` /
>   `waitUntilReached(value, timeout)` read it.
> - `ImageTransferOperation` / `BufferTransferOperation` track BOTH submissions of a transfer (the copy on the
>   transfer queue, the ownership acquire on the graphics queue) and record them on the destination:
>   `Image::recordPendingSubmission()` / `Buffer::recordPendingSubmission()` (`Vulkan::PendingSubmissions`, one
>   point per queue).
> - `Image` / `Buffer::destroyFromHardware()` hand the handle and its memory (VMA allocation, or `DeviceMemory`)
>   to `Device::destroyAfter()` while a point is unreached. With the renderer's queue registered
>   (`Device::setDeferredDestructor()`, done when the renderer gets its device, undone at the top of
>   `Renderer::onTerminate()` and in its destructor) it becomes a `DeferredDestructor::retireActionWhen()` entry:
>   destroyed after the frame delay AND once the points are reached. Without it, the calling thread waits for the
>   points (10 s bound), then destroys.
> - Any other path that writes a buffer or an image asynchronously must do the same: `tracksCompletion()` on its
>   submission, `recordPendingSubmission()` on the object.
>
> Proof (Linux, RTX 3070 Ti, validation on): citadel with `Core/Graphics/LOD/EnableAutomaticGeneration` true, 60 s:
> **40 VUIDs → 0** (20 × 00922 + 20 × 05137), the same 94 LOD levels ready. citadel, sponza, asset-loader,
> light-and-shadow-debug: 0 validation error (⚠️ the first record named `gltf-loader`, a demo id that no longer exists:
> that run loaded nothing; re-measured with `asset-loader`). **ACCEPTED on the three OS (engine 3c498654,
> 2026-10-07):** macOS M2 (MoltenVK exposes the timeline) citadel LOD 0 VUID / 0 SYNC-HAZARD, 94 levels; Windows
> NVIDIA RTX 3060 + AMD iGPU citadel LOD 94 levels, 0 upload VUID, and the 2026-10-02 citadel teardown (12 VUIDs)
> 0 / 6 runs.
> The culprit of that run: `MultiLayerMeshResource::generateLODLevel()` dropped every generated level of a mesh that
> carried its own levels, right after its upload — such a mesh is now skipped (graphics doc 20-15b, 2026-10-07).
> ⚠️ NOT covered by this mechanism, and fixed separately (2026-10-07): an image destroyed by another thread while
> it was still being CREATED (`vkBindImageMemory` on `VK_NULL_HANDLE`) — `onDependenciesLoaded()` ran twice at once
> (resources doc 07, "`onDependenciesLoaded()` runs ONCE").
