---
id: material-sampler-budget-on-small-devices
title: On a device of 16 samplers a material of 14 to 16 textures is refused by a light pass, and still casts its shadow
status: open
priority: high
scope: Graphics/Material, Saphir, Vulkan/PipelineLayout, Graphics/RenderableInstance
opened: 2026-12-28
needs: [macos]
tags: [vulkan, materials, device-limits, moltenvk, samplers]
---

# On a device of 16 samplers a material of 14 to 16 textures is refused by a light pass, and still casts its shadow

## Why

The Apple M6 (MoltenVK 1.4.2) accepts 16 samplers for one stage, outside the update-after-bind sets. A standard material
brings one combined image sampler per distinct texture, and a light pass adds its own (1 for the directional light, 3
for the spot light, counted in the generated GLSL). Measured there on 2026-12-28: 13, 14 and 15 textures are drawn in
`light-and-shadow-debug`; 16 pass the material's own check and are refused by the directional light pass; 19 are
refused at the creation of the material. Since the same day the refusal is the engine's (the pipeline layout, with the
name of the limit) and no longer a `VUID-VkPipelineLayoutCreateInfo-descriptorType-03016`.

Two things stay below what a user expects:

1. **The instance is refused pass by pass**: the shadow pass has no material texture and still draws it. Seen: no
   crate, its shadow on the ground.
2. **The ceiling itself**: Unreal Engine 5 and Unity pass 16 samplers by sharing a few samplers between many textures
   (from memory). Here every texture brings its own sampler, so the 256 sampled images the M6 accepts are out of reach.
   No store material is concerned today (the fullest binds about eight textures); an imported asset can be.

## What remains (the owner decides each)

- Whether an instance refused by one pass is withdrawn from every pass (and where: the renderable instance, the
  material at its creation with the worst pass counted).
- Whether the materials' textures leave the combined form for separate images and a few shared samplers (the reach:
  the generated GLSL of every material, the descriptor writes, the packing), or go through the bindless table.
- The colour attachments in `maxPerStageResources` (vulkan doc 28 § Known gaps).
- Run this head on the Apple M6: the refusal of the pipeline layout was produced by a probe only.

## References

- Vulkan doc `28-descriptor-set-layout-capacity-and-device-limits.md`; runs
  `2026-12-28-multi-descriptor-set-layout-capacity-validation`,
  `2026-12-28-rtx-3070-ti-pipeline-descriptor-sum-and-transmission-texture`.
