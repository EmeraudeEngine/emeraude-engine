# A descriptor set layout: its capacity, and what a device accepts of it (2026-12-28)

> Class `Vulkan::DescriptorSetLayout` (`src/Vulkan/DescriptorSetLayout.{hpp,cpp}`). Who relies on it: the family level
> of the materials (graphics doc [61](../graphics/61-the-family-level-of-the-materials.md)),
> `Graphics::IndirectPostProcessEffect::getInputLayout()`.

## Why

A layout kept its bindings in two `Base::StaticVector` of 16 and `declare()` pushed without asking `full()`: the 17th
declaration ended the application (`[Fatal][StaticVector] StaticVector::emplace_back: Capacity (16) exceeded!`, exit
code -6). A standard material declares its block and one sampler per DISTINCT texture, so the DATA decided it: 15
textures were drawn, 16 ended the application on the thread which finishes the load, with no line naming the material
(run [`2026-12-28-rtx-3070-ti-descriptor-set-layout-17th-binding-reproduction`](../../rundb/2026-12-28-rtx-3070-ti-descriptor-set-layout-17th-binding-reproduction.md)).

Owner's decision, 2026-12-28 ("28 liaisons + refus tracé"): the capacity is the real maximum of the fullest set, the
binding beyond it is refused with a trace, and a material the DEVICE cannot bind is refused at its creation with a
trace, never an abort.

## The capacity

- `DescriptorSetLayout::MaxBindings` = **28**: the fullest set of the engine is a standard material with one texture
  per component type (27) beside its block. `StandardResource::declareDescriptorSetLayout()` asserts it at compile
  time (`MaxTextureBindings + 1 <= MaxBindings`), `ShaderResource` too (12 textures + 1). A class which can declare
  more than a handful of bindings asserts its own maximum the same way; a set which needs more raises the constant.
- `DescriptorSetLayout::Bindings` is the list's type, and `computeHash()` takes it: the capacity is written once. The
  hash of a layout did not change (it reads the bindings, never the capacity).
- `declare()` returns false, with a trace naming the layout and the binding point, at the binding beyond the capacity.
  The two lists (bindings, binding flags) grow together: one test covers both pushes.
- Cost: 336 bytes more per layout object (12 bindings of 24 bytes, 12 flags of 4), a few dozen layouts in a run.

## What a device accepts: `exceededDeviceLimit()`

It returns the first limit of `VkPhysicalDeviceLimits` which the descriptors declared so far exceed — its name, the
count declared, the count accepted — or nothing.

| Limit, for one stage | Limit, whole layout | Descriptor types counted |
|---|---|---|
| `maxPerStageDescriptorSamplers` | `maxDescriptorSetSamplers` | sampler, combined image sampler |
| `maxPerStageDescriptorUniformBuffers` | `maxDescriptorSetUniformBuffers` | uniform buffer, dynamic uniform buffer |
| | `maxDescriptorSetUniformBuffersDynamic` | dynamic uniform buffer |
| `maxPerStageDescriptorStorageBuffers` | `maxDescriptorSetStorageBuffers` | storage buffer, dynamic storage buffer |
| | `maxDescriptorSetStorageBuffersDynamic` | dynamic storage buffer |
| `maxPerStageDescriptorSampledImages` | `maxDescriptorSetSampledImages` | combined image sampler, sampled image, uniform texel buffer |
| `maxPerStageDescriptorStorageImages` | `maxDescriptorSetStorageImages` | storage image, storage texel buffer |
| `maxPerStageDescriptorInputAttachments` | `maxDescriptorSetInputAttachments` | input attachment |
| `maxPerStageResources` | | every type above but the lone sampler |

- A descriptor is reached by a stage when the stage flags of its binding hold the bit of that stage; an array binding
  counts its `descriptorCount`. The stages are walked bit by bit, the sums are 64-bit.
- **Necessary, not sufficient.** Vulkan counts these limits over a PIPELINE LAYOUT (the `VUID-VkPipelineLayoutCreateInfo-descriptorType-03016`
  family): every set of the pipeline, and for `maxPerStageResources` the colour attachments of the framebuffer too. A
  layout which exceeds one alone can be bound by no pipeline; one which passes can still be too much with the others.
- Not judged: a layout created for update-after-bind (its descriptors answer to the "…UpdateAfterBind…" limits, which
  `Graphics::BindlessTextureManager` reads itself), a layout without a device, inline uniform blocks, acceleration
  structures, mutable descriptors.
- With the "maintenance7" feature the two "…Dynamic" limits give way to that extension's totals: the engine does not
  enable it.
- **Who asks**: `Graphics::Material::Abstract::createDescriptorSetLayout()`, right after the material declared its
  bindings. The material is then refused, its mesh fails to load, the application goes on:

```
[Error][MaterialStandardResource] The material 'Bindings/Many' declares 19 descriptors where this device accepts 16 (maxPerStageDescriptorSampledImages): it cannot be bound !
[Error][MaterialStandardResource] Unable to create the descriptor set layout for the material 'Bindings/Many' !
[Error][ResourceChain] The resource 'Bindings/ManyCrate' (MeshResource) fails: its dependency 'Bindings/Many' (MaterialStandardResource) failed.
```

## The limits read on six devices (2026-12-28)

| Device | Samplers, one stage | Sampled images, one stage | Samplers, in all | Sampled images, in all | Resources, one stage |
|---|---|---|---|---|---|
| NVIDIA GeForce RTX 3070 Ti (Linux) | 1 048 576 | 1 048 576 | 1 048 576 | 1 048 576 | 4 294 967 295 |
| NVIDIA RTX 3500 Ada Laptop (Windows) | 1 048 576 | 1 048 576 | 1 048 576 | 1 048 576 | 4 294 967 295 |
| Intel Graphics RPL-S (Linux, Mesa) | 402 653 184 | 201 326 592 | 402 653 184 | 201 326 592 | 201 326 592 |
| Intel RaptorLake-S Mobile (Windows) | 64 | 200 | 576 | 1 800 | 200 |
| V3D 7.1 (Raspberry Pi 5, Mesa) | 24 | 16 | 96 | 64 | 128 |
| Apple M6 (MoltenVK 1.4.2) | **16** | 256 | 80 | 1 280 | 287 |

The Apple M6 was read by a scratch program through the application's own loader (no `vulkaninfo` there); its
update-after-bind limits are 500 000 samplers and 1 000 000 sampled images for one stage. **Its 16 samplers for one
stage are the smallest figure the engine runs on today**, and a standard material reaches it (next section).

## The sets of a pipeline together (2026-12-28)

Owner's decision ("Création du pipeline layout"): `Vulkan::PipelineLayout::createOnHardware()` asks
`DescriptorSetLayout::exceededDeviceLimit(layouts)`, the form over several layouts, and refuses the pipeline layout
with the name of the limit. It is where Vulkan counts. Two families:

- the sets which are NOT update-after-bind, summed against the limits of the table above (`VkPhysicalDeviceLimits`);
- once one set of the list is update-after-bind (the bindless table), EVERY set summed against the
  "…UpdateAfterBind…" limits of `VkPhysicalDeviceVulkan12Properties`, which count a descriptor whether its set is
  update-after-bind or not. `Graphics::BindlessTextureManager` leaves 32 samplers of that budget to the other sets
  (`OtherSetsSamplerHeadroom`).

What follows a refusal: `LayoutManager::getPipelineLayout()` gives nothing (its 54 callers test it, read on
2026-12-28); for a generated program, "could not be generated: it is not tried again" — the instance is not drawn
by THAT pass, the others still draw it:

```
[Error][VulkanPipelineLayout] The sets of the pipeline layout 'RenderTargetsInstanceTransformsSSBOLightSetMaterialStandardResource16TexturesBindlessTexturesLayoutPC1:0:76' declare 17 descriptors together where this device accepts 16 (maxPerStageDescriptorSampledImages) ! Pipeline layout creation aborted.
[Error][ShaderGenerator] Unable to get the pipeline layout of the program 'RenderableInstanceDirectionalLightPass' !
[Error][ShaderGenerator] The shader program 'RenderableInstanceDirectionalLightPass' could not be generated: it is not tried again (Core.RendererService.retryFailedPrograms() lifts this).
```

**Why it was needed, measured on the Apple M6 on the head before this check**: a material of 16 distinct textures
passes alone (16 for 16), the directional light pass adds one sampler, and the validation layer answers
`VUID-VkPipelineLayoutCreateInfo-descriptorType-03016` ("max per-stage sampler bindings count (17) exceeds device
maxPerStageDescriptorSamplers limit (16)"). 13, 14 and 15 textures are drawn there; 19 are refused by the material's
own check. Run `2026-12-28-multi-descriptor-set-layout-capacity-validation`.

## Proof (2026-12-28, RTX 3070 Ti, Release, validation layer loaded)

Run [`2026-12-28-rtx-3070-ti-descriptor-set-layout-capacity-and-device-refusal`](../../rundb/2026-12-28-rtx-3070-ti-descriptor-set-layout-capacity-and-device-refusal.md):
a crate added to `light-and-shadow-debug` with a standard material of a scratch store.

| Material | Samplers in its set (counted in the generated GLSL) | Result |
|---|---|---|
| 15 distinct textures | 15 (16 bindings) | drawn, 0 `VUID-`, 0 `[Error]`, as before |
| 16 distinct textures | 16 (17 bindings) | drawn, 0 `VUID-`, 0 `[Error]` — it ended the application before |
| 19 distinct textures | 19 (20 bindings) | drawn, 0 `VUID-`, 0 `[Error]` |
| 19, the limits of the V3D 7.1 forced for one build | — | refused with the three lines above, asked three times in one instance; the 15-texture material loads after it; exit 0 |
| 16, the old capacity forced for one build | — | `The descriptor set layout 'MaterialStandardResource16Textures' already holds … bindings: binding #16 is refused !`, the material refused, exit 0 |

The sum over a pipeline, same day (run `2026-12-28-rtx-3070-ti-pipeline-descriptor-sum-and-transmission-texture`):
under the same probe, 15 textures drawn (16 with the pass), 16 refused by the directional light pass with the three
lines of the section above, once, exit 0, 0 `VUID-`; without the probe 16 and 19 textures drawn, 0 `[Error]`.

Gate `commit` OK on the lot; an independent review (three readers, one verifier) read the limits against the Vulkan
reference pages and found them right (ledger, row of 2026-12-28).

## Unreal Engine 5 and Unity

From memory, not read again: both refuse at the compilation of the material's shader. Unreal Engine 5 reports a
material which uses more than 16 samplers on the targets where samplers are not shared (its "shared" sampler sources
exist to stay under that figure); Unity fails the shader the same way on the back-ends with 16 sampler registers. This
engine refuses at the creation of the material for the set alone and at the creation of the pipeline layout for the
sum, against the figures the device itself gives: equal for the refusal. **Below for what a material may hold on a
device of 16 samplers**: their materials share a few samplers between many textures and so pass that figure; here
each texture brings its own (Known gaps, first line).

## Known gaps

- **On a device of 16 samplers for one stage a standard material holds 15 distinct textures in a directional light
  pass, 13 in a spot light pass** (3 samplers outside its set), and a material refused by ONE pass still casts its
  shadow (seen on the Apple M6: no crate, its shadow on the ground): item `material-sampler-budget-on-small-devices`.
- **The colour attachments are not counted**: `maxPerStageResources` counts them for the fragment stage, and a
  pipeline layout does not know the framebuffer (8 at most, against 128 on the smallest device read).
- **`declare()` and its wrappers are not `[[nodiscard]]`**: 106 statements drop the result (the review of 2026-12-28),
  all with constant counts far under the capacity (`Effects/Lighting/RTR.cpp`, `OceanWaves.cpp`, the render
  targets…). The one count computed at run time, `IndirectPostProcessEffect::getInputLayout()` (the contributions of
  a combine or a denoise pass), tests it since this change and gives no layout rather than a shorter one.
- **Only the materials ask `exceededDeviceLimit()` for a set alone**: every other layout is judged with the sets of
  its pipeline, not before.
- The refusal of a pipeline layout is real on the Apple M6 (`develop@4a29cf5e`, 2026-12-28): 16 textures refused by
  the directional light pass with the lines above, 0 `VUID-`; 13 to 15 drawn; no pipeline of the engine refused in
  `light-and-shadow-debug`, `relief`, `sky-lab`. The other demos were not launched there.
- **Margins read by the independent review of `4a29cf5e`** (three readers, no defect found; 487 239 tokens):
  - the combine pass of the screen-space lane can reach 15 samplers in one group, one under the 16 of the Apple M6,
    and nothing splits a group by its sampler count: one more overlay input would drop the whole group there;
  - `OtherSetsSamplerHeadroom` (32) was sized for samplers, and the sum also counts buffers and storage images
    against `maxPerStageUpdateAfterBindResources`: on a device whose update-after-bind budget sets the size of the
    bindless table (under 4 960), the fullest scene pipeline (about 31 descriptors) fits by one;
  - the update-after-bind family compares with the update-after-bind limit alone; a reader reports that the
    valid-usage text allows the larger of the two limits (not re-read here): stricter on a device which reports an
    update-after-bind limit under its regular one, never looser;
  - `maxPerStageResources` is judged for every stage a binding names, a compute stage included in a graphics
    pipeline layout (the bindless set names fragment and compute): never larger than the fragment sum today;
  - the ocean simulation declares 7 storage images for the compute stage: no device read gives that limit.
- A binding no stage reads is counted for the whole-layout limits (the limit's text says "included in a pipeline
  layout", the valid-usage text "accessible across all shader stages"); no layout of the engine declares one.

## Traps

- ⚠️ **A count which comes from DATA never goes into a `StaticVector` without `full()`**: the overflow is an abort, and
  it was reachable by a material definition.
- ⚠️ The names "maxDescriptorSet…" count a PIPELINE LAYOUT, like the "maxPerStage…" ones: none of them is the limit of
  one set.
- ⚠️ A refusal which no device at hand produces is proven by a probe: the limits copied and lowered inside
  `exceededDeviceLimit()` for one build (the figures of the V3D 7.1 above), removed before the gate. `grep PROBE`.
- The textures of a material are counted in the generated GLSL (`Core/Graphics/Shader/EnableSourceCodeDump` in a
  settings copy, an empty cache directory): the layout's identifier (`MaterialStandardResource16Textures`) is in no
  trace of a working run.
