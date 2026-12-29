---
id: logic-stalls-on-runtime-pipeline-compile
title: The render thread stalls on every pipeline compiled at first use (P1, warm the scene's pipelines in parallel at load)
status: in-progress
priority: high
scope: Graphics (program generation, Scene render-list walk, IBLBaker), Vulkan (GraphicsPipeline, the pipeline cache), Core (render thread, scene loading)
opened: 2026-10-03
tags: [macos, moltenvk, pipeline-cache, stall, threads, mobile-duel]
needs: [macos]
---

# The render thread stalls on every pipeline compiled at first use (P1, warm the scene's pipelines in parallel at load)

## Why

A pipeline is created when an instance is first prepared for rendering, inside the render thread's walk:
`Scene::populateRenderLists()` → `checkRenderableInstanceForRendering()` → `getReadyForRender()` →
`generateShaderProgram()` → `vkCreateGraphicsPipelines`. A slow compile there costs one missed frame per pipeline.
On NVIDIA (Linux) every creation takes under 1 ms (its own disk shader cache); on MoltenVK each one is SPIR-V → MSL,
then a Metal library: 50–500 ms when the MSL is new to the machine's Metal shader cache
(`$(getconf DARWIN_USER_CACHE_DIR)org.ln-isle.projet-alpha/{com.apple.metal, com.apple.metalfe, com.apple.gpuarchiver}`).

Measured on the Mac mini M6 (MoltenVK 1.4.2, 2026-10-12, validation off; one fully cold run with it gave the same
numbers, 0 `VUID-`), fully cold (Metal cache and engine pipeline cache removed): the render thread takes every compile,
one missed frame each (50–311 ms) — sponza 132 misses / 14.1 s, citadel 264 / 37.1 s (mostly the forward light-pass
permutations, one set per material, 17 materials there). The same happens during a cold pipeline-cache restore: a
scene loaded while it runs compiles on render (owner D2; M6: sponza 128 cold compiles on render, 14.77 s, max 196 ms).
`MVK_CONFIG_SHOULD_MAXIMIZE_CONCURRENT_COMPILATION` changes nothing: the compiles run one at a time on the calling
thread.

## History (what P1 builds on)

- **2026-10-03, macOS M2 (citadel)**: `logicsTask` cycles of 2.1–11.3 s on the first launch with MSL new to the Metal
  cache. Cause: `AbstractEntity::forEachComponent()` held the entity's components lock across the whole walk, and the
  render thread compiled inside it; the logic thread waited on the same lock in `processLogics()`. **Fixed** (owner:
  prepare outside the lock): the raster, RT and shadow-caster walks and `forEachRenderableInstance()` copy the
  instances (`shared_ptr`) under the locks and prepare them with none held. Accepted on the M2 (engine `e743b244`):
  446 slow creations (82.5 s, all MISS), 0 `logicsTask` over 500 ms against 15, max 278 ms against 11 324 ms, 0 `VUID-`.
  Rule and story: `docs/caution-points.md` § "Fixed: the render thread held an entity's components lock across a
  pipeline compile". The M6 run of 2026-10-12 confirms it holds (logic max 258 ms, 0 cycle over 500 ms).
- **The measuring tool** (2026-10-03): every pipeline creation is timed and asks the cache whether it served it
  (`VkPipelineCreationFeedbackCreateInfo`, Vulkan 1.3; `Vulkan/Utility.hpp`, `pipelineCreationFeedbackAvailable()`,
  `reportPipelineCreation()`). One taking 50 ms or more logs `Slow pipeline creation: '<label>' took N ms on thread
  <native id> (a pipeline cache HIT / MISS)`. The label is the generator's pass (e.g.
  `RenderableInstanceSpotLightPassFull`). Linux proof: threshold 0, 548 creations on a cold cache, all MISS with valid
  feedback, all under 1 ms. On the M2 the thread IDs matched `sample`'s: 422 creations on render, 22 on main at
  start-up, 2 on the logic thread (P3, folded in here: § P3 below).
- **P2 step 1 done** (engine `d58de797`, 2026-10-12): the pipeline cache is restored on a worker, the main thread no
  longer freezes 114 s in `vkCreatePipelineCache` on a cold Metal cache — `docs/subsystems/vulkan/18-vkpipelinecache-the-driver-cache-the-engine-now-owns.md`
  § "The asynchronous restore".

The M6 diagnosis proposed four cures (P1-P4); the owner chose P2 first. They are one item each now:
P1 here; P2 step 2 (pruning the pipeline cache) in `renderer-cache-pruning`; P3 folded back in here (2026-12-20,
§ P3 below); P4 `label-effect-and-compute-pipelines`.

## Windows, Intel iGPU (2026-12-19) — what the stall costs a user

Windows 11 26H2, Intel UHD Raptor Lake-S (driver 32.0.101.7088, forced through a settings copy), engine 71e6a3c6,
Release, windowed, scenes never compiled on that iGPU (the Intel driver keeps its own disk shader cache: an empty
engine cache directory is NOT cold, a scene compiled once on it creates its pipelines under the 50 ms threshold
afterwards):

Times are from the journal, relative to the target scene's "Scene '…' loaded !" line; every slow creation (≥ 50 ms,
all cache MISS) is on the render thread:

| Run | Render-thread creations | Effect |
|---|---|---|
| `basic-scenery` (from `forest`, menu open) | 34 after the load (10.8 s, up to 600 ms each), the last at 12.13 s | the `screenshot()` sent at once times out (5 s), the next two answer "retry"; the cancelled capture's frames are released at 12.15 s |
| `citadel` (from `forest`, menu open) | 156, from 0.30 s to 81.81 s | a `screenshot()` at 0.04 s and another at 20.58 s both time out; `Core.shutdown()` at 25.60 s waits until 81.91 s (100 of the 156 creations come after it) |
| `sponza` (from `forest`, menu open), then `Stage.loadDemo(forest)` at 2.01 s | 58 between that request and its answer (27.0 s), the last at 31.02 s | the switch back answers at 31.60 s: 29.60 s |

Stack samples (suspend, `GetThreadContext`, `StackWalk64`, names from the engine's exports, so a frame inside an
unexported function shows the nearest export; 0.1 s per sample, five samples 1.1 s apart):
- render thread, during `sponza`'s compiles (24 frames deep, all five samples): `Core::renderingTask()` →
  `Renderer::renderFrame()` → `renderFrameWithInternal()` → `Scene::prepareRender()` → `populateRenderLists()` →
  `checkRenderableInstanceForRendering()` → `getRenderableInstanceReadyForRendering()` →
  `RenderableInstance::Abstract::getReadyForRender()` → (unexported frames) → `Renderer::finalizeGraphicsPipeline()` →
  `GraphicsPipeline::finalize()` → `createOnHardware()` → `vkCreateGraphicsPipelines` → the Intel driver. During
  `citadel`'s (a 14-frame cut): the same top frames or the Intel compiler (`igc64.dll`), 234-375 ms of CPU per
  1.1 s, the rest waiting inside the driver (`NtGdiDdDDIWaitForSynchronizationObjectFromCpu`). Its thread id is the
  one every "Slow pipeline creation … on thread N" line names;
- main thread, during `citadel`'s screenshot: `Core::run()` → `Console::Controller::poll()` → `executeCommand()` →
  `Renderer::captureFrames()` → `FrameCapture::waitForCompletion()`, asleep on its condition variable in 4 samples of 5
  (the fifth after the timeout, back in the message wait): it waits for a frame, nothing waits on it;
- logic thread, then: running its cycles (`Core::logicsTask()` → `Scene::processLogics()`), not blocked.
The capture times out because no frame is presented (graphics doc 10-9b § frame capture); the switch and the shutdown
wait because the render thread holds the active scene's shared lock across the compiles (item
`cold-pipeline-cache-starves-the-console`, with the `sponza` stacks of the main and logic threads).

## macOS, Apple M6 (2026-12-20) — how far the compiles parallelize, and what a scene asks for

Run `2026-12-20-apple-m6-moltenvk-pipeline-compile-concurrency` (the macOS lane, machine idle beside the harness, load about 1.5 on 12 cores; MoltenVK 1.4.2 from ext-deps, a
standalone Vulkan program: 96 unique pipelines of about 105 ms each, a nonce in every shader keeps the Metal cache cold,
two repetitions within 2 %):

| Pipeline cache | 1 thread | 2 | 4 | 8 threads |
|---|---|---|---|---|
| `VK_NULL_HANDLE` | 10.07 s | 6.22 s | 3.40 s | 2.38 s (4.2×) |
| one `VkPipelineCache` per thread | 10.38 s | 6.20 s | 3.39 s | 2.41 s (4.3×) |
| ONE shared cache (the engine today, `Device::pipelineCache()`) | 10.34 s | 5.39 s | 4.80 s | 4.82 s (2.1× cap) |

- The shared cache caps at 2.1×: MoltenVK holds its `_shaderCacheLock` around the SPIR-V → MSL conversion and the
  library creation (read in upstream `MVKShaderModule.mm`).
- Metal alone (240 of the engine's own MSL sources, `newLibraryWithSource`): 46.1 s on 1 thread → 11.7 s on 6 (3.9×),
  flat beyond 6; `maximumConcurrentCompilationTaskCount` = 6, `shouldMaximizeConcurrentCompilation` changes nothing.
  The Metal compiler service: about 0.09 GB on 1 thread, 0.23 GB on 8.
- Not measured: an in-engine warm-up on 1 against 8 threads (the engine has none to switch yet).

What a scene requests, read in the code at engine `acc5102a`:
- `Scene::prepareRenderPassTypes()` gives EVERY lit instance 15 render pass types, whatever lights the scene holds ("the
  light set is not what this list is keyed on"). Cold M6 counts by label: each of the 15 lit passes 8× in `sponza`,
  17× in `citadel`; `sponza` has one directional light, so about 13 of the 15 permutations — about 87 % of its 14.6 s
  — are never drawn.
- The renderer's program key holds the renderable's NAME: the same material, layout and vertex format never share a
  program across two renderables.
- Thread safety in place: `m_programs` and `m_graphicsPipelines` sit under `m_programCachesAccess`, NOT held during the
  compile; the per-renderable cache and `m_readyTargets` are render-thread state.

**The live editing of a material's file hits it too** (2026-12-24, graphics topic 46): each valid version the driver has never seen creates its
pipelines on the render thread (15 on the Apple M6), without a picture meanwhile: 1.6 to 2.0 s there, 0.6 to 0.75 s on an RTX 3500 Ada
(Windows), 0.40 s on an RTX 3070 Ti (Linux). NVIDIA is not free either: "under 1 ms" above is its disk cache, for a known text.
The GLSL is compiled aside and costs nothing. An author meets it at every save: the warm-up should serve this path as well, the former version staying on the screen until the new pipelines are ready.

**The first lamp of a scene** (2026-12-26): `DeferredLightResolve::prepare()` creates its shared resources in the frame of the first punctual light it resolves:
18 to 20 ms on an RTX 3070 Ti, 115 ms on the Apple M6 (caches empty), at the first explosion of a scene without a lamp. Decision 11 below covers it. The explosions'
own pipelines are on the thread pool since then (`IndirectPostProcessEffect::updateReadiness()`, graphics doc 13-12 § 31): a first example of the contract.
Runs `2026-12-26-rtx-3070-ti-first-explosion-built-in-the-background` and `2026-12-26-apple-m6-first-explosion-built-in-the-background`.

## Owner decisions (2026-12-20, asked by the macOS lane, each with its UE5 / Unity equivalent)

1. **Variants: "Selon les lumières"** — the warm-up compiles only the passes of the light types the scene holds; a light
   type that appears later gets its variants compiled in the background, and meanwhile that light does not light the
   waiting objects. (Unity's traced variant prewarm, `GraphicsStateCollection`; in UE5's deferred renderer the light
   type is not a material permutation.)
2. **A skipped instance: "Rien, ombre comprise"** — an object and its shadow appear together, once every pass of every
   target it needs is ready: never partial lighting, never a shadow without its object. (UE5
   `r.PSOPrecache.ProxyCreationWhenPSOReady=1`, delay strategy 0.)
3. **The load: "Attente plafonnée"** — "Scene loaded" waits for the warm-up up to a cap, the rest goes on asynchronously
   under rule 2. Estimates, cold on the M6: `sponza` about 0.5 s, `citadel` about 2.5 s. The cap's value (e.g. 10 s) is
   to be confirmed with the owner with the design.
4. **Threads: "ThreadPool, plafond pilote"** — the base `ThreadPool`, capped at Metal's
   `maximumConcurrentCompilationTaskCount` on macOS (6) and at cores − 2 elsewhere; one `VkPipelineCache` per task,
   merged into the saved blob (as `Device::getPipelineCacheData()` already merges the restored and the live caches);
   no new thread.
5. **P3 folded in** ("Fusionner", 2026-12-20): the warm-up also creates the scene-independent pipelines — the IBL
   baker's two compute pipelines (below), the overlay's and the post-processing's — on a worker at load. Item
   `ibl-compute-pipelines-created-on-the-logic-thread` is closed into this one.

## Owner decisions, the design round (2026-12-21, asked by the macOS lane)

6. **Where the wait lives**: the render thread draws ONLY the overlay (the CEF menu or a HUD), not the scene, while the
   warm-up runs on the pool, until it ends or the cap; main and logic threads stay free, the console answers; nothing
   for the application to do. (UE5: the loading screen during the PSO precache.)
7. **The cap**: 10 s by default, a SETTING (its key named at code time).
8. **Variant granularity "Type + options"**: only the variants the present lights really use (a directional with CSM
   and no projection compiles the CSM variant only); an option changed in game gets its variant in the background
   under decision 1. (Unity: one variant per used keyword set.) Replaces the "15 pass types per lit instance" of
   `Scene::prepareRenderPassTypes()`; `LightSet`'s own notifications (no subscriber today) can drive a light-set signature.
9. **The renderable's NAME in the program key**: KEPT in this lot; a separate item (not opened yet) first measures how
   many programs would be shared (sponza, citadel) and what the generator reads from the resource. (UE5 / Unity share
   PSOs per material + vertex format: the target.)
10. **An instance already drawn that gains a new target** (a new shadowed light, a new render-to-texture camera) STAYS
   drawn; only the novelty waits. (UE5: an existing proxy is never removed.)
11. **Compute scope "Contrat + tous"**: an engine contract by which every pipeline owner (effect, generator, service)
   declares what it will compile, and the warm-up creates them all on the pool; the ~15 compute sites (SSR, RTR, sky,
   atmosphere, ocean, CDLOD terrain, skinning, irradiance probes, deferred resolve…) move in this lot. (UE5: the precache
   of global-pass compute PSOs.)

Still open, not asked: the compute contract's interface; what the overlay shows during the warm-up; whether the warm-up
also waits for pending resource loads (no API today). The macOS lane's outline (not agreed as contracts): a warm-up
object owned by the Scene (a task group its destructor stops and waits for), started after `Manager::activateScene()`
releases the exclusive lock, once the shadow-map targets exist; the preparation of `getReadyForRender()` split into a
thread-safe "generate" half on the pool and a render-thread "mark ready" half; a missing program becomes a silent
"pending" state (today `render()` warns and `castShadows()` traces an error); `createOnHardware()` takes the cache as a
parameter. Work stopped on 2026-12-21 (owner: close what is in progress, start nothing new): no code.

## P3 — the IBL baker's two compute pipelines on the LOGIC thread (folded in 2026-12-20)

- Two COMPUTE pipelines are created on the logic thread itself, right after "Scene will use environment cubemap …":
  124 and 144 ms on a macOS M2 (2026-10-03), 88–97 ms on the Mac mini M6 on a cold miss (2026-10-12), reported as "an
  unlabelled pipeline" by `reportPipelineCreation()` (thread id = the logic thread). On NVIDIA (Linux) under 1 ms.
- The path (re-read at engine `acc5102a`): `Scene::processLogics()` → `Scene::updateEnvironmentIBL()`
  (`Scene.lighting.cpp`) → `IBLBaker::bakeEnvironment()` → `IBLBaker::createEnvironmentBindings()` →
  `IBLBaker::ensureEnvironmentPipelines()` (`Graphics/Compute/IBLBaker.cpp`; `ProbeConvolver` calls it too), which
  creates `m_prefilterPipeline` and `m_irradiancePipeline` lazily at the first bake. The baker itself is built at
  renderer initialization (`Renderer::createDefaultResources()`, beside the BRDF LUT bake). Their shaders are fixed
  sources (`PrefilterShaderSource`, `IrradianceShaderSource`): nothing scene-dependent.
- Only the pipeline creation moves; the bake's GPU work stays where it is. Proof: macOS with a cold Metal cache, no
  `Slow pipeline creation` on the logic thread; the IBL output unchanged (the same capture on Linux).
- Until `label-effect-and-compute-pipelines` is done the two print "an unlabelled pipeline": identify them by the
  thread id and the preceding "Scene will use environment cubemap" line.

## What remains

- **The design** (2026-12-20: the macOS lane writes it on the owner's decisions above — contracts, threads, owners, the
  cap — and puts it to the owner before any code; `Renderer.cpp` / `Device.cpp` are free, alpha-PA's
  `renderer-cache-pruning` lands there first). The original intent: warm the scene's pipelines IN PARALLEL at load, behind the loading screen
  (the thread pool), so the render thread finds them ready; as the fallback, an instance whose pipeline is missing at
  first use gets it built ASYNCHRONOUSLY and is skipped until ready, never compiled inline on the render thread.
  The reference engines do both: UE5's PSO precaching (5.1+) requests a component's pipeline states when it is
  loaded, compiles them asynchronously on worker threads and, by default, does not draw a primitive whose PSO is not
  ready yet (`r.PSOPrecache.ProxyCreationWhenPSOReady`), plus a bundled PSO cache recorded offline and warmed at
  start-up; Unity warms up recorded variants behind the loading screen (`ShaderVariantCollection.WarmUp()`, Unity 6
  `GraphicsStateCollection.WarmUp()`), and without it the first use stalls its render thread too.
- If P1 keeps a SYNCHRONOUS fallback anywhere, it runs outside the active scene's lock (`withSharedActiveScene`):
  a compile under that lock blocks every exclusive access of the main and logic threads (item
  `cold-pipeline-cache-starves-the-console`).
- What the warm-up must enumerate: every program an instance of the scene will request (each render pass type and
  light-pass permutation per material and layer), the same keys `generateShaderProgram()` builds — no second list.
- Proof: the M6 cold runs above (sponza, citadel) with 0 missed frame over 50 ms from compiles on the render thread,
  and the same on a cold restore; the Windows Intel switches above with a `screenshot()` answered within its 5 s and
  the switch back answering at once; Linux (NVIDIA) unchanged; 0 `VUID-`.
- It would cure `imposter-bake-lit-rig-compiles-on-render-thread` too (the lit bake rig's synchronous compiles).

## ⚠️ Traps

- Linux hides the problem: NVIDIA compiles in under 1 ms. Reproduce on macOS with the Metal cache moved aside (the
  directories above), on Windows with the Intel iGPU and a scene never compiled on it (each attempt warms the driver's
  own cache: one cold scene per attempt; the driver cache serves the whole user session, never empty it), or on Linux
  with a temporary delay in every pipeline creation (the 2026-10-03 proof used 150 ms).
- An engine-cache MISS is harmless when the Metal cache already holds the MSL (under 50 ms on the M6): a cold Metal cache
  is the condition, not a cold engine cache.
- Never hold a lock the logic thread takes across a preparation that may generate a program or create a pipeline
  (the 2026-10-03 rule).

## References

- engine `docs/caution-points.md` § "Fixed: the render thread held an entity's components lock across a pipeline compile".
- engine `docs/subsystems/vulkan/18-vkpipelinecache-the-driver-cache-the-engine-now-owns.md`.
- Items `renderer-cache-pruning` (P2 step 2), `label-effect-and-compute-pipelines` (P4),
  `imposter-bake-lit-rig-compiles-on-render-thread`.
- Runs `2026-12-20-apple-m6-moltenvk-pipeline-compile-concurrency`.
