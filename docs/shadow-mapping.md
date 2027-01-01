# Shadow Mapping System

This document details the shadow mapping architecture in Emeraude Engine, including PCF soft shadows, global controls, and per-light configuration.

## Overview

The engine supports shadow mapping for all three light types:
- **Directional lights**: 2D shadow maps (standard or Cascaded Shadow Maps)
- **Spot lights**: 2D shadow maps
- **Point lights**: Cubic shadow maps (6-face cubemap)

## Global Shadow Mapping Control

Shadow mapping can be globally enabled/disabled via the settings system.

**Setting key:** `GraphicsShadowMappingEnabledKey` (`Core/Graphics/ShadowMapping/Enabled`)

| Value | Behavior |
|-------|----------|
| `true` (default) | Shadow maps rendered, shadow-enabled passes used |
| `false` | Shadow maps skipped, base pass types used (no shadow sampling) |

### Implementation Details

When the global setting is disabled:

1. **Shadow map rendering skipped**: `Scene::renderShadowMaps()` checks `Renderer::isShadowMapsEnabled()` and returns early
2. **Base pass types forced**: `Scene::renderLightedSelection()` selects base or `*ColorMap` pass types (no shadow sampling)
3. **Shadow samplers unused**: Descriptor sets still contain dummy shadow textures at binding 1, but the shader never samples them

**Code references:**
- `Scenes/Scene.rendering.cpp`, `Scene::renderLightedSelection()` - the switch read, then the pass of each light
- `Graphics/Renderer.hpp`, `Renderer::isShadowMapsEnabled()` / `enableShadowMaps()` - the switch itself

**Live**: `Core.RendererService.setShadowMapsEnabled(0|1)` for the run; the setting gives the value at launch and is never written.
See [`subsystems/graphics/09-9-shadow-mapping-color-projection-global-control.md`](subsystems/graphics/09-9-shadow-mapping-color-projection-global-control.md).

### Why Global Control Matters

Without the global check, disabling shadow mapping via settings caused Vulkan validation errors:

```
VK_IMAGE_LAYOUT_UNDEFINED (0) but expected VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL
```

**Root cause:** Shadow maps are created but never rendered (layout stays UNDEFINED). However, lighting passes still attempted to bind shadow-enabled descriptor sets containing these images.

**Solution:** The rendering code now checks the global setting and selects base pass types (e.g., `SpotLightPass` or `SpotLightPassColorMap`) when shadows are disabled, which generate shaders without shadow sampling code.

## PCF Soft Shadows

Percentage-Closer Filtering (PCF) provides soft shadow edges by sampling multiple points in the shadow map.

### PCF Methods

The engine supports four PCF methods, configured via `GraphicsShadowMappingPCFMethodKey`:

| Setting Value | Internal Method | Description | Sample Pattern |
|---------------|-----------------|-------------|----------------|
| `"Performance"` | Grid | Max FPS, basic quality | Square pattern, (2n+1)² samples |
| `"Balanced"` | VogelDisk | Recommended sweet spot | Circular, evenly distributed |
| `"Quality"` | PoissonDisk | Better visuals | Circular, random-looking distribution |
| `"Ultra"` | OptimizedGather | Best quality, optimized | Uses `textureGather` for efficiency |

**Default:** `"Balanced"` (VogelDisk - best quality/performance balance)

### PCF Radius Per Light Type

Each light type has different default PCF radius values:

| Light Type | Default Radius | Reason |
|------------|----------------|--------|
| Directional | 1.0 | Large coverage, subtle softness |
| Spot | 4.0 | Medium coverage, visible softness |
| Point | Auto (*100) | Depth-based contact hardening |

**Point light auto-calculation:**
```cpp
m_PCFRadius = (1.0F / static_cast<float>(resolution)) * 100.0F;
```

This creates a "contact hardening" effect where shadows are sharper near contact points and softer further away.

### Per-Vertex Lighting (Low Quality) Shadow Constraint

> [!WARNING]
> **GLSL shader inputs are READ-ONLY!**

This trap belonged to the per-vertex (Gouraud) lighting mode, DELETED in Aug 2026 along with the
whole Blinn-Phong machinery: `diffuseFactor` and `specularFactor` were computed in the vertex
shader and arrived as read-only interface-block members. The rule is kept because it applies to
ANY value a generator receives as a shader input — the fragment shader must copy before it
modifies:

```glsl
// Create local copies of read-only shader inputs
float diffuseFactor = svLight.diffuseFactor;
float specularFactor = svLight.specularFactor;

// Now safe to apply shadow factor
diffuseFactor *= shadowFactor;
specularFactor *= shadowFactor;
```

**Historical code reference** (file deleted): `Saphir/LightGenerator.PerVertex.cpp:generateGouraudFragmentShader()`

### PCF Code Generation

Shadow map filtering code is generated in `LightGenerator.ShadowMap.cpp`:

| Function | Purpose |
|----------|---------|
| `generate2DShadowMapCode()` | Non-PCF 2D shadow sampling |
| `generate2DShadowMapPCFCode()` | PCF-enabled 2D shadows |
| `generate3DShadowMapCode()` | Non-PCF cubemap shadow sampling |
| `generate3DShadowMapPCFCode()` | PCF-enabled cubemap shadows |
| `generateCSMShadowMapCode()` | Cascaded Shadow Maps |

**Code references:**
- `Saphir/LightGenerator.ShadowMap.cpp` - All shadow map code generation
- `Saphir/LightGenerator.hpp:PCFMethod` - PCF method enum

### Outside the map is LIT, and that is enforced in the GENERATED CODE

A directional light is a light at infinity: its 2D map covers a finite box, and a fragment outside
that box is not "in shadow", it is **unknown** — the only defensible answer for a sun is **lit**.
`insideShadowVolumeCondition()` guards the lookup on **all three axes** (`x`, `y` and `z` against
`w`, projectively), and `shadowFactor` keeps its `1.0` initial value when the test fails.

> [!CAUTION]
> Only **Z** was guarded until Aug 2026. Lateral overflow fell through to the sampler's address
> mode — and through the `"ShadowMap"` cache-key collision (see `src/Graphics/AGENTS.md`), that mode
> was `CLAMP_TO_EDGE`, not the `CLAMP_TO_BORDER` the shadow map explicitly requested. The edge texel
> ring therefore shadowed the entire exterior: on `reflexion-debug` (coverage 60 ⇒ a 120×120 m box,
> on a 200×200 m floor) the floor went black past the coverage limit. **Both** halves are needed and
> neither is redundant: the border mode absorbs the PCF taps that stray across the edge (a hard
> guard alone would stair-step at the limit), while the guard makes the semantic independent of
> whatever addressing the sampler cache hands out.

The same code path serves **spot** lights and is correct for them too: outside its cone a spot
already has a zero cone factor, so answering "lit" outside the map adds no light anywhere.

Structural limit, not a bug: past the coverage box there is simply **no shadow information**, so
distant casters cast nothing. The classic map's box is anchored on the **world origin** and never
follows the camera — enlarging `coverageSize` trades texel density for reach. That is what CSM
exists to solve.

## Alpha-Tested Shadows — the shadow pass must honour the opacity mask

The shadow pass renders depth only, so it is tempting to skip texture sampling entirely.
Doing that makes alpha-cut geometry cast the shadow of its **QUAD**: the palm trees of
`basic-scenery` used to drop hard rectangular blocks on the ground instead of leaf shadows.

`Generator::ShadowCasting` therefore generates a discard in the shadow fragment shader when
`needsAlphaTest` is set, delegating to `Material::Interface::generateShadowAlphaTestCode()` so
each material type samples its own opacity source. Any new material type that supports an
opacity mask MUST implement it, otherwise its cut-outs silently cast solid shadows again.

`StandardResource::requiresAlphaTestedShadows()` requires an alpha source texture, then returns
`true` for `MaterialFlagBits::AlphaTestEnabled` **as well as** for `BlendingMode::Normal`.

> [!CAUTION]
> Until Aug 2026 this text described `BasicResource` — the unlit material, **removed** by the
> material merge (`a1619516`) — and it never matched `StandardResource`, which has always gated on
> the flag ALONE. That gap was not cosmetic: a material manifest declaring an `"Opacity"` texture
> routes through `setOpacityComponent()`, which arms `BlendingMode::Normal` and NOT
> `AlphaTestEnabled`, **and there is no JSON key to request a cutout** (`getBlendingModeFromJSON()`
> accepts Normal/Add/Multiply/Screen/None only). Every JSON-authored foliage therefore cast the
> shadow of its QUAD. Measured on `reflexion-debug`: the palm dropped a solid blob, and now casts
> its fronds. The threshold needed no change — the material UBO already ships
> `DefaultAlphaThreshold` = 0.5 whether or not alpha testing was ever enabled.

Genuinely **translucent** surfaces are the deliberate trade-off: a depth-only map stores no partial
occlusion, so a window at a uniform alpha 0.3 now casts NOTHING instead of a solid block. Both are
wrong; nothing is far less conspicuous than an opaque shadow under glass. Coloured or stochastic
shadow maps are the real answer, not a different cutoff here.

Expect **hard, ragged shadow edges**: the cutout is binary, so the texture's antialiased border
texels (8.7 % of the palm's mask) collapse to all-or-nothing at the map's texel scale. PCF softens
them and is off by default.

The shadow discard uses the **same cutoff** as the colour pass, so the two agree by construction (the
third path, `GPURTMaterialData::alphaCutoff`, agrees too). History: the cutoff was a fixed 0.5 until
2026-10-05; it is now a value of the material's block (the `AlphaThreshold` key,
[`material-json-format.md`](material-json-format.md)), compared against the uniform in the three paths —
the flag's contract is in
[`05-5-material-ubo-system.md`](subsystems/graphics/05-5-material-ubo-system.md) § *Alpha Test — the Binary Cutout
Contract*.

**Code reference:** `Saphir/Generator/ShadowCasting.cpp` (fragment shader generation),
`Graphics/Material/StandardResource.cpp:requiresAlphaTestedShadows()`.

### The shadow of an ANIMATED cutout follows its frame (2026-12-24)

A flipbook's opacity is a layer of a texture array: the shadow discard samples it at `vec3(uv, frameIndex)`, the frame
the colour pass shows (one animation time per render state, `renderable-instance-system.md` § Texture Animation). The
depth-only pass gets both halves like any other pass: the vertex stage builds the coordinates
(`AbstractVertexStage::synthesizeVertexTextureCoordinates()`) and the instance pushes the frame index after its matrix,
in the three kinds of shadow map (`Unique::pushMatricesForShadowCasting()`, `Multiple::pushFrameIndexAlone()` for an
instanced cubemap). ⚠️ Until that day an animated cutout on a geometry with 2D UVs had no shadow program at all and
cast nothing (`caution-points.md` § *Saphir — 3D primary texture coordinates are the vertex stage's rule, in every
pass*); only the sprites cast one, through 120 baked quads.

### The shadow of a cutout that reads the view or the world space (2026-12-24)

A material written in a file ([graphics topic 46](subsystems/graphics/46-materials-written-in-a-file.md)) cuts its
shadow with the same `surface()` as its picture, which may read the time, the world position or the world normal. The
depth-only program of a **classic 2D** map had neither: no view set, and a push block holding the
model-view-projection matrix already multiplied. A cubemap and a cascaded map push the model matrix and bind their
view block; nothing changed for them.

| The material answers | `Generator::ShadowCasting` then |
|---|---|
| `Interface::shadowPassReadsView()` (the time) | enables `SetType::PerView` in the classic 2D program: the fragment stage reads `animationTime` in the view block |
| `Interface::shadowPassReadsWorldSpace()` (`WorldPosition`, `WorldNormal`) | enables it too, and `AbstractVertexStage::enableViewProjectionFromViewBlock()`: the program pushes the **model matrix alone** and multiplies it by `viewProjectionMatrix`, the last member of the 2D view block |

- **`viewProjectionMatrix`** (`ViewMatrices2DUBO::ViewProjectionMatrixOffset`, byte 288 since 2026-12-29, after `smokeShadow`,
  `airGrid`, `seaLevel` and the five vec4 of `seaWaves`: graphics docs 52, 58 and 63; byte 192 from 2026-12-27): the view's unjittered projection × its regular view, written at each upload by `ViewMatrices2DUBO::updateVideoMemory()`. The 2D
  view block grew by 64 bytes for it (352 today); every 2D view has it (a camera's too: the selection depth pass draws through the main view
  with this generator). Unreal's shadow depth pass of a *Masked* material and Unity's `ShadowCaster` pass give the
  world position the same way.
- **Only the programs that ask change** (owner, 2026-12-24): `ShadowCasting::readsViewProjectionFromViewBlock()` is
  true for a unique instance on the pushed-matrix path — never an instanced renderable (an instanced MESH has its model
  matrix as a vertex attribute, the world space already worked; an instanced SPRITE computes its own from its position
  and its scaling, since 2026-12-27: graphics doc 57), a
  pulled-vertex geometry (the instance-transforms entry), a
  mesh-shading surface nor the infinity view (the block holds the regular view). `Unique::pushMatricesForShadowCasting()`
  follows the program (`PushConstantContext::useViewBlockViewProjection`).
- ⚠️ **The instance-transforms table is not an answer here**: it is staged in `Scene::prepareRender()`, after the
  shadow maps are drawn. A depth pass that reads a model matrix there reads the previous frame's.
- **A material that displaces its vertices** (`Interface::displacesVertices()`, the `displace()` of a material written
  in a file) takes the same form in a classic 2D map, whatever its cutout: its depth program binds the view set (the
  time), the material's set (its block and textures, read by the vertex stage) and pushes the model matrix alone
  (`ShadowCasting::materialDisplacesVertices()`); in a cubemap and a cascaded map it only adds the material's set. The
  program key then holds the set's layout and `codegenIdentity()`. Never for a mesh-shading surface, a pulled-vertex
  geometry nor the infinity view: their shadow stays the one of the geometry.
- Not kept (owner, 2026-12-24): the same form for every 2D depth program (one more set bound per draw, every spot
  shadow and the selection outline to validate again); the model-view-projection matrix plus the model matrix's three
  rows in the push block (116 of the 128 guaranteed bytes: a heightfield no longer fits); a refusal at the load.
- Verified (Linux, RTX 3070 Ti, 0 `VUID-`): topic 46 § Verified, part 3. Before, the classic 2D program of such a
  material failed to compile (`'modelMatrix' : no such field in structure 'pcMatrices'`) and the object cast no
  shadow in the spot's map.

### The shadow of a flat card that stands for a volume (2026-12-25)

An octahedral imposter writes its own depth in the shadow pass (`Material::Interface::shadowReliefExpression()`) and looks its shadow up from its
relief (`LightGenerator::declareSurfaceRelief()`): two flat cards that cross would cut every tree along a straight line. Mechanism, cost and
what was tried: graphics topic [24-15e](subsystems/graphics/24-15e-octahedral-imposters-the-last-rung-of-a-tree.md) § *The shadow of an imposter*.

## Cascaded Shadow Maps (CSM) — STATUS: WORKING, NOT YET POLISHED (Aug 2026)

> [!IMPORTANT]
> **A CSM light lights and casts.** Verified on `reflexion-debug` with the exposure pinned: the palm
> casts, and the four witness cubes at (±75, ±75) — 106 m from the centre, far outside any classic
> map's box — cast too. Four independent defects had to fall for that, and NONE of them was the
> cause recorded for months as defect #4:
>
> | | Defect | Fix |
> |---|---|---|
> | 4a | `updateCascades()` filled the light's block (`m_CSMBuffer` then) every frame but **never called `requestVideoMemoryUpdate()`**, and `AbstractLightEmitter::updateVideoMemory()` uploads nothing without that flag | The only upload ever performed was the one from `createOnHardware()`, when the buffer is **all zeros** — black colour, zero intensity, null matrices. Hence "no light at all", permanently, for a static light. Ground mean 16.2 vs 73.7 classic; 69.8 after | **FIXED** `c7eef938` |
> | 4b | `computeCascadeProjection()` passed `minZ - margin` / `maxZ + margin` as the ortho near/far, but those are **view-space z coordinates** while `orthographicProjection()` expects positive **distances** | Cascade depth outside [0,1]: casters clipped out of the map, and the `projCoords.z` guard failing at sampling time, leaving `shadowFactor = 1.0`. No shadow, ever — independently of 4a | **FIXED** `8c6417f0` — `near = -maxZ - margin`, `far = -minZ + margin`. ⚠️ `frustumCenter` is still computed and never used: the light camera sits at the world origin, contrary to its own comment |
| 4c | The shadow-pass `distance > viewDistance` culling measured from the light ENTITY while the cascades are fitted to the MAIN CAMERA | On `reflexion-debug` the sun sits 999 m away against a 500 m viewDistance, so EVERY caster was rejected and the map rendered empty. The frustum half of the same condition was already skipped for CSM; the distance half was not | **FIXED** `882e5f29` — the perf half is done since 2026-09-24: each cascade culls its casters by RECEIVERS (§ *One pass per cascade*) |
| 4d | `cascadeScale` (the light's `csmScale`) was unreachable from `BackgroundLightingOptions`, pinning coverage to the whole camera frustum | Shadows present in the map, **sub-texel on screen** — reads as "still broken" once 4a-4c are fixed. Cost this investigation two wrong conclusions | **FIXED** `864e6582` — covered depth = viewDistance / cascadeScale; pick it from the scene |
> | 4c | The shadow-pass `distance > viewDistance` culling measured from the light ENTITY (999 m away) against a camera-derived 500 m, so EVERY caster was rejected and the map rendered empty. The frustum half was already skipped for CSM; the distance half was not | `882e5f29` |
> | 4d | `cascadeScale` was unreachable from the sky derivation, pinning the coverage to the whole camera frustum — shadows present in the map, sub-texel on screen | `864e6582` |
>
> ⚠️ The original defect #4 blamed an early return on a null shadow map. That was never it (with
> `shadowMapResolution > 0` the map exists and the function completes). **Do not act on the old
> text**; it is preserved below only as a record of the wrong lead.
>
> ⚠️ **`cascadeScale` is not optional in practice.** Covered depth = camera view distance /
> cascadeScale, split across at most 4 cascades. Leaving it at 1 makes a working CSM look broken.
> Pick it from the scene: `reflexion-debug` uses 4 (500 m → 125 m of coverage for action inside
> 106 m).
>
> ✅ **Texel snapping and a rotation-invariant fit landed Aug 2026** — see § *Cascade fit stability*
> below. Inter-cascade blending (§ *B3*) and the per-cascade depth bias (§ *the knob that did
> nothing*) have since landed too. **The polish pass now owes exactly ONE thing: a single source of
> truth for the light-space transform** — re-verified against the code 2026-09-08, it is the only
> item of the CSM rework still open. ⚠️ It is computed at **FOUR** sites, not three as this line
> claimed until Aug 2026: `DirectionalLight::updateLightSpaceMatrix()`, `DirectionalLight::move()`,
> `ViewMatrices2DUBO::updateOrthographicViewProperties()` **and `DirectionalLight::createOnHardware()`**,
> which open-codes the same frame recipe a second time with a *different* coverage fallback
> (`m_coverageSize > 0.0F ? m_coverageSize : getDistanceOrFar() * 0.5F`). Latent on top of that:
> `updateLightSpaceMatrix()` hard-codes `-m_coverageSize, m_coverageSize` while
> `ViewMatrices2DUBO` computes `halfSide = (far * 0.5F) * getAspectRatio()` — the two agree **iff the
> map is square**, which every map is today. A non-square shadow map would silently misregister.
>
> `Toolkit::generateDirectionalLight` selects CSM purely by ARGUMENT COUNT — `(name, colour, lux,
> 2048, 4, 0.5F)` is CSM, `(name, colour, lux, 2048, 140.0F)` is the classic map. The two are
> easy to confuse and the failure is silent. A resolution of 0 means the same thing for both since 2026-12-24: no shadow map, and
> the light lights without shadow.

### One uniform block for every directional light (2026-12-24)

`LightGenerator::getUniformBlock(LightType::Directional)` declares ONE layout in every directional pass, and
`DirectionalLight::m_buffer` is the one buffer behind it (148 floats, 592 bytes; the offsets are listed in `DirectionalLight.hpp`):

| Floats | Content |
|---|---|
| 0-10 | colour, direction, intensity, colour-projection index and boost |
| 12-27 | the light-space matrix: the classic shadow map and the colour projection |
| 28-30 | PCF radius, shadow bias, cascade count (0 without cascades) |
| 32-48 | the clouds' shadow: matrix and slot |
| 52-79 | the sea's light |
| 80-147 | the four cascade matrices, then the split distances |

**Why one.** A cascaded light had a block of its own, written whatever the pass that read it. The pass WITHOUT shadow
(`DirectionalLightPass`) declares the classic members, so it read the colour, the direction and the intensity of a cascaded sun in the
matrix of its first cascade. The descriptor was valid: no `VUID-`, no message, and a sun that lit nothing. Every road to that pass was
concerned: the shadow maps switched off, a light of resolution 0, `enableShadowCasting(false)`, an instance with
`disableShadowReceiving()`, a colour projection. A variant of the cascaded pass without shadow was the other way: one more program for
each material, and two writers left. The cost: an element of the shared buffer goes from 528 to 592 bytes for each frame in flight,
and a classic light uploads 272 bytes more when it changes.

**What keeps the two sides together**: a `static_assert` between `BufferSize` and `MaxUniformBlockElementCount`, and
`LightSet::initialize()`, which refuses to build the light set when the block the shaders declare has not the size the lights write.

**Measured** ([run](rundb/2026-12-24-rtx-3070-ti-directional-light-one-uniform-block.md), 2026-12-24, RTX 3070 Ti, screen-space lane, exposure pinned at sunny-16, `bypassSceneEffects(1)`, 0 `VUID-`; mean
luminance of the lower half of the frame, / 255; `off` = the shadow maps):

| Scene | Sun | Before, sun on / off | After, sun on / off |
|---|---|---|---|
| `terrain` (frozen noon, no forest, no clouds, no sea) | cascaded, shadow maps on | 66.9 / 10.2 | 66.9 / 10.2 |
| | cascaded, off | **10.2** / 10.2 | 74.0 / 10.2 |
| | classic, off | 74.0 / 10.2 | 74.0 / 10.2 |
| `light-and-shadow-debug` | cascaded, off | **67.0** / 67.0 | 177.8 / 67.0 |
| | cascaded, off, with a colour projection texture | **34.5** / 34.5 | 169.8 / 34.5 |
| | cascaded, resolution 0 (a build of the demo changed for the test) | dark, item of 2026-09-08 | 177.3 / 64.8 |
| | cascaded, `enableShadowCasting(false)` while it runs (same) | not run | 177.3 / 64.8 |
| `water-world`, from under water, the seabed at 3.4 m (the light term of the sea on) | cascaded, shadow maps on | 97.1 to 98.3 / 4.3 | 96.6 to 97.7 / 4.3 |
| | cascaded, off | **2.4** / 2.4 | 104.5 to 108.0 / 2.4 |

- `terrain` without shadow maps: the cascaded sun and the classic one give the same means to the hundredth, over the frame (67.11) and over its
  lower half (73.97).
- The shadow maps switched off, then on again: the picture of before (no pixel further than 24 levels on `terrain`, 0.014 % on
  `light-and-shadow-debug`, the noise of two captures). Launched with the setting off, then switched on: the picture with shadows.
- Resolution 0 and `enableShadowCasting(false)` give the same means, over the whole frame (95.75) and over its lower half: a light with
  no map and a light which stops casting are the same light.
- `water-world`: the waves move, hence three captures a state. With `setSeaLight(0)` (the seabed lit as in the air, nothing moves on it):
  128.9 before and after with the shadow maps, 139.6 without them after the fix (the view is not quite the same with and without them:
  compare before with after).
- The ray-traced lane ([run](rundb/2026-12-24-rtx-3070-ti-directional-light-ray-traced-lane.md), same card): `light-and-shadow-debug` gives
  the same means to the hundredth (169.76 / 64.76 with the shadow maps, 177.82 / 67.01 without; **67.01** / 67.01 before). `water-world`
  without shadow maps, its effects active: 62.4 to 65.2 / 6.9 before (the volume lit, the seabed dark), 82.5 to 85.8 / 6.9 after.
- macOS, Apple M6, MoltenVK 1.4.2 ([run](rundb/2026-12-24-apple-m6-directional-light-one-uniform-block-validation.md), 2026-12-24): the
  means of Linux within 0.3 level in every case (169.5 / 64.7 with the shadow maps, 177.6 / 66.9 without, `terrain` 73.9 / 10.2 cascaded
  and classic, largest pixel difference between the two 2 levels), 0 `VUID-`. The four `mat4` at the end of the block show no problem there.
  Windows (RTX 3500 Ada, MSVC): within 0.3 level of Linux too, 177.53 against 66.87 without the sun, the shadow maps off live or at
  launch, in Debug, and in the ray-traced lane with its effects running (166.13 against 63.20); 0 `VUID-`
  ([run](rundb/2026-12-24-rtx-3500-ada-directional-light-one-uniform-block-validation.md)). AMD: not run.

### What was broken, and what each defect cost

| # | Defect | Symptom | Status |
|---|---|---|---|
| 1 | `Scene::prepareRenderPassTypes()` never emitted `DirectionalLightPassCSM`, while `renderLightedSelection()` selects it as soon as `light->usesCSM()` | Program lookup missed at draw time → the whole directional pass was skipped. No diffuse, no specular, NO shadow. Only the ambient pass survived, so the scene looked flatly ambient-lit | **FIXED** |
| 2 | `generateCSMShadowMapCode()` emitted `ubView.viewMatrix`, which the 2D view block does not declare (the view matrix travels as a PUSH CONSTANT, vertex stage only) | The CSM fragment shader could not compile. `setBroken()` on the instance then removed the renderable from rendering entirely — a disappearing ground and a frozen animated material | **FIXED** — reads `svPositionViewSpace.z`, requested `ToNextStage` in all four light generators |
| 3 | `LightSet::initialize()` sized the shared directional UBO on the CLASSIC block (~120 B) while a CSM light always uploads the CSM block (324 B) | Cascade splits, cascade count, shadow bias and the light's own colour / direction / intensity were truncated away and never reached the GPU | **FIXED** — sized on `max(classic, CSM)`, then one block for both (2026-12-24) |
| 4 | ~~The CSM block's colour / direction / intensity are written **only** inside `DirectionalLight::updateCascades()`, which returns early when `m_shadowMap == nullptr`~~ **WRONG CAUSE — re-attributed Aug 2026 to 4a-4d** | Measured live after fixes 1-3: the ground still receives no sun from a CSM light. Switching the same scene to the classic constructor lights it correctly — an A/B on `water-world` with everything else unchanged | **CLOSED** — the symptom was real, the cause was not. Kept as a record of the wrong lead |
| 4a | `updateCascades()` fills the light's block (`m_CSMBuffer` then) every frame but **never calls `requestVideoMemoryUpdate()`**, and `AbstractLightEmitter::updateVideoMemory()` uploads nothing without that flag. The early return is NOT the cause: when `shadowMapResolution > 0` the map exists and the function runs to completion | The only upload ever performed is the one from `createOnHardware()`, at a point where `updateCascades()` has not run yet and that buffer is **all zeros** — black colour, zero intensity, null matrices. Hence "no light at all", permanently, for a STATIC light | **FIXED** `c7eef938` (pushed) — `updateCascades()` now ends on `requestVideoMemoryUpdate()`. The falsifiable prediction that isolated this cause from every other: a CSM light in **continuous motion** lit correctly even while a static one stayed black, because `move()` raises the flag every frame |
| 4b | `ViewMatricesCascadedUBO::computeCascadeProjection()` passes `minZ - margin` / `maxZ + margin` as the ortho near/far, but those are **view-space z coordinates** (negative in front of the camera) while `orthographicProjection()` expects positive **distances** | Cascade depth lands outside [0,1]: casters are clipped out of the map at render time, and at sampling time the `projCoords.z >= 0 && <= 1` guard fails, leaving `shadowFactor = 1.0`. No shadow, ever — independently of 4a | **FIXED** `8c6417f0` (pushed). The bounds were first corrected to `near = -maxZ - margin`, `far = -minZ + margin` (sign **and** order inverted); the rotation-invariant fit then superseded that by **anchoring the light camera on the snapped centre**, which makes the near plane trivially the camera and the range exactly `3 × radius`. `frustumCenter` is no longer dead — it is what the camera is anchored on |

### The CSM ⊕ colour-projection contract is now enforced in code

CSM and colour projection are mutually exclusive: the projection is addressed by the one light-space matrix of the classic
shadow map, and a cascaded light has none (it has no coverage; its position is resolved per cascade in the fragment shader).

- `prepareRenderPassTypes()` deliberately does NOT pre-generate `DirectionalLightPassFullCSM`.
- `renderLightedSelection()` ignores the colour projection texture of a cascaded light, its shadow drawn or not:
  `DirectionalLightPassCSM` with the shadow, `DirectionalLightPass` without it. Until 2026-12-24 the shadow maps switched off made it
  take `DirectionalLightPassColorMap`: another picture than with the shadows, addressed by a matrix which did not exist.
- `DirectionalLight::move()` computes no light-space matrix for a cascaded light: a coverage of 0 divides by zero.

Previously, asking for both produced a compile failure that broke the entire renderable instance.

### One pass per cascade, casters culled by RECEIVERS (Sep 2026)

Until 2026-09-24 the cascades were rendered in ONE multiview pass (`viewMask` = all cascades,
`gl_ViewIndex` selecting the matrix). A multiview pass broadcasts every draw to every view, so each
caster was rasterised into ALL the cascades. Measured on `terrain` (4 × 4096 px, forest, pinned pose,
validation ON, RTX 3070 Ti):

| | Shadow pass (GPU) | Casters drawn (sum of passes) |
|---|---|---|
| Classic map, 4096 px over ±2000 m | 15.1 ms | 8 431 instances, 74 M triangles |
| CSM, one multiview pass | 57.8 ms | the same, into each cascade |
| CSM, one pass per cascade, culled to the cascade VOLUME | **91.6 ms** | 32 882 instances, 291 M triangles |
| CSM, one pass per cascade, culled by RECEIVERS (shipped) | **34.7 ms** (12.0 / 15.7 / 6.4 / 0.7) | 7 024 instances, 84 M triangles |

**How it works now.**
- `ShadowMap< ViewMatricesCascadedUBO >` has no multiview: one single-layer framebuffer per cascade
  (`layerPassCount()` / `layerFramebuffer()`, virtual on `RenderTarget::Abstract`), all on one render
  pass, and `Renderer::renderShadowMaps()` loops over them.
- The cascade matrix still lives in the cascaded view UBO; the shader selects it with a `cascadeIndex`
  **push constant** (`PushConstant::Component::CascadeIndex`, after `frameIndex`, offset recorded on the
  `Program`), pushed by `RenderableInstance::Abstract::castShadows()` for every draw of the pass.
- `Scene::populateShadowCastingRenderList(…, cascadeIndex)` keeps a caster in cascade c only if (1) it
  touches the cascade's **caster volume** (`Frustum::shadowCasterVolume()`: the light frustum without its
  near plane, because the cast pass clamps depth) AND (2) its shadow can land on a **receiver** of the
  cascade: its box, swept along the light by `height × (1 + 1) / sin(elevation)`, must touch the slice of
  the main camera frustum whose fragments sample c — view depth in `[split(c-1) − band(c-1), split(c)]`,
  the band being the shader's cross-fade (`Core/Graphics/ShadowMapping/CascadeBlendRatio`, read by the
  scene with the same clamp). The last cascade has no far bound.
- A terrain (adaptive geometry) selects its nodes against the cascade's caster volume too (it used to
  get no volume at all under multiview — the whole grid in every cascade).
- The GPU profiler shows one nested `Cascade/<n>` line per cascade under `ShadowMap/<id>`.

⚠️⚠️ **Traps paid for.**
- **Culling by the cascade VOLUME does nothing.** A cascade is fitted with a bounding SPHERE (stable
  edges, § *Cascade fit stability*), so the volumes overlap massively: a tree 50 m from the camera sat in
  all four (3.9 cascades per caster). Only the receiver slices are disjoint.
- **At equal work, four passes cost ~1.6× one multiview pass** (91.6 vs 57.8 ms for the same triangles):
  splitting the pass only pays when the culling removes most of the work. Never split without the
  receiver test.
- **The cascades are GEOMETRY-bound, not fill-bound**: 2048 px instead of 4096 saved only 15 %
  (29.6 ms). The lever is fewer caster triangles, not a lower resolution — see below.

### Coarser shadow levels of detail — `setShadowLevelOfDetailBias()` (Sep 2026)

`RenderableInstance::Abstract::setShadowLevelOfDetailBias(n)` draws the instance's shadow `n` levels
coarser than the level the shadow pass selects, down to the coarsest level the renderable HOLDS
(`Renderable::Abstract::levelOfDetailCount()`, up to `Geometry::MaxLODLevels`, 8). 0 (the default) changes nothing.

**Levels kept for the shadow alone** — `setShadowOnlyLevelOfDetailCount(n)` (2026-12-25): the view goes through every level
a renderable holds since the [perceptual quality factor](subsystems/graphics/47-perceptual-quality-factor.md), but the `n`
coarsest of an instance that asks for it. `terrain`: 8 levels, 6 for the view, 2 for the shadow, because the crowns of the last
two are darker seen from above. Measured in one launch on the RTX 3070 Ti (Release, 2880×1620, from the ground): shadow triangles
15.2 M → 7.7 M, `ShadowMap/SunShadowMap` 9.0 → 6.7 ms, the real frame 49.7 → 47.5 ms (the `Frame` zone does not show it: the shadow
maps are outside).

**The level follows the VIEWER** (2026-12-25): it is the coarser of the level picked from the distance to the light (the former
rule, alone until then) and of the viewer's ladder, hardened by the motion of the camera; the bias comes on top.

Measured on `terrain` (trees grown with 6 levels, bias 2, same pose as above): shadow triangles
84 M → **21 M**, shadow pass 35.5 → **13.9 ms** (6.6 / 4.9 / 1.7 / 0.7) — below the 15.1 ms of the
blurry classic map it replaced. The cast shadow keeps its shape (the tree generator halves the leaves
per level and enlarges the survivors to keep the crown's coverage); it is slightly fuller, with fewer
light holes, than at the view's level 3.

⚠️ The shadow-list statistics now carry every level a geometry can hold: `getRenderStatistics()`
prints a level past 3 only when something was drawn with it.
- **The receiver sweep is BOUNDED** (`CascadeReceiverSlice::ReceiverDropAllowance` = 1 caster height below
  its base, sun elevation floored at ~3°): a caster on a ridge throwing a longer shadow into a deep valley
  drops out of the far cascades that would receive it. The scene visual components (a terrain floor) are
  never culled by it, so relief shadows stay whole.
- A classic 2D map culls with the caster volume too since that change: it used the full frustum, which
  dropped the casters standing between the light and its near plane that the depth clamp exists to keep.

### Resolution budget — CSM coverage comes from the CAMERA, not the scene

Cascade splits are derived from the main camera's near/far (`ViewMatricesCascadedUBO`, practical
split scheme), never from the scene bounding box. With the engine default `Core/Graphics/ViewDistance`
of 10000 m, 4 cascades and `lambda = 0.5`, cascade 0 alone spans **~1250 m**, so its light-space box
covers kilometres and 2048 px resolves about **1.2 m per texel** — every shadow detail below a metre
is sub-texel and simply cannot appear, even with a fully working CSM.

Two knobs: `csmScale` on the light (16-32 concentrates the cascades near the camera, shadows stop
beyond ~1/scale of the far plane), and `Camera::setDistance()` — which reaches the render target
through `updateAllVideoDeviceProperties()` and is what `Scene::updateCSMCascades()` reads. A single map (the
classic constructor) has an explicit half-extent in world units: its texel is the same wherever the camera looks. It suits
a small world only when that texel is small against the lowest caster (next section).

### What a single map cannot draw: a caster lower than its bias (2027-01-01)

A caster is drawn `DepthBiasSlopeFactor` (3.5) texels of slope deeper than it is. On a flat ground, with the light at
`elevation`, a step casts a shadow only when it is higher than about

```
3.5 x texel x cos(elevation)        texel = 2 x coverage / resolution
```

Around that height the texel grid decides, point by point: soft blots crossed by parallel streaks on a low tile, and faint
marks at regular intervals beside a mark 4 mm thick on a flat floor. Nothing is wrong in the filter: the map has no more to say.

| The sun of the testbed's `animation-debug model=uneven-ground`, 29 degrees high | Texel | Lowest step | The tiles, steps of a few centimetres |
|---|---:|---:|---|
| one map, 2048, half-extent 50 m (before) | 4.9 cm | 15 cm | blots and streaks, marks on the flat floor |
| one map, 2048, half-extent 12 m | 1.2 cm | 3.6 cm | whole shadows, scalloped edges, no mark |
| one map, 8192, half-extent 50 m | 1.2 cm | 3.6 cm | the same |
| four cascades, 2048, over the first 50 m (lambda 0.8) | finer near the camera | | whole shadows, soft regular edges, no mark |

- **A sun over a scene with low relief takes cascades** (owner decision, 2027-01-01, for the testbed's four control demos), as Unreal
  Engine 5 and Unity HDRP do for theirs. Cost, RTX 3070 Ti at 1280 x 720: the maps 0.03 -> 0.17 ms, the lighting +0.03 ms, 16 -> 64 MiB
  (run `2027-01-01-rtx-3070-ti-single-shadow-map-against-cascades`).
- **Known gaps.** The single map has neither the normal offset nor the texel snapping of the cascades: its edges stay scalloped along a slanted
  caster. And with the cascades, the edge of a few joints between two tiles keeps notches of one or two pixels (not investigated;
  the contact shadows are the suspect, the notches were fainter without them).

### Per-cascade depth bias (Aug 2026) — the knob that did nothing

⚠️⚠️ `shadowBias` was uploaded by `DirectionalLight` and `SpotLight`, declared in their uniform
blocks, and **read by nobody on either 2D path** — its only generated consumers were the point-light
cubemap ones. Setting it changed nothing at all, silently, for both the classic and the cascaded map.

It is now wired on the CSM path and means **world units — metres**. The rasterizer bias on the cast
pass cannot do this job: it is per-PIPELINE, and all cascades went through that one pipeline via
multiview, so it structurally could not vary per cascade — while cascades differ in texel size by more
than an order of magnitude. (Since 2026-09-24 each cascade is its own pass, so a dynamic depth bias per
pass would now be possible; nothing uses it.)

The per-cascade scale is **derived in the shader** rather than uploaded:

```glsl
const float cascadeInverseRadius = length(vec3(cascadeMatrix[0][0], cascadeMatrix[1][0], cascadeMatrix[2][0]));
projCoords.z -= ubLight.shadowBias * cascadeInverseRadius / 3.0;
```

After the bounding-sphere fit the orthographic X scale is exactly `1/radius` and the light view is a
rotation plus a translation, so `length(row0)` recovers `1/radius`; the depth range is `3 × radius`
by construction. That keeps the uniform block untouched — its layout is described by hand on both sides (the shaders' and the
light's) and a silent truncation has already shipped from editing one of them.

✅ **Two dead bias slots existed; one is live, the other is gone (Aug 2026).** The light-side
`ShadowBiasOffset` is wired. The view-side `ViewMatricesCascadedUBO::ShadowBiasOffset` — written
by nobody, read by nobody, exposed to shaders all the same — has been removed.

⚠️ **It cost nothing, and the note that said otherwise was wrong.** This file previously warned that
deleting it would shift every offset below it. It would not have: `shadowBias` was lane **.y of the
`cascadeProperties` vec4**, not a standalone member, so the following offsets never moved
(`WorldPositionOffset` sits at +8 either way). Verified rather than assumed — the frame comes back
bit-identical at a pinned pose and exposure (palm shadow band 69.244 → 69.244), which is also the
proof the slot really was dead. **Check whether a member is a vec4 LANE before pricing its removal.**

⚠️ Lanes .y/.z/.w of `cascadeProperties` are now RESERVED, and both hand-maintained descriptions of
that layout — the C++ offsets and `Saphir::Generator::Abstract`'s GLSL block — say so. Removing the
vec4 *itself* remains a different, genuinely offset-shifting change. And do not put a second bias
back here: two knobs on one quantity is how a compensation stack starts.

### Normal-offset — as wide as the filter needs (2026-12-27)

The position looked up in a cascade is pushed along the surface normal, toward the light, before it is projected:
`texelWorldSize × sin(angle between the normal and the light) × texels`. The texel size comes from the cascade matrix
(`2 / (resolution × length(row0))`): no uniform, no layout change. The world normal is synthesized only when the number of
texels is not 0.

**The number of texels follows the filter** (`Saphir::LightGenerator::cascadeNormalOffset()`):

```
texels = NormalOffsetScale + max(0, PCFSamples + 0.5 − Saphir::Generator::ShadowCasting::DepthBiasSlopeFactor)
```

- The filter of a cascade reads the map up to `PCFSamples` texels around the point, and half a texel more is the
  comparison's own. On a slope the map is that many slopes nearer to the light there. The bias the casters are drawn with
  covers 3.5 of them (`DepthBiasSlopeFactor`). What it does not cover is a surface in its own shadow, in thin stripes.
- An offset of one texel along the normal is worth one slope: sin(a)cos(a) of it goes along the light, sin²(a) across, which the
  slope turns into sin²(a)tan(a); the sum is tan(a).
- `PCFSamples` 4 (the high profile) asks for one texel, 8 for five; 2 (the default) or no filter asks for none.
- `Core/Graphics/ShadowMapping/NormalOffsetScale`, default 0, ADDS texels to it.
- Unreal Engine 5 (a slope-scaled bias per cascade) and Unity URP (Normal Bias, in shadow texels, enlarged with the soft filter)
  hold the same two margins.

**Measured** (RTX 3070 Ti, the picture with the shadow maps divided by the picture without them, linear):

| `reflexion-debug`, a flat open floor | near | far | horizon | under the sphere |
|---|---:|---:|---:|---:|
| `PCFSamples` 4, no offset (before) | 0.91 | 0.88 | 0.90 | 0.054 |
| `PCFSamples` 4, one texel | 1.00 | 0.99 | 1.00 | 0.055 |
| `PCFSamples` 8, five texels | 0.98 to 0.99 | 0.98 | 0.99 | 0.105 |

An open floor lost 9 to 12 % of its sun in every scene lit through cascades with this filter. On `terrain`, under a high sun, 555 000
pixels of the far slopes were darker by more than 4 levels than without shadow maps; 199 000 are left, real shadows.

- **What it costs**: 1.4 % of the pixels in firm shadow, along the edges, become fully lit; the shadow of an object thinner
  than the offset thins with it.
- ⚠️ **A cap by distance was tried and dropped**: at 2 ‰ of the distance the near floor kept 0.94, its stripes, and no contact shadow was
  better for it.
- ⚠️ **The slope weighting is what makes the offset survivable.** sin(a) is 0 where the light hits head-on, where there is no
  such stripe, and 1 at grazing incidence, where all of them live.
- ⚠️ **Toward the light, whichever side of a two-sided surface faces it**: a leaf pushed along its raw normal would look its
  shadow up behind itself.
- **History**: from August to December 2026 the offset shipped disabled: a scale of 1.0 had removed the contact shadows of
  `reflexion-debug`. The same scale no longer does (the shadow under the sphere is the same to a thousandth). Why the first measurement
  differed was not looked for.
- ⚠️ The deferred resolve offsets along the SHADING normal, the only one the G-buffer holds: a strong normal map bends the
  direction, hence 0.98 against 1.00 in forward with `PCFSamples` 8.

### The old note on the absence of a bias

The CSM sampling path compares `projCoords.z` raw. This matches the 2D **PCF** path (which also has
no explicit bias and relies on the hardware comparison sampler); only the non-PCF 2D path and the
cubemap path apply `max(ShadowBias, 0.005)`. The shadow-map render pass itself uses
`ProgramType::ShadowCasting` with `RenderPassType::SimplePass`, which leaves `depthBiasEnable` off
unless the material's options ask for it.

## Temporal coherence — where the two-state contract stops (Aug 2026)

> [!CRITICAL]
> **The two-state system freezes VALUES on the CPU. It does not freeze the GPU memory those values
> are uploaded into, and the shadow path is the only place in the engine where that difference is
> visible.** Investigated after a report of "shadow maps flicker, and only when the camera moves".

### The asymmetry that explains "why only the shadows"

The main pass carries its matrices in **push constants**, read from `m_renderState[readStateIndex]`
and baked into the command buffer at record time (`RenderableInstance/Unique.cpp`). Once recorded,
the GPU cannot see them change. The 2D view UBO deliberately holds no frame-varying value and says
so in `ViewMatrices2DUBO.cpp`:

```
/* [CAUTION] NEVER write a frame-varying value in here. This uniform buffer object is
 * SINGLE-buffered (one UBO, not framesInFlight() copies), so a value that changes every
 * frame races the GPU: the raster of frame N can read what frame N±1 wrote. ... */
```

CSM reads its cascade matrices from a UBO — by `gl_ViewIndex` until 2026-09-24, by a pushed cascade
index since each cascade is its own pass (`RenderableInstance/Abstract.cpp`, the `PerView` set is
bound for a CSM target *because* of it). So the cascade matrices are read **at GPU execution time**, out of `ViewMatricesCascadedUBO`, whose
first 256 bytes are `mat4[4] cascadeViewProjectionMatrices` — refit to the camera frustum on every
logic tick. It is the same single-buffer upload path as the 2D UBO, minus the warning, carrying
exactly what the warning forbids. Point-light cubemap shadows share the shape (6 views from a UBO).

### The four defects, ranked (OPEN unless marked)

| # | Defect | Status |
|---|---|---|
| A2 | The light UBO (`SharedUniformBuffer`) was single-instance, host-written every frame while up to `framesInFlight()-1` submitted frames were still reading it; and the scene upload ran **before** the frame's in-flight fence. | **FIXED** — one UBO region per frame-in-flight, folded into the existing dynamic offset; the upload moved behind the fence. The cascaded VIEW UBO carries one buffer and one descriptor set per frame-in-flight (it is not a dynamic-offset buffer, so the frame dimension cannot be folded into an offset). The 2D and 3D views keep ONE region and declare the frame index explicitly ignored: they carry no frame-varying value, which their own `[CAUTION]` block enforces. |
| A1 | **FIXED.** Not CSM-only: EVERY light's sampling matrix was outside the contract. The CSM matrix existed **twice, on two different regimes**: the rasterising copy is published (`m_renderState[readStateIndex]`), the sampling copy (in the light's block, `DirectionalLight::m_CSMBuffer` then) is not. `cascadeViewProjectionMatrix()` has **no `readStateIndex` overload** and serves `m_logicState`, unlike every other accessor in that class. The claim that **no light emitter had ever overridden `publishStateForRendering()`** is what changed: `AbstractLightEmitter` now overrides it (`AbstractLightEmitter.cpp:102`), writing the block into one published slot per frame-in-flight, gated on a logic generation. `cascadeViewProjectionMatrix()` still has no `readStateIndex` overload and still serves `m_logicState` — which is **correct and not a residual race**: its only caller, `DirectionalLight::updateCascades()`, runs on the LOGIC thread and publishes afterwards. Re-verified 2026-09-08. | **FIXED** |
| A3 | `m_renderStateIndex` was loaded **independently four times** inside one rendered frame. A frame straddling a publish rasterised the shadow map with tick N and the colour buffer with tick N+1. | **FIXED** — `Scene::beginRenderFrame()` latches once, every consumer reads the latch |
| A4 | The light's block (`m_CSMBuffer` then) was written by the logic thread and memcpy'd by the render thread with no synchronisation. | **FIXED** by A1 — the render thread now reads a published slot, and the publish/`m_renderStateIndex` release-acquire pair is the edge |
| A5 | `Scene::updateCSMCascades()` tested a mutex-guarded container, released the lock, then walked `LightSet::directionalLights()` **unguarded**. | **FIXED** — `LightSet::forEachDirectionalLight()` |

### ✅ FIXED (Aug 2026) — and what the measurement taught

> **Acceptance test, passed:** `global-illumination`, flashlight on (**F**), maximum movement speed.
> The lit pool on a wall **stays round**. Validation layers on, zero VUID.

⚠️⚠️⚠️ **The CPU half alone did NOT fix it, and that is the load-bearing lesson.** With the light's
block correctly published — the two-state contract finally covering lights — the halo still cut. What
closed it was the GPU half: the light UBO was a single instance, host-written every frame while
frames in flight were still reading it. **Publishing a value coherently is worthless if the memory it
is uploaded into is overwritten under the GPU's feet.** Anyone reasoning about a temporal artefact in
this engine has to check both sides of the contract, not just the CPU one.

⚠️⚠️ **A plausible frame is not a correct frame.** While converting the light UBO, a region loop
bounded by a compile-time maximum instead of the buffer's real region count wrote past the end and
left every bind carrying a dynamic offset outside the allocation. The image looked right the whole
time; only `VUID-vkCmdBindDescriptorSets-pDescriptorSets-01979` said otherwise. Read the FIRST VUID
of a burst — the "set not bound" errors that followed were consequences — and never accept "it looks
stable" as the verification for a synchronisation change.

⚠️ **`screenshot()` cannot capture this class of artefact.** The capture lands after the console
command is processed, with the camera already parked for at least a frame and everything reconverged.
A 20-pose sweep at 1 cm steps and a series of teleport-and-capture runs all came back clean while the
defect was plainly visible to the eye. For a temporal artefact the instruments are
`Core.toggleRecording()` or a human watching the screen — not a still.

### ⚠️⚠️ CONFIRMED ON SCREEN: any light that MOVES desyncs, classic map included

> **The acceptance test for this whole chapter:** in `global-illumination`, with the player's
> flashlight on (key **F**), move violently. **The lit pool on a wall must stay ROUND.** When it is
> cut by a straight chord — a crescent instead of a disc — the sampling matrix and the map disagree.
> That straight edge IS the boundary of the stale light frustum. Reproduced and captured Aug 2026.

The player's flashlight is a `Component::SpotLight` parented to the **head node**
(`projet-alpha/src/Actor/Player.cpp`, a 512² map), so it moves *exactly as fast as the camera*,
every logic tick. That makes it the fastest reproducer in the project — much faster than any sun.

**Negative control, run Aug 2026 — the colour projection is EXONERATED.** `updateLightSpaceMatrix()`
is called when `isShadowCastingEnabled() || hasColorProjectionTexture()`, and the flashlight has
**both**, so the same stale matrix feeds two consumers: the shadow lookup and the projected cookie.
Either could cut a beam with a straight edge. With `Core/Graphics/ShadowMapping/Enabled = false` and
nothing else changed, the owner moved as fast as he could and **the halo stayed perfectly round** —
while the cookie projection was still running on the same stale matrix. The cut is therefore the
**shadow depth comparison**, not the projection. (⚠️ The control is not perfectly symmetric — the
scene is brighter without shadows — but "round at maximum speed" is not a contrast effect.)

The mechanism, end to end:

| | Path | Thread | State |
|---|---|---|---|
| Rasterises the map | shadow render target's view matrices | render | **published**, `readStateIndex` |
| Samples the map | `SpotLight::m_buffer[LightMatrixOffset]`, written by `updateLightSpaceMatrix()` from `move()` | written on **logic**, uploaded on **render** by `LightSet::updateVideoMemory()` | **live logic state, no index, no publish** |

`onVideoMemoryUpdate()` does `UBO.writeElementData(...)` into a **single-instance** `SharedUniformBuffer`,
before the frame's in-flight fence. So the two matrices come from **different logic ticks** the moment
the light moves. Where the two frusta still overlap the depth comparison passes; past the divergence
it fails and the region reads as shadowed. Hence a straight-edged bite out of a round beam, moving
frame to frame — what reads to the eye as *"zone-wise z-fighting between a light and a dark version"*.

⚠️ **The invariant is about the LIGHT, not the map type.** An earlier revision of this section said a
classic map's image "cannot change when only the camera moves" and invited the conclusion that
classic maps were exempt. That is true **only for a STATIC light** — and a head-mounted torch is the
opposite of static. Restated correctly:

- **Static light, static geometry, camera moves:** the map's *content* genuinely cannot change (light
  frame anchored and rewritten only on light movement; the pass re-cleared and re-rendered
  unconditionally every frame; ambient never reaches a shadow map — `Scene::refreshAmbientLightProperties`
  walks views and textures only; every field of both UBO blocks constant). Look at the sampling side.
- **Light that moves — a torch, a lamp on a vehicle, an animated sun, ANY CSM light (refit to the
  camera every tick by construction):** the sampling matrix is outside the publish contract, so it
  desyncs. This is A1 + A2, and it is the confirmed cause.

**When the light is static and the artefact is still there, look at:**

1. **The main-pass cull reading the LIVE logic state** — `populateRenderLists()` used the
   no-argument `position()` / `frustum(0)` overloads, which serve `m_logicState`, while the logic
   thread rewrote it every tick. A torn frustum culled entities in and out for single frames,
   **only while the camera moved**. **FIXED** — both render lists now read `readStateIndex`.
2. **The PCF kernel rotation is a screen-space hash** — `LightGenerator.ShadowMap.cpp`,
   `fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453)`, in the 2D VogelDisk and
   PoissonDisk paths and in the three cubemap paths. **No frame index or time is mixed in**, so the
   field is *fixed in screen space*: surfaces slide **through** a stationary noise pattern, giving
   **crawl/swim, not flicker** — and **TAA is structurally unable to attenuate it**, because
   averaging a value that is constant in time returns that constant. `generateCSMShadowMapCode()`
   does **not** use it. Engine default is PCF *off*; a machine that enables it opts into this.
3. **The stochastic screen-space stack.** TAA, RT ContactShadows, RTAO, RTGI (animated noise), RT
   Reflection, motion blur and DoF are all temporally-accumulated estimators that converge on a
   parked camera and boil under motion. **ContactShadows is itself a shadow term** and is
   indistinguishable by eye from shadow-map flicker. Eliminate this confound **first**, one effect
   at a time, before blaming anything above.

### Amplitude laws — how to tell the classes apart on screen

- **Class B (unsnapped cascade fit) — FIXED Aug 2026:** amplitude was one shadow texel,
  ∝ 1/resolution, **independent of camera speed**, deterministic in camera pose. Kept here because
  the amplitude law is what tells this class apart from a state desync, and because the same law is
  how you would recognise a regression.
- **Class A (state desync):** amplitude = camera displacement per logic tick, ∝ camera speed,
  **independent of resolution**, non-deterministic frame to frame.
- **The PCF hash:** fixed in screen space; freezes the instant the camera parks, crawls the instant
  it moves, and survives TAA.

### Cascade fit stability — sphere fit and texel snapping (Aug 2026)

`computeCascadeProjection()` used a light-space **AABB** of the frustum slice and snapped nothing.
Two causes, one signature — shadow edges crawling continuously under camera motion, frozen at rest:

- an AABB of a **rotating** slice is not rotation-invariant, so the world size of a texel changed
  when the camera merely turned;
- nothing aligned the light-space origin to the texel grid, so the grid slid under the geometry.

Now: **bounding-sphere** fit (radius depends only on the slice geometry, constant per split for a
fixed FOV), radius **quantised** so float wobble in the split maths cannot make the texel size
breathe and defeat the snapping, light-space centre **rounded down to a whole texel**, camera
anchored on that snapped centre. References, technique only: Michal Valient, *Stable Rendering of
Cascaded Shadow Maps*, ShaderX6 (2008); Microsoft's *Cascaded Shadow Maps* D3D sample.

`frustumCenter` finally does something: it had been computed since the first revision and never
read, while a comment three lines below claimed the light camera was positioned — it was not, the
view was a pure rotation about the world origin.

The depth margin, hard-coded at 100 m, becomes **a fraction of the radius**. It was ~5× too large
for cascade 0, meaningless for cascade 3, and refit every tick, so the depth range breathed with the
fit. At `margin = radius` the range is exactly `3 × radius`, a pure function of the split. Anchoring
the camera also deletes the trap that once cost whole cascades: `orthographicProjection()` takes
positive **distances**, not view-space Z coordinates, and the near plane is now trivially the camera.

⚠️ **A sphere wastes map area against a tight AABB.** Measured on `reflexion-debug`, pinned pose and
pinned exposure: no visible loss (palm shadow band mean 68.42 → 68.50), because `cascadeScale = 4`
already concentrates the cascades. **Any CSM demo that looks blockier after this needs its
`csmScale` re-checked** — that is the expected trade, not a regression.

⚠️ Verification is temporal, so a still frame cannot show it: move **slowly** along a shadow edge.
Before, the edge crawled continuously; after, it either holds still or jumps one clean texel.

### The PCF kernel rotation is anchored to the WORLD, not to the screen (Aug 2026)

`generate2DShadowMapPCFCode()` (VogelDisk and PoissonDisk) and the three cubemap paths rotated
their sampling kernel by `fract(sin(dot(gl_FragCoord.xy, …)))`. **No frame index was ever mixed in**,
so the field was fixed in SCREEN space: a surface slides *through* a stationary noise pattern as the
camera moves. That reads as **crawl**, and — the decisive part — **a temporal filter is structurally
unable to remove it**, because averaging a value that is constant in time returns that constant. TAA
could never have helped.

Now hashed from `svPositionWorldSpace.xyz`. The rotation belongs to the surface: identical every
frame for a given world point, so nothing crawls. World space rather than light space on purpose —
a light-space anchor is stable only while the LIGHT is still, and a carried torch is the opposite.

⚠️⚠️ **A varying referenced must be a varying requested.** The world position was only ever
forwarded on the CSM path; hashing it from the 2D and cubemap PCF paths without adding
`requestSynthesizeInstruction(ShaderVariable::PositionWorldSpace, ToNextStage)` for them emitted
`'svPositionWorldSpace' : undeclared identifier`. A fragment shader that cannot compile calls
`setBroken()` on the instance, which removes the renderable from the scene **entirely** — a
disappearing object, not an error the eye can attribute to a shader. The request now covers every
PCF path.

⚠️ The log wording for this is **`Unable to compile shader '<name>'`** (`Saphir/ShaderManager.cpp`).
Grepping for "failed to compile" finds nothing and reads as success.

⚠️ Engine default is PCF **off** (`DefaultGraphicsShadowMappingEnablePCF`), so a machine that turns
it on opts into this path. `generateCSMShadowMapCode()` never used the hash at all.

⚠️ Amplitude caveat, unchanged: with `PCFSamples = 4` the kernel is 81 taps inside a **one-texel**
radius, a grossly over-converged estimator, so the rotation moves the result very little either way.
What the change removes is the screen-space anchoring, not a large error.

### B3 — inter-cascade blending: DONE (Aug 2026)

`generateCSMShadowMapCode()` selected one cascade with a break-on-first-hit loop and applied a single
matrix, so the boundary was a hard plane **locked to the camera**, between two texel grids that are
not aligned with each other. A static object's shadow switched grid in one frame as the camera
advanced — a localised pop travelling with you along the split distance, not a shimmer.

The per-cascade sample is now emitted **once**, as a GLSL function, and called twice inside a
cross-fade band: `mix(sample(n), sample(n+1), blend)` where `blend` ramps over the last
`CascadeBlendRatio` fraction of the cascade's own depth range — a fraction, so the band scales with
the split instead of being a fixed number of metres.

`Core/Graphics/ShadowMapping/CascadeBlendRatio`, default **0.1**, clamped to [0, 0.5]. **0 emits
nothing at all** — no branch, no second sample, no cost — matching how `PCFSamples`/`EnablePCF` are
already baked as GLSL literals at generator construction.

⚠️ **COST:** inside the band a fragment pays the PCF kernel **twice**. The band is a thin shell so the
average is small, but it is not free; lower or zero the ratio on a fill-bound scene.

⚠️⚠️ **EVERY input of the helper is a PARAMETER, and that is not style.** A function is emitted at
FILE SCOPE and the generator declares it BEFORE the uniform blocks: a body naming `ubLight` or the
sampler directly compiles to `'ubLight' : undeclared identifier`. Six shaders failed that way on the
first attempt — and a fragment shader that cannot compile calls `setBroken()`, which removes the
renderable from the scene entirely, so the demo simply fell apart rather than reporting a shader
problem. GLSL allows an opaque sampler as a function parameter; use that.

⚠️ Honest limit of the verification: the artefact this fixes was never visible on `reflexion-debug`
to begin with, so what is demonstrated here is that the mechanism is emitted, that every shader
compiles, that there is zero VUID and that the image outside the band is unchanged (palm shadow band
68.50 -> 69.24 at a pinned pose and exposure). The seam itself still awaits a scene that shows it.

### The old note, kept for its recognition signature


Deliberately left, at the project owner's call, until it is seen on screen. Recording what it is and
how to recognise it, so the next session does not have to rediscover it:

- **What:** `generateCSMShadowMapCode()` selects one cascade with a break-on-first-hit loop and
  applies a single matrix. The boundary is a hard plane **locked to the camera**, between two texel
  grids that are not aligned with each other.
- **How you would notice:** a static object's shadow switching grid in one frame as the camera
  advances — a localised pop travelling with you along the split distance, not a shimmer. Most
  visible on a long shadow crossing a split, at a low `cascadeScale` where the splits sit close.
- **Cost of the fix:** a second PCF kernel inside the blend band. With `PCFSamples = 4` that is 81
  extra taps for the fragments in the band.
- **Shape:** factor the per-cascade sample into one emitted helper, then sample cascade *n* and
  *n+1* in the band and `mix()` them by the normalised distance to the split. The band width belongs
  in a settings key baked as a GLSL literal — matching how `PCFSamples`/`EnablePCF` already work — so
  a ratio of 0 compiles the branch away entirely and costs nothing when off.

## Per-Light Shadow Configuration

Each light component can independently configure shadow mapping:

### Shadow Map Resolution

```cpp
light->setShadowMapResolution(1024);  // Power of 2 recommended
```

Resolution of 0 disables shadow mapping for that light.

### Shadow Bias

```cpp
light->setShadowBias(0.005F);  // Prevent shadow acne
```

Bias offsets depth comparison to prevent self-shadowing artifacts.

### PCF Radius

```cpp
light->setPCFRadius(2.0F);  // Filter radius in texels
```

Larger radius = softer shadows but more blurring.

### When a shadow map is rendered (2026-10-05)

Every map used to render every frame, whatever its light did. The shadow loop (`Renderer::renderShadowMaps()`) now
asks the render target two things, both set by the light (`AbstractLightEmitter::syncShadowMapRendering()`, called
by `enable()`, `toggle()`, `enableShadowCasting()` and `setShadowMapRenderedOnce()`):

| Light state | Map | Measured (basic-scenery, RTX 3070 Ti, 1280×720) |
|---|---|---|
| switched OFF | **suspended** (`RenderTarget::Abstract::suspendRendering()`), content kept; switched back on, it renders on the next frame, before the frame that lights with it | four point-light cubemaps (~3 ms each) stop; their sample counts freeze; 0 VUID |
| on, default | continuous (the `ShadowMap` constructors set automatic rendering) | unchanged |
| on, `setShadowMapRenderedOnce(true)` | on demand: rendered once, then while out of date only (`refreshShadowMap()`, or the console command, renders it again) | the Bulb's cubemap: 1 render instead of one per frame (~3.2 ms per frame saved); image pixel-identical to the continuous map (max difference 0, Bulb alone) |

```cpp
light->setShadowMapRenderedOnce(true);  // A static light among static casters (OFF by default)
light->refreshShadowMap();              // The light or a caster moved: render it again once
```

- macOS M2 (2026-10-05, `735d9a83`): the same behaviour, 0 VUID; a point-light cubemap costs ~23 ms there, so the
  four switched-off lights took ScenePass 65.3 → 36.3 ms and the frame 82 → 53 ms. Its once/continuous A/B is not
  bit-exact only because the ScreenSpace lane's temporal effects and the wind move every frame: the differing pixels
  are the fronds alone, and two frames of the same state differ more.
- ⚠️ **Rendered once means NOT followed** (owner, 2026-10-05: that is why it is an option, off by default): an
  animated caster keeps the shadow of the pose it had at the render, a moved light keeps its first map.
- Refused for a cascaded directional map (`shadowMapFollowsTheView()`): it is refitted to the camera every frame.
- "Casts no shadow" (`enableShadowCasting(false)`): the map is drawn once more, empty, then left alone, see below.
- The render target's update flags (`m_automaticRendering`, `m_renderOutOfDate`, the suspension) are atomics: the
  logic thread sets them, the render thread reads them.
- Volumetric scattering lit a switched-off sun with its cascaded map; it now scatters nothing from a sun that is off
  (the map is suspended, so a frozen one is multiplied by zero).

### The shadow of ONE light switched at runtime (2026-12-27)

`AbstractLightEmitter::enableShadowCasting(bool)`, console `<Light>.setShadowCasting(entity, component, enabled)` for a point, a spot and a
directional light (owner decision, 2026-12-27). Unreal: `Cast Shadows` of a light; Unity: `Light.shadows`. The light keeps lighting.
Every shadow map at once stays `Core.RendererService.setShadowMapsEnabled()`.

- **The map is drawn one last time, EMPTY** (`RenderTarget::Abstract::setKeptEmpty()`, read by `Scene::castShadows()`), then no longer
  drawn. The light passes stop reading it, but `VolumetricScattering`, `VolumetricMedia` and `WaterVolume` march the sun's map whatever
  the light says: in an empty map they find the light everywhere, so the shafts go with the shadow, as in Unreal, without a case of
  their own. A frozen map would have left the shafts of the last frame.
- **The contact shadows of the main light go too**: `IndirectPostProcessEffect::drawsMainLightShadows()` (both lanes) against
  `FrameCapabilities::mainLightShadows` in `PostProcessStack::canOccupantRun()`. A sun built WITHOUT a map keeps its contact shadows: nobody
  switched anything off (`PublishedMainLight::shadowsOff`).
- **The rays follow**: `castsShadow` of the light entry the ray-traced effects read.
- **A frame reads the PUBLISHED flag** (`publishedShadowCasting(readStateIndex)`), never `isShadowCastingEnabled()`, which is the live
  state of the logic thread: the choice of the pass and the rows of the light then come from the same published state.
- **A light which moved without a shadow** has a map view and a light-space matrix of the place it left (`move()` follows only
  while it casts): `enableShadowCasting(true)` calls `move()` with the present place.
- **Refused** for a light built without a shadow map (`false`, and a message of the console): the map is allocated at the creation only.
- **A request of render is TAKEN before the drawing** (`takeRenderRequest()`, an atomic exchange), for the shadow maps and the renders to
  textures. It was cleared after the submission: a request made by the logic thread in between was lost, and the map kept its old
  content. A failed drawing gives the request back.
- A classic (not cascaded) directional light or a spot loses nothing else: its colour projection stays.

Measured (RTX 3070 Ti, 1280×720, pinned exposure; run [`2026-12-27-rtx-3070-ti-shadow-of-one-light`](rundb/2026-12-27-rtx-3070-ti-shadow-of-one-light.md)):
the map of the light switched off goes from 139 draws per second to 0, the others go on; the picture comes back within the noise of two
captures when the light casts again, moved meanwhile or not, in a pause or not.

## Light Descriptor Sets

Each light uses one of two descriptor set configurations:

**Without shadow map** — shared UBO-only descriptor set (from `SharedUniformBuffer`):

| Binding | Content |
|---------|---------|
| 0 | Light UBO (dynamic offset) |

**With shadow map** — dedicated per-light descriptor set:

| Binding | Content |
|---------|---------|
| 0 | Light UBO (dynamic offset) |
| 1 | Shadow map sampler (2D, Cube, or 2DArrayShadow) |

**Color projection** is handled via the global `BindlessTextureManager` descriptor set, not via per-light descriptor sets. The light UBO carries a `ColorProjectionIndex` field (`uint` encoded as `bit_cast<float>`) that indexes into the bindless 2D or Cube texture array. When no texture is assigned, the sentinel value `0xFFFFFFFF` causes the shader to skip sampling (`projectionColor = vec3(1.0)`).

**Why bindless for color projection?** Per-light descriptor sets use `UNIFORM_BUFFER_DYNAMIC` at binding 0, which does not support `UPDATE_AFTER_BIND_BIT`. This makes deferred texture writes unsafe with frames-in-flight. The bindless set uses `UPDATE_AFTER_BIND_BIT` + `PARTIALLY_BOUND_BIT`, allowing textures to be registered asynchronously after resource loading completes via `ObserverTrait` notification.

**Code references:**
- `Scenes/Component/SpotLight.cpp:createShadowDescriptorSet()` - 2-binding shadow descriptor
- `Scenes/Component/PointLight.cpp:createShadowDescriptorSet()` - 2-binding shadow descriptor
- `Scenes/Component/DirectionalLight.cpp:createShadowDescriptorSet()` - 2-binding shadow descriptor
- `Scenes/Component/AbstractLightEmitter.cpp:registerColorProjectionInBindless()` - Bindless registration
- `Graphics/BindlessTextureManager.hpp` - Global bindless descriptor set

## Render Pass Types

The shader system generates different programs per pass type. Each `RenderPassType` is a combinatorial variant encoding light type + shadow mode + color projection:

### Directional Light

| Pass Type | Shadow | Color Projection | Use Case |
|-----------|--------|-------------------|----------|
| `DirectionalLightPass` | No | No | Base directional, no extras |
| `DirectionalLightPassShadowMap` | 2D | No | Standard shadow map |
| `DirectionalLightPassCSM` | CSM | No | Cascaded Shadow Maps |
| `DirectionalLightPassColorMap` | No | Yes | Color projection only |
| `DirectionalLightPassFull` | 2D | Yes | Shadow + color projection |
| `DirectionalLightPassFullCSM` | CSM | Yes | CSM + color projection |

### Point Light

| Pass Type | Shadow | Color Projection | Use Case |
|-----------|--------|-------------------|----------|
| `PointLightPass` | No | No | Base point light |
| `PointLightPassShadowMap` | Cube | No | Cubemap shadow |
| `PointLightPassColorMap` | No | Yes | Color projection only |
| `PointLightPassFull` | Cube | Yes | Shadow + color projection |

### Spot Light

| Pass Type | Shadow | Color Projection | Use Case |
|-----------|--------|-------------------|----------|
| `SpotLightPass` | No | No | Base spotlight |
| `SpotLightPassShadowMap` | 2D | No | Standard shadow map |
| `SpotLightPassColorMap` | No | Yes | Color projection only |
| `SpotLightPassFull` | 2D | Yes | Shadow + color projection |

### Helper Functions

| Function | Purpose |
|----------|---------|
| `renderPassUsesShadowMap(type)` | Returns true for `*ShadowMap`, `*CSM`, `*Full`, `*FullCSM` |
| `renderPassUsesCSM(type)` | Returns true for `*CSM`, `*FullCSM` |
| `renderPassUsesColorProjection(type)` | Returns true for `*ColorMap`, `*Full`, `*FullCSM` |

**Code reference:** `Graphics/Types.hpp` — Enum definition and helper functions

## Color Projection

Color projection allows a light to project a texture onto surfaces (like a gobo/light mask). It works **independently** of shadow maps — a light can project colors without the overhead of rendering a shadow map.

### How It Works

1. **Texture assignment:** `light->setColorProjectionTexture(texture)` assigns a 2D or cubemap texture
2. **Pass type selection:** `Scene.rendering.cpp` selects `*ColorMap` or `*Full` pass type based on `hasColorProjectionTexture()`
3. **Shader generation:** The `LightGenerator` generates bindless sampling code using the UBO's `ColorProjectionIndex`
4. **Projection coordinates:** Uses the light's `ViewProjectionMatrix` (from UBO) to project fragment position into light space

### UV Coordinate Convention

> [!WARNING]
> **ScaleBiasMatrix is already baked into ViewProjectionMatrix!**
>
> The `RenderTarget::ScaleBiasMatrix` transforms clip-space [-1,1] to UV [0,1]. It is pre-multiplied into the light's `ViewProjectionMatrix` stored in the UBO.
>
> Shadow maps use `textureProj()` which handles perspective divide + bias automatically.
> Color projection does the perspective divide manually (`projCoords = .xyz / .w`), so UVs are already in [0,1].
>
> **Do NOT apply additional `* 0.5 + 0.5` to color projection UVs** — this causes a double-bias offset.

```glsl
// CORRECT — ScaleBiasMatrix already in ViewProjectionMatrix
const vec3 projCoords = svPositionLightSpace.xyz / svPositionLightSpace.w;
uint cpIdx = floatBitsToUint(uLight.ColorProjectionIndex);
if ( cpIdx != 0xFFFFFFFFu ) {
    projectionColor = texture(uBindlessTextures2D[nonuniformEXT(cpIdx)], projCoords.xy).rgb;
}

// WRONG — double bias, pattern is offset
projectionColor = texture(uBindlessTextures2D[nonuniformEXT(cpIdx)], projCoords.xy * 0.5 + 0.5).rgb;
```

### Light Type Specifics

| Light Type | Projection Method | Bindless Array |
|------------|-------------------|----------------|
| Spot | 2D projection via ViewProjectionMatrix | `sampler2D[]` (binding 1) |
| Directional | 2D projection via ViewProjectionMatrix (non-CSM only) | `sampler2D[]` (binding 1) |
| Point | Cubemap lookup via DirectionWorldSpace | `samplerCube[]` (binding 3) |

**Note:** CSM directional lights cannot use color projection, their shadow drawn or not (CSM computes light-space position per-cascade in the fragment shader, which is incompatible with a single projection texture).

### When No Texture Assigned

The `ColorProjectionIndex` in the UBO is set to `0xFFFFFFFF` (sentinel). The shader checks `cpIdx != 0xFFFFFFFFu` before sampling — when no texture is assigned, `projectionColor` remains `vec3(1.0)` (hardcoded default). No bindless texture access occurs, and the SPIR-V compiler may optimize out the multiplication entirely.

**Code references:**
- `Saphir/LightGenerator.PerFragment.cpp` — Color projection sampling (all 4 shading variants)
- `Scenes/Component/AbstractLightEmitter.hpp:setColorProjectionTexture()` — Texture assignment
- `Scenes/Scene.rendering.cpp:renderLightedSelection()` — Pass type selection logic
- `Graphics/Types.hpp:renderPassUsesColorProjection()` — Helper function

## Image Layout Lifecycle

Shadow map images follow this layout progression:

1. **Creation:** `VK_IMAGE_LAYOUT_UNDEFINED`
2. **Still at creation, in `ShadowMap::createImages()`:** transition to `TRANSFER_DST_OPTIMAL` →
   `clearDepthImage(1.0F)` → transition to `DEPTH_STENCIL_READ_ONLY_OPTIMAL`. The descriptor set
   is written as soon as the light is created while the first shadow pass only runs on the next
   rendered frame; a light pass in between would sample whatever the allocation happened to hold,
   and undefined depth below the receiver's reference reads as SHADOW — a one-frame black flash
   on scene load. 1.0 is the far plane, i.e. "nothing occludes".
3. **Shadow pass (render pass):** `initialLayout` and `finalLayout` are both
   `DEPTH_STENCIL_READ_ONLY_OPTIMAL`; the subpass flips to `DEPTH_STENCIL_ATTACHMENT_OPTIMAL`
   while writing, with `loadOp = CLEAR`.
4. **During lighting pass:** sampled as texture, from `DEPTH_STENCIL_READ_ONLY_OPTIMAL`.

> [!CAUTION]
> Step 2 is why the depth image **must** carry `VK_IMAGE_USAGE_TRANSFER_DST_BIT` on top of
> `DEPTH_STENCIL_ATTACHMENT_BIT | SAMPLED_BIT`. It was missing between `64f71ade` and the Aug 2026
> fix: both barriers and the clear were rejected, the image never left `UNDEFINED`, the render
> pass `initialLayout` above became unreachable, and **`vkQueueSubmit` returned
> `VK_ERROR_VALIDATION_FAILED_EXT` for the shadow pass on every frame** — directional shadows
> silently gone. The NVIDIA driver hid it completely with the validation layers off. Full
> post-mortem: `docs/caution-points.md` § Vulkan Validation.

**Critical:** If shadow rendering is skipped (global setting disabled), the images are still
cleared and left in `DEPTH_STENCIL_READ_ONLY_OPTIMAL` at creation, so binding them to descriptors
is safe — they simply read as "nothing occludes".

## Settings Summary

| Setting Key | Type | Default | Description |
|-------------|------|---------|-------------|
| `GraphicsShadowMappingEnabledKey` | bool | true | Global shadow mapping enable |
| `GraphicsShadowMappingEnablePCFKey` | bool | **false** | PCF soft shadows enable |
| `GraphicsShadowMappingPCFMethodKey` | string | "Balanced" | PCF sampling method ("Performance", "Balanced", "Quality", "Ultra") |
| `GraphicsShadowMappingPCFSamplesKey` | int | 2 | PCF sample count (for Grid) |
| `GraphicsShadowMappingViewDistanceKey` | float | 5000.0 | ⚠️ **DEAD KEY** — no code reads it through `Settings`. Only the compile-time default is used, as a spot/point radius fallback (`SpotLight.hpp`, `PointLight.hpp`). Changing it in a config file does nothing |

**Code reference:** `SettingKeys.hpp` - All shadow mapping setting keys
