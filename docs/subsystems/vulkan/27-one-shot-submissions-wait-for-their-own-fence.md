## One-shot submissions wait for their own fence, never for a whole queue under the device lock (Dec 2026)

> [!IMPORTANT]
> **`Device::lockAccess()` is ONE `std::mutex` for the whole device.** `Queue::submit()`, `Queue::present()` and
> `Queue::waitIdle()` take it, and `waitIdle()` keeps it for the whole `vkQueueWaitIdle()`: while any thread waits for a
> queue to drain, no other thread can submit or present on ANY queue — the rendering thread included. A one-shot GPU job
> (a bake, a conversion, a readback) therefore never waits with `Queue::waitIdle()`: it submits with ITS OWN fence
> (`SynchInfo::withFence()`) and waits for that fence, which takes no engine lock (`Sync::Fence::wait()` is
> `vkWaitForFences()`). The device lock is held for the submission only — a few microseconds.

### Why

- Vulkan requires the host to synchronize access to the SAME `VkQueue` only; the engine's single device mutex is
  stricter, and a queue wait under it blocks every other queue.
- `Device::getGraphicsQueue()` / `getPrimaryQueue()` ROTATE over the family's queues (16 on NVIDIA,
  `DeviceQueueConfiguration::queue()`): a `vkQueueWaitIdle()` on a rotating queue also waits for whatever ANOTHER
  subsystem submitted there — the renderer's own frame when the rotation lands on `Renderer::m_graphicsQueue`. A fence
  waits for the caller's own work only.
- A fence orders the HOST only (vulkan doc 25 § the mechanism): it replaces `waitIdle()` exactly where `waitIdle()` was
  used to know that the caller's work finished before the CPU reads its result or reuses its resources.

### Measured (RTX 3070 Ti, `doom-loader` window-less, a 40 s RushMaker recording, hardware H.265 at 30 FPS)

| | Before (`Queue::waitIdle()`, 2 runs) | After (own fences, 2 runs) |
|---|---|---|
| Rendering thread: total wait for the device lock during the recording | 2.33 s and 2.87 s (5.8 % and 7.2 % of 40 s) | 6.0 ms and 6.8 ms |
| Rendering thread: waits above 1 ms | 471 and 536 | 2 and 4 |
| Rendering thread: longest wait | 5.67 ms and 5.57 ms | 1.12 ms and 1.09 ms |
| `vkQueueWaitIdle()` held under the lock | 3 600 and 3 552 calls (90 / s), up to 6.6 ms each | none during the recording |
| Frames written | 1 201 | 1 201 |

Runs: `docs/rundb/2026-12-15-rtx-3070-ti-device-lock-wait-rushmaker.md` (before) and
`docs/rundb/2026-12-15-rtx-3070-ti-device-lock-wait-own-fences.md` (after). The uncapped window-less frame rate did not
change in either case: the cost was a latency spike on the frames that met the held lock. Not measured: `present()`
(a window-less run never presents) and a windowed run at the display's rate.

Windows (RTX 3500 Ada, MSVC, 2026-12-15, run `docs/rundb/2026-12-15-rtx-3500-ada-own-fences-validation.md`): Release
and Debug 0 error / 0 warning; the three GPU self-tests match their references; a 631-frame hardware-encoded recording
under the validation layer, 0 VUID. Untested on AMD and macOS; no timing measured outside Linux.

### Who waits how (owner decisions 2026-12-15: a fence per caller, owned and reused)

| Caller | Fence | Thread contract |
|---|---|---|
| `Graphics::VideoFrameConverter` (`dispatchConversion()`, `readbackPlanes()`) — every recorded frame | `m_submitFence`, created by `create()` | one thread at a time: the recorder's encoding thread, or a console self-test on its own instance |
| `Vulkan::VideoEncoderH265::encodeFrame()` (the plane copies on a graphics queue, the encode on the video queue) — every recorded frame | `m_submitFence`, created by `create()` | same |
| `Graphics::Compute::IBLBaker` (`generateBRDFLut()`, `bakeEnvironment()`, the debug `dumpTextureFaces()`) | `m_submitFence`, created by the constructor, used through `submitAndWait()` | thread-safe: guarded by `m_submitAccess` (the LUT is baked on the thread that builds the renderer, the environments on the logic thread) |
| `Graphics::Compute::XRayAnalyzer` (`scan()`, `scanAll()`) | `submitFence` of its private state, created by `prepare()` | one scan at a time, like the command buffer it serves |
| `Graphics::OceanWaves` (`uploadSpectrum()` from `create()`, `readback()` / `selfTest()`) | `m_submitFence`, created by `create()` | the thread that owns the instance |
| `Graphics::SkyAtmosphere::bake()` — once per sky creation | a LOCAL `Sync::Fence`, beside the bake's local command pool | the creating thread |

What still calls `Queue::waitIdle()`: `VideoEncoderH265::destroy()` (once, when a recording stops, on a video queue
nothing else uses) and `Device::waitTransferQueuesIdle()` (every transfer queue, before a BLAS build:
`docs/todo/blas-build-waits-transfer-queues-under-device-lock.md`). `Device::waitIdle()` is a device-wide wait by nature
(teardown, scene switch).

### ⚠️ Traps

- **Never wait for a fence whose submission was refused**: an unsignaled fence that was never submitted is waited
  forever (`Fence::wait()` defaults to an unbounded timeout). Chain the three steps with `&&` —
  `fence.reset() && queue.submit(commandBuffer, SynchInfo{}.withFence(fence.handle())) && fence.wait()` — even where
  the result is ignored (`XRayAnalyzer`).
- **A fence created unsignaled** (`Sync::Fence{device, 0}`): the `reset()` before each submission is then harmless on
  the first use, and every later use starts from a signaled fence.
- **One fence, one waiter at a time.** `waitIdle()` tolerated two threads; a shared fence does not (one thread's
  `reset()` would un-signal the other's completed work). A class reached from two threads guards its fence with a
  mutex (`IBLBaker::m_submitAccess`, held for reset + submit + wait: it serializes that class only, never the device).
- **The fence does NOT order the GPU**: a consumer on another queue still needs a semaphore or the upload frontier
  (vulkan doc 25). The callers above read their results on the CPU, or hand them to a next step that the CPU starts
  after the wait — the same ordering `waitIdle()` gave them.

### References

- `src/Vulkan/Queue.cpp` (`Queue::submit()`, `Queue::waitIdle()`), `src/Vulkan/Device.hpp` (`Device::lockAccess()`),
  `src/Vulkan/Sync/Fence.hpp`.
- Item closed: `queue-waitidle-holds-the-device-lock` (opened 2026-09-25, found while fixing the RushMaker stepped-back
  frames, `docs/caution-points.md` § *RushMaker stepped back 3-4 frames*; it was not their cause).
