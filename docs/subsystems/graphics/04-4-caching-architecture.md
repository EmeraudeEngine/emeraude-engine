## 4. Caching Architecture

### Pipeline Selection Flow

When a `RenderableInstance` needs to be drawn, the system follows this exact sequence:

```
┌─────────────────────────────────────────────────────────────────────┐
│ 1. RENDER REQUEST                                                   │
│    RenderableInstance wants to draw on a RenderTarget               │
│    File: Graphics/RenderableInstance/Abstract.cpp                   │
└─────────────────────────────────────────────────────────────────────┘
                                    │
                                    ▼
┌─────────────────────────────────────────────────────────────────────┐
│ 2. RENDERABLE-LEVEL CACHE                                           │
│    File: Graphics/RenderableInstance/Abstract.cpp                   │
│                                                                     │
│    → Builds ProgramCacheKey with:                                   │
│      - programType, renderPassType, renderPassIdentity (!)          │
│      - layerIndex, isInstancing, isLightingEnabled...               │
│                                                                     │
│    → Looks up Renderable::m_programCache[cacheKey]                  │
│                                                                     │
│    ✓ HIT  → Use this program, skip to step 5                        │
│    ✗ MISS → Continue to step 3                                      │
└─────────────────────────────────────────────────────────────────────┘
                                    │
                                    ▼
┌─────────────────────────────────────────────────────────────────────┐
│ 3. RENDERER-LEVEL PROGRAM CACHE                                     │
│    File: Graphics/Renderer.cpp                                      │
│                                                                     │
│    → Generator (SceneRendering, etc.) computes key via              │
│      computeProgramCacheKey() which includes:                       │
│      - renderPassIdentity (!), isCubemap, renderable identity       │
│      - layerIndex, renderPassType, flags...                         │
│                                                                     │
│    → Looks up Renderer::m_programs[generatorCacheKey]               │
│                                                                     │
│    ✓ HIT  → Use this program, skip to step 5                        │
│    ✗ MISS → Continue to step 4                                      │
└─────────────────────────────────────────────────────────────────────┘
                                    │
                                    ▼
┌─────────────────────────────────────────────────────────────────────┐
│ 4. SHADER PROGRAM GENERATION                                        │
│    Files: Saphir/Generator/*.cpp                                    │
│                                                                     │
│    → Generator::onGenerateShadersCode() creates shaders             │
│      (vertex, fragment, geometry...)                                │
│    → Generator::onCreateDataLayouts() creates descriptor layouts    │
│    → Compiles SPIR-V shaders                                        │
│    → Stores in Renderer::m_programs                                 │
└─────────────────────────────────────────────────────────────────────┘
                                    │
                                    ▼
┌─────────────────────────────────────────────────────────────────────┐
│ 5. RENDERER-LEVEL PIPELINE CACHE                                    │
│    File: Graphics/Renderer.cpp → finalizeGraphicsPipeline()         │
│                                                                     │
│    → GraphicsPipeline::getKey(renderPass) builds the EXACT key of:  │
│      - renderPassIdentity (!)                                       │
│      - shader stages, vertex input, topology                        │
│      - rasterization, depth/stencil, color blend states...          │
│                                                                     │
│    → Looks up Renderer::m_graphicsPipelines[key] (Base::ExactKey)   │
│                                                                     │
│    ✓ HIT  → Use this pipeline                                       │
│    ✗ MISS → Continue to step 6                                      │
└─────────────────────────────────────────────────────────────────────┘
                                    │
                                    ▼
┌─────────────────────────────────────────────────────────────────────┐
│ 6. VULKAN PIPELINE CREATION                                         │
│    File: Vulkan/GraphicsPipeline.cpp                                │
│                                                                     │
│    → vkCreateGraphicsPipelines() with the specific RenderPass       │
│    → Stores in Renderer::m_graphicsPipelines                        │
└─────────────────────────────────────────────────────────────────────┘
                                    │
                                    ▼
┌─────────────────────────────────────────────────────────────────────┐
│ 7. DRAW CALL                                                        │
│    → vkCmdBindPipeline(pipeline)                                    │
│    → vkCmdDraw(...)                                                 │
└─────────────────────────────────────────────────────────────────────┘
```

> [!CRITICAL]
> **renderPassIdentity is MANDATORY in ALL cache keys!**
>
> Vulkan pipelines are tied to specific render passes. A pipeline created for render pass A
> (e.g., offscreen 1 sample) CANNOT be used with render pass B (e.g., main view 4 samples).
>
> ALL THREE cache levels must include renderPassIdentity:
> 1. `ProgramCacheKey::renderPassIdentity` (Renderable level)
> 2. `Generator::computeProgramCacheKey()` (Renderer program cache)
> 3. `GraphicsPipeline::getKey(renderPass)` (Renderer pipeline cache)
>
> Missing renderPassIdentity in ANY cache causes Vulkan validation errors:
> - "sample count mismatch"
> - "format mismatch"
> - "VkRenderPass incompatible"

### Renderer-Level Caches

The `Renderer` maintains global caches for performance optimization:

| Cache | Member | Key Source | Purpose |
|-------|--------|------------|---------|
| Programs | `m_programs` | `Generator::computeProgramCacheKey()` | Saphir Program cache (biggest gain) |
| Pipelines | `m_graphicsPipelines` | `GraphicsPipeline::getKey(renderPass)` — a `Base::ExactKey`, compared byte for byte | Vulkan GraphicsPipeline cache |
| Samplers | `m_samplers` | `samplerKey()` — a `Base::ExactKey` of the **content** of the `VkSamplerCreateInfo` (every field, the floats by their bits) | Texture sampler cache |

### A failed program is remembered (2026-11-15, owner decisions)

The program cache holds the SUCCESSES. A program whose generation failed left nothing behind, so the next request
generated the GLSL again, compiled it again, wrote the whole annotated source to the log again and notified
`ShaderCompilationFailed` again — at every frame for a caller asked at every frame (the final post-processing pass,
`PostProcessor::executeDirectPostProcessEffects()`), once per instance for a program several instances share.

- `Generator::Abstract::generateShaderProgram()`, after the cache miss, asks `Renderer::hasProgramFailed(key)`: a
  program known to fail is refused at once — nothing generated, compiled or traced — and
  `Generator::Abstract::isKnownFailure()` answers true. A failure of any step (the shaders' code, the vertex format, the
  data layout, the compilation, the pipeline) is recorded by `Renderer::rememberFailedProgram(key)` with ONE error line
  naming the program. Same exact key as the cache (`ProgramKey`), same thread rule (the generators), same lifetime (the
  renderer's).
- One report per failing PROGRAM (its key), not per source: two programs sharing a failing shader report twice.
- Callers asked again and again stay quiet on a known failure: the post-processor's error, the multi-draw indirect
  buffer's failure (graphics doc 26-17), and the renderer's "unable to execute the direct effects" (once per failing episode, re-armed by a success).
- `RenderableInstance::Abstract::setBroken(message)` traces when the instance BECOMES broken: the scene's per-frame
  checks called it again for an instance already broken, for each render target, at every frame. The shadow-casting
  refusal names the renderable and the render target, as the rendering one does.
- **`Core.RendererService.retryFailedPrograms()`** (console, MCP `Renderer_retryFailedPrograms`): forgets the failed
  programs — each one is generated again at its next request — and answers how many. Any thread: the request is a flag
  the owning thread serves at its next `hasProgramFailed()`. For a cause that passed (video memory full when the
  pipeline was created) and for development.
  It also lifts the refusals the instances keep (next section). An instance marked BROKEN — a structural failure —
  stays so.

Measured (Linux, RTX 3070 Ti, GCC Release configured with the fault injection, the validation layer loaded, about 18 s
after the start, `--inject-shader-compilation-failure=NAME` on an empty cache directory):

| | Before | After |
|---|---|---|
| The testbed's `default`, `PostProcessingFragmentShader`: erroneous-GLSL blocks | 3100 to 3182 | 1 |
| — `[Error]` lines | 15 500 to 15 825 | 6 |
| — journal | 21.3 MB (control without a failure: 6.9 MB) | 6.6 MB |
| — calls of `Core::onCoreShaderCompilationFailed()` | one per frame: a web interface opened from it cannot be closed | 1: it opens once and stays closed |
| `light-and-shadow-debug`, `ShadowCastingVertexShader`: erroneous-GLSL blocks | 5 (five programs) | 5 |
| — `[Error]` lines | 19 598 (16 776 "Unable to get ready for shadow casting !") | 30 |
| — journal | 15.3 MB | 6.8 MB |

`retryFailedPrograms()` twice in the `default` run: "1 failed shader program(s) forgotten", exactly one more block and
one more hook call each time. 0 VUID, exit 0 in every run. MCP conformance: 2037 checks, 0 failed. ThreadSanitizer
(`default`, llvmpipe, the command called five times while the scene renders and acts are loaded and unloaded): no
report on the memory or its request flag, no lock-order inversion.
⚠️ Removing `Saphir/Program.hpp` from `Saphir/Generator/Abstract.hpp` (include-what-you-use: a forward declaration is
enough there) broke the two files that used the shader stages through it without including them
(`Saphir/LightGenerator.ShadowMap.cpp`, `Graphics/Material/Helpers.cpp`); a platform file that does the same is found
by its own compiler only.
Peers' round 8 (2026-11-15, engine 13d88cb5 + testbed e5f46b58): macOS (Apple M6, MoltenVK 1.4.2, Apple clang with `-Wdocumentation -Werror`) and Windows (RTX 3500 Ada, MSVC 19.44) build Release and Debug with 0 warning — no platform file broke on the lighter generator header — and pass the same protocol: with a tree
configured for the fault injection, `PostProcessingFragmentShader` failing writes exactly ONE erroneous-GLSL block and
6 `[Error]` lines in 18 s, `retryFailedPrograms()` answers "1 failed shader program(s) forgotten" and exactly one more
block follows; MCP conformance 2037 / 0 on both; 0 VUID, exit 0.

### A failed program refuses its instance for ONE render target; the final pass falls back (2026-11-15, owner decisions)

A BROKEN instance (`RenderableInstance::Abstract::isBroken()`; an atomic of its own since 2026-11-16, bit `BrokenState` of the
flag word before) means "cannot be loaded in the rendering system and must be removed": the
scene components (`Visual`, `MultipleVisuals`, `ParticlesEmitter`, `Beam`, `Path`) answer `shouldBeRemoved()` for a
broken instance and their entity DESTROYS them at its next logic cycle. Until this change a program that could not be
generated broke the instance — whatever the target: measured, four components destroyed and the floor refused for the
main view at every frame because their SHADOW-CASTING program failed (the shadow pass runs first in a frame), and
nothing could bring a destroyed component back.

- **A program failure is now a refusal for that render target and that purpose, nothing more.** The instance keeps two
  small lists beside `m_readyTargets` — `m_refusedTargets` (rendering) and `m_shadowRefusedTargets` (shadow casting): the
  target, the render pass it was tried for and the renderer's retry count then. `getReadyForRender()` and
  `getReadyForShadowCasting()` record the refusal with ONE error naming the renderable, the target and the layer; the
  scene's per-frame checks skip a refused instance first (`isRefusedForRendering()` / `isRefusedForShadowCasting()`: a
  test of an empty vector for every healthy instance) and no longer break an instance for it.
  A failed shadow program: the instance casts no shadow in that target and is drawn everywhere. A failed rendering
  program: the instance is absent from that target, drawn in the others, and still casts its shadow.
- **What lifts a refusal**: the target's render pass recreated (a resize: the program's key changes), or
  `Core.RendererService.retryFailedPrograms()` — `Renderer::failedProgramsRetryCount()` is an atomic count the instance
  compares, so the retry reaches an instance that had stopped asking. Or, since 2026-12-24, a new version of a material written in a
  file (`Material::ShaderReloader::generation()`, topic 46).
- **What makes a READY instance prepare again** (`ReadyTarget`): the same render pass and file generation, a removal from the program
  cache, and the shadow maps switched on when it was prepared without them (2026-12-24: the programs of the shadowed lights were
  never made, and `resolveProgram()` kept a missing program as final). It no longer keeps a miss.
- **Broken stays structural**: no renderable, GPU resources that cannot be created (the skinning buffer, the instance
  VBO), no render pass type. Those still remove the component, as before.
- **The final pass falls back.** `PostProcessor::executeDirectPostProcessEffects()` draws the image the screen shows;
  when the program composed from the display and lens effects cannot be generated, it draws with the program WITHOUT
  effects (the generator's passthrough, which no effect can break) — one error, one warning ("The final image is drawn
  WITHOUT N of its display and lens effect(s)"), then silence. Each pass of them falls back alone. Only when that one fails too is there no picture (the
  renderer's warning, once per episode).

Measured (Linux, RTX 3070 Ti, GCC Release with the fault injection, the validation layer loaded, an empty cache
directory; `getRenderStatistics()` read 10 s after the start; a count on the injection makes the first compilations
fail and the later ones succeed):

| `light-and-shadow-debug` | View list | Shadow lists | Components destroyed |
|---|---|---|---|
| Control | 7 instances, 673 958 triangles | 30 instances, 4 033 408 triangles | 0 |
| `ShadowCastingVertexShader` fails (before this change) | the floor refused at every frame | — | 4 |
| `ShadowCastingVertexShader` fails | 7 instances, 673 958 triangles | 0 | 0 |
| — after `retryFailedPrograms()` (the compilations succeed) | 7 instances, 673 958 triangles | 30 instances, 4 033 408 triangles | 0 |
| `RenderableInstanceAmbientPassFragmentShader` fails once | 6 instances, 673 956 triangles | 30 instances, 4 033 408 triangles | 0 |
| — after `retryFailedPrograms()` | 7 instances, 673 958 triangles | 30 instances, 4 033 408 triangles | 0 |
| — failing at every compilation | 1 instance (the unlit one) | 30 instances, 4 033 408 triangles | 0 |

Fifteen shadow programs fail in that scene (five instances, three shadow maps): each is reported once (90 error lines
in all), then nothing; a retry while they still fail reports each once more.

| `default`, the final pass (`PostProcessingFragmentShader`), a screenshot 12 s after the start | Picture |
|---|---|
| Control | mean luma 120.57, 6295 distinct colours |
| The composed program AND the one without effects fail (no fallback possible: the state before this change) | black: 100 % of the pixels at 0 |
| Only the composed program fails (`…-containing=shrpCenter`) | mean luma 120.57, mean absolute difference from the control 0.01 / 255, no pixel further than 8: the sharpening alone is missing (5541 colours) |
| — after `retryFailedPrograms()` (the compilation succeeds) | 6294 distinct colours, mean absolute difference 0.004 / 255 |

0 VUID and exit 0 in every run. The commit gate is green (GCC Release and Debug, clang, clang-tidy, cppcheck,
include-what-you-use); MCP conformance 2037 checks, 0 failed; ThreadSanitizer (`default`, llvmpipe, the retry asked five
times while the scene renders): no report on the retry count or the refusals, no lock-order inversion.
Peers' round 9 (2026-11-15, engine 31d39b6a + testbed b4414eb): macOS (Apple M6, MoltenVK 1.4.2, Apple clang with
`-Wdocumentation -Werror`, 391 TUs) and Windows (RTX 3500 Ada, MSVC 19.44, 389 TUs) build Release, Debug and the
fault-injection tree with 0 warning and reproduce the two tables: the control lists identical to Linux on both (view 7
instances / 673 958 triangles, shadows 30 / 4 033 408); the shadow program failing — 15 blocks, no shadow, the view
unchanged, 0 component destroyed, and with a count of 15 the retry brings the 30 shadow instances back; the ambient
program failing once — 6 instances in the view, 7 again after the retry; the final pass — one block, one warning, the
picture kept (Windows: mean luma 2.72 against 2.72 for its control, a night scene there; macOS 128.48), and black with
"unable to execute the direct effects" exactly once when the program without effects fails too. MCP conformance
2037 / 0, 0 VUID and exit 0 in every launch. One difference, not a defect: which instance the single ambient failure
refuses follows the order the programs are generated in — the 2-triangle instance on Linux and Windows (673 956
triangles left), the large LOD-0 mesh on macOS (6292 left).

The post-process passes keep their own variant caches, keyed the same way: `CombinePass::m_variants` and
`DenoisePass::m_variants` (a generated fragment shader, its pipeline and per-frame sets per group of effects). They are
looked up once a frame, so the key is a member rebuilt by `buildLookupKey()` through `Base::ExactKey::reset()`, which
keeps its storage. It holds every input of the generated shader (the ordered prefixes, sampler names, context needs and
GLSL snippets; for the denoise pass each target's format and the group's extent). Before 2026-11-01 all three were
keyed by a bare `size_t` hash (caution-points § "A cache keyed by a bare hash").

> [!CAUTION]
> **The sampler cache key is the create-info CONTENT, not the identifier.** It used to be the
> identifier string, which meant the FIRST caller of a given name imposed its sampler on every
> later one — silently, because `getSampler()` skipped the setup lambda on a cache hit. Two call
> sites shared the name `"ShadowMap"` while requesting **opposite** addressing, so every real shadow
> map sampled with `DummyShadowTexture`'s `CLAMP_TO_EDGE` instead of the `CLAMP_TO_BORDER` +
> opaque-white border it asked for. Visible symptom: a broad black band past the edge of a
> directional shadow map's coverage (the border texel ring smeared over the whole exterior), and a
> point-light `samplerCube` fed a compare-enabled sampler — undefined per spec, working only by
> driver leniency. Consequence of the fix: **the setup lambda now runs on every call**, so it must
> stay cheap and side-effect-free, and the identifier is a debug label only — differentiating two
> samplers no longer requires encoding anything in the name.

**Statistics** available at shutdown via `programBuiltCount()`, `programsReusedCount()`, `pipelineBuiltCount()`, `pipelineReusedCount()`.

> [!CRITICAL]
> **These caches OWN their objects; consumers only borrow.** A `shared_ptr` handed out by
> `getSampler()` (and likewise programs/pipelines/layouts) is shared by many users. A consumer's
> teardown must **release its reference** (`m_x.reset()`) — **never** call `destroyFromHardware()`
> on it. The Renderer destroys each cached object **once**, at shutdown (`onTerminate`). Destroying
> a cached sampler from a texture/overlay teardown invalidated it for every other user
> (`VUID-vkDestroySampler-sampler-01082` + invalid descriptors). Fixed Jun 2026 across all
> `TextureResource` types and `Overlay::Surface`; see [`docs/caution-points.md`](../../caution-points.md)
> and [`docs/multi-scene-resource-ownership.md`](../../multi-scene-resource-ownership.md).

> [!NOTE]
> **`Texture2D`'s `-<U><V>` name suffix is now REDUNDANT, and kept as a debug label.** This block
> used to say the opposite of the one above — "the identifier IS the sampler cache key, anything
> that must distinguish two samplers has to appear in the NAME" — and that was true when it was
> written (Aug 2026) and false a day later, once the key became the create-info content. Two
> contradicting CAUTION blocks stood in this file until the second one was reread.
>
> The history is still worth keeping, because it is what the suffix is for: `Texture2D` used the
> bare identifier `"Texture2D"` for every 2D texture in the engine, so when glTF sampler addressing
> was wired in, whichever texture happened to be created first would have imposed its wrap modes on
> all the others. The suffix (`R`/`M`/`C`, appended only when the modes are not the default
> repeat/repeat) fixed that under the old keying. Under content keying the two samplers separate on
> their own, so the suffix no longer carries correctness — it only makes the two entries legible in
> a capture. ⚠️ Do not restore the old rule: putting distinguishing state in the NAME is now
> pointless, and a name that varies per material fragments nothing but the debug labels.

### Every sampled texture has a mip chain — the animated ones too (Sep 2026)

`Texture2D` builds `min(Image::getMIPLevels(w, h), Core/Graphics/Texture/MipMappingLevels)` levels, and since
2026-09-25 so does `AnimatedTexture2D` (one chain per frame layer; the upload blits every layer's,
`ImageTransferOperation`). It had ONE level: the ocean's animated normal map was sampled at full resolution at
every distance and the sea read as noise past a few dozen metres (owner: "the filtering on the water is
disgusting"). A good sampler (linear, anisotropy 8) cannot hide a missing chain. ⚠️ `CubemapMovieResource`
is unchecked.

### Texture addressing comes from the ASSET, not from a global default

`TextureResource::Abstract` carries a `WrapMode` per axis (`setWrapModes()`, defaults repeat/repeat
— the Vulkan **and** glTF default), consumed once when the sampler is built and never revisited, so
it must be set BEFORE creation on hardware, exactly like `enableSRGB()`.

⚠️ Ignoring an asset's addressing does not fail loudly — the texture simply TILES where the asset
asked for a clamp, which silently corrupts anything authored with a border. Measured on the Khronos
`TextureTransformTest`, whose scaled quads repeated instead of showing their grey border once; the
fix moved **51 %** of those two quads' pixels while leaving the quads whose UVs stay inside [0,1]
**bit-identical**. That last point is the useful one for judging regression risk: addressing is
observable ONLY where UVs actually leave [0, 1], so content that stays in range renders identically
whatever it declares (`MetalRoughSpheres` declares clamp on both axes and does not move).

### Persistent (on-disk) Caches — the Renderer owns the pipeline-cache and texture-cache I/O

The three caches above live for **one run**. Three caches survive across runs, and the disk I/O of
**two** of them is implemented in this directory:

| On-disk cache | Setting | Default | Owns the object | Does the disk I/O |
|---|---|---|---|---|
| `VkPipelineCache` (driver blob) | `Core/Graphics/Shader/EnablePipelineCache` | **true** | `Vulkan::Device` | **`Graphics::Renderer`** |
| SPIR-V binary cache | `Core/Graphics/Shader/EnableBinaryCache` | **true** (flipped Aug 2026) | `Saphir::ShaderManager` | `Saphir::ShaderManager` |
| BC7 texture cache | `Core/Graphics/Texture/EnableTextureCache` | **true** (added Aug 2026; it had NO setting before, it was on whenever the GPU reported `textureCompressionBC`) | **`Graphics::TextureCache`** (Renderer sub-service) | **`Graphics::TextureCache`** |
| Generated-GLSL dump (NOT a cache) | `Core/Graphics/Shader/EnableSourceCodeDump` | `false` | `Saphir::ShaderManager` | a DUMP — nothing ever reads it back; renamed Aug 2026, the old `EnableSourceCodeCache` key is silently ignored (no migration) |

**The part that lives here.** `Renderer::loadPipelineCache()` runs right after the device is
acquired — a cache **must exist BEFORE any pipeline is created**, so do not move that call; it
creates the empty live cache at once and restores the stored blob on a worker
(`m_pipelineCacheRestore`, Oct 2026: a driver may compile the whole blob there, 114 s on MoltenVK
with a cold Metal cache) — and `Renderer::savePipelineCache()` runs in `onTerminate()` after
`waitIdle()` and after joining that worker, when every pipeline the run compiled is in one of the two
caches (merged for the save). Design: [`../vulkan/18-…`](../vulkan/18-vkpipelinecache-the-driver-cache-the-engine-now-owns.md)
§ "The asynchronous restore". Measured on `material-debug` (294 graphics pipelines,
RTX 3070 Ti): driver disk cache OFF = **5 702 ms**, driver disk cache OFF but the engine cache
restored from disk = **31 ms** (182×, 7.4 MB blob); with the driver cache active, 33 ms. The blob
is never handed to the driver raw — the application header, the load marker and the
write-then-rename are each answering a real crash mode: full rationale in
[`src/Vulkan/AGENTS.md`](../../../src/Vulkan/AGENTS.md) § "VkPipelineCache".

**The binary cache, for context only** — no Graphics code touches it. Same demo, 232 shader
modules: **393 ms** with the cache OFF → **10.3 ms** warm (38×, 383 ms saved), and the cold run
that WRITES the 232 blobs costs 391 ms, i.e. nothing — there is no first-launch penalty, which is
why it is now on by default. It is safe to leave on because an application header, including a
**toolchain identity hash** (glslang version + SPIR-V generator version + client/target
environment pair + engine version), is validated in full before any byte reaches Vulkan. See
[`src/Saphir/AGENTS.md`](../../../src/Saphir/AGENTS.md).

**The BC7 texture cache, also implemented here** — `Graphics::TextureCache`, a sub-service of the
`Renderer`, stores the BC7 mip chains produced by the pixel path in
`~/.cache/<app>/texture-cache/` with a `.bc7cache` extension (⚠️ **not** `TextureCache/` — several
documents have claimed that directory name and it has always been wrong). Same demo
(`material-debug`, all 10 options, RTX 3070 Ti, Release): cold cache = **231 mip-level
compressions, 7 705 ms** of BC7 compression → warm cache = **0 compressions, 0 ms**. That makes it
the single biggest on-disk saving of the three — more than the `VkPipelineCache` (5 702 → 31 ms)
and about twenty times the SPIR-V binary cache (393 → 10.3 ms). Full contract: § "The two BC7
sub-services" below.

`--clear-renderer-cache` (renamed from `--clear-shader-cache`) clears **all three** on-disk
renderer caches: the SPIR-V binary cache, the `VkPipelineCache` blob, and — since Aug 2026, in
`TextureCache::onInitialize()` — the BC7 texture cache.

⚠️ **An absent cache file is the nominal first-launch state, not an error.** `loadPipelineCache()`
checks `std::filesystem::exists()` before reading, and the `--clear-renderer-cache` branch guards
each `IO::eraseFile()`; without that, the one launch where the blob and the `.loading` marker are
*supposed* to be missing printed an IO error per file — on every fresh install, since the cache is
enabled by default. See [`docs/caution-points.md`](../../caution-points.md) § "Flipping a
default to ON runs a path nobody had ever run".

### Renderable-Level Cache

Each `Renderable::Abstract` maintains a program cache per render target:

| Member | Type | Purpose |
|--------|------|---------|
| `m_programCache` | `Map<RenderTarget → Map<ProgramCacheKey → Program>>` | Programs for this Renderable |
| `m_programCacheMutex` | `std::mutex` | Thread-safe access |

**Key principle**: Programs are cached at Renderable level, not per-instance. All `RenderableInstance` objects sharing a `Renderable` share its cached programs.

**ProgramCacheKey** identifies a unique program configuration:
- `programType`: Rendering, ShadowCasting, TBNSpace
- `renderPassType`: Ambient, directional, point, spot lights
- **`renderPassIdentity`**: `Vulkan::RenderPass::cacheIdentity()`, never the handle, which the driver reuses (CRITICAL for pipeline compatibility)
- `layerIndex`: Material layer
- `isInstancing`: Unique vs Multiple rendering
- `isLightingEnabled`, `isDepthTestDisabled`, `isDepthWriteDisabled`: Instance flags

See: `Renderable::Abstract::findCachedProgram()`, `cacheProgram()`, `ProgramCacheKey.hpp`

> [!CRITICAL]
> **A shared cached program does NOT make an instance ready.** Some descriptor sets the
> sealed pipeline layout demands are **per instance** — today the skeletal skinning SSBO
> (`SetType::PerModel`). `isReadyToRender()` / `isReadyToCastShadows()` therefore also test
> `isMissingSkinningResources()`, and `getReadyForRender()` /
> `getReadyForShadowCasting()` both call `prepareSkinningResources()` before generating
> anything. Skipping that test let a second instance of a skeletal mesh be drawn without its
> `PerModel` set — which shifted every following set one slot down (Aug 2026, see
> [`docs/caution-points.md`](../../caution-points.md) § Vulkan Validation and
> [`src/Saphir/AGENTS.md`](../../../src/Saphir/AGENTS.md) § "Descriptor set binding contract").

### Window Resize and Render Pass Handle Invalidation

> [!CRITICAL]
> **When the window is resized, the swapchain is recreated with a NEW render pass!**
>
> This means ALL cached programs for the main view become stale because their `ProgramCacheKey::renderPassIdentity` no longer matches the current render pass.

**Problem scenario (before fix):**
1. Window resize → swapchain recreated → new render pass
2. `isReadyToRender()` checked `hasAnyCachedPrograms()` → returned `true` (old programs exist)
3. `render()` tried to find program with the NEW identity → failed
4. Error: "There is no suitable render program for the renderable instance"

**Solution:**
The `isReadyToRender()` function now validates that cached programs have a matching render pass:

```cpp
bool Abstract::isReadyToRender (const std::shared_ptr< RenderTarget::Abstract > & renderTarget) const noexcept
{
    // ...
    const auto renderPassIdentity = renderTarget->framebuffer()->renderPass()->cacheIdentity();
    return m_renderable->hasAnyCachedProgramsForRenderPass(renderTarget, renderPassIdentity);
}
```

**Code references:**
- `Renderable/Abstract.cpp:hasAnyCachedProgramsForRenderPass()` - Validates the render pass identity against cached keys
- `RenderableInstance/Abstract.cpp:isReadyToRender()` - Uses that validation
- `Vulkan/SwapChain.cpp:recreate()` - Creates new render pass on resize

**Since 2026-10-28 the per-frame readiness is lock-free** (owner: the CPU of a 3 600-instance city). Each instance
records what ITS OWN preparation succeeded for — `m_readyTargets` for the rendering programs (`getReadyForRender()`),
`m_shadowReadyTargets` for the shadow programs (`isReadyToCastShadows()`'s first success) — as (target, render pass
handle, **program cache generation**). The generation (`Renderable::Abstract::programCacheGeneration()`, an atomic bumped
by `clearProgramCache()` / `clearAllProgramCaches()`, never by an addition) is read BEFORE the preparation, so a removal
during it prepares again. Since 2026-12-24 a fourth number is part of it, `Material::ShaderReloader::generation()`: it changes when
an edited material file is taken ([topic 46](46-materials-written-in-a-file.md)). `isReadyToRender()` and the shadow fast path
compare them: no lock, no key, no cache
lookup (they took the cache's shared lock and walked the target's programs, or built a key with a `dynamic_cast` and a
layout hash per layer, for every instance of every list of every frame). Two more per-draw costs went the same way:
`DescriptorSetLayout::getHash()` is computed once at creation (the bindings cannot change after it), and the instance
resolves its renderable's `SkeletalDataTrait` once at construction (`m_skeletalData`). Measured: `city` side 128 by day,
the render thread's CPU per frame, 5 interleaved runs each, no CEF, no layer (RTX 3070 Ti, 1920×1080): **14.42 →
11.87 ms (median, −17.7 %)**, every pair lower, the ranges disjoint (13.8-15.0 vs 11.6-13.1).
