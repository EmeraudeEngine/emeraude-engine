## 9. Shadow Mapping & Color Projection Global Control

The `Renderer` provides a global shadow mapping enable/disable via `isShadowMapsEnabled()`.

**Setting key:** `GraphicsShadowMappingEnabledKey` (`Core/Graphics/ShadowMapping/Enabled`), the value at launch.

**Live, for the run** (2026-12-24, the setting is never written):

| Command | What it does |
|---|---|
| `Core.RendererService.setShadowMapsEnabled(0\|1)` | the shadow maps of every light: off, none is rendered nor sampled and every light lights without shadow; the ray-traced shadows are not concerned |
| `Core.RendererService.setRenderToTexturesEnabled(0\|1)` | the renders to textures (probes, screens): off, each one keeps its last picture |
| `Core.RendererService.getStatus()` | says whether each one is on |

They replace the shortcut Shift+R of `Core`, a debug one of 2025 which switched the two together, in no help page, and which the
scene editor uses for its rotation gizmo: one press did both. In Unreal the counterpart is a console command too (`ShowFlag.DynamicShadows`).

**Known gap** (2026-12-28, read in the code): off, the light shafts (`VolumetricScattering`), the clouds (`VolumetricMedia`) and the water (`WaterVolume`) still sample the sun's shadow map: they ask whether it is
ready (`isReadyForRendering()`), not whether the switch is on (`Renderer::isShadowMapsEnabled()`). They read the last map drawn, or one never drawn when the setting is off at launch. Looked at on `forest`, off by the
console then off at launch: nothing to see, 0 `VUID-` with the layer loaded. Not tried: a scene of strong light shafts, the water, a camera which moves after the switch.

**Integration with Scene:**
The Scene checks this setting when selecting `RenderPassType` for each light. The pass type is selected from a 4-branch matrix:

| Shadow | Color Projection | Pass Type (example: Spot) |
|--------|-------------------|---------------------------|
| No | No | `SpotLightPass` (0 samplers) |
| Yes | No | `SpotLightPassShadowMap` (1 sampler) |
| No | Yes | `SpotLightPassColorMap` (1 sampler) |
| Yes | Yes | `SpotLightPassFull` (2 samplers) |

Each pass type generates a **distinct shader program**. When a feature is inactive, its sampling code is not generated — no dummy texture samples, no wasted GPU cycles.

**Descriptor set architecture:** Each light creates a 2-binding descriptor set (UBO + shadow sampler) when shadow mapping is active, or uses the shared UBO-only descriptor set otherwise. Color projection is handled via the global `BindlessTextureManager` — the light UBO carries a bindless index, and the shader samples from the bindless texture array. See: Section 6 → Color Projection via Bindless.

**Why global control matters:**
Without the global check, disabling shadow mapping via settings caused Vulkan validation errors because shadow map images remained in `VK_IMAGE_LAYOUT_UNDEFINED` but descriptor sets still tried to bind them.

**Code references:**
- `Renderer.hpp:isShadowMapsEnabled()` - Global accessor
- `Scenes/Scene.rendering.cpp:renderLightedSelection()` - 4-branch pass type selection
- `Graphics/Types.hpp:RenderPassType` - 16-value combinatorial enum
- `Graphics/Types.hpp:renderPassUsesColorProjection()` - Color projection helper
- `SettingKeys.hpp:GraphicsShadowMappingEnabledKey` - Setting key

See [`docs/shadow-mapping.md`](../../shadow-mapping.md) for complete shadow mapping and color projection architecture.
