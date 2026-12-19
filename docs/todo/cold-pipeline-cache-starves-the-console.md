---
id: cold-pipeline-cache-starves-the-console
title: With a cold pipeline cache, the console stops answering for more than 30 s after the scene loads
status: open
priority: high
scope: Vulkan pipeline creation (the pipeline cache), the console / remote listener while pipelines are created
opened: 2026-11-02
tags: [pipeline-cache, console, startup]
---

# With a cold pipeline cache, the console stops answering for more than 30 s after the scene loads

## Why

Windows-PA, 2026-11-01, Intel Raptor Lake iGPU, `city`, the first launch on that device after a build, so the pipeline
cache was cold:
- the journal shows 189 "Slow pipeline creation … (a pipeline cache MISS)" lines at about 240 ms each, 187 of them on
  ONE thread (≈ 45 s of serial creation);
- after "The scene 'city' successfully loaded", `Camera.getActive()` got no console answer within 30 s;
- `Core.shutdown()` then exited cleanly, and a relaunch with the warm cache had 0 slow pipeline.

## Attributed (Windows, Intel iGPU, 2026-12-19): the render thread compiles under the active scene's shared lock

Stack samples during the stall (suspend, `GetThreadContext`, `StackWalk64`, names from the engine's exports; engine
71e6a3c6, Release, Intel UHD Raptor Lake-S, driver 32.0.101.7088, scenes never compiled on that iGPU; the numbers and
the full stacks: item `logic-stalls-on-runtime-pipeline-compile` § Windows, Intel iGPU):
- **The one thread is the render thread**: `Core::renderingTask()` → `Renderer::renderFrame()` →
  `Scene::prepareRender()` → `populateRenderLists()` → … → `GraphicsPipeline::createOnHardware()` →
  `vkCreateGraphicsPipelines`, the first-use creations of the frame (P1's mechanism), not a compile queue. Its thread
  id is the one every "Slow pipeline creation … on thread N" line names.
- **The console starves on the scene lock**: `Core::renderingTask()` draws the frame inside
  `Scenes::Manager::withSharedActiveScene()`, so it holds the active scene's SHARED lock for the whole frame, every
  compile included. A console command runs on the main thread, and most of the scene's commands take the scene
  EXCLUSIVELY (`withExclusiveActiveScene()`: `Camera.getActive()`, the components' console adapters, the scene
  manager's console); a switch takes it in `Scenes::Manager::disableActiveScene()` (sampled below), the shutdown when
  it removes the act (not sampled: inferred from its end, 0.10 s after the last creation). Each waits for the whole
  compile streak, and while it waits the main thread pumps no window message.
  Sampled during the switch away from `sponza` (five samples 1.1 s apart): the main thread in
  `Stage.loadDemo` → `Scenes::Manager::disableActiveScene()` → `RtlAcquireSRWLockExclusive` in 5 of 5, the logic thread
  parked in `Scenes::Manager::waitForAnnouncedExclusiveAccesses()` (it yields to the announced writer) in 5 of 5, the
  render thread compiling in 5 of 5.
- Measured (times relative to the scene's "loaded" line):
  - a switch away from `sponza` sent 2.01 s after its cold load answered after **29.60 s**, 0.58 s after the last of
    the 58 creations made meanwhile (27.0 s of them);
  - `Core.shutdown()` sent 25.60 s into `citadel`'s compiles logged "Removing the act 'citadel' ..." then nothing until
    81.91 s (`logicsTask : 56290 ms`), 0.10 s after the last of the 156 creations, 100 of which came after the
    request; the console client gave up after 30 s, the process exited cleanly about 57 s after the request;
  - the switch TO `basic-scenery`, requested while the render thread compiled the main menu and `forest` cold, answered
    after 22 s (40 creations, 20.0 s, meanwhile).
- Probably the Linux reading below too: its 12 s of silence would hold every first-use creation of the frame, not
  only the slow ones over the 50 ms threshold (not measured).

## Reproduced on Linux (2026-11-24, RTX 3070 Ti, driver 620.70.06, engine `develop` 74beadf5)

`city`, window-less, validation off, one console call (`Camera.getActive()`) every half second from the launch, each
given 2 s to answer. The cold case: a COPY of the owner's settings with `Core/Graphics/Shader/EnablePipelineCache`
false (the engine then neither reads nor writes the cache file: the owner's was checked untouched) and the driver's
own shader cache off for that process (`__GL_SHADER_DISK_CACHE=0`).

| | "The scene 'city' successfully loaded" | first console answer | console silent after the loaded line | slow pipeline creations |
|---|---|---|---|---|
| cold, run 1 | t = 8.1 s | t = 20.6 s | 12.5 s | 33 (2.1 s in all; 30 on one thread, 1.75 s) |
| cold, run 2 | t = 8.1 s | t = 20.1 s | 12.0 s | 34 |
| warm, first launch (the cache did not hold this scene yet) | t = 8.1 s | t = 13.1 s | 5.0 s | 18 |
| warm, second launch | t = 8.1 s | t = 8.1 s | none | 0 |

So the console IS starved after the scene reports itself loaded, on a fast discrete GPU too, in proportion to how
cold the cache is; once it answers, it answers in 5 to 27 ms. ⚠️ The creations reported slow add up to 2 s of the
12: most of the silence is not in them (creations under the report's threshold, or other first-use work — not
attributed). Nearly all the slow ones are on ONE thread here as on Windows.

## What remains

- Owner decision, now that it is attributed: the cure is P1 (`logic-stalls-on-runtime-pipeline-compile`: no
  pipeline compiled inline on the render thread), which closes this item with it; or, independently and sooner, the
  compiles leave the scene lock (the 2026-10-03 precedent for the entity's components lock, engine
  `docs/caution-points.md`), which frees the console and the switch but not the frame.
- **Requirement on P1**: if it keeps a SYNCHRONOUS fallback anywhere, that fallback runs outside the active scene's
  lock (`withSharedActiveScene()`), or the console, a switch and the shutdown wait for it.
- Proof: the Windows Intel runs above (a cold `sponza` then a switch back, a cold `citadel` then `Core.shutdown()`)
  answered within a second; the Linux cold `city` with no console silence after the loaded line; 0 `VUID-`.

## ⚠️ Traps

- Never kill an instance during the pipeline-cache restore: the crash guard then discards the cache (projet-alpha
  `test-instance` skill).
- On Windows the Intel driver keeps its own disk shader cache: an empty engine cache directory is not cold. A cold
  run needs a scene never compiled on that iGPU, and each attempt warms it; never empty the driver's cache (it serves
  the whole user session).

## References

- Windows-PA's report of 2026-11-01, round 2 of the TAA large-change test (graphics doc 13-12 § The TAA resolve).
- Item `logic-stalls-on-runtime-pipeline-compile` (P1, the cure; the 2026-12-19 Windows numbers and stacks).
- Graphics doc 10-9b § frame capture: a screenshot right after a cold switch times out for the same reason.
