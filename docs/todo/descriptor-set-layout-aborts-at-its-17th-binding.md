---
id: descriptor-set-layout-aborts-at-its-17th-binding
title: A descriptor set layout aborts the application at its 17th binding
status: open
priority: high
scope: Vulkan/DescriptorSetLayout, Graphics/Material/StandardResource
opened: 2026-12-28
tags: [vulkan, materials, robustness, latent]
---

# A descriptor set layout aborts the application at its 17th binding

## Why

`Vulkan::DescriptorSetLayout` keeps its bindings in two `Base::StaticVector` of 16 (`m_setLayoutBindings`,
`m_bindingFlags`), and `DescriptorSetLayout::declare()` pushes into them without asking `full()`: the 17th declaration
is a `Logging::fatal` then `std::abort()` (`StaticVector::emplace_back()`), where the three other refusals of that
function return false with a trace.

A standard material declares its block and one binding per DISTINCT texture
(`StandardResource::declareDescriptorSetLayout()`), and holds up to `MaxTextureBindings` of them, one per component type
(27). Nothing caps the count: a definition which gives 16 different pictures to 16 texture components, in a material
file or a glTF asset, reaches the 17th declaration on a thread of the resource pool at the end of its load, and the
application ends. The data decides it: a trust boundary which answers by an abort (Ave Robustus).

- Found by READING on 2026-12-28 (the independent review of the materials' family level), not reproduced by a run.
- Older than the family level: the `createDescriptorSetLayout()` of the standard material had the same loop.
- The other users stay under 16: a file material holds 12 textures at most (13 bindings), the sky declares 10.

## What remains

1. Reproduce: a material definition with 16 texture components on 16 different pictures, loaded on a test instance.
   Expected today: `StaticVector::emplace_back: Capacity (16) exceeded!`, then the abort.
2. The owner decides the refusal (an intent, never guessed):
   - **`declare()` refuses a full layout** (a trace, `false`): since the family level a refused declaration fails the
     creation of the material cleanly, its meshes leave the scene with a line that names it;
   - **the capacity covers the largest legitimate user** (1 + `MaxTextureBindings` = 28: 672 + 112 bytes inline, under
     the 4 KiB of Allocatus Reduxus), with the `full()` guard all the same;
   - **the material refuses at its load** past a stated count of distinct textures, with the name of the material and
     the count.
   Unreal Engine 5 and Unity, from their public documentation, not read again for this item: both meet the limit of 16
   samplers of a shader stage and answer by a compile ERROR of the material, never by a crash; Unreal raises the
   ceiling with shared samplers (the `Shared: Wrap` / `Shared: Clamp` sampler sources), Unity with textures declared
   without their own sampler. Sharing samplers is the equivalent to study if 16 distinct textures must be drawn.
3. Proof: the definition of step 1 refused or drawn, 0 `VUID-`, and the same on a device whose limit is the smallest.

## ⚠️ Traps

- The device has its own ceiling, `maxPerStageDescriptorSamplers` (the Vulkan minimum is 16): raising the capacity
  alone moves the refusal from the engine to the driver. To read on the Apple M6 and on the Intel GPU before choosing.
- The layered material (`multi-layer-splat-material`) binds texture ARRAYS, a few bindings for 16 layers: it does not
  need a larger layout, and must not be the reason to raise it.
- `computeHash()` takes the same `StaticVector` of 16 by type: the capacity is written in two places of the header.

## References

- `src/Vulkan/DescriptorSetLayout.{hpp,cpp}` (`declare()`, `m_setLayoutBindings`), base `StaticVector::emplace_back()`.
- `src/Graphics/Material/StandardResource.{hpp,cpp}` (`MaxTextureBindings`, `m_textureBindings`,
  `declareDescriptorSetLayout()`, `createTextureComponents()`).
- Graphics doc `61-the-family-level-of-the-materials.md` § Known gaps; `docs/todo/multi-layer-splat-material.md`.
