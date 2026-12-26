## 12. Post-Processing Effects

### An effect that is not CREATED is never recorded (Aug 2026)

> [!CAUTION]
> **A post-process effect holds per-frame containers that its recording code indexes without
> checking, so an un-created effect in the chain is a SEGFAULT, not a misbehaviour.** RTGI's
> `m_tracePerFrame[frameIndex]` on an empty vector is an out-of-bounds read — no null test would
> have caught it, and the stack trace points at `std::unique_ptr::operator->` with nothing to say.
> It happened twice, for two unrelated reasons:
> - a stack **installed without `createAll()`** — a demo factored its post-process setup and the
>   new code path called `Scene::setPostProcessStack()` while the old one created the effects
>   first (projet-alpha `AbstractDemo::create()`, Aug 2026);
> - a **`resize()` whose `create()` half failed** after its `destroy()` half had already run,
>   leaving the effect in the chain with its resources gone.
>
> **The contract.** `IndirectPostProcessEffect::isCreated()` says whether the effect holds its
> resources; `PostProcessStack` is the ONLY writer (`setCreatedFlag()`), because it drives the
> whole lifecycle — `createAll()`, `resizeAll()`, `destroyAll()`, and the four photographic
> effects it materializes itself in `syncCameraEffects()`. `PostProcessor` skips a
> non-created effect exactly as it skips a disabled one.
>
> - ⚠️ The skip is **silent by design**: the failure is already traced loudly where it happens
>   (`createAll()`/`resizeAll()` name the effect), and repeating it in the executor would print one
>   line per effect per frame.
> - ⚠️ `createAll()` and `resizeAll()` no longer **return on the first failure**: they used to
>   leave every remaining effect un-created, and those were recorded exactly like the one that
>   failed. They now attempt them all and report the aggregate.
> - ⚠️⚠️ **The photographic effects are created in `syncCameraEffects()`, never by `createAll()`.**
>   Forgetting their flag there does not crash — it silently skips the TONE MAPPING and leaves the
>   whole frame in linear HDR.

### Created is not ready: an effect may build its pipelines on the thread pool (2026-12-26)

An effect a scene may need in the middle of the action must not compile its shaders in the frame which asks for it: with
empty shader caches, those of `VolumetricMedia` froze that frame for 656 ms on an RTX 3070 Ti and for about a second on an Apple M6. Its
`create()` now starts jobs and returns, and the frames go on without the effect until the jobs are over.

| Step | Who | Rule |
|---|---|---|
| `create()` makes what the render thread must own (images, layouts, descriptor sets), then submits the jobs | the effect | the handle of a job (`Base::TaskHandle`) is the LAST member of the structure the job writes: destroying it stops and waits for the job, so the job may use the effect |
| `updateReadiness()` answers `Ready`, `Preparing` or `Failed` | the effect, on the render thread | `Ready` by default: an effect which builds everything in `create()` has nothing to do. What a job writes is not read before the job is over (`TaskHandle::finished()` takes the mutex the job released) |
| The answer is asked once per frame, for every effect which holds its resources, selected or not | `PostProcessStack::syncSlotSelection()`, and `materializeOccupant()` for the frame of its creation | the whole frame agrees on it: `isReady()` |
| `Failed` | `PostProcessStack::syncReadiness()` | the effect is destroyed and latched as a creation which failed, with a `[Error]` line: the slot falls back or stays off, nothing is tried again before a resize |
| `isReady()` is the condition of the recording, and of any other effect which reads its images | `PostProcessor::ChainRun::accepts()`, `syncSlotPairings()` | ⚠️ an effect which samples the image of another one tests `isReady()`, never `isCreated()`: the image is there, nothing wrote it |

- The console says it: `PostProcess.getStatus()` and `listEffects()` mark such an effect as *getting ready*.
- ⚠️ `resize()` must not throw the pipelines away: they do not depend on the size (dynamic viewport, compatible render pass). Its default,
  `destroy()` then `create()`, would take the effect out of the frame for as long as the first time: override it, as `VolumetricMedia` does.
- ⚠️ A scene effect which arrives retires the scene target ONLY when that target does not hold the attachments the chain now asks for
  (`PostProcessor::servesRequirements()`). It was retired in every case until 2026-12-26: 26 to 30 ms more in the frame of the arrival, for the same images.
- The other scene-driven effects (water, aerial perspective, stars, glints) still compile in the frame. They arrive while a scene loads, not in the
  middle of the action; the mechanism is there for them.
- Unreal Engine 5 (PSO precaching) and Unity 6 (`GraphicsStateCollection`) build pipelines in the background too, and find the list of them another way: Unreal
  collects them when a component is loaded, Unity replays a list traced in a development build. Unreal's documentation states that a draw whose
  pipeline is not ready waits for it, unless the project delays the object or shows it with a default material; here the effect is left out of the
  frame. (<https://dev.epicgames.com/documentation/en-us/unreal-engine/pso-precaching-for-unreal-engine>,
  <https://docs.unity3d.com/Manual/shader-pso-trace-warming.html>, read 2026-12-26.)
