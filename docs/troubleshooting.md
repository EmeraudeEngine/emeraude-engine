# Troubleshooting Guide

Solutions for common engine-level issues in Emeraude Engine development.

> **Application-level troubleshooting** (build, CEF, runtime) should be in the application's own `docs/troubleshooting.md`.

## Table of Contents

- [Material/Shader Issues](#materialshader-issues)
- [Physics Issues](#physics-issues)
- [macOS / MoltenVK Issues](#macos--moltenvk-issues)
  - [Uniform grey/white framebuffer after un-ticking an effect](#uniform-greywhite-framebuffer-after-un-ticking-a-photographic-effect-fixed-aug-2026)
  - [Blocky corruption on macOS — the two known classes](#blocky-corruption-on-macos--the-two-known-classes)
  - [Skinned meshes collapse on a random ~1/3 of the frames — shared VMA block](#skinned-meshes-collapse-on-a-random-13-of-the-frames--the-skinning-ssbo-shared-a-vma-block-fixed-sep-2026)
  - [Tone mapping blows out to white / auto-ISO shows nothing](#tone-mapping-blows-out-to-white-and-never-recovers--auto-iso-shows-nothing-mitigated-aug-2026)
- [Debug Display Issues](#debug-display-issues)
  - [A debug helper is dark, washed out, or invisible — the exposure ate it](#a-debug-helper-is-dark-washed-out-or-invisible--the-exposure-ate-it-fixed-aug-2026)

---

## Material/Shader Issues

### Material properties not working (reflection/refraction amount)

**Symptoms:** Setting `reflectionAmount` or `refractionAmount` to 0 still shows the effect, or wrong colors appear.

**Root cause pattern:** Shared UBO offset bug - all materials read from offset 0.

**Debugging steps:**

1. **Verify C++ values are written correctly:**
   ```cpp
   // Add a trace in Material::Abstract::updateVideoMemory(), the family level: every material class is
   // flushed there since 2026-12-28 (graphics doc 61), and the seat's members are the level's.
   TraceInfo{this->classLabel()} <<
       "updateVideoMemory for '" << this->name() << "', frame " << frameIndex << ":" "\n"
       "  UBO Index = " << m_sharedUBOIndex << "\n"
       "  UBO Offset = " << (m_sharedUBOIndex * m_sharedUniformBuffer->blockAlignedSize()) << " bytes";
   // The value itself is the class's: trace it where it is written, in StandardResource::setProperty()
   // (offset 52 = reflectionAmount), or read it back with StandardResource::property(ReflectionAmountOffset).
   ```

2. **Debug shader with visual output:**
   ```cpp
   // In LightGenerator.cpp, temporarily output UBO values as RGB:
   Code{fragmentShader, Location::Output} <<
       m_fragmentColor << ".rgb = vec3(" <<
       m_surfaceReflectionAmount << ", " <<
       m_surfaceRefractionAmount << ", " <<
       m_surfaceRefractionIOR << ");";
   ```

3. **Compare expected vs actual colors:**
   - If you set markers (0.11, 0.22, 0.33), you should see dark colors
   - If you see cyan/white (0.5, 0.95, 1.5), the shader reads wrong UBO data
   - This indicates a UBO offset problem in descriptor binding

4. **Check the critical files:**
   - `Vulkan/Buffer.hpp:getDescriptorInfo()` - Must use offset parameter
   - `Vulkan/UniformBufferObject.cpp:getDescriptorInfo()` - Must convert element index to bytes
   - `Graphics/Material/StandardResource.cpp:createDescriptorSet()` - Passes UBO index

**Solution:** Ensure `Buffer::getDescriptorInfo()` uses the offset:
```cpp
descriptorInfo.offset = static_cast<VkDeviceSize>(offset);  // NOT always 0!
```

### Shader uses undefined variable (fresnelFactor)

**Symptoms:** Shader compilation fails with "undefined variable: fresnelFactor"

**Cause:** `fresnelFactor` is declared by the **glass block of `LightGenerator`**, which requires BOTH a reflection AND a refraction component **and** high-quality mode. Emitting a `mix(refracted, reflected, fresnelFactor)` outside that block means declaring your own Fresnel term.

**Solution:** Ensure material has both components (the artistic weights are separate setters):
```cpp
newMaterial.setReflectionComponent(cubemapTexture);
newMaterial.setReflectionAmount(0.5F);
newMaterial.setRefractionComponent(cubemapTexture, 1.5F);  // 1.5 = IOR
newMaterial.setRefractionAmount(0.3F);
```

The variable is generated in `Saphir/LightGenerator.cpp`, `generateAmbientFragmentShader()` (PBR glass block). The consumer branches guarded by `!m_usePBRMode` are legacy leftovers: the merged `StandardResource` always calls `enablePBRMode()`, so no material reaches them anymore.

### Wrong IOR value (always 1.0)

**Symptoms:** IOR value is always 1.0 even when set to other values like 0.5.

**Cause:** `setIOR()` clamps values to [1.0, 3.0] range. It is the single write site: the `ior` parameter of `setRefractionComponent()`, `setRefractionComponentFromEnvironmentCubemap()` and `setRefractionComponentFromRenderTarget()` all go through it.

**Solution:** IOR must be >= 1.0 (vacuum). Common values:
- Air: 1.0003
- Water: 1.33
- Glass: 1.5
- Diamond: 2.42

### SSS faces flickering / darkening (quad-level)

**Symptoms:** Individual quads (two triangles) on SSS materials darken or flicker, especially faces directly facing the camera. Most visible with `subsurfaceIntensity = 1.0`.

**Root cause:** `smoothstep(sssWrap, 1.0, NdotLWrap)` with `sssWrap = sssIntensity = 1.0` -> `smoothstep(1.0, 1.0, x)` is undefined behavior in GLSL. Produces NaN on some GPU drivers.

**Solution:** SSS wrap is clamped: `sssWrap = min(sssIntensity, 0.99)`. This ensures `edge0 < edge1` for `smoothstep`.

**Code reference:** `LightGenerator.PBR.cpp` lines 702, 716

### GPU hang with POM on large surfaces

**Symptoms:** Application becomes unresponsive when viewing large surfaces with Parallax Occlusion Mapping (height map) active.

**Root cause:** POM ray-marching is expensive per-fragment. At far distances, the effect is invisible but still consumes GPU cycles.

**Solution:** Distance-based POM fade (built-in since Feb 2026, per material since 2026-09-22):
- Full POM closer than the fade start (default 8 m)
- Smooth fade up to the fade end (default 18 m; both heightScale and the layer count reduced)
- Complete skip beyond the fade end (the march is not run, original UVs)
- `StandardResource::setParallaxFadeDistances(start, end)` — UBO values, per material

**Code reference:** `StandardResource.cpp:generateFragmentShaderCode()` (POM section)

---

## Physics Issues

### Objects fall through floor

**Symptoms:** Physics-enabled objects pass through geometry.

**Solutions:**
1. Check boundaries are configured in scene
2. Verify the object has physics MovableTrait enabled
3. Check the Y-up coordinate system (positive Y is UP in Emeraude Engine; gravity pulls toward `-Y`)
4. Verify collision mesh is loaded for floor geometry

### Collisions not working

**Symptoms:** Objects don't collide with each other or with geometry.

**Solutions:**
1. Verify both objects have collision-enabled physics traits
2. Check collision masks and filters (ensure they overlap)

---

## macOS / MoltenVK Issues

### Everything lit by IBL is black (ground, metals, reflections) — MoltenVK < 1.4

**Symptoms:** On macOS the sky and the overlay render correctly, but the terrain is pure black
and the chrome/gold spheres are invisible. Metals get their whole appearance from the specular
IBL, so they vanish with it. No Vulkan error, no engine error — the frame is simply unlit.

**Root cause:** a **MoltenVK driver bug**, not an engine bug. In MoltenVK 1.2.11 (the version
shipped with the Vulkan SDK 1.2.296 installer) the **samplers** of a bindless descriptor array
are not encoded into the Metal argument buffer. The textures are — which makes the failure
mode confusing: the descriptors look correct from the Vulkan side.

**How to diagnose it (the decisive test):** replace the fetch with `textureSize()` on the same
bindless slot. `textureSize` needs no sampler:

```glsl
/* Returns the real size (e.g. 128) → the TEXTURE is bound, so only the SAMPLER is missing. */
vec4 probe = vec4(vec2(textureSize(uBindlessTexturesCube[2], 0)) / 1024.0, 0.0, 1.0);
```

If `textureSize` returns the right size while `texture()` / `textureLod()` returns 0, the
samplers of that set are unbound. Verified further: every slot of every binding of the bindless
set was dead (cube 0/1/2 *and* the 2D BRDF LUT), while a per-material sampler in another set
(the skybox, `set = 2`) worked — so the fault is set-wide, not per-slot.

**Solution:** use **MoltenVK ≥ 1.4**. Verified fixed on 1.4.2 with the same Metal3
argument-buffer path. To test without touching the Vulkan SDK install:

```bash
brew install molten-vk   # installs into its own prefix, SDK untouched
VK_DRIVER_FILES=/opt/homebrew/Cellar/molten-vk/<version>/etc/vulkan/icd.d/MoltenVK_icd.json ./<app>
```

**Ruled out during the hunt** (all measured, so do not re-investigate): descriptor writes
(sampler/view/layout all valid), the set index at bind time (`bindAtSet == shaderExpectsSet`),
`nonuniformEXT`, `textureLod` vs `texture`, the sampling direction, the bindless array sizes
(down to 80 descriptors), `UPDATE_AFTER_BIND`, and the generated MSL (correct and
self-consistent). The IBL bake itself was verified with `EMERAUDE_DEBUG_IBL_FACES`: every face
and every mip contained valid data.

### Storage images must declare a format qualifier

**Symptoms:** A compute shader writing to a storage image silently writes nothing on macOS.
With the validation layers on: `VUID-VkShaderModuleCreateInfo-pCode-08740`, "SPIR-V Capability
**StorageImageWriteWithoutFormat** was declared".

**Root cause:** an unformatted `uniform writeonly image2D` makes glslang emit the
`StorageImageWriteWithoutFormat` capability. That is a spec violation unless
`shaderStorageImageWriteWithoutFormat` is enabled, and it leaves MoltenVK/SPIRV-Cross with no
pixel format to translate the `imageStore()` to — Metal needs the format at shader-compile time.

**Solution:** always give the qualifier, matching the `VkImage` format:

```glsl
layout(set = 0, binding = 0, rgba16f) uniform writeonly image2D brdfLut;  /* VK_FORMAT_R16G16B16A16_SFLOAT */
```

**Code reference:** `Graphics/Compute/IBLBaker.cpp` (BRDF LUT + environment shaders).

### VK_KHR_portability_subset must be enabled whenever it is advertised

Per the Vulkan spec, a device exposing `VK_KHR_portability_subset` **must** enable it — this is
always the case for MoltenVK. Test the *extension*, never the platform: guarding the enable
with `if constexpr ( !IsMacOS )` skips the one platform that always needs it and leaves the
device created in a spec-violating state.

**And enabling the extension is only half the job** — see the next entry.

**Code reference:** `Vulkan/Instance.cpp`, graphics device features configuration.

### Enabling the portability subset does NOT enable its features (fixed Aug 2026)

**Symptoms:** no direct lighting and no cast shadows on macOS, plus artifacts and a runaway
auto-exposure. With the validation layers on:

```
VUID-VkDescriptorImageInfo-mutableComparisonSamplers-04450 : sampler comparison not available
   → the shadow-map descriptor write is REJECTED
VUID-vkCmdDrawIndexed-None-08114 : "uShadowMapSampler" ... has never been updated
   → every lit draw then samples an UNDEFINED descriptor
```

**Root cause — read this before blaming MoltenVK.** The device reports
`mutableComparisonSamplers = VK_TRUE`: the M2 *can* do hardware depth comparison. But when
`VK_KHR_portability_subset` is enabled, the spec makes every one of its features **disabled by
default** unless `VkPhysicalDevicePortabilitySubsetFeaturesKHR` is chained into
`VkDeviceCreateInfo::pNext` with the features the application wants. The engine enabled the
extension and never chained the structure, so **all 15** portability features were silently off —
`events`, `imageViewFormatSwizzle`, `samplerMipLodBias`, `triangleFans`,
`separateStencilMaskRef`… not just the sampler one.

Reading an unwritten descriptor is undefined behaviour, which is why the damage went far beyond
missing shadows: a garbage shadow factor kills the direct light, feeds nonsense into the metered
luminance and fills the frame with artifacts — with no error from the engine itself.

**Solution:** `PhysicalDevice` queries the supported portability features (separately, and only
when the extension is advertised — chaining an unsupported feature struct into the query is
undefined), `DeviceRequirements` carries the structure at the tail of its `pNext` chain, and
`Instance.cpp` copies **exactly what the device reports** into it. Requesting a feature the device
lacks fails device creation; requesting nothing loses capabilities the device has.

The KHR structure and its enumerant live behind `VK_ENABLE_BETA_EXTENSIONS`, which this project
does not define, so both are mirrored in `Vulkan/PortabilitySubset.hpp` — the same workaround
`Instance.hpp` already used for the extension *name*.

**Verified:** both VUIDs 8 and 20 occurrences → **0**; direct lighting and cast shadows restored
on an Apple M2 (MoltenVK 1.4.1). No regression on Linux.

**Code reference:** `Vulkan/PortabilitySubset.hpp`, `Vulkan/PhysicalDevice.{hpp,cpp}`,
`Vulkan/DeviceRequirements.{hpp,cpp}`, `Vulkan/Instance.cpp`.

### Bindless table exceeded the update-after-bind sampler limit (fixed Aug 2026)

**Symptoms:** with the validation layers on, **no scene loads** — the first pipeline layout that
includes the bindless set is rejected and the failure cascades to the act:

```
VUID-VkPipelineLayoutCreateInfo-descriptorType-03022 / -pSetLayouts-03036
  max per-stage sampler bindings count (4933) exceeds ...UpdateAfterBindSamplers limit (1024)
[Error][LayoutManagerService] The pipeline layout 'SSRResolveInputBindlessTextures…' is not created !
[Error][PostProcessStack] Failed to create effect in the post-process stack !
```

**Root cause:** the five bindless arrays were `static constexpr`
(256 + 4096 + 256 + 256 + 64 = **4928** `COMBINED_IMAGE_SAMPLER` descriptors) and the device limits
were never queried. Such a descriptor is charged to BOTH the sampler and the sampled-image
update-after-bind limits; MoltenVK caps samplers at **1024** (Metal's argument-buffer limit). The
reported 4933 also counts the non-UAB sets of the same layout (4928 + 5 SSR inputs): unlike their
non-UAB counterparts, the UAB VUIDs sum **every** element of `pSetLayouts`.

**This was never "working code that validation broke"** — 1024 is a hard Metal limit; without the
layers it was silently undefined behaviour.

**Solution:** `BindlessTextureManager::computeCapacities()` sizes the arrays from
`propertiesVK12()` at initialization, withholding a headroom for the other sets of a pipeline
layout. Desktop keeps 256/4096/256/256/64; Apple GPUs get a reduced profile
(1D[32] 2D[768] 3D[32] Cube[128] CubeArray[32] then; the figures of today: graphics doc 06-6) announced by a `TraceWarning`. The generated
GLSL declares unbounded arrays, so no shader change was needed. `Scene`'s constructor pushes the
same capacities into its `Scenes::BindlessTextureSet`, so it never hands out a slot the table
cannot hold.

**Known limitation:** the 2D textures per scene on Apple hardware (768 then, 924 on an M6 since 2026-12-27). Lifting it means splitting the
arrays into `SAMPLED_IMAGE` + a small `SAMPLER` array (Metal allows ~1M sampled images). That
refactor was attempted and **reverted**: it is the right design, but it lands on MoltenVK's
bindless-sampler path, which has form here (see the MoltenVK < 1.4 entry above), and it could not
be validated visually while the macOS render was still broken by the two bugs above. Redo it
against a known-good reference image.

---

### Bindless table refused on a virtualised GPU — CI cannot boot (fixed Sep 2026)

**Symptoms:** the engine selects a device and then dies before the first frame. Seen on the
**GitHub Actions macOS runner**, which is a VM:

```
[Success][VulkanInstanceService] Graphics capable physical device selected: Apple Paravirtual device
[Error][BindlessTextureManagerService] The device update-after-bind budget (96 descriptors) cannot
  host the bindless descriptor table (120 minimum, plus 32 reserved for other sets) !
[Fatal][RendererService] BindlessTextureManagerService service failed to execute!
[Fatal][Core] RendererService service failed to execute!
```

**Root cause — two thirds of that arithmetic is ours, not the device's.** The August fix sizes the
table from the device budget but kept a *uniform* floor of `MinTexturesPerArray` per array, and that
floor is `FirstDynamicSlot + 8` = **24**. Five arrays × 24 = **120**, and `FirstDynamicSlot` is 16,
so **80 of those 120 descriptors are reserved headroom holding nothing**: the named slots span 0-5
(cube 0-2, 2D 3-5) and the 6-15 range is room for future ones. On a device with 96 descriptors the
engine was refusing to start over headroom it was not using.

⚠️ **96 is not a small conformant device, it is two orders of magnitude below the Vulkan 1.2 spec
minimum of 500** for these limits. Virtualised GPUs are simply not conformant here, and the engine
has to survive one to have a macOS CI at all.

**Solution:** a third profile below `reduced`, taken only when the reduced one does not fit.
`MinimalFirstDynamicSlot` gives up the reserved *headroom* — never a named slot, every slot below 6
keeps its meaning — and the two arrays that carry neither a named slot nor an allocator (1D and 3D:
`updateTexture1D()` / `updateTexture3D()` have no caller in the engine) drop to a token capacity.
A 96-descriptor device gets **1D[4] 2D[28] 3D[4] Cube[14] CubeArray[14]** with the first dynamic slot
at 6, and the floor becomes a `deviceBudget` of **82**. Below that, initialization still fails loudly.

⚠️ **The first dynamic slot is now a RUNTIME value.** `Scenes::BindlessTextureSet` seeds its three
cursors from `BindlessTextureManager::firstDynamicSlot()`, pushed by `Scenes::Scene` through
`setCapacities()`. A cursor seeded from the compile-time `FirstDynamicSlot` would start at 16, past
the end of a 14-entry array, and register **nothing** — silently, since `registerInBucket()` returns
`UINT32_MAX` rather than failing.

**The trace now names the limit.** The five update-after-bind limits differ by three orders of
magnitude between drivers, and the old message printed only their minimum — "the budget is 96" does
not say what to fix. `computeCapacities()` traces all five and the name of the binding one, on every
device and not only on failure.

**Nothing changes on a real GPU**: budgets of 1024 (Apple/MoltenVK) and 500 (spec minimum) still take
the reduced profile with the same capacities, and the desired profile is untouched. The minimal one
is unreachable above 82.

#### Reproducing it on real hardware, without a VM

The **Khronos Profiles layer** (Vulkan SDK) forces the limits an application sees, so an M2 can be
made to report the runner's budget:

```bash
export VK_ADD_LAYER_PATH=<SDK>/macOS/share/vulkan/explicit_layer.d
export VK_LOADER_LAYERS_ENABLE=VK_LAYER_KHRONOS_profiles
export VK_KHRONOS_PROFILES_PROFILE_FILE=tools/vulkan-profiles/paravirtual-96.json
export VK_KHRONOS_PROFILES_PROFILE_NAME=VP_EMERAUDE_virtual_gpu_96
export VK_KHRONOS_PROFILES_SIMULATE_CAPABILITIES=SIMULATE_API_VERSION_BIT,SIMULATE_FEATURES_BIT,SIMULATE_PROPERTIES_BIT
```

⚠️ **Two ways to get a well-formed "nothing happened"**: `VK_INSTANCE_LAYERS` is ignored by the
current loader (use `VK_LOADER_LAYERS_ENABLE`), and `SIMULATE_LIMITS_BIT` is not a value of that
enum (it is `SIMULATE_PROPERTIES_BIT`). Both leave the limits untouched, which reads exactly like
"the simulation is refused by the device" — check with `vulkaninfo` that the numbers actually moved
before concluding anything about the engine.

A harsher variant needs no layer at all: `MVK_CONFIG_USE_METAL_ARGUMENT_BUFFERS=0` collapses
MoltenVK's own budget to **16** (measured on an M2 with `vulkaninfo`: per-stage samplers 16, set
samplers 80, per-stage resources 159), which is below the 82 floor and would therefore exercise the
loud failure instead.

**What was actually run**, on the built application, same binary, September 2026: the M2 native
device (1024) taking the reduced profile unchanged; the layer at **96** taking the minimal profile,
`RendererService` up and an autotest suite passing; the layer at **64** failing loudly with exit 1.
The `MVK_CONFIG_*` variant above is measured at the `vulkaninfo` level only — its effect on the
engine is deduced from the 82 floor, not observed.

---

### Tone mapping blows out to white and never recovers / auto-ISO shows nothing (mitigated Aug 2026)

**Symptoms:** the frame is massively overexposed, toggling HDR off/on fixes it, looking at the sky
breaks it again *suddenly*, and the Shift+F2 panel is stuck on "metering...". Green blocks may be
visible in the frame at the same time. Both validation layers are clean.

**Quick triage — read the panel first (Shift+F2 -> Exposure).** It now tells you which of the two
distinct problems you have:

| Panel says | Diagnosis |
|---|---|
| `metered: ISO <n> \| scene avg <x> nits`, `n` inside the sensor range | metering healthy — a blown frame is NOT the exposure, look elsewhere |
| `(saturated at the sensor bound)` with a **plausible** avg | the triad genuinely cannot expose the scene: stop the aperture down / shorten the shutter (a daylight scene at f/2.8 1/60 s is ~6 stops over; `ReflexionDebug` correctly uses f/11 + 1/250 s) |
| `(N metered frame(s) held data the meter refused)` and **N keeps growing** | the scene colour holds pixels that are not numbers, or the histogram does not add up (**corrupt video memory**): every frame. The metering leaves the former out and holds its last value on the latter |
| `metering...` forever | no valid measurement ever completed (pre-Aug-2026 behaviour: a latched NaN) |

**What was fixed:** the auto-exposure EMA had no sanitisation, so one corrupt frame poisoned it
permanently (`Inf - Inf = NaN`, and `clamp()` on a NaN resolved to the ISO **ceiling**). It now
validates its measurement against a physical range, **holds** the previous value on failure,
saturates dark rather than bright, and counts rejections (since 2027-01-02 the meter is a histogram that
checks its own count: graphics doc 13-12 § 49). Full write-up and the reproducible probe
numbers: [`docs/caution-points.md`](caution-points.md) -> "the auto-exposure EMA had no
sanitisation".

> [!WARNING]
> **The underlying video-memory corruption is NOT fixed** — it is only prevented from destroying
> the exposure. A provably uniform per-draw constant (`textureSize().x` = 2560) was measured
> arriving at the end of the luminance chain as **2320**, which is direct evidence of corrupt
> sampling; the same corruption shows as green blocks. Synchronization Validation is clean on the
> render path (and **verified active** via the still-open `SYNC-HAZARD-WRITE-AFTER-PRESENT` on the
> screenshot path as a positive control), so it sits below the Vulkan layers. Next instruments:
> `MTL_DEBUG_LAYER=1`, `MTL_SHADER_VALIDATION=1`, `MVK_CONFIG_DEBUG=1`, and an **Xcode** GPU frame
> capture — RenderDoc does not support Metal.

**Also note:** the device-selection pass logs
`The physical device 'Apple M2' is missing the required 'VK_KHR_portability_subset' extension !`
as an **Error** while the extension is listed as available two lines above and is correctly
enabled four lines below (`mutableComparisonSamplers: yes`). That message is misleading noise from
the scoring checklist — **it is not a portability-subset failure**, and it cost real time during
this hunt. Worth silencing.

---

### Uniform grey/white framebuffer after un-ticking a photographic effect (fixed Aug 2026)

**Symptom:** in the Shift+F2 panel, un-ticking one effect (bloom, or motion blur, or whichever is
last) turns the whole frame flat grey while HDR is still ticked. Re-ticking it restores the scene.

**Cause:** `ToneMapping` did not declare `requiresHDR()`, so the HDR scene buffer was only held up
by other effects. Which effect appears guilty depends on what else is enabled — that shifting
attribution is the tell. Full write-up: [`docs/caution-points.md`](caution-points.md) -> "the tone
mapping never declared requiresHDR".

**If you see this again on a NEW effect:** check its `requires*()` overrides before anything else.
`requires*()` must describe what your own pass reads; relying on a sibling to hold a resource up is
how this bug is written.

### Blocky corruption on macOS — the two known classes

> [!IMPORTANT]
> **MEASURED CROSS-PLATFORM CONTROL (Aug 2026) — the corruption is confined to MoltenVK/Metal.**
> The rejected-measurement counter (Shift+F2 -> Exposure, under the `metered:` line) is a *portable*
> corruption metric, and it was read on both platforms from the SAME commit:
>
> | Platform | Rejected metered frames |
> |---|---|
> | macOS / Apple M2 (MoltenVK) | **~2 per second, growing** |
> | Linux, same commit, full rebuild | **0** |
>
> Same code, same scene, same luminance chain: the measurement is plausible *continuously* on Linux.
> So the engine's Vulkan usage and CPU-side logic are sound — this is **not** a cross-platform bug
> wearing a macOS mask. The Metal-level investigation this paragraph called for is what closed it
> (see the RESOLVED block below): `MTL_DEBUG_LAYER=1` suppressing the corruption without firing a
> single assertion localized the defect to inter-encoder timing, in one run.
>
> **EXIT CRITERION (met, Aug 2026, and still the regression metric):** the corruption is fixed when
> `ToneMapping::meteredRejectedCount()` stays at **0 on the M2** — not when a screenshot happens to
> look clean. A single-frame artefact at 200+ FPS is not capturable by a screenshot, so the eye and
> the capture are both unreliable here; this counter is not. Re-read it after ANY change to the
> post-process recording path.

> [!IMPORTANT]
> **RESOLVED (Aug 2026) — both remaining classes had ONE root cause: MoltenVK's translation of
> `VK_SUBPASS_EXTERNAL` dependencies between back-to-back render passes is insufficient.**
> The post-process chain had no explicit `vkCmdPipelineBarrier` anywhere — all inter-pass
> ordering (motion blur 4 passes, bloom 10 passes, auto-exposure chain) rested on the IRT's
> external subpass dependencies. Formally correct Vulkan (hence the clean Synchronization
> Validation), but each render pass becomes its own Metal command encoder, and the resulting
> inter-encoder synchronization was a race on Apple M2.
>
> **How it was cornered:** Metal API Validation (`MTL_DEBUG_LAYER=1`) fired NO assertion but its
> serialization **suppressed the corruption entirely** (counter 0, no green blocks) — the
> signature of a timing race below the Vulkan layers, exactly where the docs said to hunt.
>
> **Fix:** `IndirectPostProcessEffect::recordFullscreenPass()` now emits an explicit write→read
> image barrier (`COLOR_ATTACHMENT_OUTPUT/WRITE → FRAGMENT_SHADER/READ`, no layout change) after
> every pass — one site covers every chained effect. Redundant (free) on conforming drivers.
>
> **Verified against the exit criterion:** `meteredRejectedCount()` stayed at **0 on the M2**
> through an active session (camera motion, both effects on, no validation layers), where the
> same build without the barrier accumulated 8 rejections within seconds. Visual confirmation:
> no displaced blocks, no green blocks. **File:** `Graphics/IndirectPostProcessEffect.cpp`.

Both were macOS-only and both looked like video-memory corruption (toggle the effects one at a
time in Shift+F2 to identify a class):

| What you see | Correlates with | Status |
|---|---|---|
| **Green blocks** | the bloom / lens glare | **fixed (Aug 2026)** — explicit inter-pass barrier, see above |
| **Displaced pixel blocks**, only around moving objects | the motion blur | **fixed (Aug 2026)** — explicit inter-pass barrier, see above |
| Oblique blocks of last frame's content, worst in motion | shadow maps, environment probes | fixed (BY_REGION removed) |

**Ruled out, do not re-investigate:** the scene render target's subpass dependencies (its
attachments are **copied** to the grab pass, so `TRANSFER_READ` in the dst mask is correct, and the
grab-pass textures get a proper `TRANSFER_DST -> SHADER_READ_ONLY` barrier with `FRAGMENT_SHADER` as
the destination stage); the skinning SSBO (properly sectioned per frame in flight, staged under a
mutex, uploaded once per frame; its memory is `HOST_VISIBLE | HOST_COHERENT`, so no
`vkFlushMappedMemoryRanges` is owed); Synchronization Validation (verified active, clean on the
render path); the motion blur tile chain itself (already `texelFetch` with explicit clamping).

**Methodology that closed it (keep for the next hunt) — measure, don't re-read the code.** Two
structural hypotheses derived from reading this code were wrong; the measurements produced every
real finding. The decisive sequence: (1) the portable rejection counter proved the corruption
platform-confined, (2) `MTL_DEBUG_LAYER=1` suppressing it *without one assertion* proved a timing
race below the Vulkan layers, (3) a single discriminating code change (the explicit barrier)
confirmed the mechanism — counter pinned at 0. For shader-side hunts, the boolean probe remains
the tool: emit the suspect condition as the resolved colour and `return` early — the artefact
draws its own silhouette. See
[`docs/temporal-stability-measurement.md`](../../../docs/temporal-stability-measurement.md) §4 in
projet-alpha.

### Skinned meshes collapse on a random ~1/3 of the frames — the skinning SSBO shared a VMA block (fixed Sep 2026)

**Symptoms (macOS only, Linux/Windows clean):** a skinned actor "flickers": on a random fraction
of the frames (25–50 %) the WHOLE mesh vanishes — every skinned Visual of the actor, its cast
shadow included — leaving a few pieces (bones whose matrices still read valid data). Owner report
on the Paladin in `animation-debug`; the Fox next to it never vanished. Core validation clean,
Synchronization Validation clean, Metal API Validation silent. The rate is decided **at launch**:
four identical launches gave 33 %, 25 %, 0 %, 17 %.

**Root cause:** MoltenVK binds descriptor sets through Metal3 argument buffers and must make every
referenced `MTLBuffer` resident (`useResource:usage:stages:`). A VMA block is ONE `MTLBuffer`
shared by many `VkBuffer`s, and MoltenVK records the residency stages PER `MTLBuffer` from the
stage flags of the descriptor bindings that reference it (skinning VERTEX|COMPUTE, instance
transforms VERTEX only, RT SSBOs FRAGMENT, UBOs VERTEX|FRAGMENT). When the skinning SSBO's block
was left resident for another stage, the vertex fetch of every bone read zero and the vertices
collapsed to the actor origin. Upstream: [KhronosGroup/MoltenVK#1870](https://github.com/KhronosGroup/MoltenVK/issues/1870)
(open). Per-launch randomness = which block the SSBOs land in; per-frame randomness = which other
sets reference that block in the encoder.

**Fix:** the skinning SSBO owns its device memory on portability-subset devices
(`Buffer::setDedicatedMemory(true)` → `VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT`, in
`RenderableInstance::Abstract::createSkinningResources()`). Tested on the extension, never on the
platform. Measured: 0 % on 4/4 launches with the fix against ~2/3 of 22 launches without.

**How to bench it — several launches, always.** A single clean launch proves nothing (7 of 22
broken-build launches were clean). Metric: over 12–15 captures 1 s apart, count the non-white
pixels of the region holding the actor and its shadow; a vanished frame reads ~6 000 against
~43 000. Forcing one section for every frame, `vkDeviceWaitIdle()` before the host write, four
sections instead of three, MoltenVK 1.4.2, the argument-buffer mode: all measured, none of them
is the variable.

---

## Debug Display Issues

### A debug helper is dark, washed out, or invisible — the exposure ate it (fixed Aug 2026)

**Symptoms:** the orientation compass spheres are no longer bright red/green/blue but nearly black,
and their brightness changes when the camera aperture, shutter speed or ISO changes. Turning
lighting off does not help. The geometry is there — a screenshot with the exposure widened shows it.

**Cause:** the helper was drawn in the **scene pass**, whose colour buffer holds **absolute
luminance**. `ToneMapping` multiplies everything in it by the camera exposure
(`hdrColor *= exposure`, plus the auto-exposure factor). An exposure calibrated for a few thousand
nits crushes an LDR `1.0` vertex colour to black. This is **not** a lighting problem: an unlit
instance (`EnableLighting` off, which is the default) is affected exactly the same, because the
exposure multiply happens downstream of every lighting decision.

**Fix:** a helper that must be read as authored is **not scene content**. Draw it after the
post-process chain, like the editor gizmos and `Scenes::Debug::Compass`:

- compile its pipeline against `Renderer::overlayFramebuffer()`, not the scene render target;
- record it after `PostProcessor::executeDirectPostProcessEffects()` (the three gizmo sites in
  `Graphics/Renderer.cpp`);
- disable depth test/write and culling.

Full contract: [`src/Scenes/AGENTS.md`](../src/Scenes/AGENTS.md) § "Debug Helpers and the Exposure Trap".

**The trap in reverse:** if a helper must be *occluded* by the scene (a ground grid, a boundary
plane), it cannot move to that pass — it needs the depth buffer. Such a helper has to stay in the
scene pass and be anchored in absolute luminance instead, and it will still be touched by bloom and
TAA. `Scene::enableGroundZeroDisplay()` and the boundary planes are in that category and are
**still affected** — they were deliberately left in the scene pass.

---

## Related Documentation

- [`docs/caution-points.md`](caution-points.md) - Engine critical warnings
- [`src/Graphics/AGENTS.md`](../src/Graphics/AGENTS.md) - Graphics system
- [`src/Physics/AGENTS.md`](../src/Physics/AGENTS.md) - Physics system
- [`src/Saphir/AGENTS.md`](../src/Saphir/AGENTS.md) - Shader system
