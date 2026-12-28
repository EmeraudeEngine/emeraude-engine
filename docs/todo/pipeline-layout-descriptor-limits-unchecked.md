---
id: pipeline-layout-descriptor-limits-unchecked
title: The descriptors of a whole pipeline are never compared with the device's limits
status: open
priority: high
scope: Vulkan/PipelineLayout, Vulkan/LayoutManager, Graphics/Material
opened: 2026-12-28
tags: [vulkan, materials, robustness, device-limits, latent]
---

# The descriptors of a whole pipeline are never compared with the device's limits

## Why

A device bounds the descriptors a PIPELINE LAYOUT holds, for one stage and in all (`maxPerStageDescriptorSamplers`,
`maxPerStageDescriptorSampledImages`, `maxPerStageResources`, the `maxDescriptorSet…` ones). Since 2026-12-28 a
material whose set ALONE exceeds one is refused at its creation, with the name of the limit
(`Vulkan::DescriptorSetLayout::exceededDeviceLimit()`, vulkan doc `28-descriptor-set-layout-capacity-and-device-limits.md`).
The sum over the sets of a pipeline is judged by nobody: such a pipeline layout is handed to the driver, which Vulkan
does not allow (undefined behaviour without the validation layer).

- Measured: the fragment shader of the spot light pass declares 3 samplers outside the material's set. On a V3D 7.1
  (16 sampled images for one stage) a material holds 13 textures at most; the check of the set alone accepts 16.
- Limits read: RTX 3070 Ti and RTX 3500 Ada 1 048 576; Intel (Windows) 64 samplers and 200 sampled images for one
  stage; V3D 7.1 24 and 16. The fullest store material binds about eight textures: latent on every device the engine
  runs on today, reachable by an imported asset on a small one.
- Unreal Engine 5 and Unity refuse at the compilation of the material's shader, that is per program (from memory).

## What remains

1. **Decided by the owner on 2026-12-28** ("Création du pipeline layout"): the refusal sits at the creation of a
   pipeline layout — the sum of its sets which are not update-after-bind, per stage and in all, refused with the
   name of the limit; the program is then "not generated, not tried again" and the instance is not drawn in that
   render target (the path of a shader which does not compile). It is where Vulkan counts. Not kept: the check of
   every set alone moved down into `Vulkan::LayoutManager` (the post-process input layouts stay unjudged alone; the
   sum covers them once they are in a pipeline), and leaving the sum to the validation layer.
2. The colour attachments count for the fragment stage in `maxPerStageResources`: the pipeline layout does not know
   them, the graphics pipeline does.
3. Proof: the probe of doc 28 (the limits of a small device forced for one build), a material which fits alone and
   not with the engine's sets: refused with a trace, 0 `VUID-`, no abort.
4. Read the limits of the Apple M6 (no `vulkaninfo` there: the engine's own Vulkan information tool).

## References

- `src/Vulkan/PipelineLayout.{hpp,cpp}`, `src/Vulkan/LayoutManager.cpp`, `src/Vulkan/DescriptorSetLayout.cpp`
  (`exceededDeviceLimit()`), `src/Graphics/Material/Abstract.cpp` (`createDescriptorSetLayout()`).
- Runs `2026-12-28-rtx-3070-ti-descriptor-set-layout-17th-binding-reproduction`,
  `2026-12-28-rtx-3070-ti-descriptor-set-layout-capacity-and-device-refusal`.
