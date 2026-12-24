# Saphir 2.0 — materials and effects from supplied shaders

**Status:** lots 1 to 3 done, lot 4 in progress (opaque and cutout materials, their live editing, the time and what the rays see
work; a blended surface remains).
**First version:** 2025-11-26. **Revised:** 2026-12-23, against the code of that day (read, not measured or run).

Goal: write a material or a post-process effect as a GLSL file plus parameters, without a C++ class, while Saphir
keeps the lighting, the shadows, the G-buffer and every variant.

## 1. Decisions

| Date | Decision (owner) |
|---|---|
| 2026-10-13 | Hand-written GLSL for scene programs dropped from the board, with the never-called `setSourceCode()` / `loadSourceCode()` |
| 2026-12-23 | The need is reopened. A supplied material fills a **`surface()`** function (§ 4). Entirely free vertex / fragment shaders are not offered |
| 2026-12-23 | A supplied material is a **new resource class** with its own class id, not a `"Shader"` key in the `StandardResource` format: that class is already 8350 lines, and the two formats share almost no field |
| 2026-12-23 | The home-made parser, `#pragma saphir` and the full `MaterialDescriptor` migration of the 2025 version are dropped (reasons below) |
| 2026-12-23 | **Failure**: a magenta material on a first load; on a reload, the last valid program stays |
| 2026-12-23 | **Hot reload**: a setting, available in Release too, off by default (a look is tuned at the real speed) |
| 2026-12-23 | **Shipped applications**: the sources compile on the user's machine, with the SPIR-V cache; SPIR-V prepared ahead comes later. Until then the first launch pays the compilation, **below** Unreal and Unity, which compile ahead |
| 2026-12-23 | **Parameters**: per material first; per object is a later lot of its own (it touches the instance data) |
| 2026-12-23 | **Includes**: assembled by the engine before glslang, which keeps refusing `#include`; each file under a guard, so an include in an inactive `#if` does not remove the next one |
| 2026-12-23 | **Changed files**: a thread reads the dates of the files in use, plus a console command that forces the reading |
| 2026-12-23 | **Engine library**: the prefix `Emeraude/` is reserved for files embedded in the binary; its content comes with lots 3 and 4 |
| 2026-12-23 | **Store**: `Shaders`, reused; its four unused files are deleted |
| 2026-12-24 | **Lot 4**: `Material::ShaderResource`; variants through a `Parent` key; the time in this lot; constants and named textures for the rays. Detail and syntax: [the item](todo/saphir-surface-materials.md), which replaces § 4.2 where they differ |
| 2026-12-24 | **Lot 4, part 3**: a cutout with a fixed threshold (`AlphaThreshold`), its shadow drawn by the same `surface()` (a cutout that requires `ViewDirection` is refused); `i.time` on the renderer's animation clock, folded on one hour; a `reactive` output of `Surface`, per pixel, 0.49 by default; the `RayTracing` block names constants, parameters and textures per role (`SourceChannel`, `Factor`). Syntax and measurements: [graphics topic 46](subsystems/graphics/46-materials-written-in-a-file.md) |

Why no free shaders for materials: such a shader would have to write its own lighting, shadows, G-buffer outputs,
motion vectors and reactive mask, for every pass, and would break each time the engine changes one of them.

**Kept from the 2025 version:** GLSL fragments supplied by the user, declared inputs, validation against the geometry.

**Dropped:**
- **The home-made GLSL parser and the `#pragma saphir` syntax.** The parameters are declared in JSON, which the
  material format already uses, and glslang already reports the errors of the GLSL.
- **The full migration to a `MaterialDescriptor`.** It would rewrite `StandardResource` (8350 lines of `.cpp`) for no
  gain at runtime, and supplied shaders do not need it.

## 2. Where Saphir stands

| Domain | Through Saphir? |
|---|---|
| Scene objects, shadows, overlay, gizmos (mesh shaders, heightfield, ocean included) | Yes: generated GLSL |
| Direct effects (`DirectPostProcessEffect`: FXAA, vignetting, grain…) | Yes: each effect appends its GLSL to one generated pass |
| Indirect effects and compute (SSR, RTR, TAA, clouds, IBL…) | Compilation only: raw GLSL in C++ strings, about 40 `.cpp` calling `ShaderManager::getShaderModuleFromSourceCode()` |

Generating a fullscreen or compute pass from a material and a geometry would bring nothing: the third row is a
legitimate use. Its defects are elsewhere:

- its GLSL lives in C++ strings, shared through the `Effects/Shared/*GLSL.hpp` headers, without `#include`;
- **it bypasses the shader caches**: `getShaderModuleFromSourceCode()` neither reads nor writes the SPIR-V cache (a
  `TODO` in the function says so), so each call compiles again. The cost at startup is not measured.

Other findings:

- **A new kind of material needs a C++ class** implementing `Material::Interface`.
- **An input left out of the program cache key serves an old shader.** Audited on 2026-12-23: the missing inputs were
  added, and a Debug build reports a wrong hit ([`pipeline-caching-system.md`](pipeline-caching-system.md)).
- **The SPIR-V optimizer and validator are off** (`ShaderManager::compile()`: `disableOptimizer = true`,
  `validate = false`). Whether the optimizer helps on our drivers is unknown: an A/B decides.

## 3. The equivalents

| | Unreal Engine 5 | Unity | This design |
|---|---|---|---|
| Custom surface code, engine lighting | Material graph, *Custom* HLSL node | Shader Graph, *Custom Function* node; surface shaders (Built-in pipeline) | `surface()` in a GLSL file |
| Custom fullscreen effect | Post-process material | Fullscreen Shader Graph, custom pass | effect file (§ 5) |
| Node editor | Yes | Yes | **No: below.** Not planned here |
| Custom material seen in ray-traced reflections | Lumen hit lighting evaluates the material | HDRP ray tracing evaluates the shader | **Declared fallback values: below** (§ 4.4) |

This table is from general knowledge: check it against their public documentation before relying on a detail.

## 4. Materials: the `surface()` contract

### 4.1 The GLSL file

```glsl
#include "Common/Noise.glsl"

void surface (in SurfaceInput i, inout Surface s)
{
	s.albedo = texture(uRock, i.uv).rgb;
	s.roughness = mix(0.9, 0.1, uWetness);
	s.normal = texture(uRockNormal, i.uv).xyz * 2.0 - 1.0;
}
```

The author never writes `main()`, a `layout(…)` qualifier, a descriptor set or an output.

- **`SurfaceInput`**: what the fragment receives. Candidates: `uv`, `uv1`, world position, world normal, vertex colour,
  view direction, time. Only the inputs a material declares are synthesized: each one costs an interpolant and may
  require a vertex attribute.
- **`Surface`**: filled with defaults before the call, so a shader writes only what it changes. Each field feeds one
  existing `LightGenerator::declareSurface*()`:

| Field | Fed to | Default |
|---|---|---|
| `vec3 albedo` | `declareSurfaceAlbedo()` | 0.5 |
| `float opacity` | `declareSurfaceOpacity()`, alpha test | 1.0 |
| `vec3 normal` | `declareSurfaceNormal()` | (0, 0, 1) |
| `float roughness` | `declareSurfaceRoughness()` | 0.5 |
| `float metalness` | `declareSurfaceMetalness()` | 0.0 |
| `float ambientOcclusion` | `declareSurfaceAmbientOcclusion()` | 1.0 |
| `vec3 emissive` | `declareSurfaceAutoIllumination()` | 0.0 |

`normal` is in **tangent space**, Khronos convention (+Y up): the light generator turns it by the TBN matrix.
Clear coat, sheen, transmission, anisotropy, iridescence and subsurface have their own `declareSurface*()`; they come
later, one opt-in group at a time.

⚠️ `declareSurface*()` takes a variable NAME, never an expression (`docs/subsystems/saphir/11-…`): Saphir copies the
fields into named variables after the call.

⚠️ The scene programs have no general time value today. `time` exists in the post-process push constants, and the wind
times in the instance-transforms block. An animated material needs one in the view block.

### 4.2 The material file

⚠️ First design. The syntax in use is in [graphics topic 46](subsystems/graphics/46-materials-written-in-a-file.md).

```json
{
	"Shader": "Terrain/WetRock.glsl",
	"Inputs": ["UV", "WorldPosition"],
	"Parameters": {
		"uWetness": { "Type": "Float", "Default": 0.3, "Min": 0.0, "Max": 1.0 },
		"uRock": { "Type": "Texture2D", "Data": { "Name": "Grounds/Rock-albedo" }, "ColorSpace": "sRGB" },
		"uRockNormal": { "Type": "Texture2D", "Data": { "Name": "Grounds/Rock-normal" }, "ColorSpace": "Linear" }
	},
	"BlendingMode": "None",
	"AlphaThreshold": 0.0,
	"RayTracing": { "Albedo": [0.35, 0.33, 0.30], "Roughness": 0.6, "Metalness": 0.0 }
}
```

Saphir derives the material uniform block (std140 offsets included), the samplers and the descriptor set layout from
`Parameters`. A changed value updates the block and never compiles a shader.

### 4.3 How it plugs in

A new `Material::Interface` implementation, beside `StandardResource`:

- `generateFragmentShaderCode()` emits the structures, the parameters, the user source, then the call to `surface()`;
- `setupLightGenerator()` declares the variables of the table above;
- `generateShadowAlphaTestCode()` calls the same `surface()` when the alpha test is on, so the shadow matches the
  cutout;
- the geometry is checked against `Inputs`, and refused with a message naming the missing attribute.

**Vertex displacement** is lot 5: a second optional function, `displace()`, in a second file (key `"Displace"`, with a
mandatory `"MaxDisplacement"`). It runs in the scene pass, the shadow pass AND the previous-frame position (motion vectors),
or the object would leave its shadow and ghost. The expressions it goes through are
`AbstractVertexStage::vertexPositionExpression()`, `previousVertexPositionExpression()` and `vertexFrameExpression()`. Its
contract, settled by the owner on 2026-12-24: [topic 46](subsystems/graphics/46-materials-written-in-a-file.md) § *Moving the
vertices*.

### 4.4 Ray tracing: a known gap

The traced lanes shade a hit from `GPURTMaterialData`; they do not run the material's shader. Without a declaration the
default is a grey dielectric (`Interface::exportRTMaterialData()`). The `RayTracing` block supplies constants, and may
later name the textures to use. A procedural pattern will therefore not appear in a traced reflection or in RTGI: this
stays **below Unreal and Unity**. What would close it: running `surface()` at the hit (its cost on the RTX 3070 Ti is
unknown), or baking its result into textures.

## 5. Effects from a file

A `ShaderEffect` (on a camera, its own values) uses a `ShaderEffectResource`: a JSON file that names a GLSL file and declares its
parameters. How it works: [graphics doc 13-12 § 48](subsystems/graphics/13-12-post-processing-effects/48-effects-written-in-a-file.md).

```glsl
void effect (in EffectInput i, inout vec4 color)
{
	color.rgb = mix(color.rgb, vec3(dot(color.rgb, vec3(0.2126, 0.7152, 0.0722))), uAmount);
}
```

- projet-alpha's 1-bit style, once a C++ class, is a file since 2026-12-23.
- It works on the final image. A second place, before the tone mapping: [the item](todo/shader-effects-before-the-tone-mapping.md).
- Each file effect has its own full-screen pass, never merged: no name collision, and it reads the result of the previous ones.
- The depth and the normals are bound on request.
- The C++ effects are `MergedPostProcessEffect`, with live values
  ([graphics doc 13-12 § 47](subsystems/graphics/13-12-post-processing-effects/47-direct-effects-live-values-and-passes.md)).
- The source hash joins the program key: a reloaded file on the same object is another program.

Multi-pass effects (their own targets, history, half resolution) stay in C++ through `IndirectPostProcessEffect`.

## 6. The common base: GLSL sources as files

Built by lot 2; how it works: [`subsystems/saphir/28-shader-sources-as-files.md`](subsystems/saphir/28-shader-sources-as-files.md).

- **A shader source resource**, in the `Shaders` data store, loaded like every other resource.
- **Includes** relative to the store, confined, guarded; a cycle and an excessive depth are refused. Generated GLSL keeps
  refusing an `#include`.
- **Errors in the author's file**: a message gives the file and line the author wrote.
- **The hash of the RESOLVED source** (includes expanded) and of the parameter layout enters every program key,
  including the shadow generator's.
- **A trust boundary** (Ave Robustus): sizes bounded, JSON read through `FastJSON`, a refusal instead of a crash. The
  confinement protects the file system, not the GPU: a supplied shader can still loop long enough to lose the device.
- **A failure stays visible and harmless**: an explicit error, and the magenta material (§ 1).
- **Hot reload** (a setting, off by default): a changed file recompiles off the render thread; the running program is replaced only
  when the new one compiles. A failed program is remembered (`Renderer::rememberFailedProgram()`): the new source hash
  gives a new key, so a corrected file is tried again.
- **The raw GLSL of the existing effects** gains from the same base (SPIR-V cache, `#include`), but moving it into
  files is a separate decision.

## 7. Lots

| # | Lot | Item | Done when |
|---|---|---|---|
| 1 | Program cache key audit | done 2026-12-23: [`pipeline-caching-system.md`](pipeline-caching-system.md) § *Identities* | every input that changes the GLSL is in the key |
| 2 | Sources as files: resource, includer, `#line`, SPIR-V cache for raw sources, hot reload | done 2026-12-23: [`28-shader-sources-as-files.md`](subsystems/saphir/28-shader-sources-as-files.md) | an error names the author's file and line; an edited file is read again without a relaunch |
| 3 | Effects from a file, with live parameters | done 2026-12-24 on the three OS: [topic 48](subsystems/graphics/13-12-post-processing-effects/48-effects-written-in-a-file.md) | `BitmapMonochromeEffect` rewritten as a file, same image; an edited file shows without a relaunch |
| 4 | `surface()` materials, alpha-tested shadows and ray-tracing fallback included | [`saphir-surface-materials`](todo/saphir-surface-materials.md); opaque materials and live editing: [topic 46](subsystems/graphics/46-materials-written-in-a-file.md) | a `StandardResource` material rewritten as a file gives the same image, in both lighting lanes |
| 5 | `displace()`: vertex displacement in the scene, shadow and motion passes | written and verified on Linux 2026-12-24, Windows and macOS to come: [`saphir-displace-function`](todo/saphir-displace-function.md), [topic 46](subsystems/graphics/46-materials-written-in-a-file.md) § *Moving the vertices* | no detached shadow, no ghosting under TAA |

Lot 1 comes first: with supplied sources, the key's weakness would become a daily defect. Each lot is verified on Linux,
Windows and macOS (MoltenVK), 0 `VUID-`. The optimizer A/B (§ 2) is independent of the lots.

Later, without an item yet: parameters per object, and SPIR-V prepared ahead for shipped applications.

## 8. Still to settle

Nothing: the contract of `displace()` (lot 5) was settled on 2026-12-24 (§ 4.3).

## References

- Current architecture: [`saphir-shader-system.md`](saphir-shader-system.md); caches:
  [`pipeline-caching-system.md`](pipeline-caching-system.md); material JSON:
  [`material-json-format.md`](material-json-format.md)
- Code: `src/Graphics/Material/Interface.hpp`, `src/Saphir/LightGenerator.hpp`, `src/Saphir/ShaderManager.cpp`,
  `src/Saphir/Generator/SceneRendering.cpp`, `src/Saphir/Generator/ShadowCasting.cpp`,
  `src/Saphir/Generator/PostProcessing.cpp`, `src/Graphics/DirectPostProcessEffect.hpp`
