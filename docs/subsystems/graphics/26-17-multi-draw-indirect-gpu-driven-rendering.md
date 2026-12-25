## 17. Multi-Draw Indirect (MDI) — GPU-Driven Rendering

### Overview

Two layers cut the CPU cost of a scene with many objects:
1. **State-sorted rendering (always active)**: the opaque lists are sorted by distance band, then by state, and a `RenderStateTracker` skips
   the redundant Vulkan binds between consecutive draws.
2. **Multi-draw indirect (opt-in, `Core/Graphics/MDI/Enabled`, default false)**: in the UNLIT opaque list, a run of
   consecutive draws of the same renderable becomes ONE `vkCmdDrawIndexedIndirect`, with the regular programs.

### Phase 1A — State-Sorted Rendering

Opaque objects are sorted by a composite 64-bit key `(pipeline|distance band|material|geometry|place in the band)`. A `RenderStateTracker` skips redundant Vulkan bind commands between consecutive draws.

**Sort key structure** (`RenderBatch::createStateSorted()`):
- Bits 63-48: Pipeline identity (instance flags hash)
- Bits 47-39: Distance band, two per doubling of the distance (`logarithmicDistanceKey()`, 9 high bits)
- Bits 38-23: Material identity (low bits of pointer address)
- Bits 22-7: Geometry identity (low bits of pointer address)
- Bits 6-0: Place of the distance inside its band

**The distance comes before the state** (owner, 2026-12-25). The engine has no depth pre-pass: a far object drawn before the
near one that hides it is shaded for nothing. Until that day the order was pipeline, material, geometry, then the distance in
millimetres clamped to 16 bits: the order of the draws followed the ADDRESSES of the materials and of the geometries, different
at each launch, and past 65 m the distance said nothing at all. Measured in ONE launch on the `terrain` demo (RTX 3070 Ti,
2880×1620, Release, same draws and same triangles), the order changed live ([the run](../../rundb/2026-12-25-rtx-3070-ti-opaque-order-by-distance.md)):

| View | Order by state | By band, then state | Strictly front to back |
|---|---|---|---|
| Forest, from the ground, `ScenePass` | 33.3 ms (frame 48.9) | 25.0 ms (40.7) | 24.9 ms (40.6) |
| The same, perceptual quality factor at 0 | 26.6 ms (39.5) | 20.1 ms (33.0) | 20.2 ms (33.2) |
| From 150 m above | 29.9 – 30.2 ms | 30.8 ms | 29.4 ms |

The frame here is the `Frame` zone of the profiler: it leaves the shadow maps out. The bands cost no more than the strict order from the ground, and keep the draws of one material and one geometry together.
Unity's `SortingCriteria.CommonOpaque` does the same (quantized front to back, then the state changes); Unreal draws a depth
pre-pass first, which this engine does not have.

**Tracked state** (`RenderStateTracker`):
- Pipeline bind (skipped if same `VkPipeline` handle)
- Viewport/scissor (set once per pass)
- Geometry bind (skipped if same geometry + layer)
- Descriptor sets: view, material, light, bindless (skipped if same `VkDescriptorSet` handle)
- Push constants: **NEVER skipped** (unique model matrix per object)
- Pipeline change **invalidates** all descriptor set tracking (Vulkan layout compatibility)

**Special objects exclusion**: Sprites (`isSprite()`), InfinityView, depth-test-disabled, depth-write-disabled objects use distance-only sorting to preserve order-dependent rendering behavior.

**Frustum culling fix**: Sprites skip frustum culling (`Scene.rendering.cpp`). Billboard rotation is a vertex shader operation, but culling uses CPU-side AABB from the flat quad geometry (Z=0 extent). At grazing angles, the AABB is paper-thin and falsely rejected by the frustum.

**Code references:**
- `Scenes/RenderBatch.hpp:createStateSorted()` — Composite sort key
- `RenderableInstance/RenderStateTracker.hpp` — POD state tracker
- `RenderableInstance/Abstract.cpp:render(..., RenderStateTracker &)` — Tracked render overload
- `Scenes/Scene.rendering.cpp:renderOpaque()` — Phase 1A render loop
- `Scenes/Scene.rendering.cpp:renderLightedSelection()` — Phase 1A for lighted objects

### Multi-draw indirect — the batches of the unlit opaque list (rebuilt 2026-12-16)

**Principle: an indirect draw is a regular draw.** It uses the program the object would be drawn with anyway (the
`SimplePass` program of the instance-transforms path), so it gets everything that path does — previous model matrix
(motion vectors), TAA jitter, the animated material frame, wind — and nothing has to be kept in step with a second
vertex path. Each object's model matrices already sit in the scene's `SceneInstanceTransforms` SSBO ([scenes doc 13](../scenes/13-instance-transforms.md)); its slot travels through the command's `firstInstance`, which becomes
`gl_InstanceIndex`. No shader variant, no per-draw buffer, no `gl_DrawID`, no `shaderDrawParameters`.

**The pass** (`Scene::renderOpaque()` → `MDI::BatchBuilder::render()`), once per call, in list order:
1. `buildSegments()` walks the state-sorted list. Consecutive eligible entries sharing a `BatchKey` — program,
   renderable instance's renderable, layer, LOD level, animation frame (`animationFrameIndex()`) — form one batch, up
   to the device's `maxDrawIndirectCount`. An ineligible entry, or a batch of one, is drawn on its own. Order is
   kept: the list is state-sorted, so batches form where the sort already grouped the draws.
2. `reserveCommands()` makes room in the frame's indirect buffer (grows it if needed, see below).
3. `writeCommands()` writes one `VkDrawIndexedIndirectCommand` per object (`RenderableInstance::Abstract::
   indirectCommand()`: the layer's index range, or the whole index buffer for a single layer, `instanceCount` 1,
   `firstInstance` = the object's InstanceTransforms slot).
4. The draws are recorded: a batch through `RenderableInstance::Abstract::renderIndirect()` (the regular state bind
   of the FIRST object of the batch — pipeline, geometry, push constants, view / scene transforms / material /
   bindless sets — then one indirect call), an individual entry through the tracked `render()`, with the scene
   transforms set.

**Eligibility** (`RenderableInstance::Abstract::indirectDrawProgram()`, nullptr = drawn on its own): a unique
instance (no instance VBO, `instanceCount() == 1`), not a sprite, no infinity view, depth test and write on, an
indexed geometry that is not adaptive (LOD selected per node), and a resolved program
on the instance-transforms path with no mesh shader, no billboard and no `PerModel` set (skinning, heightfield).
Everything else goes through the ordinary per-object path — which is CORRECT, not a degraded fallback: instanced
batches, sprites and skinned meshes draw exactly as with MDI off.

**Why the batch is correct.** The only per-object values of the instance-transforms push block are the model
matrices (in the SSBO, selected by `firstInstance`) and the animation frame index (part of the batch key). Every
other piece of state comes from the renderable, which the batch key fixes.

**The indirect buffer** (`Vulkan::IndirectBuffer`, host-visible): one per frame in flight, `InitialCommandCapacity`
= 1024 commands (20 KiB) at first. ⚠️ It is **frame-linear**: `renderOpaque()` runs several times in one frame
(each render-to-texture, then each view) and every call appends after the previous ones; `beginFrame(frameIndex)`
(called by `Renderer` after the frame's fence wait) rewinds it. A call that does not fit grows the buffer to the
power of two that holds the WHOLE frame so far (cursor + the call); the old buffer goes to the `DeferredDestructor`
(the draws already recorded this frame still read it) and the cursor restarts at 0 in the new one. ⚠️ Sizing for
the call alone recreated a buffer of the same size at every frame when several calls each fit but not together. Traced: `Frame slot N: the indirect buffer grew to …`.
There is no cap: measured to 16384 commands (below).

**Failure paths** (nothing dropped): a buffer that cannot grow or be mapped, a frame that would need more than 2³²
commands → the batches of that call are drawn one by one (`refusedDraws`), traced ONCE per episode (re-armed by a
call whose commands were written: graphics doc 04-4's rule for a failure asked again at every frame). A `render()`
called outside its `beginFrame()` is a contract fault of the caller: traced every time, same refusal. A batch whose program refuses at record time (`renderIndirect()` returns false) → its objects are
drawn through `render()`.

**Console**: `Core.RendererService.getMDIStats()` → `indirectCalls`, `indirectDraws`, `individualDraws`,
`refusedDraws`, `commandCapacity`, `totalDraws`, `indirectRatio` of the last completed frame.

**Vulkan features**: `multiDrawIndirect`, `drawIndirectFirstInstance` (VK 1.0, required by `Vulkan::Instance`).

**Setting**: `Core/Graphics/MDI/Enabled` (default false: the lit lists, where most objects of a real scene go, are
not batched — item `lit-lists-drawn-per-batch-without-mdi`).

#### Measured (2026-12-16, RTX 3070 Ti, Release, validation layer loaded, window-less 1280×720)

Test scene: `balls-of-steel` with `lighting=false` (no light at all: every object goes to the unlit opaque list —
the demo option exists for this path).

| Scene | MDI | Indirect calls / draws | Individual | Buffer | VUID |
|---|---|---|---|---|---|
| `balls=1000`, default pose | on | 1 / 453 | 2 | 1024 | 0 |
| `balls=5000`, default pose | on | 1 / 2111 | 2 | 4096 | 0 |
| `balls=10000`, pose asked (0, 1200, 1500) → origin, clamped by the boundary (below) | on | 1 / 9335 | 2 | 16384 | 0 |
| `doom-loader` (unique meshes) | on | 0 / 0 | 56 | 1024 | 0 |

Pixel A/B at rest (`balls=1000`, 60 s settle, 3 captures per launch): MDI off against MDI on differs by 0.13 mean,
0.82 % of pixels by more than 2 levels — inside the floor of two MDI-OFF launches (0.13 to 0.14, 0.97 %).
`doom-loader`: 0.016 to 0.020 off against on, 0.017 to 0.020 inside a launch. The run:
`docs/rundb/2026-12-16-rtx-3070-ti-mdi-regular-programs.md`.

⚠️ `Act.setPosition(0, 1200, 1500)` does not stay there: the world boundaries hold the player's capsule
(`Scene::insideBoundaries()`, physics doc 06), and macOS read the position back at (0, 126.25, 127.75) 4 s later. The
10000-ball rows were measured from that clamped pose.

Verified on macOS (Apple M6, MoltenVK) and Windows (RTX 3500 Ada) on the same heads: 0 VUID, one indirect call of 9552 /
9647 draws at 10000 balls, the buffer grown to 16384 (through 2048 and 4096: the balls are added over several frames),
the pixel A/B off against on inside each machine's floor between two launches, conformance 2190 / 0. The run:
`docs/rundb/2026-12-16-multi-mdi-regular-programs-validation.md`. Untested on AMD.

#### What it saves (measured 2026-12-16, RTX 3070 Ti, Release, no validation layer, VSync off)

`balls-of-steel lighting=false`, 3 alternated off / on launch pairs per count, a 10 s window at a fixed pose. Means:

| Objects drawn | Rendering thread CPU / frame, off → on | GPU ScenePass, off → on | FPS, off → on |
|---|---|---|---|
| ~610 (1000 balls) | 0.60 → 0.61 ms | 0.194 → 0.190 ms | 540 → 541 |
| ~4450 (5000 balls) | 3.18 → 3.21 ms | 0.434 → 0.410 ms | 314 → 311 |
| ~9960 (10000 balls) | 8.97 → 8.93 ms | 1.001 → 0.912 ms | 111.5 → 112.0 |
| ~9950, `ScreenSpace` lane | 5.34 → 5.35 ms | 0.773 → 0.722 ms | 187 → 187 |

**MDI saves no CPU here**: the draw recording it removes is a small part of the rendering thread's per-object
work, which saturates that thread at 10000 objects and sets the frame rate. It saves 6 to 9 % of the GPU ScenePass
at 10000 objects. So the setting stays off by default; extending MDI (the lit lists, `indirect-draw-batching`) is
worth it only once that per-object CPU work is known and reduced. The run:
`docs/rundb/2026-12-16-rtx-3070-ti-mdi-performance.md`.

Why (`perf`, run `2026-12-16-rtx-3070-ti-render-and-logic-thread-profile`, 10000 objects, `ScreenSpace`): the batch
builder's own per-object work costs MORE than the per-object draws it replaces — `writeCommands()` + `buildSegments()`
27.4 % of the rendering thread against 17.4 % for `render()`. `buildSegments()` resolves every object's program again
(`indirectDrawProgram()` → `resolveProgram()`), and `writeCommands()` reads each object's geometry and layer range
although a batch shares them (only `firstInstance` differs). Both threads' main cost is elsewhere: 60 to 63 % in
`Scene::populateRenderLists()`, which rebuilds the render lists at every frame.

#### What the former implementation got wrong (removed 2026-12-16, consolidation lot C3)

The former MDI path had its own vertex shader variant (per-draw SSBO read through a buffer device address and
`gl_DrawID`, `PerDrawData`, `IsMultiDrawIndirectEnabled`, `getReadyForMDI()`). Its defects, each one gone with it:
- a fixed 4096-entry buffer: the entries past it were silently not drawn (item `mdi-batch-cap-drops-draws`);
- instancing and LODs ignored: `instanceCount` 1 and `geometry(0)` whatever the selected level
  (`mdi-draws-instanced-batches-wrong`);
- the per-draw and indirect buffers were per frame in flight but NOT frame-linear: each `renderOpaque()` of the same
  frame (render-to-texture, then views) overwrote what the previous one had recorded;
- the fallback `render()` was called without the scene transforms set, so an object whose program declares it was
  skipped;
- no previous model matrix (wrong motion vectors under MDI), the frame index a "TODO: animated materials";
- the report of a wrong texture after the first frame (`mdi-wrong-texture-after-first-frame`, palm trunks of
  `basic-scenery` showing the skybox) was never reproduced on the 2026-10 campaign; that scene has no unlit object
  any more, and the new path binds exactly the sets of a regular draw.

**Code references:**
- `MDI/BatchBuilder.hpp/.cpp` — segments, the frame-linear indirect buffer, the statistics
- `RenderableInstance/Abstract.hpp/.cpp` — `indirectDrawProgram()`, `indirectCommand()`, `renderIndirect()`,
  `bindTrackedDrawState()` (shared with the tracked `render()`), `animationFrameIndex()`
- `Scenes/Scene.rendering.cpp:renderOpaque()` — the call
- `Renderer.cpp` — construction (with the deferred destructor), `beginFrame()`, shutdown order
- `Renderer.console.cpp` — `getMDIStats`
- `Vulkan/CommandBuffer.cpp:drawIndexedIndirect()`, `Vulkan/IndirectBuffer.hpp`
- Traps: `docs/caution-points.md` § *Scenes — a per-frame GPU buffer written by `renderOpaque()`* (frame-linear
  buffers, a batch draws with the state of its first object)
