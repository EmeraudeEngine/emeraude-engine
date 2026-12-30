## 6. Bindless Textures Manager

### Overview

The `BindlessTexturesManager` provides a global descriptor set with arrays of textures that can be indexed dynamically in shaders using non-uniform indexing. This eliminates the need to rebind descriptor sets for each material.

> [!CRITICAL]
> **Per-scene ownership — the manager only ever reflects the ACTIVE scene.**
> The bindless table has no scene concept of its own. Each scene owns a
> `Scenes::BindlessTextureSet` (the bindless analogue of `LightSet`) that **describes** the
> textures it uses (RT material textures, light color projections, environment cubemap) and
> **allocates its own dynamic slots** from `FirstDynamicSlot`. Scene code (`SceneMetaData`,
> light emitters, `Scene::enable`) registers into that per-scene set, **never into the manager
> directly**. The manager READS the active scene's set each frame via
> `BindlessTextureManager::syncTextureSet(set, sceneTimeMS)` (driven by the `Renderer` right
> after `Scene::prepareRender`) and writes the descriptor table from it — this also performs
> the per-frame animated-texture frame-view swap and the environment-cubemap write (falling
> back to the engine default cubemap when the scene has none).
>
> Because only one scene is active at a time and the table is mirrored from the active set,
> two scenes may legitimately reuse the same slot indices — **table capacity is the largest
> scene, not the sum of all scenes**.
>
> **On scene disable**, `Scenes::Manager::disableActiveScene()` calls
> `BindlessTextureManager::clearTextureSet(scene.bindlessTextureSet())` (under the exclusive
> lock): each of that scene's freed dynamic slots is overwritten (no `waitIdle()`: the switch stays hitch-free)
> with an engine dummy (2D → dummy color-projection 2D; cube + reserved env slot → default
> cubemap). This is REQUIRED — the global table outlives a single scene, so a scene that stops
> being active must leave no descriptor behind, otherwise a later `deleteScene` destroys
> samplers/images still referenced by the descriptor set (`VUID-vkDestroySampler-sampler-01082`).
> The set's CPU data persists with the scene (re-enable re-syncs it). cube-array slots have no
> dummy yet (rare; see `docs/caution-points.md`).
>
> This replaced an earlier design where scenes registered/unregistered directly in the manager,
> which leaked slots and left dangling descriptors on scene switch.

### Architecture

```
┌─────────────────────────────────────────────────────────────────────┐
│ BindlessTexturesManager (single global descriptor set)              │
├─────────────────────────────────────────────────────────────────────┤
│ Binding 0: sampler1D[256]   │ 1D texture array                      │
│ Binding 1: sampler2D[4096]  │ 2D texture array                      │
│ Binding 2: sampler3D[256]   │ 3D texture array                      │
│ Binding 3: samplerCube[256] │ Cubemap texture array                 │
│ Binding 4: samplerCubeArray[64] │ Cubemap array texture array       │
│ Binding 5: sampler2DArray[64]   │ 2D array texture array (2026-12-30)│
└─────────────────────────────────────────────────────────────────────┘
```

**Binding 5, the 2D array textures (2026-12-30).** What a ray reads of a layered material (its albedo, data and
normal arrays, doc `63-layered-materials.md` § What the rays see) and the mask clipmap of a surface which gives masks to
one (doc `64-heightfield-masks.md`). No reserved slot: the first one is 0. Registered by the SCENE, never by the
material: `SceneMetaData::resolveArrayTextures()` asks `BindlessTextureSet::registerTexture2DArray()` for each array
a material or a surface names when it builds the ray tables, and writes the slot into the table; a refusal
(`UINT32_MAX`) is written as "none" and the hit falls back, a warning traced once. `unregisterTexture2DArray()`
gives the slot back. Capacities: 64 desired, 16 in the reduced profile, 4 in the minimal one (three per layered
material since the normal maps at a hit, one per surface with masks: 21 materials and one surface, 5 and one, 1
and one). A material whose normal array alone finds no slot keeps its slices and takes the geometry's normal. The raster does not use this binding: a layered material's own program
binds its three arrays in its material set.

### Table Capacities Are Device-Dependent — Never Hardcode Them

> [!CRITICAL]
> The array sizes are **resolved at runtime** in `BindlessTextureManager::computeCapacities()` from
> the device's update-after-bind budget. The `DesiredMaxTextures*` constants (256/4096/256/256/64/64:
> 1D, 2D, 3D, cube, cube array, 2D array)
> are a **target, not the effective capacity**.
>
> **Why:** a `COMBINED_IMAGE_SAMPLER` descriptor is charged to BOTH the sampler and the sampled-image
> update-after-bind limits, per set AND per stage. Desktop drivers advertise millions and get the
> desired capacities. MoltenVK advertises **1024 samplers** (Metal's argument-buffer limit) while
> sampled images stay at 1M, so the desired total (4928) blew the budget by ~5x and every pipeline
> layout including the bindless set was rejected. Without the validation layers it did not error — it
> was silently undefined behaviour.
>
> **Reduced profile** on Apple GPUs (an M6, 1212 descriptors): **1D[32] 2D[908] 3D[64] Cube[128] CubeArray[32] 2DArray[16]** (computed from the constants on 2026-12-30, when the 2D array table took 16 from the 2D one: 924 before; read on the device the same day, run `2026-12-30-apple-m6-layered-rays-and-rigid-motion-validation`: the set is created with its sixth binding, 0 VUID), announced by
> a `TraceWarning` at startup. The 3D array held 32 until 2026-12-27: the 32 clouds of a full scene took them all, and the two
> textures of the smoke's shadow, or some of the clouds, found no place (owner's choice: 32 more, taken from the 2D array). Proven on an M6: `terrain`, three launches, 32 clouds of 32, no `[Error]`, and an explosion
> which shades the ground (run `2026-12-27-apple-m6-live-dust-and-lit-smoke`). The minimal profile (3D[4]) stays too small for such a scene: the log says which clouds find no place.
> ⚠️ A new system which files a 3D texture counts itself there: the `static_assert` of `Scene::prepareSmokeShadow()` holds the
> clouds and the smoke alone. To see that profile on a desktop GPU, give `applyBudget()` 1212 in place of the device's budget for one build. A headroom is withheld from the budget because the update-after-bind
> VUIDs sum **every** set of a pipeline layout, including non-UAB ones such as the SSR/RTGI inputs.
>
> **Rules:**
> - Bound a slot index with `manager.maxTextures2D()` and friends, **never** with
>   `DesiredMaxTextures2D`.
> - The per-scene `Scenes::BindlessTextureSet` receives these capacities from `Scene`'s constructor
>   via `setCapacities()` — a set handing out a slot beyond the table size would have its descriptor
>   write rejected by the manager and the texture would never appear.
> - The generated GLSL declares **unbounded** arrays (`Declaration::Sampler::UnboundedArray`), so
>   capacities never leak into shader code. Keep it that way.
> - Read the startup trace before blaming a missing texture on anything else.

### Reserved Slots

> [!IMPORTANT]
> Each slot is an index into **ONE typed array** — cube slots index `texturesCube[]`
> (binding 3), 2D slots index `textures2D[]` (binding 1). The numbering restarts per array.

> [!IMPORTANT]
> **The IBL cubes are one GROUP PER FRAME IN FLIGHT** (2026-11-03, owner decision): frame f reads slots
> `iblSlotBase(f) + Environment/Irradiance/PrefilteredCubemapSlot` (`iblSlotBase(f) = 3f`, `IBLReservedCubeSlots` =
> 3 × `MaxFramesInFlight` = 15), and only frame f's `syncTextureSet(f, …)` writes them — the frame that read them last
> has completed (its fence was waited). One shared group, rewritten in place, was read by frames still PENDING on the
> GPU: `UPDATE_AFTER_BIND` does not freeze a submitted frame's descriptors (AMD RADV, 4 frames in flight: two frames of
> the day sun over the night IBL after a time-of-day jump; graphics doc 13-12 § 43). Every reader adds the frame's base:
> the raster through the view block's `iblSlotBase` (`Saphir::Keys::ViewIBLCubeIndex()`, written render-side for the
> frame's region by `ViewMatrices*UBO::updateVideoMemory()`), the effects through their own per-frame block (SSR /
> SSGI push constants, `GIDenoiser::FrameUBOData::iblParams` for RTGI, `RTR::TraceFrameUBOData::iblSlotBase`,
> `IrradianceProbeVolume` `iblParams`, `VolumetricMedia` `ambient.w` as uint bits). A new reader that indexes a bare
> slot reads another frame's IBL. The minimal profile keeps the groups in the cube array only (23 entries), the 2D and
> cube-array arrays keep their 6-slot reserved region. The other slots a pending frame reads: § Slots rewritten while
> frames are in flight.

| Slot | Array | Constant | Purpose | Written by |
|------|-------|----------|---------|------------|
| 3f + 0 | cube | `EnvironmentCubemapSlot` (an offset) | Scene environment cubemap, frame f's copy | `syncTextureSet(f, …)` per frame (default cubemap fallback) |
| 3f + 1 | cube | `IrradianceCubemapSlot` (an offset) | IBL diffuse irradiance (32² RGBA16F, stores E/π), frame f's copy | `Scene::updateEnvironmentIBL()` → `BindlessTextureSet` → `syncTextureSet(f, …)` (default fallback) |
| 3f + 2 | cube | `PrefilteredCubemapSlot` (an offset) | IBL GGX-prefiltered environment (128² RGBA16F, 6 mips), frame f's copy | same path as 3f + 1 |
| 3 | 2D | `BRDFLutSlot` | Split-sum BRDF LUT (128² RGBA16F, scale/bias on F0 in RG) | `Renderer::createDefaultResources()` at boot, baked by `Compute::IBLBaker` |
| 4 | 2D | `GrabPassSlot` | Scene color grab pass | `Renderer::refreshGrabPass()` at a resize / scene target recreation, after the other frames in flight completed |
| 5 | 2D | `GrabPassDepthSlot` | Scene depth grab pass | same as slot 4 |
| 16+ | all | `FirstDynamicSlot` | Dynamic texture allocation (the cube array from `firstDynamicCubeSlot()`, past the IBL groups even in the minimal profile) | per-scene `BindlessTextureSet` |
| 0+ | 3D | — | Volumetric cloud SHAPES (`Graphics::CloudShapeResource`), Sep 2026 — the 3D array has NO reserved region, its cursor starts at 0 | `Scenes::Component::CloudVolume` → `BindlessTextureSet::registerTexture3D()` → `syncTextureSet()` |

> ⚠️ The 3D array had no allocator until the clouds (Sep 2026): `updateTexture3D()` existed and
> nobody called it. `BindlessTextureSet::setCapacities()` now takes the 3D capacity too, and
> `clearTextureSet()` does NOT park freed 3D slots on a default (there is no default 3D texture):
> a stale 3D descriptor is harmless under `PARTIALLY_BOUND` as long as no shader indexes it, which a
> cloud that left the set guarantees.

### Usage

**Registering a texture (scene side — into the per-scene set, NOT the manager):**
```cpp
// e.g. from SceneMetaData::rebuild or a light emitter
uint32_t index = scene.bindlessTextureSet().registerTexture2D(texture); // global table index
// Store 'index' in the material SSBO / light UBO for shader access.
```

**Reflecting the active scene into the GPU table (Renderer side, per frame):**
```cpp
bindlessManager.syncTextureSet(scene.bindlessTextureSet(), scene.lifetimeMS());
```

### Slots rewritten while frames are in flight

> [!IMPORTANT]
> **A SUBMITTED frame reads a slot when the GPU runs it, not when it was recorded.** The bindings carry
> `UPDATE_AFTER_BIND | PARTIALLY_BOUND`: `UPDATE_AFTER_BIND` covers updates between the bind and the SUBMISSION only, and
> `UPDATE_UNUSED_WHILE_PENDING` (not set) would only cover descriptors a pending frame does NOT use. Core validation's
> pending-update check (`VUID-vkUpdateDescriptorSets-None-03047`) exempts `UPDATE_AFTER_BIND` bindings: the layer stays
> SILENT on this class, so a new writer must be argued, not tested. The engine's answer, case by case (owner decisions
> 2026-12-15, consolidation lot B2; the IBL groups 2026-11-03, § Reserved Slots):
>
> | Data | What a pending frame reads | Rule |
> |---|---|---|
> | IBL cubes | its own group | one group per frame in flight (§ Reserved Slots) |
> | **Animated 2D textures** (`TextureResource::AnimatedTexture2D`) | its own slot | **one slot per frame in flight**: `BindlessTextureSet::registerTexture2D()` gives the texture `BindlessTextureManager::texture2DSlotCount()` = `MaxFramesInFlight` (5) CONSECUTIVE slots, taken from the cursor (never from the freed singles, which are not contiguous; an unregistration returns them as singles). Frame f's `syncTextureSet(f, …)` writes slot `base + f` only (the current animation frame's 2D view); `SceneMetaData::rebuild(…, frameIndex, …)` writes `base + frameIndex` into frame f's material SSBO (`GPURTMaterialData`, one SSBO per frame in flight). No shader changed. Decided by the TYPE, not `frameCount()`: the count is unknown while the texture loads, and the slots are reserved at registration. The raster never reads these slots (it samples the 2D array with a per-draw layer push constant). |
> | Animated 2D texture as a light's color projection | — | **refused** (`AbstractLightEmitter::registerColorProjectionInBindless()`, an error trace): a light publishes ONE index per logic state, read by every frame, so it cannot name a per-frame slot. Animated gobos use a cube ARRAY (`AnimatedTextureCubemap`, a layer index). |
> | Grab pass (`GrabPassSlot`, `GrabPassDepthSlot`) | the images it blitted | **the other frames in flight are waited for** before the slots are rewritten (`Renderer::refreshGrabPass()`): a one-time stall on a rare event (a resize, a scene target recreation, which the per-frame "settle the chain" decision may call mid-run) instead of a pair of slots per frame. The current frame's fence is skipped (`beginFrame()` waited and reset it: nothing would signal it before this frame's submission). The old images stay alive in the deferred destructor. |
> | `clearTextureSet()` (scene disable / switch) | possibly a parked dummy, or the next scene's texture | **accepted as is**: the slots are allocated PER SCENE from `FirstDynamicSlot`, so the next scene's `syncTextureSet()` rewrites the same indices anyway; at most the frames in flight at the switch — a cut in the picture anyway — can sample a dummy or the next scene's texture, never a destroyed one (`Scenes::Manager::deleteScene()` drains the device before erasing a scene). Its early return (no 2D nor cube entry) skips the IBL reset: harmless, each frame rewrites its own group at its next sync. |
> | Overlay surface images (a region re-upload) | — | not a slot: the write is ordered on the renderer's queue (vulkan doc 25 § Write after read). |
>
> ⚠️ **The cost of a per-frame animated texture**: `MaxFramesInFlight` (5) 2D slots instead of one. Where the device
> descriptor budget cuts the table (MoltenVK on the Apple M6: 956 2D slots, `docs/caution-points.md` § *A descriptor set
> larger than maxPerSetDescriptors must be confirmed by vkGetDescriptorSetLayoutSupport*), a scene with many animated
> textures fills it five times faster; a registration beyond it fails (`registerTexture2D()` returns `UINT32_MAX`).
>
> Validated 2026-12-15 on Linux (RTX 3070 Ti), macOS (Apple M6) and Windows (RTX 3500 Ada, the 13 animated textures of
> `doom-loader` with the ray-traced lane resident): 0 VUID, which proves no regression only (the layer cannot see this
> class) — `docs/rundb/2026-12-15-multi-bindless-frames-in-flight-validation.md`. Not measured on AMD (the RTX shows none
> of these; the IBL case was the AMD RADV one): untested on AMD.

**Updating reserved slots directly (Renderer-owned: grab pass, default env, IBL):**
```cpp
bindlessManager.updateTexture2D(BindlessTextureManager::GrabPassSlot, grabPass);
```

**In GLSL shaders:**
```glsl
layout(set = BINDLESS_SET, binding = 1) uniform sampler2D textures2D[];

// Access with non-uniform index
vec4 color = texture(textures2D[nonuniformEXT(textureIndex)], uv);
```

### Color Projection via Bindless

Light color projection textures are registered into the **scene's `BindlessTextureSet`** during `createOnHardware()` or asynchronously via `ObserverTrait` notification when resource loading completes. Each light UBO carries a `ColorProjectionIndex` field (`uint` encoded as `bit_cast<float>`) that indexes into the bindless 2D or Cube array. The light stores a `Scenes::BindlessTextureSet *` (set in each light's setup from `scene.bindlessTextureSet()`), not a manager pointer.

- **2D lights** (directional, spot): `set.registerTexture2D()` → `sampler2D` array at binding 1
- **Point lights**: `set.registerTextureCube()` → `samplerCube` array at binding 3
- **Sentinel value**: `UINT32_MAX` means no color projection texture assigned
- **Unregistration**: by texture instance (`set.unregisterTexture2D(texture.get())`), done in the light's `destroyFromHardware()` and
  when `setColorProjectionTexture()` replaces or removes the texture: a light changes its projection at any moment of its life
- **The render reads the published flag** (`publishedColorProjection(readStateIndex)`), never `hasColorProjectionTexture()`, whose
  pointer the logic thread writes

⚠️ **A registration is counted** (2026-12-25): the set gives one slot to a texture shared by several users and frees it when the LAST
one has unregistered. Before, the first one gone — a fire that dies, a cloud removed — freed the slot of all the others, and the next
texture registered took it. Register once, unregister once.

The bindless set is bound during lighting passes when `renderPassUsesColorProjection(renderPassType)` returns true, alongside the standard environment cubemap usage.

**Code references:**
- `Scenes/Component/AbstractLightEmitter.cpp:registerColorProjectionInBindless()` - Registration
- `Scenes/Component/AbstractLightEmitter.cpp:unregisterColorProjectionFromBindless()` - Cleanup
- `RenderableInstance/Abstract.cpp:render()` - Bindless set binding condition
- `Saphir/Generator/SceneRendering.hpp` - Pipeline layout enablement

### Lifecycle Constraints

> [!CRITICAL]
> **VMA Allocation Order**
>
> The BindlessTexturesManager holds references to Vulkan resources. During shutdown:
> 1. `Renderer::clearDefaultResources()` releases texture references
> 2. `ResourceManager::unloadUnusedResources()` frees VMA allocations
> 3. Only then can `Device::destroy()` safely destroy VMA allocator
>
> The `Core::terminate()` loop calls `unloadUnusedResources()` after each service
> to ensure proper cleanup order.

**Code references:**
- `BindlessTexturesManager.hpp/cpp` - Manager implementation
- `Renderer::createDefaultResources()` - Default cubemap initialization
- `Renderer::clearDefaultResources()` - Cleanup before shutdown

### GrabPass — NEED-DRIVEN arming (Aug 2026)

The grab blit (scene capture for TranslucentGB refraction/transmission) records whenever the
frame contains TranslucentGB objects (`Scene::hasTranslucentGBObjects()`) or a water seen through (`hasWaterThroughGrabPass()`), and the
colour once more between the two (graphics doc 59); `Renderer::enableGrabPass(true)`
remains a manual force-on.
> [!WARNING]
> The flag alone used to gate the blit and NOTHING in the engine ever set it: the machinery
> was pre-allocated but dead, and every grab-pass material sampled an unfilled bindless slot
> (measured on CarConcept: uniform sky-blue glass, no interior, and NO "GrabPass" zone in
> `getGPUTimings()`). **The GPU timings are the one-command diagnostic**: a grab-pass material
> on screen without a GrabPass zone in the frame = the blit is not armed.
