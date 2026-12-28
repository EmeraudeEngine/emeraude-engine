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

## The limits read on five devices (`vulkaninfo`, 2026-12-28)

| Device | Samplers, one stage | Sampled images, one stage | Samplers, in all | Sampled images, in all | Resources, one stage |
|---|---|---|---|---|---|
| NVIDIA GeForce RTX 3070 Ti (Linux) | 1 048 576 | 1 048 576 | 1 048 576 | 1 048 576 | 4 294 967 295 |
| NVIDIA RTX 3500 Ada Laptop (Windows) | 1 048 576 | 1 048 576 | 1 048 576 | 1 048 576 | 4 294 967 295 |
| Intel Graphics RPL-S (Linux, Mesa) | 402 653 184 | 201 326 592 | 402 653 184 | 201 326 592 | 201 326 592 |
| Intel RaptorLake-S Mobile (Windows) | 64 | 200 | 576 | 1 800 | 200 |
| V3D 7.1 (Raspberry Pi 5, Mesa) | 24 | 16 | 96 | 64 | 128 |

The Apple M6 (MoltenVK) is not read: no `vulkaninfo` there.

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

Gate `commit` OK on the lot; an independent review (three readers, one verifier) read the limits against the Vulkan
reference pages and found them right (ledger, row of 2026-12-28).

## Unreal Engine 5 and Unity

From memory, not read again: both refuse at the compilation of the material's shader. Unreal Engine 5 reports a
material which uses more than 16 samplers on the targets where samplers are not shared (its "shared" sampler sources
exist to stay under that figure); Unity fails the shader the same way on the back-ends with 16 sampler registers. This
engine refuses at the creation of the material, against the figure the device itself gives: equal for the set alone,
**below for the sum over a pipeline** (Known gaps, first line).

## Known gaps

- **The sum over a pipeline is judged by nobody**: item `pipeline-layout-descriptor-limits-unchecked`. Measured: the
  fragment shader of the spot light pass declares 3 samplers outside the material's set, so on a device with 16
  sampled images for one stage a material holds 13 textures at most, and the check of the set alone accepts 16.
- **`declare()` and its wrappers are not `[[nodiscard]]`**: 106 statements drop the result (the review of 2026-12-28),
  all with constant counts far under the capacity (`Effects/Lighting/RTR.cpp`, `OceanWaves.cpp`, the render
  targets…). The one count computed at run time, `IndirectPostProcessEffect::getInputLayout()` (the contributions of
  a combine or a denoise pass), tests it since this change and gives no layout rather than a shorter one.
- **Only the materials ask `exceededDeviceLimit()`**: every other layout goes to the driver unjudged.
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
