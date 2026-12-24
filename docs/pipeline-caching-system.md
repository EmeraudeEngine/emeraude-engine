# Pipeline Caching System

Complete reference for the Emeraude Engine's multi-level graphics pipeline caching architecture.

## Overview

The engine uses a **3-level caching system** to avoid redundant shader generation and pipeline creation. This is critical for performance as shader compilation and Vulkan pipeline creation are expensive operations.

## The Problem This Solves

Without caching:
- Every `RenderableInstance` would trigger full shader generation
- Every draw call would require a new Vulkan pipeline
- Frame times would be measured in seconds, not milliseconds

With caching:
- Identical configurations reuse existing programs/pipelines
- Typical scene: ~50 programs built, ~1500 reused
- Frame-time impact: negligible after initial load

## Cache Levels

```
┌────────────────────────────────────────────────────────────────┐
│                    LEVEL 1: ShaderModule                       │
│                    Location: ShaderManager                     │
│                    Key: Source code hash                       │
│                                                                │
│  Benefit: Reuse compiled SPIR-V between programs               │
│  Example: Two materials using same lighting → share modules    │
└────────────────────────────────────────────────────────────────┘
                              │
                              ▼
┌────────────────────────────────────────────────────────────────┐
│                    LEVEL 2: Program                            │
│                    Location: Renderer::m_programs              │
│                    Key: Generator::computeProgramCacheKey()    │
│                                                                │
│  Benefit: Skip entire shader generation (BIGGEST GAIN)        │
│  Example: Same material on different meshes → share program    │
└────────────────────────────────────────────────────────────────┘
                              │
                              ▼
┌────────────────────────────────────────────────────────────────┐
│                    LEVEL 3: GraphicsPipeline                   │
│                    Location: Renderer::m_graphicsPipelines     │
│                    Key: GraphicsPipeline::getKey(renderPass)   │
│                                                                │
│  Benefit: Reuse Vulkan pipeline objects                        │
│  Example: Same program with same states → share pipeline       │
└────────────────────────────────────────────────────────────────┘
```

## Complete Pipeline Selection Flow

When a `RenderableInstance` needs to be drawn:

### Step 1: Render Request
```
RenderableInstance wants to draw on a RenderTarget
File: Graphics/RenderableInstance/Abstract.cpp
```

### Step 2: Renderable-Level Cache (ProgramCacheKey)
```cpp
// File: Graphics/RenderableInstance/Abstract.cpp
ProgramCacheKey key;
key.programType = ProgramType::Rendering;
key.renderPassType = RenderPassType::SimplePass;
key.renderPassIdentity = framebuffer->renderPass()->cacheIdentity();  // CRITICAL!
key.layerIndex = 0;
key.isInstancing = false;
// ...

// Lookup in Renderable::m_programCache
auto* program = renderable->findCachedProgram(renderTarget, key);
if (program) {
    // HIT: Skip to Step 5
}
```

### Step 3: Renderer-Level Program Cache
```cpp
// File: Graphics/Renderer.cpp
const auto cacheKey = generator->computeProgramCacheKey(); // Saphir::Generator::ProgramKey, compared EXACTLY

// Lookup in Renderer::m_programs
auto it = m_programs.find(cacheKey);
if (it != m_programs.end()) {
    // HIT: Skip to Step 5
}
```

### Step 4: Shader Program Generation
```cpp
// Files: Saphir/Generator/*.cpp
generator->onGenerateShadersCode(program);    // Create GLSL
generator->onCreateDataLayouts(...);          // Descriptor layouts
// Compile to SPIR-V
// Store in Renderer::m_programs
```

### Step 5: Renderer-Level Pipeline Cache
```cpp
// File: Graphics/Renderer.cpp → finalizeGraphicsPipeline()
const auto& renderPass = renderTarget.framebuffer()->renderPass();
auto key = graphicsPipeline->getKey(*renderPass);  // Base::ExactKey, the renderPass included!
key.add(static_cast< const void * >(program.pipelineLayout()->handle()));

// Lookup in Renderer::m_graphicsPipelines (compared byte for byte, the hash only places it)
auto it = m_graphicsPipelines.find(key);
if (it != m_graphicsPipelines.end()) {
    // HIT: Use existing pipeline
}
```

### Step 6: Vulkan Pipeline Creation
```cpp
// File: Vulkan/GraphicsPipeline.cpp
vkCreateGraphicsPipelines(..., renderPass.handle(), ...);
// Store in Renderer::m_graphicsPipelines
```

### Step 7: Draw
```cpp
vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline);
vkCmdDraw(commandBuffer, ...);
```

## Critical Rule: renderPassIdentity

> **Vulkan pipelines are tied to specific render passes.**

A pipeline created for render pass A **CANNOT** be used with render pass B if they have different:
- Sample count (1 vs 4 samples)
- Attachment formats (BGRA vs RGBA, different depths)
- Attachment count
- Load/store operations

### The Bug This Prevents

Without `renderPassIdentity` in cache keys:

1. Offscreen rendering creates pipeline for RenderPass A (1 sample, RGBA)
2. Main view rendering requests same material
3. Cache returns pipeline from step 1 (WRONG!)
4. Vulkan validation error: "sample count mismatch"

### Required Implementation

**ALL THREE cache levels MUST include renderPassIdentity:**

#### 1. ProgramCacheKey (Renderable level)
```cpp
// File: Graphics/Renderable/ProgramCacheKey.hpp
struct ProgramCacheKey {
    uint64_t renderPassIdentity{0};  // MANDATORY
    // ... other fields
};
```

#### 2. computeProgramCacheKey() (Generator level)
```cpp
// File: Saphir/Generator/*.cpp
ProgramKey MyGenerator::computeProgramCacheKey() const noexcept
{
    ProgramKey key{ClassId};

    // MANDATORY: First component after the class identifier
    if (const auto* fb = this->renderTarget()->framebuffer(); fb != nullptr)
    {
        key.add(fb->renderPass()->cacheIdentity());
    }

    // ... every other input that changes the generated GLSL or the pipeline (values, enums, the renderable's identity)
    return key;
}
```

> [!CAUTION]
> **The renderer's program cache compares its keys EXACTLY (2026-10-31).** `Renderer::m_programs` was keyed by a bare
> `size_t` (a boost-style `hashCombine` of the inputs, the render pass handle — an address — among them) with no
> equality behind it, and `SceneRendering` did not even start from its class identifier. Two programs whose hashes met
> shared one entry: the first one generated was served for both. On projet-alpha's `city` a spot-shadow program
> (`sampler2D`) was drawn for the sun's cascaded pass (a 2D-array view), `VUID-vkCmdDrawIndexed-viewType-07752` in
> 1 run in 6 to 12 (Linux), a cube one on macOS. `Saphir::Generator::ProgramKey` is the byte sequence of every input
> (fixed-width values, length-prefixed texts) and compares byte for byte; the hash only places it. The pipeline cache
> followed the same day: `m_graphicsPipelines` is keyed by `Base::ExactKey` (`GraphicsPipeline::getKey()`, a bare
> `size_t` `getHash()` before). `ProgramKey` is now an alias of that base class. On 2026-11-01 the last ones followed:
> `Renderer::m_samplers` (every field of the `VkSamplerCreateInfo`, the floats by their bits) and the `m_variants` of
> `CombinePass` and `DenoisePass`. Those two are looked up ONCE A FRAME per group, so their key is a MEMBER rebuilt
> with `Base::ExactKey::reset()` (it keeps its storage: no allocation once it reached its size). It holds every input
> of the generated shader, the GLSL snippets included — the old signature saw only the prefixes, the sampler count
> and the needs, and relied on a snippet being a function of those — and, for the denoise pass, each target's format
> and the group's extent (the variant's framebuffers take it). No cache of the engine is keyed by a bare hash any more.

#### 3. getKey() (Pipeline level)
```cpp
// File: Vulkan/GraphicsPipeline.cpp
Base::ExactKey GraphicsPipeline::getKey(const RenderPass& renderPass) const noexcept
{
    Base::ExactKey key{ClassId};

    // MANDATORY: the render pass identity first
    key.add(renderPass.cacheIdentity());

    // ... the layout, the shader stages (specialization constants included), every state, by value
    return key;
}
```

> [!CAUTION]
> **Every pipeline state that changes the result belongs in `getKey()`, VALUES included.** The renderer
> shares one pipeline among every request with the same key (`Renderer::finalizeGraphicsPipeline()`), and the
> shader modules are shared by source: two layers whose generated sources are identical get the SAME pipeline when a
> state they differ in is left out of the hash. Until 2026-10-29 the rasterization part hashed `depthBiasEnable` but not
> the bias factors: a decal layer (`RasterizationOptions::setDepthBias()`) and the wall under it, whose light-pass
> sources are identical, shared the wall's light-pass pipeline — the decal drew its light passes with the wall's bias,
> behind its own ambient depth, and stayed UNLIT (a city's HLOD proxies: their windows black by day on the three OS).
> The depth-bias constant, clamp and slope and the line width are hashed now.

## Required Includes

When implementing `computeProgramCacheKey()` in generators:

```cpp
#include "Vulkan/Framebuffer.hpp"
#include "Vulkan/RenderPass.hpp"
```

## Identities: never an address, a handle or a name

These caches outlive what their keys describe. A Vulkan handle or an address comes back for another object once freed,
and two resources can carry one name. A key therefore takes `cacheIdentity()` — a `Vulkan::CacheIdentity`, a number
given once per run and never reused — from the render pass, the renderable and the direct post-process effect:

- `Vulkan::RenderPass` renews it at each creation on the hardware;
- a COPIED or ASSIGNED effect takes a new one: its parameters are literals of the generated GLSL;
- a **material** gives `Material::Interface::codegenIdentity()` to the three keys: what its layout and its flags do not tell of its GLSL
  (0 by default; the author's text and the declarations for [a material written in a file](subsystems/graphics/46-materials-written-in-a-file.md));
- the counter is defined in the engine's library: in a header, an application's module would have its own on Windows.

## A forgotten input is reported in Debug

On a cache hit, a Debug build generates the program again and compares its pipeline with the cached one
(`Saphir::Generator::Abstract::verifyCachedProgram()`). A difference is an `[Error]`: `The program cache served the
wrong program for '…'`. It reports only: the cached program is still served, as in Release. The final pass opts out
(`verifiesCachedPrograms()`): it asks at every frame. So a Debug run's build and reuse counters include the check:
compare counters in Release only.

Before 2026-12-23 the keys held the renderable's NAME, the effects' addresses, the render pass handle, and neither the
instance's depth states nor the scene's inputs. Reproduced in one scene: a filled and a wireframe ground of the same name
were both drawn filled, and a sprite took the depth state of the first instance (16 wrong hits, 0 after). The reuse
did not change (Linux RTX 3070 Ti, Release, programs built and pipelines built, the same before and after): `city`
8744 / 464, `sponza` 7174 / 176, `post-processor-effect-debug` then `water-world` 667 / 191, `animation-debug` then
`relief` twice 203 / 150.
Windows (RTX 3500 Ada) and macOS (M6), the same day: 0 wrong hit and 0 `VUID-` over six demos in Debug; `sponza` 7174 / 176 on
Windows, 4789 / 176 on macOS (no ray-tracing lane).

⚠️ `city` follows the wall clock: its counts change with the hour. On one binary, 8744 / 464 by day (street lamps out),
8346 / 456 at night (lamps lit; Windows the same). Compare two runs of the same hour: the log says `lit` or `out`.

Known gap: a shadow filtering setting changed live reaches the renderables prepared after it only
(`Renderable::ProgramCacheKey` does not hold those settings). An A/B on one is made by relaunching.

## Cache Key Components by Generator

### SceneRendering
| Component | Purpose |
|-----------|---------|
| `renderPassIdentity` | Pipeline compatibility |
| `isCubemap` | Render target type |
| `renderable->cacheIdentity()` | Geometry, materials and rasterization options |
| Instance depth test / depth write | The program holds its pipeline, and two instances of one renderable can differ |
| `layerIndex` | Material layer |
| `renderPassType` | Ambient, directional, point, spot |
| `flags` | Instancing, lighting, facing camera |
| `materialLayoutHash` | Material descriptor layout (pipeline compatibility) |
| `materialFlags` | **Material codegen flag bits** — same layout, structurally different GLSL (e.g. the alpha-test discard) must not share a program (Aug 2026) |
| `isLightingRequested()`, `useInstanceTransformsSet()` | What the scene decides |
| `LightGenerator::addCodegenInputs()` | The shadow filtering settings, written as literals and branches (PCF, normal offset, cascade blend) |

### ShadowCasting
| Component | Purpose |
|-----------|---------|
| `renderPassIdentity` | Pipeline compatibility |
| `isCubemap` | Point light vs directional |
| `renderable->cacheIdentity()` | Geometry, materials and rasterization options |
| `layerIndex` | Material layer |
| `flags` | Instancing, facing camera |
| `materialLayoutHash` + `materialFlags` | Only when alpha-tested shadows are needed: which alpha source feeds the shadow discard (Aug 2026) |

> [!IMPORTANT]
> **Material values are still not part of any key.** The `materialFlags` addition (mirrored in
> `Renderable::ProgramCacheKey`) discriminates the *structural* shape of the generated GLSL. A
> per-material VALUE (an alpha cutoff, a scale…) must reach the shader through the material UBO —
> never as a baked literal — or a material changed on ONE renderable keeps the program built with the old value.
> Precedent: `StandardResource`'s `AlphaThreshold` UBO slot; counter-example kept fixed: `BasicResource`'s
> 0.5 cutoff (its 12-float block is full).

### OverlayRendering
| Component | Purpose |
|-----------|---------|
| `renderPassIdentity` | Pipeline compatibility |
| `isCubemap` | Render target type |
| `premultipliedAlpha` | Blend state |
| `isBGRASurface` | Fragment shader swizzle |

### TBNSpaceRendering
| Component | Purpose |
|-----------|---------|
| `renderPassIdentity` | Pipeline compatibility |
| `isCubemap` | Render target type |
| `renderable->cacheIdentity()` | Geometry, materials and rasterization options |
| `layerIndex` | Material layer |
| `flags` | Instancing, facing camera |
| Instance depth test / depth write | The program holds its pipeline |

## Debugging Cache Issues

### Symptoms of Missing renderPassIdentity

```
VUID-VkGraphicsPipelineCreateInfo-renderPass-00xxx
Validation Error: sample count mismatch
Validation Error: format mismatch
Validation Error: VkRenderPass 0x... is not compatible
```

### Diagnosis Steps

1. **Check all three cache levels** include renderPassIdentity
2. **Verify includes** are present in generator .cpp files
3. **Add logging** to see cache hits/misses:

### Sharing pipelines across DIFFERENT render passes (compatibility)

A pipeline created against render pass A may legally be used inside render pass B when
the two passes are **compatible**. The Vulkan rules exempt **only** the load/store ops
and the initial/final/reference image layouts — everything else must match:

- attachment count, formats and sample counts, **and**
- the **subpass dependency list, verbatim** — a differing `dependencyCount` alone makes
  every draw fail `VUID-vkCmdDrawIndexed-renderPass-02684`
  ("dependencyCount is incompatible ... 1 != 2").

Live example: the swap chain's `offscreenComposite` pass reuses the pipelines created
against the `postProcess` pass (PP quad, gizmos, overlay) and therefore carries a
verbatim copy of its two subpass dependencies — see
[`docs/post-processing-pipeline.md`](post-processing-pipeline.md) § 2 and
`SwapChain::createOffscreenCompositeRenderPass()`.
   ```cpp
   Tracer::debug(ClassId, "Cache key: {}, hit: {}", cacheKey, wasHit);
   ```

### Statistics

At shutdown, `Renderer` logs cache statistics:
```
Programs built: 47
Programs reused: 1482
Pipelines built: 89
Pipelines reused: 3241
```

Low reuse counts indicate cache key issues.

## File Reference

| File | Purpose |
|------|---------|
| `Graphics/Renderable/ProgramCacheKey.hpp` | Cache key structure |
| `Graphics/RenderableInstance/Abstract.cpp` | Renderable-level cache lookup |
| `Graphics/Renderer.cpp` | Renderer-level caches |
| `Saphir/Generator/Abstract.cpp` | Base generator with cache integration |
| `Saphir/Generator/SceneRendering.cpp` | 3D rendering generator |
| `Saphir/Generator/ShadowCasting.cpp` | Shadow map generator |
| `Saphir/Generator/OverlayRendering.cpp` | 2D overlay generator |
| `Saphir/Generator/TBNSpaceRendering.cpp` | Debug TBN visualization |
| `Vulkan/GraphicsPipeline.cpp` | Pipeline hash computation |

## See Also

- [Graphics System](graphics-system.md) - High-level rendering architecture
- [Saphir Shader System](saphir-shader-system.md) - Shader generation details
- [Render Targets](render-targets.md) - Offscreen rendering setup
