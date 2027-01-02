# Caution Points

Critical warnings, known pitfalls, and hard-won lessons for Emeraude Engine development.

## Table of Contents

- [Graphics/Material System](#graphicsmaterial-system)
- [Ray Tracing / Acceleration Structures](#ray-tracing--acceleration-structures)
- [Resources / Loaders](#resources--loaders)
- [Animation](#animation)
- [Scene Rendering](#scene-rendering)
- [Shader/GLSL Pitfalls](#shaderglsl-pitfalls)
- [Build / Compiler](#build--compiler)
- [Platform-Specific](#platform-specific)
- [Vulkan Validation](#vulkan-validation)
- [Console / MCP](#console--mcp)
- [Concurrency / ThreadSanitizer](#concurrency--threadsanitizer)

---

## Graphics/Material System

### Fixed: a black background turned what is lit white, and the exposure followed the resolution (2027-01-02)

**Symptom**: a scene without a sky, its ground under 5000 lx drawn at 255, black above; the same atrium 0.53 EV darker on a 1920 × 1080 window than window-less at 1280 × 720. No error, no validation message.
**Cause.** The auto-exposure averaged the logarithm of the whole picture, black floored at 1e-4 nit, through a chain reduced by 4 per pass. Each black pixel weighed seven orders of magnitude; a level that is not exactly 4 × the next left texels no tap
read (77 % of the picture at 1280 × 720).
**Fix.** A histogram of every texel, the black ones left out, averaged between two percentiles (graphics doc 13-12 § 49).
**The lesson.** A reduction by fixed steps covers the whole picture only when every level divides exactly: count what it reads, or read everything once in a compute pass. And a meter that must be proven takes an input whose answer is known (a white
ground under a known illuminance), not a scene that looks right.

### Fixed: the lens styles erased the anti-aliasing — an effect that re-reads the image after others (2026-12-23)

**Symptom**: none reported, no error: 8 of the 13 camera presets had no FXAA nor sharpening. Found by a test that listed
`FXAASharpen` twice (that one did not compile).
**Cause.** The direct effects shared one shader and one source image; `ChromaticAberration`, `Pixelation` and `VerticalJitter`
write the pixel from the SOURCE, so what came before them was computed, then lost. "At most one per stack" was written in a
comment, and the presets broke it.
**Fix.** Such an effect starts a pass and reads the previous one's result (graphics doc 13-12 § 47).
**Rule**: an effect that writes the fragment without having read it returns `true` from `overrideFragmentFetching()`.

### Fixed: SSGI's horizon search hid the sky from an open floor, more or less with the view (2026-12-24)

**Symptom** (`default`, screen-space lane): after a camera turn, a straight step across a plain floor, on the old edge of
the screen, for ~110 frames. Every open ground was too dark (128 where the traced lane gives 162).
**Cause.** The visibility V of an open plane is 1 from every view; it was not. The slices were uniform on the SCREEN, a
sample carried its nearest texel's depth at another UV, and a clamp to 1 cut the noise on one side. The history only laid
two wrong values side by side: shortening it hides nothing on the first picture.
**Fix.** Slices uniform around the view vector, the depth interpolated at the sample's UV, V = visible arc / open arc
(graphics doc 13-12 § 18: the measurements, the known gaps).
**Rules.** Test a screen-space visibility on a plane FIRST, from several views, at 1 m and at 2 km, at a silhouette, under
an orthographic camera: the answer is known without a reference picture. A point interpolated between two depths across a
silhouette exists nowhere: never let it carry a full weight. `mix(a, a, t)` is not `a`: write `a + (b - a) * t`. A defect
the temporal history SHOWS is not the history's until the raw estimate is proven the same in both views.

### Fixed: a half-resolution pass read the G-buffer on a texel CORNER — SSGI's 10 px grid at 1280 × 720 (2026-11-24)

**Symptom** (`jungle-ruins content=full-stage`, the screen-space lane, Windows and Linux): a thin line every 10 px across and
every 45 px down over sloped ground, locked to the screen, at 1280 × 720 only (nothing at 1024 wide). SSAO drew the
same lattice, far weaker.
**Cause.** The centre of a half-resolution pixel is the corner four full-resolution texels share. Read there with the
G-buffer's NEAREST samplers (`texture(depthTex, vUV)`) or by `texelFetch(…, ivec2(vUV * size), 0)`, the texel
returned hangs on the rounding of the interpolated UV; the position unprojected at `vUV` with that depth is half a
texel off its surface, on one side or the other with the pick. The rounding repeats with twice the odd factor of the
reduced size (640 = 2⁷ · 5 → 10 px).
**Fix.** `Effects/Shared/GBufferTexelGLSL.hpp`: `emGBufferTexel()` names the texel by integer arithmetic on
`gl_FragCoord`, `emGBufferTexelUV()` gives its centre; SSGI (both passes) and SSAO read their centre from that texel
and unproject at its centre. Far slope, profile folded on 10 px: 1.573 → 0.009 on Linux, 7.908 → 0.016 on Windows
(its own captures); no lattice on macOS. Verified on the three OS on 2026-11-24; not run on AMD.
**Rule.** A pass smaller than the G-buffer NEVER reads it at `vUV`: graphics doc 13-12 § 45 (the measurements, the
two traps of the measurement). The other reduced passes still do: item `reduced-passes-name-their-gbuffer-texel`.

### Fixed: SSAO darkened the open sea by 20-30 % and striped it on Intel (2026-10-27)

**Symptom** (`water-world`, screen-space lane; found by the macOS peer's slot sweep — only `AmbientOcclusion` removed a
horizon "stair-step"; Windows: static 13-px row stripes on the Intel iGPU only). Linux, 400 m up, exposure pinned: the far
sea 46.0 luma at a 25 km view distance (55.4 at 4 km) against 69.1 with the AO slot off. The ray-traced lane (RTAO):
76.9 against 77.0 — an open sea takes no occlusion.
**Three causes, three fixes (item `ssao-darkens-open-sea-at-distance`, closed the same day):**
1. **The constant 0.025 m bias under the depth buffer's own step.** The occlusion test now uses `max(bias, 2 × step)`,
   the step measured per pixel through the frame's reconstruction (`depthStepMetres()`: one float ulp of the stored depth,
   in metres; on the sea at 1-3 km 5-25 cm). Far sea 46.0 → 61.3 (25 km), 55.4 → 65.4 (4 km). Identical by construction
   closer than ~145 m (2 steps under the bias). ⚠️ The step was MEASURED, not computed from n/d²: the textbook estimate
   (0.6-2.4 m at 1-2 km) overstated it ten times — a confidence fade built on it had no effect and was dropped.
2. **The kernel rotation `fract(sin(dot(vUV, …)) * 43758.5453)`**: a sin() whose precision is the GPU's own — Intel's
   static 13-px stripes. Now the engine's interleaved gradient noise on the pixel coordinates (`EMEN_MARCH_DITHER_GLSL`).
3. **Screen-space AO is view-dependent**: at grazing angles the wave crests in front of a sample count as occluders —
   the remaining ~11 %, not removed by the bias, nor by orienting the hemisphere along the depth-reconstructed normal
   (tested: no change). Open water now REFUSES the post-process AO: `StandardResource::setAOResponse()` (new, material
   UBO `aoResponseParameters.x`, slot 144, UBO 144 → 148 floats; JSON `AOResponse`), 0 on the demos' ocean material.
   Far sea with SSAO 69.1 = without. The AO response was FORCED to 1.0 for a material without an AO texture before.
**Proof** (Linux, validation layer loaded): `water-world` both lanes, `asset-loader` (DamagedHelmet, AO texture: response
= aoIntensity × 1.0), `relief` (close AO intact: the grooves still occluded), `liminal` — 0 `VUID-`. **Three OS**
(engine `640d1f7b`): the M6's diagonal step and row streaks gone (Δ 12.3 → 1.7, streak 1.13 → 0.33, = AO off); the Intel
iGPU's 13-px stripes gone (row RMS 2.4-2.8 → 0.6, autocorrelation 0.9 → 0.36), its far sea 51.8 → 74.1 against 74.0 without
AO; NVIDIA screen-space lane equal on and off; `relief`'s AO intact on all three, no periodic pattern (spectrum peak at
the cobblestone scale); MSVC Release + Debug, MoltenVK, 0 `VUID-`. A better screen-space AO (GTAO) is its own item,
`ssao-ground-truth-horizon-based`.

### Fixed: the direct specular had no geometric specular antialiasing — sun glints burst under the motion blur (2026-10-27)

**Symptom** (`water-world`, TAA off, owner): facing the sun or the moon, the glints on the water doubled in brightness
while the camera moved — above all SLOWLY — and dimmed back when it stopped.
**Attribution** — runtime A/B on settings copies, the owner judging the motion by hand: the RTR temporal accumulation
off changed nothing; the MOTION BLUR off removed it; the motion blur on with the RTR accumulation off brought it back.
⚠️ A scripted motion (`setPosition` at ~25 Hz) is NOT a camera motion for this test: it changed the framing of the
captures, and its numbers compared two different views.
**Cause.** The Tokuyoshi & Kaplanyan filter (σ² 0.25, κ 0.18) widened only the roughness WRITTEN TO THE G-BUFFER
(RTR, SSR); the direct lights' BRDF (`LightGenerator.PBR.cpp`) read the material's raw roughness. On the FFT ocean's
normal map, whose normal varies within the pixel, a sub-pixel facet at the GGX peak filled the WHOLE pixel: rare
one-pixel glints tens of times above white, their surplus hidden by the tone curve's saturation. The motion blur is
off below 0.5 px (`minVelocityPixels`) and gathers ±½ of the motion beyond, so the slightest motion spread each glint
over 2-3 pixels still saturated — the visible area doubled or tripled at once. Fast motion spreads it below
saturation, hence "above all slowly". The motion blur was right; its input was aliased.
**Fix.** `LightGenerator::specularAntialiasedRoughness()` — the single implementation, called by the G-buffer write
and by the direct lights (every lobe of the base layer reads `pbrFilteredRoughness`). ⚠️ Emitted at the top of the
light pass: BEFORE the `discard` of an unlit fragment (derivatives need uniform control flow) and before the
two-sided flip of N (a flip boundary would read as a huge variance).
**Measured** (still camera facing the glint, 3 captures each, crop of the glint area, residual over a 9 × 9 median):
glint pixels (> 40/255) ~19 000 → ~152 000, saturated pixels ~70 → ~3 800 — the glitter is now a SUN PATH along the
waves instead of sparse dots; 0 `VUID-` with the validation layer loaded. Owner: "le rendu est beaucoup mieux de base"
and no burst in motion any more. **Three OS** (engine `33df4a4a`, 2026-10-27): macOS M6 and Windows (RTX 3500 Ada RT lane,
Intel iGPU screen-space lane) green — builds 0 warning, 0 `VUID-`, every light-pass pipeline compiled, the glitter a sun
path (isolated one-pixel glints 3-7 % of the glint pixels on the M6), `relief` with 0 black / non-finite pixel.
**Its cost on the Intel iGPU (2026-11-02, Windows-PA, Raptor Lake UHD, driver 32.0.101.7088, `reflexion-debug`
1280×720): ScenePass +0.8 ms (8.45 → 9.22, 1.7 % of a 46 ms frame); nothing measurable on the RTX.** Split by
throwaway patches, 3 launches per point: the whole cost is the explicit `dFdx`/`dFdy` of a COMPUTED value — the
filter's arithmetic alone is free, and every derivative form costs the same (fine or coarse, of the normal map or of
the interpolated TBN axis, before or after the reach discards). The compiler's statistics
(`VK_KHR_pipeline_executable_properties`) show no cause on the directional pass (same SIMD widths, no spill, ±3
instructions); on the point and spot passes the block does cost codegen (the mid-size variants lose their SIMD32
executable, the `Full` / `ShadowMap` SIMD16 variants spill 448-1216 bytes of scratch). The directional pass has no
`discard`, so its cost is not helper lanes after a discard; the hardware mechanism was not identified (no vendor
profiler was used). **Owner decision 2026-11-02: the
cost is accepted** — the alternatives were the G-buffer's filtered roughness read back in the light pass (a
same-render-pass read) and a texture-space prefilter (Toksvig / LEAN).
**The point and spot passes, timed (2026-12-19, Windows, the same Intel iGPU and driver, engine 71e6a3c6, Release,
window-less 1280×720, layer off, GPU profiler on):** one binary with a throwaway switch that gave ONLY the point and
spot passes the raw roughness (the clear coat's too), arms alternated A B A B A B, one cache directory per arm, per
launch the median of 16 `getGPUTimings()` readings after the compiles settled. The stub was proven in the shaders (the
SPIR-V keeps the names): `pbrFilteredRoughnessNormalDdx` in 24 / 24 point and 24 / 24 spot fragment shaders with the
block, 0 / 24 and 0 / 24 without, 30 / 30 directional in both. `light-and-shadow-debug` (a sun with CSM, a point light
and a spot light, both shadowed): ScenePass **52.83 → 52.51 ms (−0.32, 0.6 %)**, arms not overlapping, twice (the
first series −0.31); the frame 93.73 → 93.36. `labyrinth` (ceiling spots without shadows): 6.33 → 6.15, inside the
spread of one arm (0.43 ms): not measurable. The codegen loss seen in the compiler's statistics does not turn into a
larger cost than the directional one. **Owner decision 2026-12-19: accepted** as for the directional passes; the block
stays GLOBAL. Unity HDRP and UE5 make it opt-in per material (HDRP's "Geometric Specular Anti-aliasing", the same
screen-space variance kernel; UE5 through the material); this measurement does not justify a per-material switch.
The run: `docs/rundb/2026-12-19-uhd-raptor-lake-direct-specular-aa-point-spot.md`. The whole Intel bisect it belongs
to: graphics doc 13-12 § 46 (`46-the-intel-igpu-frame-time-bisect.md`).
**Completed the same day — every specular consumer of the roughness, except the sheen** (closes the item
`specular-antialiasing-at-the-source`, opened 2026-09-23):
- the AMBIENT pass filters ONE roughness (`LightGenerator::AmbientFilteredRoughness`) read by the split-sum lookup AND the
  G-buffer write (SceneRendering no longer computes its own), from the UNTURNED normal (`ambientPerturbedNormal`, or the
  view-space geometric one — which the ambient pass therefore always requests now);
- the prefiltered environment's LOD (`StandardResource`: the bindless reflection and a dynamic probe's cubemap,
  `SurfaceReflectionRoughness`) along the unturned world normal `reflectionNormalRaw`;
- the CLEAR COAT, along its own normal (its map, else the base's): its direct lobe (`PBRClearCoatFilteredRoughness`) and its
  environment LOD (`SurfaceClearCoatReflectionRoughness`). **The sheen is NOT filtered** (owner decision 2026-10-27, as
  Filament: a soft retro-reflective Charlie lobe that hardly aliases).
Left raw ON PURPOSE: the low-quality reflection (no per-pixel normal there), the transmission LODs (another lobe), the
reflectivity participation mask, the ray-traced material data (no derivatives in a ray). ⚠️ Known and unchanged: the
shore foam's roughness (`SurfaceRoughnessFoamed`) is emitted AFTER the environment sample, so the ocean's environment LOD
reads the unfoamed roughness while its split-sum reads the foamed one; and a coat WITHOUT its own normal map still takes
the base's environment colour. Runtime 2026-10-27, the validation layer loaded: `water-world`, `asset-loader` (CarConcept's
clear-coated paint, DamagedHelmet), `relief`, `liminal` (clear coat) — 0 `VUID-`, every program compiled, 0 black pixel.

### Fixed: the ocean stopped compiling — the model scale was requested for transmission EXCEPT depth-based opacity (Sep 2026)

`'svModelScale' : undeclared identifier` in `RenderableInstanceAmbientPassFragmentShader` (the CEF Shader Debugger
opened by itself on `terrain`): commit `2b7a0060` (Beer's law over the world thickness, 2026-09-24) moved the
`ShaderVariable::ModelScale` request of the grab-pass path into a block that excluded depth-based opacity, because
that Beer term reads the water column in metres. But the grab-pass REFRACTION scales its ray by the model scale
(`gpRayScale`) either way — `water-world`'s ocean (transmission + depth-based opacity) was broken since.
**Fix:** requested for every transmissive material. ⚠️ Verifying a shader-generation change on the demos one
already has in mind is not verification: a material combination it did not think of breaks elsewhere.
The erroneous GLSL is on stderr (`START OF ERRONEOUS GLSL`): a log that redirects stderr elsewhere hides it.

### Fixed: an animated texture had ONE mip level — the sea was noise past a few dozen metres (Sep 2026)

> **Symptom (owner, 2026-09-25):** "the filtering on the water is disgusting", then "is the mipmapping active on the
> water?" — it was not.

`AnimatedTexture2D::createTexture()` built its image with `mipLevels = 1`: the animated normal map of the ocean was
sampled at full resolution at every distance (the sampler was right: linear, anisotropy 8, nothing to read), worse
once `terrain` tiled it once per metre. **Fix:** the full chain, as `Texture2D` builds (`getMIPLevels()` capped by
`Core/Graphics/Texture/MipMappingLevels`, plus `TRANSFER_SRC` for the blits); the upload already blits every layer's
chain (`ImageTransferOperation`). 0 VUID. (Since 2026-10-21 every layer's chain is filtered on the CPU and uploaded as
it is — `MipChain::build()`, graphics § 39 § The mip filter — and the image needs no `TRANSFER_SRC`.) ⚠️ `CubemapMovieResource` (animated cubemaps) has not been checked.


### The UV transform table is INDEXED — the component picks a slot, it does not own one

> **What it replaced (2026-09-14):** six fixed `vec4` pairs in the material UBO, one per component
> type — albedo, roughness, metalness, normal, AO, emissive — and a `switch` in
> `transformedTexCoords()` whose `default:` returned the PLAIN coordinates. Fourteen component types
> fell through it, so `KHR_texture_transform` on a sheen, clear coat, specular, iridescence,
> transmission or volume map was parsed, sometimes logged, and dropped.
>
> **Why indexed rather than wider:** measured over **1347 materials** (Khronos corpus + project),
> only **38** declare any UV transform at all, **31 of those declare exactly ONE** shared by every
> map they carry, and **none declares more than three**. Widening the fixed table to all twenty
> component types would have cost 160 floats for the benefit of 2.8 % of materials; a four-entry
> table plus one index per component type costs 60 and serves every one of them.
>
> **The layout:** `uvwTransform[4]` (scale.xy, offset.zw), `uvwRotation[4]` (cos, sin), and
> `uvwIndex[7]` — one float per `ComponentType`, packed four to a `vec4`. **Slot 0 is always the
> identity**, so a component that declares nothing indexes it and comes out unchanged.
>
> ⚠️⚠️ **The index is a VALUE in the UBO, never a GLSL literal.** The slot POSITION is a function of
> the ComponentType and is identical for every material, so that part is a literal; the entry it
> holds is per-material and must not be. The program cache keys on the descriptor layout and the
> material flag bits, never on values — two materials with the same layout share a program, and a
> baked index would serve one material's transform to the other. Same rule as every other per-material
> value.
>
> ⚠️ **The trig stays on the CPU**, resolved once per material in `syncComponentUVWTransforms()`: the
> angle is a material constant, and a `sin`/`cos` in the shader is paid per pixel per frame forever.
>
> ⚠️ A material declaring more than three distinct transforms keeps the identity on the surplus maps
> and **says so once** in the log. A wrong transform would be worse than an absent one, and silence
> worse than both.
>
> **The control for any change here is `TextureTransformTest`** — the only asset in the bench that
> declares a rotation, and the one that exercises offset, scale and clamp together. The rewrite left
> it **bit-exact** (0.00 % of pixels, delta 0), as did `MetalRoughSpheres` and `WaterBottle`. If it
> moves, the table is wrong.

### A `PixelFactory::Color` CLAMPS to [0,1] — so it cannot carry a factor that may exceed 1

> **Symptom:** a material parameter that the format explicitly allows above 1.0 renders as though
> it were exactly 1.0. No warning, no log line, nothing in the shader to blame — the value is gone
> before the material ever sees it.
>
> **Root cause:** `Color< float >`'s constructor runs every component through `Math::clampToUnit`
> (`emeraude-base/src/PixelFactory/Color.hpp:78`). That is correct for a COLOUR and wrong for a
> MULTIPLIER, and the two are easy to confuse because the glTF field is called
> `specularColorFactor`.
>
> **Measured (2026-09-14):** `KHR_materials_specular` allows `specularColorFactor` above 1 so a
> material's IOR cannot cap its specular response, and `SpecularTest`'s seventh row exists to check
> it — its last sphere must read as a mirror ball. Through a `Color` the row was **flat**:
> 9.33 / 9.35 / 9.05 / 8.87 out of 255. Carried as a `Math::Vector< 3, float >` it becomes
> **10.22 / 26.42 / 47.13 / 70.95**, a monotone ramp, while the six other rows stay identical to
> the hundredth — the control.
>
> **The rule:** a value the format calls a *factor*, *weight*, *gain* or *scale* goes in a
> `Math::Vector`, never a `PixelFactory::Color`, however colour-shaped its name. Do NOT widen
> `Color` to fix a case like this: it is a foundation type whose [0,1] contract is relied on
> everywhere. Add the overload that takes the vector, as `setSpecularColor()` does.
>
> ⚠️ Energy conservation is not what is at stake, and checking it is not enough to clear this:
> the shader already clamps the RESULT (`F0 = min(dielectricF0 * specularColor * specularFactor, 1)`).
> It was the TRANSPORT of the authored value that was lossy.

### A shared-UBO bank that fills up takes a material's MESH out of the scene — FIXED 2026-09-14

> **Symptom:** an asset with many distinct materials renders with **geometry missing**. No VUID, no
> black frame, no missing-resource warning; the object simply is not there, and a grid of test cells
> just looks sparser than the reference. The log carries `Unable to add the PBR material to the
> shared uniform buffer !` (`… the material …` since the family level, 2026-12-28), one line per
> lost material and with no total, which reads like a
> cosmetic complaint.
>
> **Root cause:** `SharedUniformBuffer::computeBlockAlignment()` sizes the bank from a **hard-coded
> 65536** (`src/Graphics/SharedUniformBuffer.cpp:86` — the device's `maxUniformBufferRange` sits
> commented out on the same line), `addElement()` returns false once every seat is taken, and
> `Material::Abstract::getSharedUniformBuffer()` (of `Material::Interface` until 2026-12-28) states the
> consequence in its own comment: the
> material **fails to load entirely, removing its sub-meshes from the scene**.
>
> **The arithmetic, and why it MOVES:** seats = 65536 / (material block aligned to
> `minUniformBufferOffsetAlignment`). The block is **416 bytes** today and alignment is 64 on this
> NVIDIA device ⇒ 448 ⇒ **146 seats**. The block was 320 bytes before `KHR_texture_transform`'s
> rotation added a second block of 6 vec4 in Aug 2026, i.e. **204 seats**. Every future material
> field narrows the ceiling again, and nothing announces it.
>
> **Measured (2026-09-14):** both Khronos iridescence grids declare 344 untextured materials — all
> in the same `MaterialStandardResourceSimple` bank — and **197 of them (indices 146…342) fail**.
> Isolated spheres read 203…216 with a seat and 19.8…31.1 without, against a background of
> 16.7…32.7: **57 % of each grid is absent from the scene.**
>
> ⚠️⚠️ **The trap when you go to verify it:** a sphere whose material failed shows whatever is
> BEHIND it, and in a 7×7×7 grid that is almost always another sphere. A naive per-cell probe
> therefore reports the missing half as *saturated and correlated with its declared parameters* —
> a plausible, publishable, completely wrong reading. Restrict the measurement to cells with
> **nothing in front of or behind them** before concluding anything.
>
> **Do not** diagnose this as an unwired material feature: it looks exactly like one, the same way
> the resource-key collapse did (see *Fixed: an asset NAME was used as a resource identity*).
> Count the `Unable to add` lines and compare with the asset's material count first.
>
> **Fixed 2026-09-14**, two halves:
> 1. `SharedUniformBuffer::bankSize()` is now the single place a bank's size is decided, and it is
>    `min(maxUniformBufferRange, 65536)`. ⚠️ **The device limit is a CEILING, never the size to
>    allocate** — desktop AMD reports it in the gigabytes, and *allocating that* is the defect the
>    old `TODO: this doesn't work with desktop AMD graphics card` note was about, which is why the
>    limit had been commented out in favour of a bare constant. Honour a device that offers less;
>    cap one that offers absurdly more.
> 2. `addElement()` allocates **another bank** instead of returning false, which is what this
>    class's own sizing comment always claimed it did. Capacity comes from more banks, never from a
>    bigger one.
>
> ⚠️ **Why both bank vectors are `reserve()`d to `MaxBankCount` at construction, and why that is
> load-bearing:** a material writes its own block through `writeElementData()` from the logic
> thread while another material is still loading and may be adding a bank. Reserved, a `push_back`
> can never reallocate, so a reader indexing a bank that already existed when it got its seat is
> safe. Remove the reservation and the growth becomes a use-after-free that only shows under
> concurrent loading.
>
> **The ceiling (2026-10-28): 256 banks** (16 MiB at the 64 KiB bank, the frame-in-flight regions inside; 113 material or spot
> light blocks per bank, 28 928 in all). It was 64 (7232 spot lights): `city` at side 128 asked 7508. A bank is
> allocated only when the previous ones are full, so the ceiling costs nothing below it (the two vectors reserve 256
> pointers). Beyond it a light is refused alone (`LightSet`, scenes doc 16), a material fails to load.
>
> **Measured after the fix**, same scene: zero `Unable to add` lines, zero VUID, and the isolated
> seat-less spheres go from 19.8…31.1 (the backdrop) to **30.1…217.2, mean 187.9** — the grid is
> complete, and its pastel iridescence is visible for the first time.

### ⚠️ A material flag nobody names may still be read: `flags()` enters the keys of the programs (2026-12-28)

> **What nearly happened:** the flag `UseTangentSpace` was listed as dead (one writer,
> `ShaderResource::parseRequirements()`; two readers, `usingNormals()` and `usingTangentSpace()`, themselves without a
> caller in any repository) and its removal was decided with theirs. Without it, two materials written in a file with
> the same text, parameters and textures, one requiring `TangentSpace` and the other not, would have shared ONE cached
> program: the second drawn with the code of the first, no error, no `VUID-`.
>
> **Mechanism:** `material->flags()` goes whole into `Renderable::ProgramCacheKey::materialFlags`
> (`RenderableInstance::Abstract`) and into the keys of the shader generators (`Saphir/Generator/ShadowCasting.cpp`):
> the program caches key on the layout and on the FLAG BITS. `codegenIdentity()` covers what the flags do not tell, and
> for a file material it hashes the declarations, where `TangentSpace` adds no member to `SurfaceInput`.
>
> **Rule:** a flag of `MaterialFlagBits` is read by name AND through `flags()`. A probe of the member functions
> (`[[deprecated]]` on each, every translation unit parsed) does not see the second: before removing a flag, or the
> line which raises it, search `flags()`. Graphics doc `61-the-family-level-of-the-materials.md` § Traps.

### A colour AND a texture cannot both be the same material component — the second `emplace()` is rejected SILENTLY

> **Symptom:** a material is given both a colour and a texture for the same component (albedo being
> the usual case); only one of them shows up, and **nothing is logged**.
>
> **Root cause:** `Material::Interface`'s component map is filled with `m_components.emplace(...)`.
> `emplace` on an existing key is a no-op that returns `false` — **first call wins**, second call
> discarded without a trace. Two setters that both create the same `ComponentType` therefore
> silently conflict.
>
> **The correct authoring pattern:** the **texture** is the component, the **colour** is the TINT —
> `setAlbedoComponent(texture)` + `setAlbedoColor(colour)`. That is what the shader multiplies
> anyway, so nothing is lost.
>
> **Two ordering rules of the same family** (also silent when violated):
> - Unlit content needs its emissive **in this order**: `setAutoIlluminationComponent(1.0F)` FIRST
>   (it CREATES the component), then `setEmissiveStrength(<nits>)`, then `enableUnlit()`.
>   `setAutoIlluminationAmount()` alone is a post-creation setter and does **nothing** if the
>   component does not exist yet.
> - Dropping an `enableVertexColor()` call loses the vertex colours with **no log at all**
>   (`VertexBufferFormatManager` emits `declareJump(VertexColor)` and discards the attribute).
>
> **Measured during:** the app-side migration of the material merge (Aug 2026), where each of these
> cost a debugging round with an empty log.

### Fixed: Diamond-square ground/terrain — non-power-of-two division now snaps instead of failing (Jun 2026)

> **Symptom:** loading a demo whose ground used `loadDiamondSquare` (e.g. `basic-scenery`)
> crashed with `SIGSEGV` in the demo's `onBuilding` at `ground->getLevelAt(...)`. The log showed
> `The grid division (2000) must be a power of two to use diamond square!`.
>
> **Root cause:** diamond-square displaces the grid by recursive halving, so the division must be
> a power of two. `sceneAreaSize()` returns `2000` (a non-power-of-two), which every demo passed
> verbatim as `gridDivision`. `loadDiamondSquare` rejected it and returned `false` →
> `onSetupGroundLevel` returned `nullptr` → `m_groundLevel` was null → the demo dereferenced it.
>
> **Fix (zero-failure):** `BasicGroundResource::loadDiamondSquare` and
> `TerrainResource::loadDiamondSquare` now **snap `gridDivision` up to the next power of two**
> (`EmEn::Base::Math::nextPowerOfTwo`, e.g. 2000 → 2048) and log an info instead of failing. The
> relief is still generated and a ground is **always** produced — callers never get a null ground
> for a non-power-of-two division.
>
> **Takeaway:** `gridDivision` is not guaranteed to be used verbatim by diamond-square loaders — it
> is snapped to a valid power of two. `loadPerlinNoise` and the flat `load` accept any division.
>
> **Files:** `Graphics/Renderable/BasicGroundResource.cpp`, `Graphics/Renderable/TerrainResource.cpp`,
> `emeraude-base Math/Base.hpp` (`nextPowerOfTwo`).

### Critical: Shared UBO Offset (Materials)

> [!CRITICAL]
> **The `Buffer::getDescriptorInfo()` function MUST correctly apply byte offsets!**
>
> Materials use a **SharedUniformBuffer** where multiple materials share a single Vulkan UBO.
> Each material has a unique `m_sharedUBOIndex` that determines its offset in the buffer.
>
> **Bug pattern (fixed in Jan 2026):**
> - `Buffer.hpp:getDescriptorInfo()` was ignoring the offset parameter (`offset = 0`)
> - All materials read from offset 0, regardless of their actual UBO index
> - Result: Material B reads Material A's data → wrong reflection/refraction amounts
>
> **Files involved:**
> - `Vulkan/Buffer.hpp` - `getDescriptorInfo(offset, range)` must use `offset`
> - `Vulkan/UniformBufferObject.cpp` - Must convert element index to byte offset: `elementOffset * m_blockAlignedSize`
> - `Graphics/Material/StandardResource.cpp` - Uses `m_sharedUBOIndex` for UBO slot

### Critical: Shared UBO Registry Is Reached Concurrently (Materials)

> [!CRITICAL]
> **Never write `getSharedUniformBuffer()` then `createSharedUniformBuffer()`.** Use the atomic
> `SharedUBOManager::getOrCreateSharedUniformBuffer(name, blockSize)`.
>
> Material buffer identifiers encode only the material kind and its texture count
> (`MaterialStandardResource2Textures`), so distinct materials share one identifier **by design** — and
> materials are loaded in parallel on the resource thread pool. A separate get-then-create is a
> check-then-act race.
>
> **Bug pattern (fixed Aug 2026):**
> - Two threads load two 2-texture PBR materials of the same mesh; both miss the lookup, both create.
> - The loser gets `nullptr` from `createSharedUniformBuffer()` and its **whole material fails to
>   load** → every sub-mesh using it vanishes from the scene.
> - Lived on the `reflexion-debug` dragon: wings missing on some runs, body on others.
>
> **Log signature to recognize it instantly:**
> ```
> [Info] There is no shared uniform buffer named 'MaterialStandardResource2Textures' !   <- TWICE in a row
> [Error] A shared uniform buffer named 'MaterialStandardResource2Textures' already exists !
> [Error][MaterialStandardResource] Unable to get the shared uniform buffer !
> [Error][MaterialInterface] Unable to load the material resource '...' !
> ```
> The **doubled info line is the proof of concurrency**: single-threaded, the first miss would have
> created the buffer. A non-deterministic *"part of the mesh is missing, differently each run"* should
> always send you looking for a check-then-act on a shared registry.
>
> **Two aggravating factors were present and are also fixed:**
> - `m_sharedUniformBuffers` was a bare `std::map` with **no mutex**: two concurrent `emplace()` are a
>   plain data race, not merely a lost insertion — red-black tree corruption was possible.
> - `SharedUniformBuffer::addElement()` scanned and claimed a seat unguarded, so two materials could
>   take the **same** UBO offset and silently overwrite each other's uniform block. The mutex meant for
>   it (`m_memoryAccess`) was declared and **never locked anywhere** — a dead mutex. It is now
>   `m_elementsAccess` and actually held.
>
> **Files:** `Graphics/SharedUBOManager.{hpp,cpp}`, `Graphics/SharedUniformBuffer.{hpp,cpp}`,
> `Graphics/Material/Interface.cpp`. Full contract in
> [`src/Graphics/AGENTS.md`](../src/Graphics/AGENTS.md) §5.

### Material Property Array Layout (std140)

Since the material merge, `StandardResource` **IS** the PBR (metallic-roughness) material, and its
float array is **80 floats / 320 bytes** (std140 aligned). The authoritative layout is the comment
sitting above the `*Offset` constants in `Graphics/Material/StandardResource.hpp`; the offsets most
often traced:

| Offset | Property | Range | Notes |
|--------|----------|-------|-------|
| 0-3 | albedoColor | vec4 | RGBA, also the TINT factor over the albedo texture |
| 4 | roughness | float | 0-1 |
| 5 | metalness | float | 0-1 |
| 6 | normalScale | float | 0-1 |
| 8 | ior | float | 1.0-3.0 (clamped by `setIOR()`) |
| 9 | iblIntensity | float | 0-1 |
| 10 | autoIlluminationAmount | float | 0-1 (emissive MASK, not a brightness; the G-buffer mask is 0 while `emissiveStrength` is 0) |
| 12-15 | autoIlluminationColor | vec4 | RGBA |
| 48 | emissiveStrength | float | nits — the actual emissive brightness |
| 50 | opacity | float | 0-1 |
| 51 | alphaThreshold | float | 0-1, glTF `alphaCutoff` |
| **52** | **reflectionAmount** | float | 0-1, artistic mix (texture/probe modes) |
| **53** | **refractionAmount** | float | 0-1, artistic mix (texture mode) |
| 56-79 | per-component UVW transforms | 6 × vec4 | `KHR_texture_transform`, neutral `(1,1,0,0)` |

> [!CAUTION]
> **There is no `ambientColor` / `diffuseColor` / `specularColor` / `shininess` float any more** —
> that layout died with the legacy Blinn-Phong material. `BasicResource` keeps its own, much smaller
> block (`DiffuseColorOffset`, `SpecularColorOffset`, `ShininessOffset`); never read one material's
> offsets against the other.

**Debugging tip:** If reflection/refraction amounts seem wrong, trace:
1. C++ side: Are values written to correct offsets?
2. Shader side: Is the UBO struct layout matching?
3. Descriptor: Is the correct byte offset used?

### An alpha-tested material IS opaque — never teach `isOpaque()` about `AlphaTestEnabled` (Aug 2026)

> [!CAUTION]
> **`MaterialFlagBits::AlphaTestEnabled` (`1U << 16`, set by `BasicResource::enableAlphaTest()`) is a
> binary CUTOUT: the fragment shader discards below a cutoff and the material STAYS OPAQUE.** The
> intuitive "fix" — making `Material::Interface::isOpaque()` return `false` for it — breaks the feature
> instead of completing it, in two places at once:
>
> 1. The Scene dispatches the layer into the **distance-sorted translucent list**: a per-frame sort and
>    the loss of state-sorted batching, for a mask that has nothing to sort.
> 2. `Vulkan::GraphicsPipeline::configureColorBlendState()` keys its default branch on
>    `material.isOpaque()`. A `false` there flips `blendEnable` to `VK_TRUE` and installs the factors of
>    `blendingMode()`, so the already-binary alpha gets **colour-blended** on top of the discard.
>
> The flag adds a discard and changes **NOTHING ELSE** about how the material is classified. That is the
> whole point: `enableBlending()` is what a genuine gradient needs; a coverage mask must not pay for it.
> Gating the discard on the blending mode was the original defect — it left no way to obtain a cutout
> without also leaving the opaque list.
>
> **The cutoff is FIXED at 0.5 and deliberately not configurable.** Two structural blockers: the shader
> **program cache keys on the DESCRIPTOR LAYOUT hash**, not on flags or values, so a per-material cutoff
> literal baked into the generated GLSL could serve one material's program to another with the same
> layout; and all twelve floats of `BasicResource`'s material-properties buffer are already claimed, so a
> uniform-borne cutoff would require growing the block. The three paths now agree at 0.5 — colour
> discard, shadow discard, and `GPURTMaterialData::alphaCutoff`. **Fix the cache key before making it
> configurable.**
>
> **Related:** `isAlphaTest()` returns `true` for the flag (RT hit-time alpha test) and
> `BasicResource::requiresAlphaTestedShadows()` does too — a cutout must cast a cutout shadow, not a
> solid rectangle.
>
> **Full contract:** [`src/Graphics/AGENTS.md`](../src/Graphics/AGENTS.md) § 5, "Alpha Test — the Binary
> Cutout Contract".
>
> **Files involved:** `Graphics/Material/Interface.hpp` (flag, `isOpaque()`, `isAlphaTest()`),
> `Graphics/Material/BasicResource.{hpp,cpp}` (`enableAlphaTest()`, discard generation,
> `requiresAlphaTestedShadows()`), `Vulkan/GraphicsPipeline.cpp:configureColorBlendState()`.

### Fresnel Effect (Reflection + Refraction)

When both reflection AND refraction components are present:

1. **`fresnelFactor` is auto-generated** by `LightGenerator.cpp` (the PBR glass IBL block) during
   shader generation — the legacy material used to emit it itself, and no longer exists
2. It's computed with the Schlick approximation from the dielectric F0 (0.04)
3. The lighting code in `LightGenerator.cpp` uses it to blend between reflected and refracted colors
4. **`ior`** (offset 8) **is clamped** to [1.0, 3.0] - values below 1.0 (like 0.33) become 1.0

### A packed texture: the planner rewrites the JSON, RT needs the channel, upscales are texture resamples (2026-10-20)

`StandardResource::load(json)` packs the canonical maps BEFORE parsing (graphics § 39 § The repack): the definition
the parsers read is a REWRITTEN copy — a grouped map's `Name` is a `Packed/…` texture and its `SourceChannel` the
packed channel. Debugging a store material, read the log line "maps … packed into '…'" first, or switch
`Core/Graphics/Texture/Packing` off. Three traps met:
- A packed role read by ray tracing needs its channel in `GPURTMaterialData` (the opacity: `OpacityChannelShift`):
  without it the RT alpha test read a packed albedo's RED as the opacity (Grid003 +2.7 brighter under RT only —
  attributed by switching the lane to screen space, where the packed render was already identical).
- An upscale of a source goes through `Processor::resampleTexture()` (centres aligned, wrapping), never
  `Processor::resize()` (corners mapped, Black past the border: half a texel off, darkened tile edges).
- Normal + height in one BC7 cost the normal its fine grain (mean |d| 2.63): the normal stays alone, the height
  lives in the Data texture's A.

### The BC7 texture cache keyed an entry on its pixels only, not on the mip chain asked (fixed 2026-10-20)

`TextureCache::cacheKey()` folded the pixels, the size and the channel count — not the mip levels asked of the
compression. A run with `Core/Graphics/Texture/MipMappingLevels` = 1 (any consumer with that setting) wrote one-level
entries that every later full-chain run was served, and the reverse. Found by the macOS peer (124 of 306 entries on
the Mac held one level; Sand002's colour and normal came back without mips, 4.0 MiB instead of 5.34); reproduced on
Linux with a settings copy asking one level: 12 levels served before the fix, 1 after; the default run keeps 12. The
mip count is in the key now. ⚠️ A key change ORPHANS the old entries (they stay on disk, unreachable): clearing the
directory (`--clear-renderer-cache`) is the owner's call.

**Version 4 (2026-10-20, D8 — graphics § 39):** the cache holds BC7, BC5 and BC4 chains; the header carries the block
format (after the version, before the mip count) and `tryLoad()` refuses an entry whose format is not the one asked
(and checks every level's size against THAT format: 8 bytes per block for BC4). The format is folded into the key for
BC5 and BC4 only: a BC7 key is the version-3 key, so the first version-4 run REWRITES each BC7 file under its old name
instead of orphaning it (one re-encode per texture, no disk growth). The same pixels as a BC7 texture and as a `#normal`
variant are two entries. **Version 5 (2026-10-21):** the colour under the transparent texels of a BC7 chain is dilated
first (`Processor::fillTransparentColour()`), so every alpha texture's blocks changed.
**Version 7 (2026-12-28):** an alpha declared as DATA (`TextureResource::Usage::dataAlpha`: the height of the packed Data
texture) is no longer an opacity — nothing dilated under its zeros, no coverage held; folded into the key of a BC7 chain
when set. ⚠️ A binary mask's holes start under the alpha test's cutoff, not at 0: a height of two plateaus had half of
its neighbours' occlusion and roughness rewritten (graphics § 39 § What the alpha of a texture means).

### A grey-scale image file is ONE channel since 2026-10-21 (graphics § 39, D8 step 2)

`ImageResource::readLocalData()` no longer expands a `ChannelMode::Grayscale` file to RGBA. Code that reads an
ImageResource's pixels must not assume 4 channels: take `colorCount()` into account, or expand locally
(`Processor< uint8_t >::toRGBA()`, as `CursorAtlas` does). The in-tree consumers were adapted (`TextureCompressor`,
`PackRecipe::fillChannel()`, the R8 views, `MovieResource`, `CursorAtlas`); the scene loaders still decode RGBA.

### GPUTextures: the material reads `GPUTextures/<entry>`, and two texture paths are compared CONVERGED (2026-10-21)

A JSON material whose set (`TextureSet`, else its name) has entries in the `GPUTextures` store reads them through
`Texture2D` resources named `GPUTextures/<entry>`, created by `StandardResource::planGPUTextures()` before the repack —
never store files: the texture component finds them by prefix, as `Packed/` ones (graphics § 40 L2). Only components
declared as textures are replaced; an ambiguous set (a purpose served twice) is refused whole.
- ⚠️ **A/B of a GPU texture against its sources**: with a cold cache the sources are BC-encoded at load, seconds after
  the GPU path is ready, so a capture a few seconds later compares two GI / TAA accumulations of different ages (+0.66
  with RT, 0.38 in screen space, noise 0.14): wait for convergence (30 s on `relief`) — then they match within noise.
- ⚠️ **`relief` and `sponza` do not always start at the same camera pose** (`relief` 4 runs in a row on 2026-10-21, the
  image 15–21 apart; `sponza` 3 in 9): check the framing before reading an image difference, or compare what the GPU
  holds (the texture-cache blobs, the KTX2 levels, `getTextureMemory()`).

### Material Types Registration

> [!CRITICAL]
> **All material types must be registered in `Material::Types` array!**
>
> The `Material::Types` array in `Materials.hpp` is used by `FastJSON::getValidatedStringValue()`
> to validate material type strings from JSON. If a type is missing, it falls back to `BasicResource`.
>
> **Bug pattern (fixed Jan 2026):** the lit material's `ClassId` was missing from `Material::Types`,
> so a mesh JSON declaring it silently fell back to Basic — a lit material loaded as a cheap one.
>
> ⚠️ **Live trap since the material merge:** the array holds exactly TWO entries,
> `MaterialBasicResource` and `MaterialStandardResource` — the ClassId `"MaterialPBRResource"` no
> longer exists. Any manifest still carrying it fails validation and falls back to **Basic**, in
> silence. (The scene-definition JSON is a separate path: there the `"Type"` strings `"Standard"`
> and `"PBR"` are accepted as synonyms — `Scenes/DefinitionResource.cpp`.)
>
> **Files involved:**
> - `Graphics/Material/Materials.hpp` - Types array definition
> - `Graphics/Renderable/MeshResource.cpp:parseLayer()` - Uses validated type

### MeshResource Layer Parsing (C++20 Pattern)

The `parseLayer()` function uses a C++20 lambda template to avoid code duplication:

```cpp
auto loadMaterial = [&] < typename ResourceType > () -> std::shared_ptr< Material::Interface >
{
    auto * container = serviceProvider.container< ResourceType >();
    if ( !materialResourceName )
    {
        TraceError{ClassId} << "...";
        return container->getDefaultResource();
    }
    return container->getResource(materialResourceName.value());
};

if ( materialType == StandardResource::ClassId )
    return loadMaterial.operator() < StandardResource > ();
```

**Code reference:** `Graphics/Renderable/MeshResource.cpp:parseLayer()`

### Shader Variable Naming: TBN Matrices

> [!IMPORTANT]
> **`TangentToWorldMatrix`** transforms vectors **FROM tangent space TO world space**.
>
> Construction: `NormalMatrix * mat3(Tangent, Bitangent, Normal)` where T,B,N are columns.
>
> **Code references:**
> - `Saphir/Keys.hpp:ShaderVariable::TangentToWorldMatrix`
> - `Saphir/AbstractVertexStage.cpp:synthesizeTangentToWorldMatrix()`

---

### FFT ocean: the Nyquist bins break the two-by-two packing, and the amplitude is a QUARTER (2026-09-28)

`Graphics::OceanWaves` packs two real fields per complex inverse FFT (IFFT(A + iB) = a + ib only when a and b are real,
i.e. A and B Hermitian). The Nyquist row and column (index N/2) are their own mirror in the FFT's native order: under an
ODD operator (i kx, −i kx / |k|) the Hermitian symmetry breaks there, the field turns complex and its imaginary part
lands in its partner — measured by the self-test (`Core.RendererService.testOceanWaves()`) as 1-3 % errors on exactly the
three fields whose partner carried an odd factor. The initial spectrum is zero on those bins. Second trap of the same
test: h(k, t) = h₀(k) e^(iωt) + conj(h₀(−k)) e^(−iωt) sums two independent draws, and a complex draw of unit Gaussians
already carries E|ξ|² = 2, so E|h|² = S(k) Δk² needs an amplitude of sqrt(S Δk² / 4); a half doubled the variance.
Engine item `ocean-fft-surface`.

---

### Clear water: the BASE colour filters the transmission at every depth, and the sea must not cast shadows (2026-09-28)

Two causes stacked to keep `water-world`'s shallow lagoon opaque dark blue, whatever the Beer-Lambert settings (fully
clear attenuation — white over 1000 m — changed nothing visible):
1. **KHR_materials_transmission tints the transmitted light by the base colour** (`LightGenerator.cpp`, the reflection +
   transmission branch: `grab × Beer × albedo`). The demo ocean's base colour {0.02, 0.15, 0.20} multiplied the seabed by
   ~0.15 at ANY depth: a fixed dark filter the attenuation cannot lift. Clear water needs a near-white base colour, its
   colour coming from the attenuation over the measured water column (projet-alpha `OceanWaterBody::albedoColor`).
2. **The sea-level surface cast shadows onto its own seabed**: the whole underwater terrain was lit by the ambient term
   only. The scene's sea visual now disables shadow casting (`Scene.rendering.cpp`, next to the background's): a water
   surface lets the sun through, and it only ever shadowed what lies under it. Found by elimination — with both fixes
   the sand shows through a few metres of water, turquoise deeper.
Where the terrain ends the grab pass has no seabed behind the water (unbounded column, full absorption): a hard edge
between lagoon and open sea that only a seabed beyond the island removes.
Shore foam on top of the same measure (`enableShoreFoam()`, docs/subsystems/graphics/05-5-material-ubo-system.md
§ Depth-based opacity and shore foam): the band must use the VERTICAL depth, or it widens toward the horizon; and the
far-plane depth the sky leaves must be rejected on the raw depth — water near the far plane reads as a thin column
there, which drew a dotted foam line along the whole horizon.

---

### Whitecaps from the Jacobian: four traps between the first image and a sea that looks right (2026-09-28)

`Graphics::OceanWaves` accumulates a foam coverage per cascade where the Jacobian of the horizontal displacement falls
under a threshold (owner decision: accumulated, not instantaneous). What the first images got wrong:
1. **A cascade's own Jacobian rarely folds.** Each cascade holds one band of the spectrum; on the default sea (10 m/s)
   `testOceanWaves()` measured per-cascade minima of 0.53-0.66 and 1 % quantiles of 0.73-0.80, so a textbook threshold
   below 0.5 never births anything. The default 0.78 births on ~1 % of the surface, the whitecap cover observed at
   10 m/s (Monahan & O'Muircheartaigh 1980); the self-test reports the quantiles for any other sea.
2. **The short-wave cascade saturates.** The 8 m cascade (waves under 1.33 m, periods under a second) re-foamed faster
   than a 2.5 s lifetime decays: a grey carpet on the whole near sea. Waves that short break without air entrainment
   (microscale breaking): a cascade births foam only when its band's longest wave reaches `whitecapMinimumWavelength` (2 m).
3. **Bilinear coverage draws polygons.** The 512 m cascade stores foam at 2 m per texel; a bilinear field compared to a
   threshold (or to a noise) has straight contours — paper-scrap whitecaps. Read through a cubic B-spline in four
   bilinear taps (Sigg & Hadwiger, GPU Gems 2 ch. 20), frayed by the foam pattern three times finer than the shore's.
4. **TAA smeared them into streaks — fixed the same day.** Not motion blur, not depth of field (both ruled out by
   disabling them): the ocean's vertex stage reported its current position as the previous one, so TAA reprojected
   the moving surface with a zero velocity. `Graphics::OceanWaves` now copies the displacement it is about to
   overwrite into a PREVIOUS displacement (binding 4), and the vertex stage displaces the same lattice point by it
   (`ocPreviousPosition`, requested only when the velocity is); the first update copies its own result (zero
   velocity, never an undefined one). Measured at the same pose: foam gradient anisotropy 0.52 before, 0.43 after,
   0.42 with the TAA off.

## Ray Tracing / Acceleration Structures

### Every sub-geometry of a renderable is TRACED: a geometry never carries a group the rasterizer alone selects (2026-12-24)

**Symptom:** one animated sprite in view multiplied the cost of the traced passes; nothing in screen space. The fire of
the testbed's `game-logic` (ONE sprite, `fire001`, and a shadow-less point light): 52-55 ms a frame while it burns,
18 ms once it has died, `RTREffect/trace` 27-29 ms against 3.1 ms and `RTGIEffect/trace` 11.9-12.7 ms against 3.1 ms
(RTX 3070 Ti, 2880×1620 in a window, 2026-09-26). A retired explosion sprite left in the TLAS cost ~110 ms the same way.
**Mechanism:** `SpriteResource::prepareGeometry()` baked 120 COINCIDENT quad groups (`MaxFrames`), one per animation
frame slot, each carrying its frame in a third texture coordinate, and the draw selected the group of the current frame
(sub-geometry index = frame). The rasterizer drew one of them. `Geometry::Interface::buildAccelerationStructure()` makes
one BLAS geometry per sub-geometry, and the instance of a blended or alpha-tested material is `FORCE_NO_OPAQUE`: every
ray crossing the sprite was handed up to 120 candidates through `rtCandidateIsSolid()` (a sub-geometry row, a material
row, three indices, three UVs, one texture sample each); on a transparent texel none is confirmed, so none shortens the
ray. Each animated sprite also took 120 rows of `SceneMetaData::MaxRTSubGeometries` (16 384: 136 sprites filled it).
**Fix (owner, 2026-12-24: one quad everywhere):** an animated sprite is ONE quad on 2D coordinates; its frame is the
frame index of the matrix push constants, like every animated material (§ *Saphir — 3D primary texture coordinates are
the vertex stage's rule, in every pass*). The three draw branches that read "3D primary coordinates" as "the
sub-geometry IS the frame" are gone (`RenderableInstance::Abstract`: `indirectDrawProgram()`, `drawRenderedGeometry()`,
`drawShadowCaster()`): the sub-geometry argument of a draw is the material LAYER, never a frame. A flipbook has as many frames
as its texture, no longer 120.
**Measured, the mechanism** (an instrument that traced the first group only, same picture path otherwise; RTX 3070 Ti,
1280×720 without a window, Release, medians of three launches a side): `RTREffect/trace` 2.057 → 0.255 ms,
`RTGIEffect/trace` 2.892 → 0.440 ms, frame 9.66 → 4.91 ms. "Sprite + its light" is not above "sprite alone": the light
costs nothing, and one alpha-tested quad costs nothing measurable.
[`rundb/2026-12-24-rtx-3070-ti-animated-sprite-one-traced-quad.md`](rundb/2026-12-24-rtx-3070-ti-animated-sprite-one-traced-quad.md).
**Measured, the delivered change** (same protocol, validation layer off): `RTREffect/trace` 1.955 → 0.252 ms,
`RTGIEffect/trace` 2.856 → 0.429 ms, frame 9.54 → 4.84 ms; the traced reflection of a sprite follows its animation as
before. [`rundb/2026-12-24-rtx-3070-ti-animated-sprite-one-quad-delivered.md`](rundb/2026-12-24-rtx-3070-ti-animated-sprite-one-quad-delivered.md).
⚠️ **Rule:** whatever sits in the vertex and index buffers of a traced renderable sits in its acceleration structure.
A per-frame or per-state copy baked as extra sub-geometries is traced whole, by every ray type.
⚠️ **Not settled here:** `disableShadowCasting()` does not reach the rays (every TLAS instance and every ray query use
the mask `0xFF`): a shadow or occlusion ray is still stopped by a sprite's solid texels. Measured on a cutout sprite in
the sun, its shadow-map shadow removed: 3 741 ground pixels darker by more than 8 levels, 967 without the traced contact
shadows, 76 without the traced ambient occlusion either (noise: 110 / 110 / 18). Item `ray-types-have-no-visibility-mask`.

### Opacity micromaps measured on Sponza's cypress: correct, but NO gain — the cost is the foliage traversal (2026-10-05)

The cypress leaves (`LeafSpring`, ~1.35 M alpha-tested card triangles) cost ~20 ms of RTGI trace and ~9 ms of RTR
trace on an RTX 3070 Ti at 2880×1620 (cypress hidden: 37.9 → 20.4 ms; every candidate accepted without a fetch:
→ 17.7 ms; the texture fetch alone ≈ 3 ms). A VK_EXT_opacity_micromap PROTOTYPE (owner decision, then abandoned;
patch not kept in the tree) baked the cutout alpha on the GPU (4-state, the specification's space-filling curve,
10 samples per sub-triangle) and attached it to the BLAS. Measured, `--window-less` (no input can move the camera):

| RTGI trace | without | with |
|---|---|---|
| exact 4-state, level 3 (2880×1620, windowed) | 37.6 ms | 39.6 ms |
| exact 4-state, level 4 (1280×720) | 9.0 ms | 8.8 ms |
| 2-state FORCED on the GI rays (`gl_RayFlagsForceOpacityMicromap2StateEXT`) | 38.4 ms | 33.7 ms |

- **Correct**: at steady state the image with and without micromaps agree (0.5 % of pixels > 8 levels, the 10-sample
  classification). It works on Ampere (driver: subdivision up to level 12), 0 VUID with validation.
- **No gain** because needle cards are thinner than any affordable sub-triangle: 54-67 % of the sub-triangles stay
  "unknown" and still reach the shader; and even with NO shader call (2-state) the ray still TRAVERSES 1.35 M
  overlapping triangles. A real gain needs less foliage geometry in the BLAS, not a finer opacity.
- ⚠️ **A first "38 → 17 ms" was an ARTEFACT**: the shader alpha test samples with `texture()` (implicit LOD,
  undefined in a ray-query loop) and, combined with the micromap, confirmed unknown sub-triangles as solid — rays
  stopped early, the image 7 % darker. Item `rt-alpha-test-candidate-texture-lod`.
- Traps met, for whoever retries: the instance flag `FORCE_NO_OPAQUE` turns the micromap's OPAQUE sub-triangles back
  into candidates (Vulkan spec, "Ray Opacity Culling") — an instance with micromaps must drop it; the micromap
  barriers exist only in synchronization2; a bake in the same rebuild that REGISTERS the textures reads empty
  bindless slots (`BindlessTextureManager` copies the scene's set later) — every sub-triangle came out transparent;
  `centroid` is a GLSL reserved word; the irradiance probes converge in tens of seconds — compare converged frames,
  window-less, or a clicked test window moves the camera.

### The in-texture sun was counted twice by the ray-traced lanes: whole-frame probe flashes (2026-10-05)

Since 2026-09-13 the IBL bake masks the brightest `InTexture` celestial body (its energy is the analytic directional
light's, WITH shadows). But two readers of the RAW environment cubemap (bindless cube slot 0) did not: the RTGI sky
term (`skyRadiance()`, a GI ray that escapes the scene) and the irradiance probe volume's sky term (a probe ray that
escapes). On Sponza (Kloppenheim 05, whose sun disc carries ~80 % of the sky's illuminance on the ground) a ray landing
on the disc brought the sun back a second time, UNSHADOWED, as rare enormous samples; on the probes (one sample feeds a
whole probe) they made whole-frame FLASHES — mean luminance 57.4 → 65-74 on isolated frames, then a decay through the
0.97 hysteresis.
- **Measured**, RTX 3070 Ti, `sponza --window-less`, deterministic settings copy (RTGI / RTR temporal, animated noise,
  TAA, motion blur, depth of field OFF; exposure pinned f/11 1/250 ISO 1600), 40 captures ~1.5 s apart after 60 s:

  | Run | Median | Max | Flashes (> median + 3) | Per-pixel temporal σ |
  |---|---|---|---|---|
  | shipped | 57.72 | 68.97 | 2 / 40 | — |
  | probes OFF | 56.91 | 56.91 | 0 / 40 | 0.00 |
  | sky clamped (diagnostic only, biased) | 57.58 | 57.65 | 0 / 40 | 0.12 |
  | **star mask (the fix)** | 57.74 | 58.27 | **0 / 40** | 0.29 |
  | star mask, validation layers ON | 57.73 | 58.10 | 0 / 40, **0 VUID** | — |

  The median does not move (the body's energy was already the directional light's); the residual σ is the uniform
  Monte Carlo noise of the probe update (random ray rotation every frame), no hot spot left.
- **Peers (2026-10-05, engine `a7409def`)**: Windows NVIDIA RTX 3060 Laptop + AMD Radeon iGPU — MSVC /W4 /WX clean,
  sponza with validation 0 VUID / 0 `[Error]`, RT lane, temporal ON, 40 pinned captures: 0/40 flashes on both
  (NVIDIA median 59.36, max − median 0.21; AMD 79.20, a slow monotonic convergence, no flash). macOS M2 — Apple clang
  clean, 0 VUID, the IBL bake unchanged within launch noise (A/B against `5a748fd2`); the M2 has no RT lane, so the
  RTGI / probe splices were not compiled to Metal there.
- ⚠️ **The GI GRAINS of those test frames are NOT the sun**: isolated bright pixels (> +60 over a 5×5 median) are
  ~14.1 k per frame shipped, masked, sky-clamped and probes off alike — they are the raw 8-sample half-resolution RTGI
  with its temporal accumulation switched OFF by the test settings. RTGI gets the mask for consistency (same
  double count, rarer per pixel), not because it cured a measured symptom.
- **The fix**: ONE mask for every reader, `Graphics/Effects/Shared/StarMaskGLSL.hpp` (`emMaskStar(L, starMask,
  rimWidening)`: L outside the cone, the cone's rim inside it), used by the IBL bake (`maskStar()` now delegates to it,
  same logic), RTGI (`FrameData.skyStarMask`, filled from `PostProcessor::setSkyStarMask()` →
  `FrameContext::skyStarMask`) and the probe volume (`IrradianceProbeParams.skyStarMask`, the UBO now 11 vec4). The
  Renderer computes it once per frame from `Scene::environmentStarMask()` (now public). The rim is widened by one
  top-level texel of the cube read.
- ⚠️ **A new reader of the environment cubemap that LIGHTS a surface (diffuse or glossy, not a view of the sky) must
  go through `emMaskStar()`** — or read the baked IBL, already masked. A view of the sky (the skybox, a refraction
  through glass) keeps the body.
- ⚠️ The micromap prototype seemed to "cure" the flashes: fewer candidates reached the alpha-test shader, so a
  different set of rays escaped — a coincidence of the ray distribution, not a fix. Attribute a flash by switching
  ONE contributor at a time (here `Core/Graphics/RayTracing/IrradianceProbes/Enabled`), converged frames only.

### CDLOD terrain — what the adaptive grid taught, and the traps of its replacement (2026-09-22)

Every `TerrainResource` floor is `Geometry::CDLODTerrainResource` since 2026-09-22: one shared patch
displaced by a height clipmap, Strugar's selection and geomorph, per-pixel normals, a dedicated
ray-tracing proxy ([`subsystems/graphics/17-15b-postprocessstack-race-condition.md`](subsystems/graphics/17-15b-postprocessstack-race-condition.md)
§ "Adaptive geometries"). It replaced `AdaptiveVertexGridResource` (deleted). What that grid's day of fixes taught
still holds:

- ⚠️⚠️ **A terrain's rendering buffers are not traceable.** The adaptive grid's IBO stacked every LOD
  of every sector (converting it put the terrain in the BLAS eight times over), and it did not even
  override the strip conversion, so every terrain was ABSENT from the TLAS while the log repeated
  `uses TriangleStrip but generateTriangleListIndicesForRT() returned empty indices` (2237 times in two
  minutes: `SceneMetaData` retries on every TLAS refresh). The CDLOD patch is flatter still — so the
  terrain traces a DEDICATED proxy built from the CPU grid (`Interface::dedicatedRTVertexBufferObject()`,
  read by the BLAS build AND the hit-shading metadata through `rtVertexBufferObject()` / `rtVertexFlags()`;
  a geometry that gave the BLAS one buffer and the hit shaders another would shade the wrong triangles).
- ⚠️⚠️ **The full-resolution surface is quadratic and unbounded**: 4096 m at 1 m is 33.5 M triangles,
  **7.5 GiB against 5.05 GiB** of VRAM measured on an 8 GiB card. Hence `Core/Graphics/RayTracing/TerrainBLASMaxTriangles`
  (2 000 000, owner decision): the finest power-of-two step that fits — step 8, 524 288 triangles, for the
  4096 m proxy.
- ⚠️⚠️ **A geometry that replaces what it traces must say so, LAST**: the proxy re-centres as the camera
  travels, and the BLAS keeps the previous surface without a word — no error, no VUID. The swap calls
  `markAccelerationStructureStale()` as its last statement; the old buffers leave through the
  `DeferredDestructor`. Proving it is a LOG measurement (one rebuild per re-centre), never two images:
  two runs do not move the same way.
- ⚠️⚠️ **A move decision is a DISTANCE between the wanted centre and the held one, never an inequality**
  (`Grid::subGridCenter()` clamps at the grid border, where the camera stays past any threshold for
  ever): the grid once regenerated its whole 896 MiB window six times in eight seconds while the camera
  drifted along the border. The proxy uses the same test.
- ⚠️⚠️ **Two cameras, two questions.** The LEVEL comes from the camera whose picture it is — for a shadow
  map the MAIN camera (`Scene::castShadows()`), never the light, or the shadow swims at every boundary —
  and the FRUSTUM is the pass's own. The shadow pass once drew the adaptive grid's whole IBO (46 M indices
  per shadow target) because it did not take the adaptive branch; both paths go through
  `drawAdaptiveGeometry()`.
- ⚠️ **A level of detail is chosen from the distance to the node's BOX SURFACE** (`AACuboid::distanceTo()`,
  with each node's own Y range): from the sector CENTRE, the sector under the camera sat at 8 m quads and
  the 1 m data was never drawn — a 0.6 ms `ScenePass` that looked fast because it drew nothing.
- **Two measurement traps**: the `terrain` sun is ANIMATED (11.5 % of mean luminance between two runs
  80 s apart at a pinned exposure) — bench with `--demo-options 100000,25`; and `forest`'s wind moves
  31.6 % of the pixels within one run — attribute on ground-only blocks.

Traps of the CDLOD work itself:

- ⚠️⚠️⚠️ **The ray-tracing proxy must split its cells along the DRAWN patch's diagonal** (fixed 2026-09-27):
  the patch splits each quad along (x, z)–(x + 1, z + 1) — imposed by the geomorph, which collapses odd vertices
  onto even ones — while the proxy used the Grid convention, (x, z + 1)–(x + 1, z). The two surfaces then part by
  |(h00 + h11) − (h10 + h01)| / 2 at every cell centre: metres on `water-world`'s diamond-square (`factor` 75 on
  1 m cells). Wherever the drawn triangle sinks under the traced one, RTAO, RTGI and RTContactShadows start their
  rays INSIDE the proxy and all three blacken the same region — large, textured, stair-edged patches (the stairs
  are the RT buffers' resolution) that read like pits, and vanish in the screen-space lane. Measured at a replayed
  pose: crop mean 27.2 → 103.3/255 (105.7 in the screen-space lane), pixels below 30/255 11.0 % → 2.4 %.
  **Bisect such a patch by LANE first** (`PostProcess.setLightingMode(ScreenSpace)` on the same instance): a
  patch that only the RT lane draws is a traced-vs-drawn geometry mismatch, not a G-buffer defect.
  ⚠️ At step > 1 (the `terrain` demo: 8 m proxy cells) the proxy cannot match the drawn 1 m surface at all; the
  sub-step relief is missing from what the rays hit, so the same kind of self-occlusion remained possible there —
  and it happened: the next point.
- ⚠️⚠️⚠️ **A proxy coarser than the drawn surface blackens the hollows near the camera** (owner report on
  `water-world`'s archipelago, fixed 2026-11-23): grey lobes with comb-shaped edges around a brown core, in the
  hollows of the sand, close to the ground, gone when the camera rises. The archipelago's 2048 cells of 1.25 m make
  8.4 M triangles, so under the 2 M budget the proxy took step 4 — 5 m cells — and in a hollow its chord passed
  above the drawn ground: up to **0.58 m** on a surveyed 80 m block (43 % of the dry nodes under it by more than
  5 mm). The traced effects start their rays from the DRAWN surface, lifted along the normal by a bias that grows
  with the camera distance (`normalBias × max(1, distance) × min(1 / N·V, 10)`: 1 cm per metre for
  `RTContactShadows`, 5 mm for `RTAO`); close to the camera the lift is smaller than the gap, the ray starts INSIDE
  the proxy and hits the underside of its triangle at once (every TLAS instance carries
  `VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR`). The contact shadows draw the lobes, RTAO and RTGI the
  core; the comb is the normal map moving the lift from ripple to ripple. It vanishes from above because the lift
  grows with the distance and both effects fade out (`RTContactShadows` at `maxDistance × 10` = 20 m, `RTAO` at
  `maxDistance × 20` = 40 m) — NOT because the CDLOD joins the proxy (its finest level reaches 384 m).
  - **Measured** (RTX 3070 Ti, window-less 1280 × 720, exposure pinned, 0 `VUID-`; pixels of the traced capture
    darker than the screen-space capture of the SAME launch and pose by more than 12/255, of 537 600; target
    (−547.5, 3.78, −218.0), eye (−543.5, 7.28, −214.0)): **249 929** at step 4, 79 183 at step 2 (budget 2.1 M,
    +162 MiB), 0 at step 1 (budget 8.4 M, **+846 MiB**) — and **0 with the fix at the default budget** (654 912
    triangles, +8 MiB). With a 600 000 budget the same binary leaves the window out (a warning) and shows 249 923
    again. `AmbientOcclusion` off removes 16 % of the patch pixels of a 12 m pose, `ContactShadows` off 93 %.
    Confirmed by the owner's eye the same day, in a 2880 × 1620 window on the screen the report came from.
  - **The fix: a level of detail in the proxy, centred on the camera** (owner decision; graphics doc 17-15b
    § "A level of detail in the proxy"): the terrain's own cells within 128 m, then nested windows that halve the
    resolution up to the budget's step, in ONE watertight mesh (base `VertexFactory::buildNestedLattice()`). The
    alternatives weighed: back-face culling of the terrain's instance (removes the false occlusion, not the
    mismatch), a larger budget (quadratic: refused by the 8 GiB target).
  - **A nested proxy re-centres with the camera, and a rebuild's BLAS is built synchronously on the frame path**
    (`Interface::buildAccelerationStructure()` waits for the builder's fence): 4.5 ms for 524 288 triangles, 8.2 ms
    for 2.1 M, 54 ms for 8.4 M at load; in motion, 3.9–4.7 ms per rebuild of the 654 912-triangle proxy, one per
    ~71 m at 50 m/s, 7.5 ms at most over 13 builds; none standing still, none drifting outside the map (the move
    decision compares the window wanted with the window held). Owner decision: synchronous, a non-blocking rebuild
    only if a hitch is ever seen.
  - ⚠️ **Two levels must never give one node two vertices**: a border node of a finer window is THE vertex the
    coarser cells use (the lattice does it); two copies an ulp apart are a crack for a ray.
  - ⚠️ The window must cover the camera distance up to which a short ray acts, less the slack travelled between
    two rebuilds (64 m): the terrain warns at load when `MaxDistance` × the effect's `FadeRangeFactor` passes it.
    Those two factors MIRROR the shaders' literals (`RTContactShadows.hpp`, `RTAO.hpp`): change both.
  - ⚠️ **How to find such a mismatch again**: bisect by lane first, then by slot, on ONE instance
    (`PostProcess.setLightingMode(ScreenSpace)`, `PostProcess.disable(slot)` / `select(slot, effect)`) — a patch
    only the ray-traced lane draws is a traced-versus-drawn mismatch. The gap needs no picture:
    `Core.SceneManagerService.getGroundLevel(x, z)` on every drawn node, against the same nodes taken every `step`
    cells and interpolated along the proxy's diagonal ((x, z)–(x + 1, z + 1)). The budget is read when the terrain
    loads: a budget A/B needs a settings copy and a relaunch. `water-world`'s grove is not seeded: compare the two
    lanes inside ONE launch, never two launches. The two other poses of the measurement — eyes
    (−538.5, 13.01, −209.0), 12 m away, and (−541.5, 38.78, −212.0), 35 m up — keep a residue with or without the
    fix (700 to 3 600 pixels): the sea's moving foam at the shore, not sand.
  - **Verified on the three OS** (2026-11-23, base 7801d5a, engine a1b93c56). Windows (RTX 3500 Ada, MSVC, Release
    and Debug 0 warning): the same eyes, the same two proxy lines, **0** at the close pose (89 and 3 575 at the two
    others, on the foam line), 0 `VUID-`. macOS (M6, MoltenVK, no ray-traced lane): the same proxy line (built in
    28 ms) and a rebuild on a move, a clean capture, 0 `VUID-`. A rebuild's window is centred on the camera's cell
    snapped to 2 cells: (−537.5, −210) for a camera at (−538.5, −209.0), (−542.5, −215) at (−543.5, −214.0).
  - Not measured: a before / after on `terrain` (its proxy is at step 8, but the 48 m block surveyed near its
    origin sinks under such a proxy by 8 cm at most; it loads with three nested windows, 820 736 triangles, 0
    `VUID-`); an AMD GPU.
- ⚠️⚠️⚠️ **`PushConstantBlock::bytes()` counted a `vec2` as 16 bytes** (it summed `size_bytes()`, the
  PADDED size) while std430 packs it in 8. The range only grew, so nothing ever failed — until the
  heightfield computed its node offset from it: the CPU pushed the node at **96** while the shader read it
  at **80**, every terrain vertex went to garbage, and the frame showed **no terrain and zero validation
  messages** (the push landed inside the range). Diagnosed by tracing the pushed offset against the
  generated GLSL. `bytes()` now uses the exact std430 sizes (vec2 8, vec3 12, vec3 arrays on 16).
  ⚠️ The exact size then revealed a second, older lie: the post-processing block declared 24 B while
  `PostProcessor::PushConstants` pushes 28 (`deltaTime` was missing from the GLSL) —
  `VUID-vkCmdPushConstants-offset-01795`, now declared. **A push struct and its GLSL block are mirrors:
  change both** — there are TWO GLSL mirrors (`Saphir/Generator/PostProcessing.cpp`, twice, and
  `CombinePass.cpp`). 16 bytes since 2026-10-25 (frame size, time, deltaTime): the clip planes and `tanHalfFovY`
  left for the view reconstruction (graphics doc 13-12 § 41).
- ⚠️⚠️ **Saphir emitted the functions BEFORE the uniform blocks, samplers and push constants**: a
  function reading any of them did not compile. They are emitted last now, right before `main()`.
- ⚠️⚠️ **A vertex-stage preparation asked after `generateMainUniqueInstructions()` is never emitted**
  (the normal matrix of the pixel-frame outputs named a variable nothing declared): the heightfield's
  pixel-frame outputs are declared before it.
- ⚠️ **The clipmap is written on the GRAPHICS queue ahead of the frame, never through the transfer
  queue's region upload**: `Image::writeDataRegion()` transitions the whole image on another queue while
  frames in flight sample it. A barrier recorded on the graphics queue has every earlier command in its
  first scope, and the frame's fence covers the submission.
- ⚠️ **R16 heights are 6 cm of quantum over the `terrain` range (-2000 m + [0, 4000] m)**: the normals are
  baked from those 16-bit heights. No banding was seen on the first captures; if contouring ever appears
  on gentle lit slopes, the culprit is this quantum, not the bake (owner decision R16, 2026-09-22).

### Measured: the diamond-square's finest level is white noise at the vertex frequency (2026-09-22)

`Algorithms::DiamondSquare` displaced level k by `roughness × halfSize` — a fixed 2⁻¹ decay per level
(Brownian, H = 1) with `roughness` only weighing the whole noise against the corner values before a
normalisation that erased even that. On a 1 m grid the last level deposits ±0.4 m per vertex, which a
lit mesh shades as a **regular woven lattice** aligned on the grid (the `forest` note that "the
division count is a look, not a quality knob" was this). `DiamondSquareParams::hurst` (default 1 =
the historical relief; declared LAST so a positional `{factor, roughness, seed}` keeps its meaning;
JSON key `Hurst`) sets the per-level decay `2^-H`. Measured on a 4096 × 1 m grid with the `terrain`
slopes: vertex-frequency curvature **0.44 m → 0.083 (1.25) → 0.017 (1.5) → 0.004 (1.75)**, 64 m slope
0.25 → 0.19 → 0.16 → 0.15. `terrain` runs at 1.25: 1.5 read as a flat sheet up close. ⚠️ The
generator's other signature, straight subdivision creases along the grid axes, remains at every H —
it is the algorithm's, not the exponent's.
⚠️ Fixed 2026-09-28 in emeraude-base (its `docs/caution-points.md` § Diamond-square): those creases and a CONE TIP
at every coarse point came from the LINEAR averages of midpoint displacement; the generator now takes the 4-point
cubic rule. A higher hurst had made them MORE visible, by removing the fine noise that hid them (water-world's spawn
sat on one).

**Files**: `src/Graphics/Geometry/{Interface,CDLODTerrainResource}.{hpp,cpp}`, `src/Graphics/Geometry/HeightfieldSurface.hpp`, `src/Saphir/Generator/HeightfieldSurfaceHelper.{hpp,cpp}`, `src/Saphir/{VertexShader,FragmentShader}.{hpp,cpp}`, `src/Saphir/Declaration/PushConstantBlock.cpp`, `src/Graphics/Renderable/TerrainResource.{hpp,cpp}`, `src/Graphics/RenderableInstance/Abstract.{hpp,cpp}`, `src/Graphics/Renderer.{hpp,cpp}`, `src/Scenes/Scene.rendering.cpp`, `src/SettingKeys.hpp`; emeraude-base `Math/Space3D/AACuboid.hpp`, `Algorithms/DiamondSquare.hpp`, `VertexFactory/Grid.hpp`.

### A mesh's uniform scale: the instance draws it, the Visual bounds it (2026-09-28)

> [!CRITICAL]
> **`Renderable::uniformScale()` is the MESH's own unit** — its definition's `UniformScale` key (a mesh
> authored in centimetres carries 0.01). Since 2026-09-28 the instance DRAWS it in every path through
> `RenderableInstance::Abstract::applyLocalTransformation()` (world × author matrix × mesh scale: push
> constants, instance-transforms SSBO, TLAS), the `Visual` bounds it (collision model, culling, rendering
> octree), and the LOD radius includes it together with the entity frame's scale.
>
> - **The AUTHOR's scale goes on the entity frame** — never on the renderable (a shared resource: every
>   instance, and the unit lost) and not in addition to it on the instance matrix.
> - ⚠️ **Before**: only `Toolkit::generateRenderableInstance()` applied it, on the ENTITY; every Visual built
>   through a component builder drew the raw geometry, so callers set the scale TWICE (renderable, for the
>   LOD radius, + instance matrix or entity frame, for the drawing). Those doubles were removed with the
>   change — any new one draws the mesh at the square of its scale.
> - ⚠️ The definitions' former key `BaseSize` was never read by anything (35 store meshes carried it, 10
>   with a value ≠ 1, several of them wrong); the key is `UniformScale`.
> - ⚠️ A SPRITE's uniform scale is NOT drawn (its store values, ×64, never were; only the culling radius
>   used them). Item `docs/todo/sprite-uniform-scale.md`.

### Fixed: TLAS Instance Transform Must Include Renderable Scale (Apr 2026)

> [!CRITICAL]
> **The TLAS instance transform must combine entity world coordinates WITH the
> renderable instance's transformation matrix (which carries `uniformScale`).**
>
> **Bug pattern (fixed Apr 2026):**
> - `SceneMetaData::rebuild()` built the TLAS instance transform from
>   `worldCoordinates->getModelMatrix()` only (position + rotation)
> - The `renderableInstance->transformationMatrix()` (containing `uniformScale`)
>   was ignored
> - Result: RT effects traced against raw object-space geometry while the
>   rasterizer rendered the scaled version → **phantom/ghost shapes** for any
>   mesh with a non-identity transformation matrix (e.g. scaled meshes)
>
> **Fix:**
> ```cpp
> auto finalMatrix = batch.renderableInstance()->transformationMatrix();
> if ( const auto * worldCoordinates = batch.worldCoordinates(); worldCoordinates != nullptr )
> {
>     finalMatrix = worldCoordinates->getModelMatrix() * finalMatrix;
> }
> ```
>
> **Files involved:**
> - `Scenes/SceneMetaData.cpp:rebuild()` - TLAS instance construction

### Fixed: RTR Self-Reflection Rejection Too Aggressive (May 2026)

> [!WARNING]
> **The RTR trace shader's self-reflection rejection rejected any hit whose
> normal was within ~25° of the ray-origin surface normal — silently excluding
> all reflections off parallel surfaces at a distance (cube tops, ceilings,
> stacked horizontal walls reflected in the floor).**
>
> **Old check** (`Graphics/Effects/Lighting/RTR.cpp` ~line 372):
> ```glsl
> if (dot(hitNormal, worldNormal) > 0.9) { outReflection = vec4(0.0); return; }
> ```
> Intent was to reject the floor reflecting itself (a numerical artifact from
> imperfect normal-offset). But cube tops have normal=(0,−1,0) identical to the
> floor's UP, so `dot=1.0 > 0.9` → rejected → cube *never* appears in the floor's
> reflection. Curved surfaces (sphere, sphere of the palm-like meshes) happen to
> work because their normals vary, never hitting the threshold.
>
> **Fix:** combined check that requires BOTH normal-parallelism AND tiny hitT:
> ```glsl
> if (dot(hitNormal, worldNormal) > 0.99 && hitT < 0.05) { /* reject */ }
> ```
> Real reflections off parallel surfaces have `hitT >> 0.05` and pass through.
> True self-intersection artifacts are caught by the `hitT < 0.05` clause.
>
> **Open thread:** SSR.cpp likely shares this pattern (memory references both
> SSR and RTR using the rejection). Not modified in this fix; verify next time
> SSR is tuned.
>
> **Files involved:**
> - `Graphics/Effects/Lighting/RTR.cpp` — trace shader self-rejection check

### Fixed: RT TLAS Collection Hardcoded to Layer 0 (May 2026)

> [!CRITICAL]
> **The RT batch creation in `Scenes/Scene.rendering.cpp` only checked
> `renderable->isOpaque(0)` — a renderable whose first layer was alpha-tested
> or transparent was excluded *entirely* from the TLAS, even if other layers
> were opaque.**
>
> **Symptom:** the palm tree (`MultiLayerMesh` with leaves on layer 0 + opacity
> map → `isOpaque(0) = false`) was completely invisible to RT rays. The user
> could see the sphere's reflection in the floor *through* the palm trunk's
> position — proof that rays were passing through where the palm geometry should
> have been. Even the opaque trunk on a later layer was missed.
>
> **Old code** (three call sites: scene visuals ~line 994, static entities
> ~line 1041, scene nodes ~line 1098):
> ```cpp
> if ( renderable != nullptr && renderable->isOpaque(0) )
> {
>     RenderBatch::create(rtList, distance, renderableInstance, &worldCoordinates, 0);
> }
> ```
>
> **Fix:** iterate all layers, emit one RT batch per opaque layer with the
> correct `subGeometryIndex`. Each batch becomes a separate TLAS instance with
> its own material lookup in `SceneMetaData::rebuild`:
> ```cpp
> if ( renderable != nullptr )
> {
>     const auto isLighted = m_lightSet.isEnabled() && renderableInstance->isLightingEnabled();
>     auto & rtList = isLighted ? m_rtOpaqueLightedList : m_rtOpaqueList;
>     const auto layerCount = renderable->layerCount();
>     for ( uint32_t layer = 0; layer < layerCount; ++layer )
>     {
>         if ( renderable->isOpaque(layer) )
>         {
>             RenderBatch::create(rtList, distance, renderableInstance, &worldCoordinates, layer);
>         }
>     }
> }
> ```
> Validated visually 2026-05-14: palm trunk reflects in the floor and correctly
> *occludes* the sphere's reflection that was previously visible through the
> trunk's screen position.
>
> **Resolved follow-ups** (May 2026, see entries below):
> - Alpha-test layers in RT — handled via ray-query candidate confirmation +
>   `gl_RayFlagsNoneEXT` + per-material `IsAlphaTest` flag + opacity sampling.
> - Multi-instance / same-BLAS material aliasing — replaced by multi-geometry
>   BLAS (one `VkAccelerationStructureGeometryKHR` per sub-geometry) + shader-
>   side `rayQueryGetIntersectionGeometryIndexEXT` lookup. One TLAS instance per
>   renderable now, with per-sub-geo material in `GPUMeshMetaData::materialIndices`.
>
> **Files involved:**
> - `Scenes/Scene.rendering.cpp` — three RT-batch-creation sites (scene visuals,
>   static entities, scene nodes)
> - `Scenes/SceneMetaData.cpp:rebuild()` — already supports per-batch
>   `subGeometryIndex` for material lookup (no change needed)

### Fixed: Multi-Geometry BLAS Resolves Multi-Layer Material Aliasing (May 2026)

> [!CRITICAL]
> **Renderables with multiple opaque layers used to produce multiple TLAS
> instances pointing to the same BLAS. Vulkan's ray query picks one instance
> per hit, so triangles from layer A could be attributed to layer B's material
> — e.g. palm trunk wood texture appeared on the leaves' triangles in
> reflections, and vice versa.**
>
> **Fix:** each `Geometry::Interface` now builds a BLAS with one
> `VkAccelerationStructureGeometryKHR` per sub-geometry (sharing VB/IB but each
> with its own `primitiveOffset`/`primitiveCount` derived from `subGeometryRange(i)`).
> A single TLAS instance per renderable suffices; the RT trace shaders use
> `rayQueryGetIntersectionGeometryIndexEXT(rayQuery, true/false)` to identify
> which sub-geometry was hit and look up the correct material via
> `GPUMeshMetaData::materialIndices[geomIdx]`.
>
> **Data layout:** `GPUMeshMetaData` grew from 32 B to 48 B (3 `uvec4` instead of 2).
> RTR/RTGI shader indexing uses `* 3u` stride. The third `uvec4` held
> `materialIndices[4]` inline until Sep 2026; it now holds the offset of the
> instance's first row in a shared **sub-geometry table** — see the section below,
> which also fixes what that inline array was silently getting wrong.

### Fixed: the RT hit shader read the WRONG TRIANGLE of a multi-layer mesh (Sep 2026)

> [!CRITICAL]
> **The BLAS partition above gives each sub-geometry its own `primitiveOffset` into
> ONE SHARED index buffer. `rayQueryGetIntersectionPrimitiveIndexEXT` therefore counts
> from the start of the HIT geometry, while the shader indexed the shared buffer as if
> the count were absolute — so every hit on a sub-geometry other than the first read
> another sub-geometry's triangle.** Right material, wrong vertices: wrong UVs, wrong
> normals.
>
> **Symptom, owner-reported 2026-09-13 on `light-and-shadow-debug --demo-options 0,1`:**
> in the mirror floor's ray-traced reflection the palm TRUNK's bark was stretched, with a
> hard, sharply bounded dark band at its base. The trunk rendered directly was correct —
> the raster passes `subGeometryRange(i)[0]` as `firstIndex` to `vkCmdDrawIndexed`, so
> only the RT path was affected. The palm's two layers are leaves (sub-geometry 0, 596
> faces) then bark (sub-geometry 1), so each of the 80 trunk triangles read one of the
> first 80 LEAF triangles: the bark texture landed on leaf UVs (the stretch) and the
> borrowed normals faced away from the lights wherever a run of them agreed (the band).
> The leaves looked fine because they ARE sub-geometry 0.
>
> **Fix:** a per-sub-geometry indirection table, `GPUSubGeometryData` (set 0, **binding 4**),
> one `uvec2` row per BLAS geometry — `.x` = first index in the shared buffer, `.y` =
> material index. `GPUMeshMetaData` carries `subGeometryTableOffset` and the row count, so
> a hit reads row `offset + geometryIndex`. The shared GLSL is `EMEN_RT_SUBGEOMETRY_GLSL`
> (`rtHitFirstIndex()`, `rtHitMaterialIndex()`), spliced before every `getMeshAccessor()`,
> whose signature now takes the geometry index.
>
> ⚠️ **The table is filled from the partition the BLAS was ACTUALLY built with**, never
> re-derived: `Geometry::Interface::BLASGeometryFirstIndices()` publishes it, and the
> skinned path reads `RenderableInstance::Abstract::rtRefitInputs()`. Two sites deciding
> "do we partition?" separately would drift the day one of the do-not-partition cases
> changes (a single sub-geometry, or the TriangleStrip CPU-index fallback whose converted
> indices no longer map to the original ranges).
>
> **The inline `materialIndices[4]` is gone with the same change.** It capped a mesh at 4
> sub-geometries while the BLAS partitioned without a cap, so groups 5 and beyond silently
> took material 0 — `Humans/OldMan` carries seven. The table has no per-instance ceiling;
> only the scene total is bounded (`SceneMetaData::MaxRTSubGeometries`).
>
> **Caveat — more groups than materials:** a geometry may carry more sub-geometries than its
> renderable has materials. Each still gets a row, with the correct first index; a row past the
> renderable's last material slot takes material 0. Until 2026-12-24 the animated sprite was that
> case, with 120 groups — one per animation frame slot — all of them traced: § *Every sub-geometry
> of a renderable is TRACED*, at the head of this section.
>
> **Files involved:**
> - `Vulkan/AccelerationStructureBuilder.{hpp,cpp}` — `buildBLAS` takes
>   `std::vector<BLASGeometryInput>`, each input has a `firstIndex` field
> - `Graphics/Geometry/Interface.{hpp,cpp}` — partitions by `subGeometryRange(i)` and
>   publishes the result through `BLASGeometryFirstIndices()`
> - `Scenes/GPUMeshMetaData.hpp` — 48 B instance entry + the 8 B `GPUSubGeometryData` row
> - `Scenes/SceneMetaData.{hpp,cpp}` — builds and uploads the table per frame-in-flight
> - `Graphics/Renderer.cpp` — RT descriptor set binding 4
> - `Graphics/Effects/Shared/RTAlphaTestGLSL.hpp` — `EMEN_RT_SUBGEOMETRY_GLSL`, and
>   `getMeshAccessor(instance, geomIdx, primitive)`
> - `Graphics/Effects/Lighting/RTR.cpp`, `RTGI.cpp`, `Graphics/IrradianceProbeVolume.cpp`
>   — call sites; RTAO and RTContactShadows inherit it through `EMEN_RT_SCENE_DATA_GLSL`

### Fixed: every ray-traced reflection was PI times too bright (Sep 2026)

> [!CRITICAL]
> **RTR shaded its hit points without the Lambert `1/PI` normalisation, on both the direct
> diffuse lobe and the flat scene ambient. A reflected surface came out PI = 3.14 times
> brighter than the same surface rendered directly — a passive mirror outshining its
> source.**
>
> **Measured 2026-09-13 on `light-and-shadow-debug --demo-options 0,1`** (mirror floor:
> albedo 1, roughness 0, metal — a PERFECT mirror, so the reflection must carry
> essentially the full luminance of what it reflects). Reflected/direct luminance of the
> same object inside ONE frame, linearised through gamma and the ACES curve — a ratio
> taken inside one frame is exposure-independent, which is what makes two auto-exposed
> captures comparable:
>
> | Object | Screen-space | Ray-traced, before | Ray-traced, after |
> |---|---|---|---|
> | Brick cube | 0.40 | **2.26** | 0.82 |
> | Sphere | 0.40 | **1.73** | 0.83 |
> | Palm trunk | 0.52 | **1.82** | 0.80 |
>
> **Why RTR alone had it:** the raster emits `kD * albedo / 3.14159265`
> (`Saphir::LightGenerator::generatePBRFragmentShader`) and `iblBaseColor * 0.3183098862`
> for the scalar ambient (`LightGenerator.cpp`); RTGI emits `albedo / PI`; the irradiance
> probe volume divides its gathered irradiance by PI. RTR was the only member of the
> family without it — ⚠️ for the DIRECT term: the probe volume's flat AMBIENT term missed its 1/PI too, until
> 2026-09-25 (§ *a light's COLOUR dimmed its light*). ⚠️ The two other irradiance sources it adds — the probe query and the
> bindless irradiance cube — already store `E/PI`, so they must NOT be divided again.
>
> **Same change, second divergence:** the radius falloff. The raster uses
> `max(1 - dot(d/r, d/r), 0)` and no attenuation at all when the radius is 0; RTR, RTGI and
> the probe volume used `clamp(1 - d/r, 0, 1)²` and an inverse square. The two curves return
> 0.25 against 0.75 at half the radius, so a traced surface was lit by a third of what the
> rendered one received at mid-range. All three now use the raster curve verbatim.
>
> ⚠️ **What this reveals about the screen-space lane:** on a PERFECT mirror the ray-traced
> ratio is now ~0.8 (the effect's own `intensity` 0.8 times the distance fade), which is
> the physically expected figure, while the screen-space lane sits at 0.38-0.50 — it is the
> LOW one. Its `facingFade = 1 - pow(dot(viewDir, reflDir), 5)` (`SSR.cpp`) costs roughly
> half the reflection on a floor seen at a shallow angle. That term hides a real screen-space
> limitation (a ray coming back toward the camera cannot be traced), so it is not a defect to
> delete — but "screen-space is the correct level" no longer holds, and the two lanes are
> expected to disagree here.
>
> **Still divergent, deliberately left open** (owner scoped the fix to the free
> divergences, 2026-09-13): no ambient occlusion at the hit, no Fdez-Agüera multi-scatter
> deduction on the hit's IBL diffuse, the material's own `IBLIntensity` dropped, no colour
> projection (gobo), binary shadow ray against a filtered shadow map. Each makes a
> reflection brighter than the rendered surface and each needs new data in the RT SSBOs.

### Fixed: Sprite RT Pipeline — Per-Frame Bindless + CPU Billboard (May 2026)

> [!WARNING]
> **Sprites combine two RT-hostile features: their albedo is an
> `AnimatedTexture2D` (a `VK_IMAGE_VIEW_TYPE_2D_ARRAY` not samplable via the
> bindless `sampler2D[]` descriptor), and their geometry is a flat XY quad in
> object space, rotated face-camera only by the rasterizer's vertex shader.**
>
> **AnimatedTexture path:** `AnimatedTexture2D` now pre-creates one
> `VK_IMAGE_VIEW_TYPE_2D` view per layer (in addition to the main 2D_ARRAY
> view). `BindlessTextureManager::syncTextureSet()` (each frame) recognizes the texture (the resource read as an
> `AnimatedTexture2D` through `ResourceTrait::as< T >()`, a `dynamic_cast` until 2026-12-15), computes the current
> frame from `Scene::lifetimeMS()`, and writes that frame's 2D view (`writeAnimatedTexture2D()`; until May 2026
> `SceneMetaData::rebuild` did it through `updateTexture2DFromDescriptorInfo`). ⚠️ UPDATE_AFTER_BIND does NOT
> make this invisible to frames already submitted: a frame pending on the GPU read the newer view. Since 2026-12-15 an
> animated texture holds ONE SLOT PER FRAME IN FLIGHT (`BindlessTextureManager::texture2DSlotCount()`), frame f writing
> and naming `base + f` only (graphics doc 06-6 § Slots rewritten while frames are in flight). Animation in
> reflections stays in sync with the rasterizer's animation state.
>
> **Billboard path:** for `Renderable::isSprite()` instances,
> `SceneMetaData::rebuild` overwrites the rotation columns of the TLAS instance
> transform with a cylindrical (Y-axis-only) face-camera rotation toward the
> current camera position. Translation and uniform scale are preserved. The
> sprite stays upright regardless of camera elevation.
>
> **Caveats:**
> - Texture-array bindless slot would be cleaner long-term (no per-frame
>   descriptor update churn) but requires a new descriptor binding. The
>   pragmatic per-frame swap is fine for the current sprite count.
> - Cylindrical billboard means cameras directly above/below a sprite see a
>   degenerate horizontal direction — the code falls back to a default
>   `(fx=0, fz=1)` facing to keep the rotation well-defined.
> - Sprites also need `Material::Interface::isAlphaTest()` to return true so
>   the trace shader skips transparent texels — see `SpriteResource.cpp` where
>   `setOpacity` is ALWAYS called (even at Opacity=1.0) to set the
>   `OpacityEnabled` flag.
>
> **Files involved:**
> - `Graphics/TextureResource/AnimatedTexture2D.{hpp,cpp}` — per-frame 2D views
>   and `imageViewForFrame(uint32_t)` accessor
> - `Scenes/SceneMetaData.{hpp,cpp}` — `rebuild()` signature adds `sceneTimeMS`
>   and `cameraPosition`; per-frame bindless refresh + billboard rotation
> - `Scenes/Scene.rendering.cpp` — passes `lifetimeMS()` and
>   `viewMatrices().position()` to `rebuild()`
> - `Graphics/Renderable/SpriteResource.cpp` — `setOpacity` always called

### Fixed: Unlit Sprite Alpha/Blending Regression from RT `setOpacity` Forcing (June 2026)

> [!WARNING]
> **Side-effect of the RT alpha-test fix above.** Forcing `setOpacity()` on every
> sprite (to set `OpacityEnabled` for `isAlphaTest()`) silently broke the **raster**
> rendering of all unlit alpha-blended sprites (smoke, fireball, any
> `BasicResource` sprite without `enableLighting()`).
>
> **Root cause:** the unlit fragment output path (`SceneRendering.cpp` →
> `Material::Interface::fragmentColor()`) returned `vec4(SurfaceColor.rgb,
> <uniform Opacity>)` whenever `OpacityEnabled` was set — **discarding the
> texture's per-texel alpha channel**. With the RT fix now setting `OpacityEnabled`
> on every sprite (uniform Opacity defaulting to 1.0), the output alpha became 1.0
> everywhere → `Normal` blending with `srcAlpha=1.0` rendered the sprite as an
> opaque quad instead of a soft alpha gradient.
>
> **Why the lit path was immune:** `BasicResource::setupLightGenerator()` already
> prioritizes the texture alpha channel (`SurfaceColor.a`) over the uniform
> opacity. Only the unlit `fragmentColor()` ignored it.
>
> **Fix:** `BasicResource::fragmentColor()` now mirrors `setupLightGenerator()` —
> when the texture has an alpha channel (`m_textureComponent->alphaEnabled()`), the
> output alpha is driven by `SurfaceColor.a` (optionally `× uniform Opacity` when a
> global fade is also requested). The uniform-opacity-only branch is now a fallback
> for alpha-less textures. RT alpha-test (driven by `OpacityEnabled || BlendingEnabled`)
> is unaffected.
>
> **Takeaway:** `OpacityEnabled` must NOT mean "override the texture alpha". A flag
> repurposed as an RT signal must stay neutral on the raster path.
>
> **Files involved:**
> - `Graphics/Material/BasicResource.cpp` — `fragmentColor()` respects texture alpha

### Fixed: Lit Sprite Shadow-Map Vertex Shader — `vaModelMatrix` Undeclared (June 2026)

> [!WARNING]
> **A billboard sprite with `enableLighting()` failed to compile its
> light/shadow-pass vertex shader** (`DirectionalLightPassColorMap`, also spot and
> point-light cubemap passes). GLSL error: `'vaModelMatrix' : undeclared identifier`.
>
> **Root cause:** `LightGenerator::generateVertexShaderShadowMapCode()` computed the
> light-space position as `PositionLightSpace = ViewProjectionMatrix * vaModelMatrix
> * vec4(Position, 1.0)` (and `DirectionWorldSpace` likewise for point lights),
> branching only on `isInstancingEnabled()` → `Attribute::ModelMatrix` (`vaModelMatrix`)
> vs push-constant. But a **billboard sprite** is instanced AND face-camera: its main
> matrix path (`VertexShader::prepareModelViewMatrix()` / MVP) declares
> `ShaderVariable::SpriteModelMatrix` (`svSpriteModelMatrix`, computed in-shader from
> `vaModelPosition`/`vaModelScaling`) and never declares the `vaModelMatrix` attribute.
> The shadow code referenced a variable that does not exist for sprites.
>
> **Fix:** mirror the billboard branch from `prepareModelViewMatrix()`. When
> `isInstancingEnabled() && isBillBoardingEnabled()`, use `ShaderVariable::SpriteModelMatrix`
> instead of `Attribute::ModelMatrix`. Safe because the sprite's `gl_Position`
> synthesis always prepares `SpriteModelMatrix` before the light code runs (it is
> emitted earlier in the final shader).
>
> **Takeaway:** any shader-gen path that consumes the model matrix must account for
> the THREE matrix sources — instanced attribute (`vaModelMatrix`), push constant,
> and billboard-sprite in-shader (`svSpriteModelMatrix`). Grep for `Attribute::ModelMatrix`
> when adding a new vertex code path; a bare instancing check is incomplete.
>
> **Files involved:**
> - `Saphir/LightGenerator.ShadowMap.cpp` — `generateVertexShaderShadowMapCode()`
>   billboard branch for both `PositionLightSpace` and `DirectionWorldSpace`

### Fixed: RTGI Bounce Lighting Leaked Through Walls — Missing Shadow Rays (Jul 2026)

> [!WARNING]
> **Symptom:** in an enclosed scene (GlobalIllumination demo, S-shaped Cornell box,
> single shadow-casting omni light), RTGI flooded fully occluded rooms with bright
> indirect light. Surfaces with no line of sight to the light (back faces of columns,
> shadow zones behind occluders) glowed **brighter** than directly exposed ones,
> reading like a "ray inversion". Color bleeding direction was correct — only the
> injected energy was wrong.
>
> **Root cause:** the trace pass' `computeDirectLighting()` (direct Lambert lighting
> evaluated at every bounce hit point) had **no occlusion test toward the lights**.
> Every hit point received full `color × intensity × NdotL × attenuation` straight
> through any wall. The raster direct pass is shadow-mapped, so the final image mixed
> correct direct shadows with unoccluded indirect fill — worst exactly where the
> scene should be darkest.
>
> **Fix:** one shadow ray per light per bounce hit (`shadowRayVisibility()` in
> `RTGI.cpp`'s trace shader): ray query with `gl_RayFlagsTerminateOnFirstHitEXT |
> gl_RayFlagsOpaqueEXT` from `hitPos + hitNormal × max(bias, 0.001)` toward the light
> (`tMax` = distance to a point/spot light, 10000 for directionals), contribution
> zeroed when occluded. Early-out skips the ray when `NdotL × attenuation ≤ 0`.
>
> **Expected behavior after the fix (NOT bugs):**
> - Occluded floors/ceilings adjacent to lit walls can stay near-black: this is
>   **one-bounce** GI — a surface that only "sees" shadowed geometry gets nothing,
>   because bounce hit points on shadowed surfaces contribute zero direct light.
>   Filling those areas requires a second bounce (future axis), not a bug fix.
> - A wall facing a bright opening lights up while the floor/ceiling of the same
>   corridor stay dark: cosine weighting — the wall faces the lit surfaces head-on,
>   floor/ceiling see them at grazing angles. SSGI shows the same structure.
>
> **Known gap:** `RTR.cpp` has the same unshadowed `computeDirectLighting()` — the
> error only shows in reflections OF shadowed regions (too bright), masked by
> Fresnel/roughness/distance fade. Porting the shadow ray to RTR is pending
> (validate against a reflection-heavy demo before/after).
>
> **Files involved:**
> - `Graphics/Effects/Lighting/RTGI.cpp` — `shadowRayVisibility()` + gated
>   contribution in `computeDirectLighting()` (trace shader)

### Fixed: SSGI Indirect Light Ignored Receiver Albedo — New Albedo G-Buffer Attachment (Jul 2026)

> [!WARNING]
> **Symptom:** a coloured surface lit ONLY by indirect light rendered grey in SSGI (a green
> column in shadow lost its colour entirely; a blue one washed to lavender). RTGI was correct:
> it recovers the receiver's albedo via a primary ray + the RT material SSBO. SSGI, screen-space,
> had no albedo source — its apply pass did `color += gi` with no receiver modulation
> (indirect diffuse must be `albedo × irradiance`).
>
> **Fix:** a fourth MRT attachment on the scene render target — **albedo,
> `VK_FORMAT_R8G8B8A8_SRGB`** (written linear, encoded on store, decoded on sample), written by
> the ambient/simple pass from `LightGenerator::albedoShaderExpression()` (Standard albedo /
> Basic diffuse / white fallback), and consumed by SSGI's apply pass
> (`gi *= texture(albedoTex, vUV).rgb`).
>
> **Contract points (MUST stay consistent when touching any of this):**
> - **Fixed MRT order:** `[0]=color, [1]=normals, [2]=materialProperties, [3]=albedo`, depth
>   last. The shader generator detects the layout **by color attachment count**
>   (`SceneRendering.hpp`: `>1`, `>2`, `>3`) — each attachment forces every one before it
>   (`Renderer::recreateSceneTarget()`: albedo ⇒ matprops ⇒ normals).
> - **Clear values:** `Renderer::m_clearColors` is now `std::array<VkClearValue, 5>` with
>   **`[4]` = depth** (was `[3]`); the per-combination subset arrays in `Renderer.cpp`
>   (both CLEAR and LOAD dispatch blocks) must cover every attachment combination.
> - **Blend states:** one `appendColorBlendAttachment()` per present MRT attachment
>   (`SceneRendering::onGraphicsPipelineConfiguration()`) — count must equal the subpass
>   color attachment count.
> - **Requirements plumbing:** `IndirectPostProcessEffect::requiresAlbedo()` →
>   `PostProcessStack::requiresAlbedo()` → `PostProcessor::updateCachedRequirements()/configure()`
>   (now 5 bool params) → scene target formats → GrabPass (albedo image + copy in
>   `PostProcessor::recordBlit()`) → `GrabPassAlbedoAdapter` → effect
>   `execute(..., inputMaterialProperties, inputAlbedo, lightSet, ...)` (signature grew by
>   one param across ALL 16 effects).
> - Allocation is **on demand**: no stack effect requires albedo → no attachment, zero cost.
>
> **Files involved:** `Graphics/{Renderer,SceneRenderTarget,GrabPass,PostProcessor,PostProcessStack}.{hpp,cpp}`,
> `Graphics/IndirectPostProcessEffect.hpp`, `Saphir/Keys.hpp` (`OutputAlbedo`),
> `Saphir/LightGenerator.{hpp,cpp}` (`albedoShaderExpression()`),
> `Saphir/Generator/SceneRendering.{hpp,cpp}`, `Graphics/Effects/*/*.{hpp,cpp}`
> (signature), `SSGI.{hpp,cpp}` (consumer).
>
> **Update (Aug 2026):** RTGI now follows the SAME convention as SSGI — see the next section.

### Fixed: RTGI Applied Receiver Albedo Before the Blur — Texture Detail Destroyed in Dark Areas (Aug 2026)

> [!WARNING]
> **Symptom:** in GI-dominated areas (dark zones, direct light ≈ 0) the RTGI contribution
> visually REPLACES the pixel, and because the trace multiplied the receiver albedo at
> HALF resolution BEFORE the bilateral blur + temporal accumulation, the texture detail
> embedded in the GI term was blurred away — mushy stone/floor textures in shadowed Sponza.
>
> **Rule — albedo demodulation (applies to ANY future GI/denoise path):** the
> denoise/temporal chain must carry **demodulated irradiance only**; the receiver albedo is
> re-applied at FULL resolution in the combine pass (`CombineContribution::needsAlbedo` +
> `gi *= texture(emAlbedo, vUV).rgb`). Standard practice: SVGF (Schied et al. 2017, HPG),
> NVIDIA NRD. Both SSGI and RTGI now share this convention.
>
> **Energy coupling — multi-bounce feedback:** with a demodulated cache (the screen history until
> 2026-09-12, the irradiance probe volume since), the feedback read at bounce hits is irradiance,
> NOT outgoing radiance: it MUST be multiplied by the HIT surface's albedo at consumption
> (`albedo * probeFeedback(hitPos, hitNormal, sampleDir)` in the trace shader). Forgetting that factor makes the geometric series undamped (`1/(1-strength)`,
> ×5+ energy runaway on bright walls); double-applying it kills the bounce fill.
>
> **Validated A/B (2026-08-05):** Sponza dark corridor — global luminance ratio 0.996,
> floor texture gradient ×1.64; Cornell GI demo — uniform ≤2% run-to-run drift, colour
> bleed hue preserved, no runaway.
>
> **Files:** `Graphics/Effects/Lighting/RTGI.{hpp,cpp}` (trace shader, descriptor set 1
> renumbered — albedo binding removed, history=2, frame UBO=3; `combineContribution()`;
> `readsChainColorUpstream()` now `false`).

### Fixed: Undithered Radial God Rays = Flickering "Dash Train" Under TAA (Aug 2026)

> [!WARNING]
> **Symptom:** a receding line of small bright dashes on the floor (Sponza dark corridor,
> toward the lit doorway), flipping violently with the TAA jitter phase — the single most
> unstable feature of the whole frame on the temporal-stability map (peak-to-peak flips of
> 220/255 while the GI mottle peaked at 12).
>
> **Root cause (VolumetricLight, radial-blur god rays):** the radial march took `numSamples`
> UNIFORM steps from the pixel toward the light's screen position with no dither. A bright
> source SMALLER than one step (a door slit, a sky gap in the occlusion mask) falls between
> taps: each tap that does catch it paints a discrete ghost copy of the source along the
> radial direction — banding, not noise. Under TAA the occlusion mask is cut from the
> JITTERED depth buffer, so every sub-pixel wiggle of the source silhouette replicates onto
> the entire dash train at once.
>
> **Fix:** offset the march start by a per-pixel fraction of ONE step using interleaved
> gradient noise (J. Jimenez, "Next Generation Post Processing in Call of Duty: Advanced
> Warfare", SIGGRAPH 2014). The banding dissolves into fine sub-step speckle that the radial
> accumulation and TAA smooth. Measured (corridor bench, 8-shot series ×2): trail-region
> pixels flipping >64/255 went 1979-2707 → 210-350 (÷9), full-frame p99.9 halved (50-59 → 26-32).
>
> **The dither is deliberately STATIC per pixel** — same rule as the RTGI noise (see
> "Animated GI Noise" below): TAA integrates over its own jitter; a frame-varying dither
> fights the history and regresses.
>
> **Rule for ANY stepped screen-space march** (god rays, SSR, SSGI, volumetric fog): never
> ship uniform steps without a per-pixel dither of the march origin — undersampling shows up
> as coherent, TAA-hostile banding on any source smaller than the step.
>
> **RESIDUAL RESOLVED (2026-08-06) — the streaks themselves still vibrated ("le filet").**
> Attribution A/B (effect removed): ~90% of the door+trail region's mid-tail instability
> (pixels flipping >16/255: 4200–8500 → ~450) was still VolumetricLight. Three
> SAMPLING-side hypotheses were implemented and measured NEUTRAL: a fractional 2×2-gather
> occlusion mask, jitter-compensated depth sampling (vUV + jitterUV), and an unjittered
> light-position projection. The actual mechanism: **a source narrower than a pixel
> RASTERIZES differently at every TAA jitter offset** — the door slit's footprint in the
> depth buffer genuinely changes with the Halton phase, so the occlusion mask flux truly
> oscillates and the radial march integrates that into a streak-scale vibration. No stable
> sampling can fix a source that really changes; **averaging over the jitter cycle can**:
> a temporal EMA on the occlusion mask (ping-pong pair, blended in the occlusion pass,
> `Parameters::temporalAlpha` default 0.2 ≈ 8 frames, 1 = off, no reprojection — the mask
> is soft and view-anchored; ⚠️ FALSE under a turning camera, it smeared: reprojected since 2026-12-28, graphics doc 13-12 § 06). Measured: the region returned exactly to the
> effect-removed floor (px>16 ≈ 450, crop p99.9 40-53 → 11-12, full-frame p99.9 18-26 →
> 6.6), energy preserved, owner-validated live (static + fast camera rotation, no visible
> mask ghosting). The neutral sampling corrections were KEPT (principled, zero-cost:
> the gather anti-aliases the half-res mask, the compensation stabilises the silhouette
> position); the EMA is the active ingredient.
>
> **Lesson:** when a post-effect amplifies a tiny bright source (radial blur, bloom
> streaks), check whether the source's RASTERIZED footprint is jitter-stable before
> blaming the effect's sampling — a sub-pixel source under TAA is a genuinely oscillating
> signal, and the only cure at the effect level is temporal.

### Measured: Animated GI Noise Cannot Beat a Frozen Pattern Under a Fixed-Alpha EMA (Aug 2026)

> [!WARNING]
> **Context:** the RTGI noise seed is purely spatial (`hash2(gl_FragCoord)`, no frame index) —
> the pattern is frozen by design. With TAA active, the Halton jitter makes that static pattern
> shimmer (owner-isolated: switching TAA → FXAA freezes it — the jitter only exists when the
> stack requires it, `PostProcessStack::requiresJitter()`), through two paths: the re-rasterized
> G-buffer wiggles the trace inputs, and the TAA resolve resamples a high-frequency static
> pattern at sub-pixel offsets. NOT matrix-related: swapping the effect's projection matrix for
> the unjittered form had no measurable effect (2026-08-05, note in RTGI.cpp).
>
> **The measured lesson:** animating the seed (R2 sequence per frame) to "let the temporal EMA
> average the error" REGRESSED the temporal peak-to-peak ×2.4 (Sponza corridor bench: mean
> 0.67 → 1.65, >4/255 area ×9, both runs concordant) with no spatial gain. A fixed-alpha EMA
> retains `α/(2−α)` of the input variance (≈23% at α=0.1) — and a frozen pattern's temporal
> variance is ~zero by construction, so ANY seed animation loses on that metric. An NRD-style
> per-pixel 1/N accumulation counter only reaches parity (computed at N=32-64).
>
> **The rule:** seed animation is only viable AFTER the per-frame estimator noise is cut ahead
> of the resolve — a variance-guided à-trous filter chain (SVGF, Schied et al. 2017) or more
> samples. Measurement protocol: projet-alpha `docs/temporal-stability-measurement.md`
> (8-shot series ×2 runs — single runs differ by up to ×1.85 and prove nothing).
>
> **RESOLVED (2026-08-06):** the SVGF chain landed in `Graphics::GIDenoiser` (variance-guided
> à-trous + per-pixel 1/N accumulation counter) and `Temporal/AnimatedNoise` flipped to
> **default ON** (owner decision, owner-validated live). Measured with the full chain: ptp
> 0.55–0.57 vs the 0.67–0.83 marbled baseline, energy restored, fireflies dissolved. The rule
> above STANDS for any new temporal estimator: a frozen pattern also poisons the SPATIAL
> filter — stable bright outliers have near-zero temporal variance, so a variance-guided
> luminance weight protects them as "converged signal" (visible fireflies). Animation and
> the denoiser are a package: neither works alone.

### Fixed: the screen-space lane lit enclosed spaces with the UNOCCLUDED sky (Sep 2026)

> [!CAUTION]
> **Measured on `sponza`, upper gallery, exposure PINNED (f/11 · 1/250 s · ISO 100), 2880×1620,
> RTX 3070 Ti, 0 VUID: the same frame read 11.2/255 mean in the RayTracing lane and 52.8 in the
> ScreenSpace lane.** The galleries were lit as if the courtyard had no roof.
>
> **The cause was the indirect-diffuse OWNERSHIP contract, not a knob.** `RTGI` claimed the indirect
> diffuse, so `Scene::updateIBLDiffuseOwnership()` switched the raster ambient pass' diffuse IBL leg
> off and the sky reached every surface through rays that measure its visibility. `SSGI` claimed
> nothing and had no sky term, so the weight stayed at 1 and the ambient pass applied the **whole
> irradiance cubemap** to every surface — attenuated only by the short-range SSAO, with the SSGI
> bounce added on top.
>
> **The fix**: SSGI runs a **GTAO horizon search** (Jimenez et al., SIGGRAPH 2016; Intel XeGTAO as
> the implementation reference) and composites `irradianceCube(bentNormal) * skyLuminance * V` inside
> its trace, so the sky rides its existing SVGF denoiser. It then claims the ownership like RTGI.
> Full description, settings and acceptance table: graphics doc 13-12 § 18.

**Three traps this defect and its measurement have already sprung:**

- ⚠️⚠️⚠️ **Identify WHAT the crop holds before measuring it — geometry, or the background?** The
  first acceptance table of this fix reported "open sky: ratio 1.0000, bit-identical", measured on
  "the grass outside Sponza". **That grass is the SKYBOX**: the demo builds no ground (no
  `enableBasicGround()`) and the Intel asset is the building alone, so everything below the edge of
  its platform is the Kloppenheim05 cubemap, meadow and rocks and flowers included. A background is
  drawn unlit, writes no albedo and no material-properties G-buffer: NO lighting term can move it,
  in any lane, ever — so an A/B on it returns a perfect ratio for every term, and reads as a proof.
  The valid open-sky surface on that scene is the ROOF (real geometry, V ≈ 1). Two rules, in order:
  name the surface, then check that it MOVES with the term under test. **A ratio of exactly 1.0000
  is not a result, it is a warning.**
- ⚠️⚠️⚠️ **Measure a surface's sky visibility, never reason about it from the floor plan.** Put the
  camera at the point and look straight up (`setPosition(x, y, z)` + `lookAt(x, y+10, z+0.01)`), then
  integrate the sky pixels of the capture weighted by `cos⁴θ` (the cosine-weighted solid angle of a
  rectilinear image plane; an 85° vertical FOV covers 62 % of the cosine-weighted hemisphere). It
  takes 30 seconds and it is exact. Reasoning instead — "a courtyard is open, so `V = sin(atan(W/2H))`
  ≈ 0.45" — put a 12× error into a published table and opened an item against the wrong lane: that
  Sponza floor is under the arcade and really sees **V ≥ 0.036**, which is what the traced lane
  delivers. See graphics doc 13-12 § 18.
- ⚠️⚠️ **`global-illumination` is NOT a bench for a sky term.** The demo declares no background and
  `setAmbientLightIntensity(0)`, so `FrameContext::skyLuminance` is 0 AND the reserved irradiance
  cube slot holds the engine's default **black** 16² cubemap: every sky term, raster or effect, is
  exactly zero there and an A/B measures nothing. The item's plan named it as the "no double count"
  test; it took a look at `onSetupLighting()` to see it could not be. A sky bench needs a scene with
  a background AND a lit surface that sees the sky — on `sponza` that is the ROOF
  (`setPosition(-9, 22, 0)` + `lookAt(-9, 0, 2)`), never the meadow under the horizon, which belongs
  to the cubemap (see the rule above).
- ⚠️⚠️ **A pinned exposure is pinned to A SCENE.** `f/11 · 1/250 s · ISO 100` is the daylight triad
  the Sponza measurements use; on the (indoor, one-omni) `global-illumination` bench the same triad
  renders a mean of 0.0/255 — a black capture that looks exactly like a broken lane. Bracket the
  triad on the scene at hand before concluding anything (that bench sits at `f/5.6 · 1/60 s ·
  ISO 800`, mean 123).
- ⚠️ **Comparing two lanes in DISPLAY space understates everything.** The tone mapper is ACES plus a
  gamma: on the gallery pose the display-space gap reads 4.6×, the linearised one 8.4×. Undo the
  gamma, then invert the ACES fit `(x(2.51x+0.03))/(x(2.43x+0.59)+0.14)` — a quadratic — before any
  ratio.

### Fixed: RTAO/RTGI tMin Skipped Near Occluders + SSAO Double Intensity & Screen-Edge Band (Jul 2026)

> [!WARNING]
> Three AO/GI defects caught by the GlobalIllumination demo's symmetric mode bench:
>
> **1. RTAO bright crease line (`RTAO.cpp`):** the ray query used `tMin = adaptiveBias`
> (`bias × max(1, cameraDist) × grazingFactor≤10` — can exceed a metre). tMin skips REAL
> geometry closer than it, so at wall/floor creases the adjacent surface was never hit →
> a bright line exactly where AO must be darkest, wider with distance/grazing. **Fix:**
> tMin is a tiny constant (0.001); the adaptive origin offset alone prevents
> self-intersection (hemisphere directions never descend below the surface). Same fix
> applied to `RTGI.cpp` bounce rays (same pattern → light leak at creases).
>
> **2. SSAO applied its intensity TWICE (`SSAO.cpp`):** once in the compute pass
> (`occ × intensity`) and once in the apply pass via an EXTRAPOLATING `mix(1.0, ao,
> intensity)` (t = 1.5 by default → overshoots below the computed AO). Default SSAO was
> far too dark ("violent"). **Fix:** compute pass stores the pure visibility term;
> intensity applied once in the apply pass, clamped.
>
> **3. SSAO black band at screen edges:** projected sample UVs were never validated; the
> clamp-to-edge depth sampler recycled border depth → false full occlusion (ragged solid
> black strip at the bottom of the frame on close grazing floors). **Fix:** out-of-frame
> samples are skipped (treated as unoccluded).
>
> **4. RTAO had the SAME double-intensity defect as SSAO (§2):** trace pass multiplied
> `occlusion × intensity` AND the apply pass ran an unclamped extrapolating
> `mix(1.0, ao, intensity)` — with the 1.5 default, more than double the physical
> darkening ("violent" AO). **Fix:** trace stores the pure visibility term; intensity
> applied once at apply, clamped. Both AO defaults dropped **1.5 → 1.0** (pure
> visibility; owner decision — raise via settings if a stronger look is wanted).
>
> **New settings keys (override the Parameters structs in `create()`, like the GI group):**
> - `Core/Graphics/PostProcessing/AmbientOcclusion/RayTracing/` gained `Intensity` (1.0), `Bias` (0.005),
>   `MaxDistance` (2.0), `BlurRadius` (4), `NormalSigma` (0.5).
> - **First screen-space group** `Core/Graphics/PostProcessing/AmbientOcclusion/ScreenSpace/`:
>   `Radius` (0.5), `Intensity` (1.0), `Bias` (0.025), `SampleCount` (32) — read by
>   `SSAO::create()` (which previously read no settings at all).
> - `Core/Graphics/PostProcessing/IndirectDiffuse/ScreenSpace/` (same day): `MaxDistance` (5.0),
>   `Intensity` (0.8), `Thickness` (0.5), `SampleCount` (8), `StepCount` (16),
>   `BlurRadius` (4), `DepthSigma` (1.0), `NormalSigma` (0.5) — read by `SSGI::create()`;
>   demos construct SSGI bare. The `ScreenSpace/` group mirroring `RayTracing/` is the
>   prerequisite for the RT/SS effect-pair factory idea.

### Fixed: RTR Shadow Rays + The "Reflections Must Match The Raster" Contract (Jul 2026)

> [!WARNING]
> **Porting the RTGI shadow-ray fix to RTR naively caused two REGRESSIONS** (caught in a
> reflection-heavy indoor scene): floor-tile reflections vanished, and reflections showed a
> phantom dark shape that did not exist on screen.
>
> **Root cause of both:** the shadow ray disagreed with the raster's shadowing model.
> 1. In raster, **a light without a shadow map deliberately shines through geometry**.
>    Shadow-raying ALL lights made reflected surfaces darker than the surfaces themselves,
>    and painted exact ray-traced shadows (of real occluders) that the raster never draws —
>    the phantom shape.
> 2. `computeDirectLighting()` had no ambient term (a hardcoded `vec3(0.15)` stood in),
>    so once the unshadowed leak was gone, ambient-lit reflected surfaces went black.
>
> **The contract (applies to every RT effect evaluating direct light at hit points):**
> **reflections/bounces must reproduce what the raster shows — no more, no less.**
> - Shadow rays are traced ONLY for lights that cast shadows in raster. The flag is
>   carried per light in the RT light SSBO's 4th vec4, slot `.z` (`LightSet.cpp` fill:
>   `isShadowCastingEnabled()`); both `RTR.cpp` and `RTGI.cpp` gate on it.
> - The reflection hit lighting includes the ACTUAL scene ambient
>   (`LightSet::ambientEmissionChromaticity() × FrameContext::ambientIlluminance` since 2026-09-25 — the colour is a
>   unit-luminance chromaticity, the removed `ambientLightColor()` dimmed it — through RTR's frame UBO).
>
> **Files involved:** `Scenes/LightSet.cpp` (flag), `Graphics/Effects/Lighting/RTR.{hpp,cpp}`
> (shadowRayVisibility + gating + ambient push constants), `RTGI.cpp` (gating).

> **Addendum (Aug 2026) — two more ways the reflection diverged from the raster, both fixed:**
> - RTR shaded its hit points with `LightSet::ambientLightIntensity()`, which is NOT what the
>   raster shades with: under a sky-driven scene the raster's scalar ambient is ZERO (the
>   irradiance cubemap replaces it) while the LightSet keeps the manifest's 17 000 lx. Every
>   reflection carried that flat ambient on top of its IBL. `Scene::effectiveAmbientIlluminance()`
>   is now the single rule, delivered as `FrameContext::ambientIlluminance`.
> - RTR's SHADOW ray (and both RTGI rays) used `gl_RayFlagsOpaqueEXT`, which accepts every
>   triangle of a cutout instance whole — a leaf shadowed as a solid quad. Every scene ray now
>   applies the ONE shared alpha-test rule of `Effects/Shared/RTAlphaTestGLSL.hpp`.
>   RTAO and ContactShadows apply it too — ⚠️ at a price that scales with the ray count: RTAO at
>   full resolution × 8 spp doubled (12.3 → 26.3 ms on Sponza's ivy), at half resolution it costs
>   7.2 ms, i.e. less than the uncorrected full-res effect. The resolution is the owner's setting.

### Fixed: every "dynamic" material property was DEAD after creation (Sep 2026)

> [!WARNING]
> **Symptom:** `SkyBoxResource` dimmed its material's emissive strength for the night
> (`StandardResource::setEmissiveStrengthValue()`, documented "a dynamic property") and the drawn
> sky stayed at full daylight while the IBL, fed by the same luminance, went dark. Not specific to
> the sky: 39 setters of `StandardResource` (`setRoughness`, `setOpacity`, `setAlbedoColor`,
> `setIBLIntensity`, `setEmissiveStrengthValue`, …) wrote the CPU copy and raised
> `m_videoMemoryUpdated`, and **nothing consumed that flag** — `updateVideoMemory()` had exactly one
> caller, `create()`. A material changed once on the GPU, at creation, ever.
>
> **Fix (contract):** the setters go through `markVideoMemoryDirty()`, which raises the flag ONCE
> per flush and registers the material with `Renderer::requestMaterialVideoMemoryUpdate()`
> (thread-safe, any thread); `Renderer::flushMaterialVideoMemoryUpdates()` drains the list on the
> render thread once per frame, right after the in-flight fence and before the scene's own
> uploads, calling the now-virtual `Material::Interface::updateVideoMemory()`. ⚠️ A material element
> lives in ONE frame region (the material UBO is not frame-partitioned): the write may land while a
> previous frame still reads it — for a property VALUE that is "one frame early at worst", never a
> structural hazard. Frame-partitioning the material UBO is the day a property must be exact per
> frame. **Rule:** a "dynamic property" is only dynamic if something uploads it — grep the consumer
> of a dirty flag before trusting the word in a doc comment.
>
> **Addendum (2026-10-06): the flag was lowered AFTER the upload, a lost update.** A change made by
> the logic thread between `writeElementData()` and `m_videoMemoryUpdated = false` found the flag
> still up, did not register, and was then forgotten until the NEXT change — the last value of a
> sequence (a lamp switched off, its linked panel: `AbstractLightEmitter::linkEmissiveMaterial()`)
> could stay on the GPU for ever. `StandardResource`, `BeamResource` and `PathResource` now hold a
> `std::atomic< bool >`, raised by `exchange(true)` and lowered BEFORE the properties are read. The
> property floats themselves are still written by one thread while another copies them (engine item
> `material-properties-written-across-threads`, closed by the addendum below).
>
> **Superseded (2026-11-11): one region per frame in flight, and the properties under a lock.** The
> "one frame early at worst" above was a write into the region the submitted frames still read, and
> the floats were a data race. The four materials (Standard, Beam, Path, SkyAtmosphere) now have one
> uniform-block region and one descriptor set per frame in flight, a `DirtyFrameRegions` mask (the
> flush of frame f rewrites region f only, after its fence; the material stays registered until every
> region holds the change), and a `Base::Mutex` the thread-safety analysis proves on every access. The
> atomic flag is gone. Graphics doc 05-5 § Per-frame regions and the properties lock.

### Fixed: a component moving its OWN entity from processLogics() deadlocked the logic thread (Sep 2026)

> [!CAUTION]
> **Symptom:** the whole engine froze on a BLACK frame the moment `sponza --demo-options sun=animated` (the
> animated sun) started — the remote console still answered (main thread alive), nothing else did,
> no validation error, no log line after the scene load. `Core.shutdown()` was accepted and never
> completed. Both the owner's build and the AI's reproduced it identically.
>
> **Root cause:** `AbstractEntity::processLogics()` walks `m_components` UNDER `m_componentsMutex`
> and calls each `processLogics()`. `Component::SunCourse` aims its pivot there through
> `Node::setPosition()` → `onLocationDataUpdate()` → `AbstractEntity::onContainerMove()`, which
> took the SAME mutex to dispatch `move()` to the siblings. A `std::mutex` is not recursive:
> the logic thread waited for itself, forever. The scene never published a state again.
>
> ⚠️ **Superseded 2026-10-17 (Ave Robustus II P-W, owner decision):** layer 1 below is replaced — the components now
> run on a COPY of the list WITHOUT the lock (CP.22), so a re-entry takes the lock afresh and `m_componentsMutex` is a
> plain annotated `Base::Mutex` again; the dispatching thread's structural changes are still refused, another thread
> waits for the dispatch end (`awaitComponentDispatch()`). Measured: `sponza --demo-options sun=animated` (this case) runs and
> shuts down; the interleaved A/B on `balls-of-steel`'s logic cycle, +0.9 % median, inside the noise (±4 %).
>
> **Fix (contract, two layers — owner rule: if a deadlock is easy to write, make it impossible):**
> 1. `m_componentsMutex` is a **`std::recursive_mutex`**: any same-thread re-entry from a
>    component's `processLogics()` — a move, `getComponent()`, `forEachComponent()`,
>    `containsComponent()` — is legal by construction. The cost is an owner check per lock,
>    once per entity per cycle.
> 2. `onContainerMove()` requested while the component loop runs is still **DEFERRED** — the
>    coordinates are kept (`m_deferredMoveCoordinates`) and dispatched right after the loop, in
>    the same cycle (the last request of a cycle wins) — so the siblings are never moved in the
>    middle of their own iteration. Same pattern as the deferred collision-boundaries refresh.
>
> What the recursive mutex would have let through is refused instead: `linkComponent()`,
> `removeComponent()` and `clearComponents()` called from inside the component loop trace an
> error and do nothing (they would invalidate the running iteration). A component that wants to
> go returns `true` from `shouldBeRemoved()`. **A component may move or query its entity from
> `processLogics()`**; it is the entity's job to make that safe, never the component's to know.
>
> **Second defect found on the way — a DISABLED light stopped tracking its frame.** The three
> `move()` overrides (`DirectionalLight`, `PointLight`, `SpotLight`) returned early on
> `!isEnabled()`, so a light moved while off and switched on later kept a STALE direction, shadow
> frame and light-space matrix (whatever its last enabled `move()` had staged). Removed: a light
> tracks its frame whether it emits or not — emitting is the render passes' decision, and they
> skip a disabled light themselves. And `DirectionalLight::resolveDirection()` (the one expression
> behind the uniform lane and the shadow camera) falls back to the frame's forward axis for a light
> AT the origin in position-to-origin mode: normalising a null position wrote NaN into the light
> buffer, which the vertex shader normalises again.
> Since 2026-10-12 it is the ONLY expression: the five sites that open-coded `-position.normalized()`
> (shadow matrices, CSM, the light-space matrix, the RT light SSBO in `LightSet`) call it too — a light at the origin
> got a ZERO direction there. Never re-open-code the rule.
>
> **Rules:** anything a component triggers from `processLogics()` that reaches back into its
> entity (a move, a notification, a boundaries change) goes through a DEFERRED path consumed
> after the lock — never a direct re-entry. A freeze with a live console and a black frame is a
> logic-thread deadlock first: look for a lock taken twice on the same thread before anything GPU.

### Fixed: removeStaticEntity() forgot the entity BEFORE unlinking its components — ghost lights, pure virtual crash (Jul 2026)

> [!WARNING]
> **Removing an entity that carries a light crashed the render thread with
> `pure virtual method called`.** Core-dump backtrace: `Core::renderingTask()` →
> `Scene::updateVideoMemory()` → `LightSet::updateVideoMemory()` →
> `Component::Abstract::getWorldCoordinates()` → `__cxa_pure_virtual`.
>
> **Root cause:** `Scene::removeStaticEntity()` called `this->forget(entity)` FIRST, then let the
> entity die. The component-destruction notifications (`DirectionalLightDestroyed`, ...) — the
> mechanism that unregisters lights from the `LightSet` — fired while the scene was no longer
> observing: they went into the void, the light stayed registered, and the render thread then
> dereferenced a destroyed component.
>
> **Fix:** `staticEntity->clearComponents()` BEFORE `this->forget()` — every component unlink
> notification is dispatched while the scene still listens.
>
> **Lesson:** an entity's components must be unlinked while its observers are still attached;
> `forget()` is the LAST step of a removal, never the first.

### LIFTED (IBL lot 3, Jul 2026): star-less skies now model objects; reflections follow the live sky

> [!NOTE]
> The two July 2026 limitations of the environment consumption are **gone**:
> - **A star-less sky models objects**: the ambient pass reads the baked diffuse irradiance
>   cubemap (reserved slot 1) by the world normal — verified live (Backrooms room, zero
>   analytic light: the model is shaded by the ceiling lights and pink walls).
> - **Reflections follow the LIVE sky**: `setReflectionComponentFromEnvironmentCubemap()`
>   never captured anything (it flags the bindless path); the shader now reads the
>   GGX-prefiltered cubemap (reserved slot 2) which is RE-BAKED at every background switch
>   (`Scene::updateEnvironmentIBL`). The old raw slot-0 mirror read is gone with it.
>
> ⚠️ Remaining sibling caution: the LEGACY `setReflectionComponent(texture)` (explicit
> texture) is still a static per-material capture — by design.
>
> SSR's ray-miss environment fallback (lot 4) also reads the bindless prefiltered slot
> (set 1 of its resolve pipeline, roughness-driven LOD) — its old dedicated `envCubemap`
> binding and the never-called `setEnvironmentCubemap()` are GONE, and
> `IndirectPostProcessEffect::recordFullscreenPass()` gained an optional bindless-set
> parameter any post effect can reuse.

### Fixed: the sky manifests put their bodies where the pictures do not (Sep 2026)

> **Symptom (owner, 2026-09-24/25):** `forest` had two suns; "check `terrain` for two suns too" —
> then "fix this whole mess".

**What was wrong.** The `Direction` of 13 store bodies still had the Y-DOWN sign of July 2026: the
derived sun sat below the ground and lit the scene from beneath (no ground shadow), and the IBL mask
(`Scene::environmentStarMask()`, which follows the MANIFEST whatever `applyStars` says) sat on empty
sky while the painted body stayed in the bake. On `terrain` (`applyStars = false`, its own animated
sun) the painted `StormyDays` sun was therefore still lighting the scene from the IBL. Worse, a sign
flip would not have fixed them: `StormyDays` → 34° for a disc painted at 17.8°, `ViolentDays` 138°
off, `Miramar` 103°, `Interstellar` 148°. And `IndustrialSunsetPureSky` had a painted sun and no star.

**Measured, not flipped** (`tools/sky-manifest.py --locate NAME --store DIR --preview P [--around AZ,EL]`,
every preview LOOKED at):

| Sky | Picture | Estimate kept | Elevation, azimuth atan2(z,x) |
|---|---|---|---|
| StormyDays, ViolentDays | packed LDR, clipped | inscribed disc of the plateau | 17.8°, 45.5° / 17.3°, 44.3° |
| Clouds, GreenLandscape | equirect LDR, clipped | inscribed disc | 37.2°, 113.8° / 15.8°, -110.1° |
| Miramar, DNSpace, GrimmNight, Moon | disc visible, partly or not clipped | disc centroid (`--around`) | 54.3°, 52.8° / 47.0°, -125.3° / 22.5°, 71.1° / 10.2°, 75.7° |
| SmallTown, Interstellar | glow half hidden / beside a planet | smoothed glow peak (`--around`) | 8.4°, 170.0° / 49.1°, 68.7° |
| JeGray, IndustrialSunsetPureSky | equirect HDR | radiance-weighted centroid | 21.3°, 36.1° / 4.1°, 36.5° |
| Forrest, Mountains | nothing painted | the author's azimuth, Y sign fixed | 30.1°, 20.6° / 82.8°, 174.5° |

Unchanged and verified: `AutumnFieldPureSky`, `Kloppenheim05` (0.0° from the tool), `AxisDebug`, and
`BlueSky`, whose star is declared NOT in the texture (nothing is painted). The 12 other skies show no body.
Photometry re-measured for the two HDR skies (owner decisions): `JeGray` 25 500 → 9 250 nits, 5 000 →
1 840 lx, AverageColor grey → (0.639, 0.773, 1.0); `IndustrialSunsetPureSky` sun 920 lx at 2400 K (the
engine's Kasten-Young reddening at 4.1°) with 15 010 lx of ambient, ANCHORED ON ITS SKY (4 800 nits).
Checked in the engine: aimed at the measured `StormyDays` direction, the painted sun sits on the screen
centre, and the bake logs `masked out … toward (0.66771, 0.305805, 0.67871)`.

**Traps.**
- ⚠️⚠️ **An LDR sun is a PLATEAU, and its outline follows the clouds.** A centroid of the white texels
  was dragged 4.4° up by a lit cloud edge hanging off `StormyDays`' disc (6.6° at a 0.99 threshold); a
  "centre of radial symmetry" was dragged 8.6°. The point of the plateau FARTHEST from its outline (the largest inscribed disc) is not
  moved by thin appendages. The plateau is the SATURATED white (≥ 0.995 of the peak): at 0.98 it took the
  whole glow (a 12.9° "disc").
- ⚠️ **An unclipped disc has no plateau**: a moon's brightest texels are its lit limb (`Moon`: 4.2° off
  the centre). Take the centroid of the region above half the local peak.
- ⚠️ **A body is not always the brightest thing in the sky**: `Interstellar`'s global peak is a cloud top;
  `--around` restricts the analysis to 15° around a hint read on the preview.
- ⚠️⚠️ **A veiled sun cannot anchor the photometry**: `IndustrialSunsetPureSky`'s sun carries 0.4 % of the
  horizontal illuminance, and a plausible 10 000 lx on it gave a 52 000-nit sky (the recommendation had
  been made BEFORE the picture was measured). Read `sun/sky`, then anchor on the sky (`--sky-luminance`).
- The IBL mask is ONE angular diameter (0.53°): on an LDR sky whose clipped sun spans 9°, it removes
  almost nothing. That is harmless (the rim it reads is still the plateau) and what remains is sky, not a
  sun: the `StormyDays` glow is ~1 klx of directional skylight against tens of klx for `terrain`'s sun.
- ⚠️ A photo sky cannot follow an animated sun: `terrain` keeps `StormyDays` and its painted sun stays
  VISIBLE at 17.8° while the course moves (owner decision, 2026-09-25) — the lighting is right, the
  picture is a backdrop. Only a procedural sky would follow.

### Fixed: SimplePass normal-mapped shader referenced an undeclared `N` — in BOTH quality levels (Jul 2026)

> [!NOTE]
> **Obsolete since the static-lighting removal (Jul 2026)**: the `SimplePass` is no longer
> remapped to a light-pass type (`checkRenderPassType()` is gone) — it is strictly unlit, and the
> `N` declaration guard covers the `AmbientPass` only. Kept for history; the two-quality-levels
> caution below remains fully valid.

> [!WARNING]
> **A `SimplePass` material with a normal map fails to compile the moment a post-process
> effect enables the normal G-buffer attachment.** Symptom seen on WaterWorld / BallsOfSteel:
> `Unable to compile shader 'RenderableInstanceSimplePassFragmentShader'`, then a cascade of
> `Unable to get ready the renderable instance` for every affected renderable — the scene
> renders nothing. Three distinct GLSL errors were hit, one per shading path:
> `'N' : undeclared identifier` (high-quality Blinn-Phong), `'N' : redefinition` (high-quality
> PBR), `'ViewTBNMatrix' : undeclared identifier` (low-quality Gouraud, any material).
>
> **Root cause:**
> - `SceneRendering` writes `svOutputNormal` for the `AmbientPass` **and** the `SimplePass`,
>   using `LightGenerator::finalNormalViewSpaceExpression()`, which returns the bare identifier
>   `N` (`= normalize(transpose(ViewTBNMatrix) * surfaceNormal)`) whenever normal mapping is on.
> - `N` was only declared in the `AmbientPass` branch of `generateFragmentShaderCode()`. But
>   `checkRenderPassType()` **remaps `SimplePass` to a light-pass type**, so a `SimplePass` never
>   entered that branch → `N` (and its `ViewTBNMatrix` dependency) was never declared.
> - **Latent** until then: with no post-process the normal attachment does not exist, so the
>   `svOutputNormal` write is never generated and the missing symbols are never referenced.
>
> **The quality trap (⚠️ the load-bearing subtlety):** high and low quality
> (`Core/Graphics/Shader/EnableHighQuality`, default `false`) route through **different
> generators**. In **high** quality PBR self-declares a two-sided-flipped `N` and Blinn-Phong
> does not; in **low** quality **every** material — PBR included — is shaded by the **Gouraud**
> generator, which declares neither `N` nor requests `ViewTBNMatrix`. So a fix validated in one
> quality level can still be broken in the other. The first fix attempt passed high quality
> then failed low quality on the exact same scene.
>
> **Fix (two guards, both quality-aware):**
> - `generateFragmentShaderCode()` declares `N` up-front for
>   `AmbientPass || (SimplePass && !(m_usePBRMode && highQualityEnabled()))` — everything except
>   the *only* self-declaring path, high-quality PBR (declaring it there would redefine `N`).
> - `generateVertexShaderCode()` synthesizes `ViewTBNMatrix` (`ToNextStage`) for
>   `SimplePass && !highQualityEnabled()` — the low-quality Gouraud vertex path is the only one
>   that does not request it itself. Keeps the G-buffer normal normal-mapped in both levels.
>
> **Files involved:**
> - `Saphir/LightGenerator.cpp:generateFragmentShaderCode()` — up-front `N` guard
> - `Saphir/LightGenerator.cpp:generateVertexShaderCode()` — `ViewTBNMatrix` request for low-Q SimplePass
> - `Saphir/LightGenerator.PBR.cpp` — high-quality PBR path self-declares `N`
> - `Saphir/LightGenerator.PerVertex.cpp` — Gouraud (low quality), declares no `N`
> - `Saphir/Generator/SceneRendering.cpp:561` — `svOutputNormal` write (AmbientPass || SimplePass)
> - See `src/Saphir/AGENTS.md` → "MRT normal output — the `N` declaration contract".
>
> **Verification:** the check needs the two shading families in one scene × high/low quality. Since
> the material merge, `StandardResource` IS the PBR material, so the non-PBR half must be a
> **`BasicResource`** material (WaterWorld's floor and sea are both Standard now). Toggle
> `EnableHighQuality` and confirm zero shader errors in both.

### Fixed: Direct diffuse was missing the Lambertian 1/pi — legacy Blinn-Phong vs PBR disagreed by a factor of pi (Jul 2026)

**Symptom.** Sunlit ground rendered markedly brighter than the sky that lit it, and brighter than a
PBR surface beside it under the same light. Owner's words: "flashy as hell". On `water-world`, sand
under a 100000 lx sun reached ~28000 nits against an 8000-nit sky dome.

**Root cause.** Light intensities are ILLUMINANCE in lux, so a Lambertian surface emits
`albedo * E * cos(theta) / pi`. That `1/pi` existed in exactly ONE place in the whole Saphir
generator — the ambient pass (`LightGenerator.cpp`, `albedo * 0.3183098862`). The PBR generator had
its own (`LightGenerator.PBR.cpp`: `kD * albedo / 3.14159265`). The **legacy Blinn-Phong direct
diffuse had none** — that path serves `BasicResource` since the material merge — so the two material
models differed by pi (~3.14x) on direct lighting.

**Fix.** `LightGenerator::generateFinalFragmentOutput()` now builds a `diffuseIlluminance`
expression (`lightIntensity * 0.3183098862`) and uses it at all four diffuse emission sites (plain,
reflection, refraction, reflection+refraction).

> [!WARNING]
> The normalisation is deliberately **NOT** folded into `finaleDiffuseFactor`: that same expression
> is reused as a raw geometric N.L term inside the PBR low-quality specular `pow()` further down, and
> scaling it there would change the highlight exponent's input rather than its energy.

**Moot since the material merge (Aug 2026):** the legacy Blinn-Phong material was deleted, so
"the legacy specular is not normalised either" no longer describes anything that exists.

### Fixed: the material-facing grab pass was 8-bit under an HDR scene, and its transmission was scaled twice (Jul 2026)

Two coupled defects on grab-pass transmission (water, glass — any `setTransmissionComponentFromGrabPass`).

**(a) Format.** `Renderer` allocated the grab with `swapChainCreateInfo.imageFormat` — an 8-bit
`B8G8R8A8_SRGB` — while the scene target it is blitted from is `R16G16B16A16_SFLOAT` under HDR.
`vkCmdBlitImage` therefore **clamped the scene radiance to [0,1]**, so every refraction sampled a
blown-out white image. Note the `PostProcessor` has its own, separate grab that always honoured HDR;
only the material-facing one did not.

Fixed by `Renderer::refreshGrabPass()`, which derives format and extent from the image the grab
actually copies (the scene target when post-processing is active, the swap chain otherwise). It is
called at renderer init, from both exits of `recreateSceneTarget()`, and on resize.

**(b) Unit.** With (a) fixed, the shallow water turned solid white. The PBR reflection+transmission
block scaled BOTH terms by `scaledIBLIntensity()` = `IBLIntensity * backgroundLuminance`. That is
correct for the reflection — a cubemap texel is normalized [0,1] and needs the sky luminance to
become a luminance — but **wrong for a grab-pass transmission, which is already the rendered scene
in nits**. It multiplied the scene by the sky luminance a second time. Worst at the shoreline, where
Beer's law absorbs almost nothing so the sunlit sand comes through undimmed.

Fixed by teaching the generator the unit of its source:
`LightGenerator::declareSurfaceTransmission(..., bool transmissionIsSceneRadiance)`, passed as
`m_isUsingGrabPassForTransmission` from `StandardResource`. When set, the transmission term skips the
luminance scale; the reflection term always keeps it.

> [!IMPORTANT]
> **The rule: scale by the environment luminance only what came out of the environment cubemap.**
> Anything read back from the rendered scene (grab pass, and by extension any screen-space capture)
> is already an absolute luminance.

### Fixed: a thin grab-pass glass scaled its transmission twice and kept a white diffuse ambient (2026-10-03)

**Symptom** (projet-alpha citadel, Khronos' CarConcept at dusk, RT lane): the windows were a white halo
around a cabin glowing orange and cream. In the `+ModelViewer` (daylight exposure) the same glass
looked right. Hiding the glass nodes (`Visual.setDrawDistance(…, 100000, 0)`) showed the dark red
cabin behind it. So the glass, not the cabin, made the light; switching the RT effects off made it
whiter still.

Two defects of the THIN-SURFACE branch (`LightGenerator.cpp`: transmission without a reflection or
refraction component, the branch a glTF `KHR_materials_transmission` glass takes), read in the dumped
ambient shader (`Core/Graphics/Shader/EnableSourceCodeDump`):

- **(c) The transmission unit, again.** The (b) fix above went into the reflection + transmission block
  only. The thin-surface block still multiplied its grab-pass sample by `scaledIBLIntensity()`. It now
  takes the same `transmissionScale` rule: none for a scene-radiance source, the environment luminance
  for a cubemap one.
- **(d) The diffuse ambient was not weighted by the transmission.** Both ambient diffuse legs (the scalar
  `albedo / π × ambient` and the IBL `albedo × irradiance × environment luminance`) were added at full
  weight. The direct passes weight theirs (`kD × (1 − transmission)`, `diffuseWeightShaderExpression()`).
  A clear glass (white base colour, transmission 1) took the whole ambient of a white Lambertian
  surface: milky over the cabin once (c) was fixed. Both legs now take `(1 − transmission)`
  (`KHR_materials_transmission`: what passes through is transmitted, not diffusely re-emitted).

Measured from the same pose: the windshield centre went from cream (sRGB ≈ 111, 98, 73, with orange
and white blown-out regions) to clear dark glass with the cabin behind it, as in Khronos' reference.
`TransmissionTest` in the `+ModelViewer` still reads right. Citadel's water takes the reflection +
transmission branch, which neither change touches; 0 `VUID-`.

### Fixed: the render thread held an entity's components lock across a pipeline compile (2026-10-03)

**Symptom** (macOS M2, citadel, the first launch with MSL new to the machine's Metal cache): `logicsTask`
cycles of 2.1–11.3 s. `AbstractEntity::forEachComponent()` holds `m_componentsMutex` for its whole callback,
and `Scene::populateRenderLists()` prepared instances inside it (`checkRenderableInstanceForRendering()` →
program generation → `vkCreateGraphicsPipelines`, hundreds of ms each under MoltenVK). The logic thread takes
the same lock in `AbstractEntity::processLogics()`. Linux never showed it: NVIDIA compiles in under 1 ms.

**Rule:** a lock the logic thread takes (an entity's components, the scene's nodes or static entities) is held
only to COPY what is needed (`shared_ptr` instances), never across a preparation that may generate a program or
create a pipeline. Applied to the raster, RT and shadow-caster walks and to `forEachRenderableInstance()`.
Proof and the remaining render-thread stall: `docs/todo/logic-stalls-on-runtime-pipeline-compile.md`. A slow
pipeline creation (≥ 50 ms) is reported with its pass, thread and cache hit / miss (`reportPipelineCreation()`).

### Fixed: the ambient diffuse of a metal was not weighted by (1 − metalness) (2026-10-03, owner)

The ambient pass's diffuse legs (the scalar `albedo / π × ambient`, the IBL `albedo × irradiance ×
environment luminance`, and their `mix()` forms beside a reflection or refraction component) took no
`(1 − metalness)`, while the direct passes (`kD`) and the RTGI composite (the G-buffer albedo's alpha
`(1 − metalness)(1 − transmission)`) did. A metal took the ambient of a Lambertian surface of its base
colour on top of its specular IBL. Every leg now takes `diffuseWeightShaderExpression()`, the direct
passes' weight (metalness and transmission; `1.0`, i.e. nothing, for a material with neither).

**Where it shows:** only where the raster ambient is not zeroed: a sky-lit scene WITHOUT an
indirect-diffuse provider. With RTGI or SSGI on, `IBLDiffuseWeight` is 0 and the scalar ambient is
zeroed by a sky-derived scene, so those legs weigh nothing. The `+ModelViewer` (two direct lights)
does not move either. Measured A/B (a build with the old weight against the new one, everything else
equal):
- `+ModelViewer` MetalRoughSpheres and CarConcept: 0.00 % / 0.02 % of pixels changed.
- Citadel, screen-space lane: 0.06 %, below the run-to-run noise of 0.09 %.
- Citadel, screen-space lane with `PostProcess.disable(IndirectDiffuse)`: 4.7–5.1 % of the pixels
  change, all on the CarConcept (its paint is metallic: no `metallicFactor`, so 1 under a clearcoat),
  99–100 % of them darker. The flat bright red of a matte surface becomes the reflective dark red of
  the RT lane.

Accepted (engine `cdcf68e7`): macOS M2 by A/B — the paint's mean luminance 32.0 → 15.1, the rest of the frame
identical, 0 `VUID-`. Windows NVIDIA — the paint 40 % darker on the screen-space lane without indirect diffuse.

### Fixed: a glTF emissive texture dropped its emissiveFactor (2026-10-03, owner)

glTF's emitted colour is `emissiveFactor × emissiveTexture` (× `KHR_materials_emissive_strength`). The
texture path sampled the texel alone. It is now multiplied by the material's `AutoIlluminationColor`,
as the albedo's texel is by `AlbedoColor`. Both texture setters (the one the loaders call, and the JSON
`Texture` filling) set that colour to WHITE, the identity, since its default is black. The glTF loader
then writes `emissiveFactor` there. FBX keeps white: a texture connected to FBX's emissive colour
replaces it.

Measured A/B in the `+ModelViewer` (deterministic to the pixel):
- `DamagedHelmet` (factor 1, 1, 1): 0 pixels changed.
- `CompareAlphaCoverage` (factor 0.118 on the fur): the "glTF" logo, white and blown out before, glows
  at its factor; 1.2 % of the pixels changed.

Accepted (engine `cdcf68e7`): macOS M2 by A/B — DamagedHelmet 0 pixels changed, CompareAlphaCoverage's white
logo gone; Windows NVIDIA — the same. 0 `VUID-`.

⚠️ Per the spec, an emissive texture with the default factor (0, 0, 0) emits NOTHING now.

### Fixed: a per-frame descriptor set rewritten after the frame's first passes were recorded (2026-10-29)

**Rule: the frame-in-flight fence only covers the PREVIOUS use of a frame slot.** Inside the frame, the shadow maps
and the render-to-textures are recorded BEFORE the main view's `prepareRender()`; a descriptor set they bound must
not be updated afterwards (`VUID-vkUpdateDescriptorSets-None-03047`, no `UPDATE_AFTER_BIND` on it).
`SceneInstanceTransforms::updateVideoMemory()` grew the frame's SSBO when the main view staged more entries than it
held, and REWROTE the frame's set. The validation layer then SKIPS the faulty update (that is what its "skip" does), so
the set kept the retired buffer, the deferred destructor destroyed it, and every later draw read a destroyed buffer:
`VUID-vkCmdDrawIndexed-None-08114` on `ubInstanceTransforms` on every draw (21 million on macOS-PA's M6 with the
duplicate limit at 0) and the scene stopped drawing — only under the validation layer; without it the driver took the
update (undefined behaviour that happened to work). Reproduced on Linux: projet-alpha `city 128,1,12,0`, the HLOD
proxies forced everywhere, night, restored, day, a teleport to (0, 60, −700) — 18 × 03047 + 20 × 08114.

Fix (owner's choice among: a new set at growth / UPDATE_AFTER_BIND on that set / pre-sizing): a growth gives the frame
a NEW descriptor set (`replaceDescriptorSet()`), the old set and the old buffers are retired through the deferred
destructor, never rewritten. The passes recorded earlier keep the old set, whose buffer holds the entries they read
(they were uploaded there by their own `prepareRender()`); `Scene::prepareRender()` re-reads the set AFTER the upload.
A growth is traced (`Frame slot N: the instance transforms grew to … bytes`). Measured: the same sequence, 3 launches
(2 with the duplicate limit at 0), 0 VUID; the growth ran 6 times in one launch (1719 then 2267 entries, the 3 slots)
and the city drew whole.

### Fixed: a glow switched off read black — the G-buffer's emissive mask ignored the strength (2026-10-29)

The material-properties G-buffer's emissive mask (B low nibble) was `autoIlluminationAmount` alone. RTGI, SSGI, RTAO
and SSAO reject an emissive pixel (`× (1 − mask)`): a material whose emission is SWITCHED OFF
(`setEmissiveStrengthValue(0)`, a lit window by day) kept the mask at 1 and lost its indirect light. The mask is now
`amount × (emissiveStrength > 0)` (`Saphir::LightGenerator`). Measured (a city's HLOD proxy, a shaded facade, RT lane):
window / wall luminance 0.23 → 0.60 and 0.67 → 0.82. The same day, `GraphicsPipeline::getHash()` learned the depth-bias
values (`docs/pipeline-caching-system.md`): the same windows were also drawn unlit by the light passes.

⚠️ The logo is now FAINTER than on Khronos' reference, where it shows through half-way. That is not
the factor: the loader anchors emissive 1.0 at 2000 nits (`EmissiveLuminanceAnchor`, an Aug 2026
experiment), so 0.118 × 2000 ≈ 240 nits disappears against a fur lit by the viewer's sunny-16
exposure. Khronos' viewer adds the emissive in display units. **The emissive's unit is decided (owner,
2026-07-26):** glTF emissive is read as the specification's nits, with no import multiplier, and the engine never
compensates the Blender exporter defect (glTF-Blender-IO#1766). The anchor is an experiment to remove (item
`remove-emissive-luminance-anchor`).

### A half-float target silently turns a physical luminance into NaN (Sep 2026)

**Symptom:** the rewritten lens flare injected the sun as a disc of ~5e7 nits into its `RGBA16F`
source target and showed NO ghost at all — no VUID, no error, a flat diff. A half float stops at
65 504: the value became +inf, and bilinear filtering turned `0 · inf` into NaN downstream.

**Rule:** a target that may hold a physical source (the sun, a lamp seen directly, a specular of one)
is written in DISPLAY units (× the camera's exposure) or clamped — never in raw nits. Suspect it whenever an HDR
effect "does nothing" while its inputs trace as large numbers: trace the value, compare with 65 504.
**The scene colour buffer is PRE-EXPOSED since 2026-10-24**: it holds nits × E_pre, the frame's pre-exposure,
so a physical scene stays in range (`basic-scenery`'s pure-blue light: 0 overflow, peak 163, where it used to reach
+Inf for any blue albedo above 0.19; `light-and-shadow-debug`'s mirror floor: peak 1.4 instead of 56 032). It moved
the trap rather than removing it: ⚠️ **any radiance synthesised from a CPU constant in nits must be × E_pre**, an
absolute epsilon on a radiance changes meaning, and a temporal history must rescale by the ratio of the E_pre it
was written at — graphics doc 41 (`subsystems/graphics/41-scene-colour-pre-exposure.md`).
**Measure it** with the overflow census (next section) before and after any change, and with the invariance test
(force E_pre, compare against automatic).

### Reading the overflow census — three ways to draw a false conclusion (Sep 2026)

`Core.RendererService.setOverflowCensus(1)` / `getFrameDiagnostics()` count, per frame and per image, the
NaN / Inf / fp16-ceiling texels of the scene radiance (`src/Graphics/AGENTS.md` § "The overflow census",
`docs/ai-runtime-control.md` § 6). Its numbers are easy to misread:

- ⚠️⚠️ **A count means something only once `Core.RendererService.testOverflowCensus()` answered `PASS` on that
  machine.** The predicate is integer-only on purpose (a fast-math compiler folds `isnan()`/`isinf()` away), but a
  driver, a translation layer (MoltenVK) or a shader compiler can still break it: the self-test counts a 16×16
  image of raw half bit patterns with a known answer (tested 256, NaN 21, Inf 12, ceiling 8, peak 65 472). Any
  other tuple = the census is blind there, a clean 0 proves nothing, take no baseline.
- ⚠️ **`ToneMapInput` = 0 does NOT mean the scene colour is clean.** The TAA and SSR guards scrub non-finite
  values out of the chain before the tone mapper (`TAA.cpp`, `SSR.cpp`), so the tone mapper's input can read 0
  while `SceneColour` — the grabbed scene colour the chain starts from — overflows. The gap between the two
  channels IS those guards; read `SceneColour` (and the raw traces) for what the renderer produced.
- ⚠️ **`ceiling` is not `Inf`.** A GPU may round an overflowing float → half conversion to 65 504 instead of +Inf;
  both are counted apart, and `overflow = NaN + Inf + ceiling` is the figure. A channel whose `peakFinite` sits
  just under 65 504 with `ceiling` 0 is at the edge, not clean.

Also: the counts arrive `framesInFlight` frames late (`frame` in the JSON, not `renderedFrame`), and a channel
flagged `invalid` (`tested != expected`) is a census defect, never a property of the scene.

### Fixed: Beer's law absorbed over the MESH thickness, not the world one (Sep 2026)

**Symptom:** a transmissive material whose volume thickness was authored for its mesh turned a strong
colour it does not have once the mesh was scaled — a near-white `Parametrics/Diamond` on a 40-unit
model shown 5 m tall came out navy blue with `Thickness` = 20 mesh units. At scale 1 (every bench),
nothing shows.

**Cause:** `KHR_materials_volume` gives `thicknessFactor` in MESH space and `attenuationDistance` in
WORLD space. The screen-space refraction scaled the factor by `svModelScale`; the five Beer sites of
`LightGenerator.cpp` did not, and divided a mesh length by a world length.

**Fix:** the light generator receives `StandardResource::volumeThicknessWorldExpression()`, and the
model scale is synthesized for every transmissive material (`src/Saphir/AGENTS.md` § *One volume
thickness for both consumers*). ⚠️ The same rule makes a LIBRARY material scale-dependent twice over:
its thickness is in the units of the mesh it was tuned on, its attenuation distance in metres. A
parametric gem on a model of another size needs its thickness re-measured, and its attenuation
distance is then a CHOICE: kept, the stone absorbs physically (a 2 m emerald is nearly black); stretched
by the same factor, it keeps the library's colour. `forest`'s chick stretches it (owner decision, after
the physical version read "just an anthracite block").

### Fixed: the clouds were invisible to every depth-based occlusion test (Sep 2026)

The god rays and the lens flare find their occluders in the depth buffer, and the volumetric clouds
write none: both shone straight through a cloud in front of the sun. The cloud pass now publishes its
per-pixel view transmittance and both multiply by it (`src/Graphics/AGENTS.md` § *The light shafts and
the lens flare see the clouds*). ⚠️ Any FUTURE effect that decides visibility from the depth buffer
(a sun-disc bloom, a sky-occlusion mask) inherits the same blindness: consume the transmittance
through `consumesMediaTransmittance()`, never re-derive a mask from the depth alone.

### Fixed: the grab pass was recreated IN PLACE while frames still used it (Sep 2026)

**Symptom:** at the act teardown of a scene holding ONE refracting material (a `Parametrics/Diamond`
chick on `forest`), `VUID-vkDestroyImage-image-01000` twice, `VUID-vkFreeMemory-memory-00677`, then the
same image/memory handles reported LEAKED by `vkDestroyDevice`. Nothing visible, and intermittent from
the outside: it fired on every run whose teardown recreated the scene render target (the log shows
`Scene render target created` twice), never on the others.

**Cause:** `Renderer::refreshGrabPass()` — called by every scene-target recreation — used
`GrabPass::recreate()`, i.e. `destroy()` then `create()` on the spot, while the grab's blit (it runs
on every frame whose scene holds a TranslucentGB object) was still in flight. `recreateSceneTarget()`,
three lines above, already retired the target it replaced through the `DeferredDestructor`; the grab
pass it then refreshed did not.

**Fix:** the previous `GrabPass` is handed to `DeferredDestructor::retireAction()` and a fresh one is
created; `GrabPass::recreate()` is DELETED so the in-place path cannot come back. Verified: 0 VUID on
the teardowns that recreate the target (3 of 3), against 3 of 3 before.

⚠️ **The rule it restates:** a GPU object a recorded command buffer may still reference is RETIRED,
never destroyed — and a "recreate" helper that calls `destroy()` is a destruction. A pre-allocated
object used only when some content is on screen (here: a refracting material) hides the defect until
that content shows up; the new content is NOT the cause.

### Fixed: the legacy specular was PHONG despite being named Blinn-Phong (Jul 2026)

**The trap.** `LightGenerator` dispatches the non-PBR paths to functions called
`generatePhongBlinnVertexShader` / `generatePhongBlinnFragmentShader` /
`generatePhongBlinnWithNormalMap*`. The names promised Blinn-Phong; the maths inside was plain
**Phong** — `R = reflect(rayDirection, N)` then `pow(max(dot(R, V), 0), shininess)`. There was no
half vector anywhere in the legacy path. Owner's verdict: "une vieille erreur".

**Two axes, both named after Phong — do not confuse them.**

| Axis | Options | Where it lives here |
|---|---|---|
| WHERE the lighting is evaluated | **Gouraud** (per-vertex colour) vs **Phong shading** (per-fragment, interpolated normals) | `highQualityEnabled()` — `Core/Graphics/Shader/EnableHighQuality`. `false` → `generateGouraud*`; `true` → `generatePBR*` / `generatePhongBlinn*` |
| WHICH specular formula (the BRDF) | **Phong model** (`R·V`) vs **Blinn-Phong model** (`N·H`) vs **Cook-Torrance GGX** | PBR materials → GGX; everything else → Blinn-Phong since this fix |

Blinn-Phong is **not** "Blinn plus Phong": it is Blinn's 1977 amendment of Phong's model, replacing
the reflected ray by the half vector `H = normalize(L + V)`. It says nothing about which shader stage
evaluates it — the two axes combine freely, and this engine offers all four combinations.

> [!IMPORTANT]
> `DefaultEnableHighQuality` is **`false`**, so a fresh install runs the **Gouraud** path. It is not
> dead code — verify changes to the legacy lighting in BOTH quality levels. Note also that the
> grab-pass transmission path is gated on high quality, so water renders flat and opaque with HQ off.

**Why the half vector, concretely.**
- `dot(R, V)` goes negative over a wide region at grazing angles and the highlight is **truncated
  along a hard edge**. `dot(N, H)` stays positive whenever light and eye are on the same side, so the
  falloff is continuous. Most visible exactly on the large flat surfaces this engine renders — ground
  planes and sea level.
- Phong's lobe is rotationally symmetric around `R`, so the highlight stays a **disc** at any viewing
  angle. The half-vector lobe **stretches** with obliquity, which is what real specular reflection does
  on a flat surface — the sun's glitter path on water.
- `N·H` makes the term a microfacet **normal distribution over H**, the same family as the PBR path's
  GGX, so `shininess` and `roughness` can be related. Parameterised around `R`, they cannot be — which
  is structurally why a `BasicResource` and a `StandardResource` could never agree under one light.

**Changed sites:** `LightGenerator.PerFragment.cpp` (view space, reuses `twoSidedN` / `twoSidedV`),
`LightGenerator.PerFragment.NormalMap.cpp` (**tangent** space — N, V and H all in tangent space),
`LightGenerator.PerVertex.cpp` (view space, computed in the vertex shader). The function names are now
truthful, so nothing was renamed.

> [!CAUTION]
> **Material shininess values are now wrong, in a specific direction.** `dot(N, H) > dot(R, V)` for the
> same geometry, so at an UNCHANGED `shininess` every highlight is **WIDER** than the Phong one it
> replaced. Verified live on `water-world`: the sand went visibly glittery. Rule of thumb — a Blinn
> exponent needs roughly **4x** the Phong one for the same visual width (`Grounds/desert001`'s 192
> wants something nearer 768). Was tracked in the historical root `TODO.md`.
>
> **RESOLVED (Jul 2026)** — both the normalisation and the shininess retune were done in one pass,
> exactly as this note asked. See the next entry, "The legacy specular was not energy-normalised, and
> `Shininess` was authored as a glossiness". The retune did NOT become a per-file sweep: the manifest
> key was re-interpreted at the parse boundary instead.

### Fixed: a light's COLOUR dimmed its light — it is now a unit-luminance chromaticity (Sep 2026)

The colour multiplied the photometric intensity with no normalisation, everywhere (raster light passes, CSM block,
RT light SSBO, five effects, the ambient): a tinted light emitted only the Rec.709 luminance of its colour — an
orange (255, 140, 40) 38 % less than white, a Kelvin sun at 3000 K 24 % less, a `DarkBlue` ambient at 5000 lx
120 lx. Owner decisions (2026-09-25): the colour becomes a chromaticity scaled to UNIT luminance
(`Color< float >::unitLuminanceChromaticity()`), the components taken RAW — no sRGB decode, because no colour
CONSTANT of the engine is decoded (material albedo and emission constants, the view UBOs: decoding only lights
would have made `Marble`'s ball and its own light drift apart in hue) — and the intensity stays the true lux / cd.

Traps met on the way:
- **Two directional writers**: `onColorChange()` filled the classic block, `updateCascades()` refilled the CSM block
  from the colour every tick. Normalising only the first would have left every CSM sun on the old convention. (One block and
  one writer since 2026-12-24: the two blocks also left a cascaded sun unlit without its shadow map.)
- **A channel exceeds 1** (pure blue 13.85): any clamping `Color< float >` on the path silently undoes it — the
  probe-volume ambient (`IrradianceProbeVolume::FrameInputs::ambient`) was one, and ALREADY capped every probe ambient
  above 1 lx at 1 (fixed, together with its missing 1/π: the raster and RTR divide the ambient illuminance by π, the
  probes did not). The lens flare capped the scalar before the colour multiply: its ceiling now holds on the
  brightest channel.
- **A colour used as a dimmer** loses its dimming: `LampFlicker::colorForHealth()` also cost 37 % of luminance at
  health 0 — moved to the intensity (`luminanceForHealth()`); the hand-lit demo ambients were migrated to the
  illuminance they actually delivered (old intensity × old luminance), so their look is preserved.
- **Same audit, RTGI**: its trace walked min(SSBO length, 16) = 16 slots whatever the frame's light count, while the
  packer never clears the tail, so a light disabled since (the sun course at dusk shifts the later lights down one
  slot) was counted twice. It reads the frame's light count now (`skyParams.w` of its frame block; `Renderer::rtLightCount()` then, `RayTracingFrame::lightCount` since 2026-11-15), as RTR and
  the probes already did, and KEEPS its deliberate 16-light cap for the GI bounces (the SSBO holds 128: a scene with
  more lights sees only the first 16 in its GI, as before).
- **RTGI's bounce hits add no flat ambient** (RTR and the probes do): pre-existing, item
  `rtgi-bounce-hits-miss-flat-ambient`.
- **Also found, fixed as a lot of its own the same day**: point and spot lights had had no inverse-square falloff
  since 2026-08-12 — § *Fixed: point and spot lights had NO inverse square for six weeks*.

### Fixed: point and spot lights had NO inverse square for six weeks (2026-08-12 → 2026-09-25)

> [!CAUTION]
> **Every lane agreed, and every lane was wrong.** From `1c1d94ba` (2026-08-12, "the Blinn-Phong machinery is
> gone") to 2026-09-25, a point or spot light fell off as `max(1 - (d/r)², 0)` — no `1/d²` anywhere. That commit
> deleted `Saphir/LightGenerator.PerFragment.cpp`, the generator of the windowed inverse square of 2026-07-26, and
> the PBR light pass it left behind carried only the radius curve. On 2026-09-13 RTGI, RTR and the probes were
> "fixed" to copy the raster curve verbatim, because the traced bounce disagreed with the direct lighting — which
> made all four lanes consistent AND wrong. Found by the light-colour audit of 2026-09-25, reading the generated
> shader code: nothing on screen looked wrong, every demo having been tuned against the law it had.

What it cost: a candela meant nothing (a light delivered about its full intensity at any distance well inside its
radius), the radius was the dimmer, and every point/spot light tuned since then compensated for it. The
photometric contract of `Graphics::Photometry` — lumens as a bulb is sold, `I / d²` lux, a derived culling radius
of 1 lx — was void for every punctual light.

**The fix: ONE helper, `Graphics/Effects/Shared/LightFalloffGLSL.hpp`**, spliced into the raster light pass
(Saphir `LightGenerator.PBR.cpp`, `EMEN_LIGHT_FALLOFF_BODY_GLSL`) and into RTGI, RTR and
`IrradianceProbeVolume` (`EMEN_LIGHT_FALLOFF_GLSL`), so the lanes cannot drift apart again:

```glsl
float emLightFalloff (float d, float r) /* saturate(1 - (d/r)^4)^2 / max(d^2, 0.01^2); r <= 0 = inverse square alone */
```

⚠️ **Not the July version**: it used `1 / (d² + 1)`. Unreal's `+1` is in CENTIMETRES² (its units); in metres it
halves the illuminance at 1 m and biases everything a camera frames. The helper clamps at 1 cm instead (Frostbite,
Lagarde & de Rousiers, SIGGRAPH 2014). ⚠️ A light with no radius is now the inverse square alone, unbounded; it
used to be NO attenuation at all.

**The re-tune (owner decision: keep the looks).** Every point/spot light of projet-alpha's demos was re-powered so
it delivers, at its SUBJECT, the illuminance it delivered before: `P_new = P_old × (1 - x²) · d² / (1 - x⁴)²`, with
`d` the light-to-subject distance and `x = d/r` — the ratio of the two laws at `d`. The subject is named in a
comment at each light (the pin-ups, a room's faces, a spot's target; for `normal-map-debug`, the mean over its quad,
integrated). The actors' lumens (`Fire`, the flashlight, `Marble`, `Drone`) were authored under the inverse square on
2026-07-28 and were NOT touched: they are physical again, so a scene lit by actors got darker at a distance, as it
should. Measured against a build of the old law, same pose, pinned exposure, display luma (0-255):

| Demo | Subject | Old → new |
|---|---|---|
| simple-room | floor, walls | floor 212.8 → 212.8 (red channel), walls 0.84-0.92 |
| sprite | the two pin-ups | 96.3 → 89.5 and 96.4 → 90.7 (0.93-0.94) |
| light-and-shadow-debug | the object cluster + floor | 0.97-1.03; the floor near the spot +5 to +11 % |
| global-illumination | the lit cell's walls | 1.00-1.06; the corridor beyond it 0.33-0.37 |
| global-illumination, traced lane | walls vs the mirror column (RTR) | walls 0.59-0.67, mirror 0.76: the lanes moved together |
| normal-map-debug | the quad (mean) | 0.89 — the illuminance mean is kept, the tone curve compresses the brighter centre |
| citadel | the gate, the courtyard behind it | 0.89-1.02; the lintel under the gate torch 1.2-1.4 |
| game-logic | the poussins (demo spots) | 0.97-1.04; the ground lit by the `Fire` ACTOR 0.12-0.19 (owner: stays physical) |
| liminal, fill grid | the three halls | north 0.94-1.16, central 0.93-1.10, south 0.76-1.40 |
| basic-scenery, fills | obelisks, foreground ground, palm belt | 0.97, 0.55, ~0.06 display (0.09 linear) — the red Bulb's lost 300 m flood, NOT the flying lights: see below |

**A lamp that lit a whole hall evenly cannot keep that look from one point.** Tuned on its nearest subject,
`Liminal`'s far walls and columns fell to ~10 % and `basic-scenery`'s obelisks to 2-4 %. Those scene fillers were
replaced by fitted fill lamps (owner decision): non-negative least squares on the former illuminance field, sampled
over the surfaces and grouped (floor, ceiling, walls, columns, per hall), so each group keeps its mean. A per-sample
relative fit does NOT work: the ceiling 3 m above a lamp is a hot spot that no power can match, and samples the old
lamps never reached (beyond their radius) veto any light.

⚠️⚠️ **Attribute a lost look by switching the suspect OFF on the reference build, never by reasoning on the law.**
`basic-scenery`'s palm belt (70-500 m, now 0.09 of its former look) was first blamed on its four flying lights
(1 000 000 lm, radius 500 m under the lost law: on paper they flooded everything within 500 m). Switched off on the
old-law build, they changed nothing at the spawn (medians ×1.00-1.04 over 30 frames): the belt was the red Bulb's
300 m flood, and a flood designed for the flying lights would have been built on a false premise — the owner had
already approved it. The belt waits for the scene-colour pre-exposure (projet-alpha item
`basic-scenery-palm-belt-lost-bulb-flood`): the high flood tried for it was capped by the fp16 headroom and
measured at 0.28. ⚠️ That scene's palms are re-drawn at every launch (the scene randomizer is seeded from
`std::random_device`): compare launch-averaged statistics, never one frame per build.

⚠️ The powers this gives are NOT physical references — the former looks were floodlights (`basic-scenery`'s flying
lights put ~80 000 lx on the ground under them, full sunlight, now 64 000 000 lm each). Physical values live in the
actors and in imported assets.

⚠️⚠️ **Two lanes that agree prove nothing about the law.** The 2026-09-13 fix compared RTGI with the raster and
made them agree; neither was compared with `I / d²`. Check a falloff against the physics — the illuminance at
two distances from a known candela — never only against the other lane.

⚠️ **The measurement needs a build of the OLD law**, not a memory of it: the reference was the committed engine
(`git archive HEAD`) built in a scratch tree next to the working one. A pinned exposure is mandatory (the
auto-exposure absorbs a uniform change), the camera pose must be re-applied just before the capture (a physical
player drifts, and a moved mouse turns it), and an animated scene (the fire sprites, `basic-scenery`'s flying
lights, `normal-map-debug`'s tint) is compared by masked regions of the subject, never by the whole frame.

### Fixed: lights added to a DISABLED light set lit nothing, and only an Info line said so (Sep 2026)

> **Symptom (2026-09-25):** switching the `sprite` demo's pin-ups to `Lighting::Lit` changed NOTHING — measured
> 7.15 → 7.19 / 255 on their legs, with three 2500 W fire point lights 2-3 m away.

The demo installed a background and created three point lights, but never enabled its light set
(`enableBasicLighting()` or an `onSetupLighting()` that calls `LightSet::enable()`). A disabled set is not an
ambient-only mode: `LightSet::initialize()` returns before creating any light on the hardware, and the render lists
file every instance as unlit (`isLighted = m_lightSet.isEnabled() && renderableInstance->isLightingEnabled()`), so
the instance's own state is ignored. The only trace was `[Info][LightSet] Lighting is not enabled for scene 'sprite'.`

**Fix:** `initialize()` now WARNS when lights were added to a disabled set (`… yet N light(s) were added to it: they
will light nothing !`), and `sprite` enables its set. Once lit, the pin-ups read 59 / 255, and 59 with
`IndirectDiffuse` disabled: direct light.

**Rule:** a scene that creates a light enables its light set before the scene is enabled. Installing a background
never does it for you.

### The light RADIUS is a culling bound, not a dimmer — and an "artistic" emissive is 1 nit (Aug 2026)

> ⚠️ **The radius half of this section was FALSE from 2026-08-12 to 2026-09-25**: `1c1d94ba` had deleted the
> windowed inverse square it describes. It holds again since the falloff was restored — ONE helper,
> `Graphics/Effects/Shared/LightFalloffGLSL.hpp`, with `1 / max(d², 0.01²)` in place of the `1 / (d² + 1)` below
> (§ *Fixed: point and spot lights had NO inverse square for six weeks*).

> [!CAUTION]
> **Two independent consequences of the photometric migration, both of which make things
> VANISH rather than look wrong.** Found on the `game-logic` fire and explosions, which had been
> invisible since the migration.

**1. Animating the radius no longer dims anything.** The pre-photometric falloff was
`max(1 - (d/r)^2, 0)`, where the radius genuinely shaped the whole curve — so growing and shrinking
it was the natural way to animate a flash or a dying fire. The photometric falloff is

```glsl
/* emLightFalloff(d, r), Graphics/Effects/Shared/LightFalloffGLSL.hpp — the raster AND the traced lanes. */
window = clamp(1 - (d/r)^4, 0, 1)
lightFactor *= (window * window) / max(d * d, 1.0e-4)
```

The window sits **near 1.0 over most of the range** (0.88 at half the radius) and only bites near `d == r`; the
whole falloff is carried by `1 / d²`, which depends on the distance alone. So the radius is now a
**culling bound**: set it where the contribution stops mattering and leave it there. An effect that
used to breathe by scaling its radius now either does nothing visible or pops its hard edge in and
out. **Move the envelope to the intensity** — see `EffectsToolkit::FX::createFlashEffect()`, whose
keyframes are the reference shape for a detonation (instant peak, fast decay; holding near-peak for
half the duration reads as a lamp switching on, and floods the scene).

**2. An emissive authored artistically emits exactly 1 nit.** The emitted quantity is
`autoIlluminationColor * autoIlluminationAmount * emissiveStrength`, the AMOUNT is clamped to [0,1]
because it is the emissive MASK, and `emissiveStrength` defaults to 1. So the conventional
`"AutoIllumination": 1.0` — the artistic maximum — is **one candela per square metre**, which is
invisible next to anything real. The brightness belongs in `EmissiveStrength`, in nits.

⚠️ **Sprites could not express this at all until Aug 2026**: `SpriteResource::load()` parsed
`AutoIllumination` but no strength key, so a flame sprite was structurally stuck at 1 nit. It now
reads `EmissiveStrength`, the same key and contract as `StandardResource` and
`KHR_materials_emissive_strength`.

⚠️ **Reference luminances, because the intuition is wrong here**: a candle flame is ~**10 000**
nits, not 5-10 — a flame is SMALL, not dim, and its luminance must not be confused with the
illuminance it casts. Clear sky ~8000, SDR monitor 200-300, explosion fireball an order of
magnitude above a flame, sun 1.6e9.

⚠️ **Symptom shape to recognise**: both failures are SILENT. Nothing logs, nothing warns, the
geometry is drawn and the light is enabled — the contribution is simply five orders of magnitude
below what the auto-exposure is metering, so it reads as "the asset disappeared". When something
vanishes after a photometric change, check the UNITS before suspecting the renderer.

### Fixed: a radius of ZERO meant "no attenuation" to the GPU and "cull me everywhere" to the CPU (Aug 2026)

> [!CAUTION]
> **The CPU and the GPU disagreed about what a null light radius means, and the CPU won.** A light
> correctly placed, correctly valued, enabled, and listed in the light set lit **nothing at all** —
> no log line, no validation error, no warning. Found on `WorldLobby.usdz`, whose 29 fixtures were
> every one of them in this state.

The two readings, before the fix:

| Side | Code | Reading of `radius == 0` |
|------|------|--------------------------|
| GPU | `if ( lightRadius > 0.0 )` gates the distance attenuation | **unbounded reach**, no attenuation window |
| CPU | `touch()` built `Sphere{m_radius, position}` | **degenerate sphere** |

The CPU reading was fatal because of two lines nobody reads together:

- `Space3D::Sphere::isValid()` is `m_radius > 0`;
- `isColliding(Sphere, Sphere)` returns **false immediately** when either sphere is invalid.

So `touch()` answered false **unconditionally** — not "point outside sphere", not even true for geometry
sitting on the emitter. And `Scene.rendering.cpp` culls on exactly that answer, for point lights and
spotlights alike:

```cpp
if ( instance->isLightDistanceCheckEnabled() && batchCoordinates != nullptr && !light->touch(instanceWorldSphere) )
{
    continue;
}
```

⚠️ **That check is ON by default** — the flag is `DisableLightDistanceCheck`, opt-in to disable. A
zero-radius light was therefore dropped from **every draw of the scene**.

**The fix, in two halves — the second is not optional.**

1. `SpotLight::touch()` and `PointLight::touch()` (both overloads each) now return `true` when
   `m_radius <= 0`, so a null radius means unbounded reach on both sides. `DirectionalLight::touch()`
   already did exactly this.
2. `SceneDataConsumer::attachLight()` now DERIVES a culling bound when the asset declares no range,
   via `Graphics::Photometry::cullingRadiusFromIntensity()` — `r = sqrt(I / E)` with `E` =
   `Photometry::CullingIlluminance` (1 lux). Without this half, half one turns every rangeless asset
   light into an unbounded one: bound to every draw, one light pass each. **USD declares no range on
   any light type**, so this is the branch every USD fixture takes — 3751 cd gives ~61 m, against a
   lobby some 20 m across. (From 2026-08-12 to 2026-09-25, with the inverse square lost, this radius was where
   the fixture reached ZERO while keeping most of its candela inside it; the premise holds again.)

⚠️ **Why 1 lux**: it is far below anything an interior scene grades against (a lit room reads
200-500 lx), so the cut cannot produce a visible boundary, while still bounding reach to something the
culling can reject. The 0.05 lx photopic floor gives ~274 m and culls nothing; 5 lx gives ~27 m and
can clip a dim far surface.

⚠️ **The measurement that isolated it** was a KNOWN-GOOD CONTROL, not a code read: the player's
flashlight lit the same scene perfectly. The only relevant difference was `setRadius(30.0F)` in
`Player.cpp`. When asset lights fail and an engine-made light succeeds in the same frame, compare the
two **setters**, not the two shaders — the lit path was never the suspect.

⚠️ **Do not restate "a null radius disables the attenuation, so the symptom is an OVER-lit room"**
without this correction. That was true of the shader in isolation and false of the engine, because the
light never reached the shader. It is exactly the kind of half-truth that sends the next session
hunting an exposure bug.

### Fixed: the legacy specular was not energy-normalised, and `Shininess` was authored as a glossiness (Jul 2026)

**Two independent defects that compounded into one symptom** — every sunlit legacy Blinn-Phong
surface read as a uniform bright sheet, and the sky it stood under looked washed out by comparison.
The material that carried them was the legacy `StandardResource`, deleted by the material merge; the
shading path survives for `BasicResource`, and so does the trap. Diagnosed on
`basic-scenery` under `Clouds` (6000 nits dome, 50000 lx sun at 5000 K).

**Defect 1 — the term was a raw multiple of the ILLUMINANCE.** The legacy specular was emitted as
`specularColor * illuminance * pow(max(dot(N, H), 0), shininess)`: no `(n+2)/(8*pi)` normalisation
and, less obviously, **no cos(theta)** either — `SpecularFactor` was multiplied by `LightFactor`
(shadow/attenuation) but never by `N.L`. Its diffuse sibling had carried the Lambertian `1/pi` since
the fix two entries up, so the two terms of the SAME material were on different scales, and neither
could be compared to a light authored in lux or candela.

**Defect 2 — the manifest key was never an exponent.** `"Shininess"` is consumed directly as the
Blinn-Phong exponent, but the data store was authored as a perceptual glossiness in `[0,1]`:

| Authored value | Files |
|---|---|
| `0.1` | **3834** of 3917 |
| `0.5` | 37 |
| `0.9` | 29 |
| `2.0` / `9.0` / `10.0` / `20` / `160` | 13 |

An exponent of `0.1` never decays: `pow(0.8, 0.1) = 0.978`, so the lobe covers the whole hemisphere
and every surface behaves as a uniform mirror sheet. **Measured on the sand** (`Grounds/Dust001`,
albedo 0.27, specular grey 0.5, shininess 0.5) under that sun:

| Term | Value |
|---|---|
| Diffuse `0.27 * 35031 / pi` | 3 011 nits |
| Specular `0.5 * 50000 * pow(0.8, 0.5)` | **22 350 nits** |
| The sky's own bright cloud | ~4 000 nits |

The ground outshone the sky by 5x, so the auto-ISO stopped down to hold it, and the sky lost its
substance. That is the whole "flashy ground / flat sky" signature.

**The fix, and where each half lives.**

| Half | Site | Note |
|---|---|---|
| Energy normalisation + `N.L` | `LightGenerator.PerVertex.cpp`, `.PerFragment.cpp`, `.PerFragment.NormalMap.cpp` | `pow(N.H, n) * ((n + 2) / (8*pi)) * DiffuseFactor` — `DiffuseFactor` already carries `N.L * LightFactor`, so the attenuation is applied exactly once. `TODO.md` proposed scaling next to `finaleSpecularFactor` in `generateFinalFragmentOutput()` instead; the factor sites were chosen because the exponent AND `N.L` are both in scope there. |
| Glossiness -> exponent | `specularExponentFromGlossiness()` on the legacy material, called ONLY from the two JSON parse sites | `exp2(1 + 10 * gloss)` (UE3 convention): `0.0 -> 2`, `0.1 -> 4`, `0.2 -> 8`, `0.4 -> 32`, `0.5 -> 45`, `0.9 -> 1024`. **Gone with the legacy material** — see the caution below for what consumes the key today. |

> [!CAUTION]
> **The conversion belongs to the JSON boundary and NOWHERE else — and it is a ROUGHNESS conversion
> now.** `specularExponentFromGlossiness()` died with the legacy material. The merged
> `StandardResource` is PBR and reads `"Shininess"` as the glossiness it is, storing
> `roughness = 1 - glossiness` (`SurfaceDefinition::readRoughness()` since 2026-12-28). Nothing downstream re-interprets it: a
> value held by a `StandardResource` is a roughness in `[0,1]`, full stop.
>
> ⚠️ **`BasicResource` did NOT follow, and that is the live trap.** It still consumes `"Shininess"`
> (or `"Value"`) as a RAW Blinn-Phong exponent — `BasicResource::DefaultShininess` is `200`, there is
> no remap anywhere — while the data store holds glossiness values (`0.1` in 3834 of 3917 files). A
> legacy manifest loaded as a Basic material therefore lands on an exponent of `0.1`, which the three
> legacy generators clamp to `max(shininess, 1.0)`: the widest possible lobe, i.e. exactly the
> uniform-sheet look Defect 2 describes. Convert at the call site when authoring a Basic material
> from that data.
>
> The 13 files that legitimately carried exponents were converted to glossiness in the data store
> (`gloss = (log2(n) - 1) / 10`), so the manifest key has exactly ONE meaning: a glossiness in `[0,1]`.

**Verified.** `basic-scenery`, ground + sky only, controlled camera. The rendered ground/sky mean
luminance ratio landed at **1.64**, against **1.65** computed independently from the manifest
(ground 3 070 nits = 3 011 diffuse + 59 specular; sky mean = linear(`AverageColor` 0.31) x 6000 =
1 860 nits). The ground stopped clipping (band max 238 -> 194) and the sky mean ROSE 53 -> 79,
because the exposure no longer had to absorb a 22 000-nit ground.

> [!NOTE]
> Still unnormalised, deliberately out of scope here: the **PBR low-quality specular approximation**
> in `LightGenerator.cpp` (`lqSpecPower`), which multiplies the raw illuminance and reuses `N.L`
> inside its own `pow()`. ⚠️ VOID since Aug 2026: `lqSpecPower` lived in
> `generateFinalFragmentOutput()`, written for the Gouraud path, and was deleted with it.

### Known Issue: MRT Normal Blend for Translucent Materials

> [!WARNING]
> **The MRT normal attachment for TranslucentGB materials uses incorrect alpha
> for blending, making normal-mapped reflections nearly invisible on low-roughness
> translucent surfaces (e.g. water).**
>
> **Problem:**
> - `SceneRendering::onCreateGraphicsPipeline()` duplicates the color blend state
>   for MRT normal/material property attachments
> - The MRT normal output packs roughness+metalness into alpha:
>   `outNormal.a = roughness + metalness * 2.0`
> - For the AmbientPass of translucent materials (Normal blending mode),
>   `SRC_ALPHA` uses `outNormal.a` (e.g. 0.03 for water) instead of visual opacity
> - Result: water normal contributes only 3% to MRT — ground normal dominates at 97%
> - RT post-process effects (RTR, SSR, SSAO, RTAO) see a flat surface
>
> **Status:** Diagnosed. A fix using `blendEnable = VK_FALSE` for MRT attachments
> in AmbientPass was tested and confirmed working (visible with exaggerated normal
> intensity), but caused the water surface to disappear. Needs a more careful approach —
> possibly separate blend states per attachment using Vulkan independent blend.
>
> **Files involved:**
> - `Saphir/Generator/SceneRendering.cpp:onCreateGraphicsPipeline()` - MRT blend state duplication
> - `Vulkan/GraphicsPipeline.cpp:configureColorBlendState()` - Blend state per render pass type

### Fixed: MRT Material Properties Alpha Preservation in Light Passes (May 2026)

> [!WARNING]
> **MRT attachments inherit the color attachment's blend state, but opaque light
> passes use REPLACE alpha (`srcAlpha=ONE, dstAlpha=ZERO`). A light-pass shader
> writing `vec4(0.0)` to an alpha-encoded MRT attachment zeroes out the alpha
> channel in every lit pixel — silently corrupting any data stored in alpha.**
>
> **Symptom:** post-process effects reading the matprops MRT alpha (fog response,
> DoF mask) saw `A = 1.0` only on sky/unlit pixels (untouched clear value) and
> `A = 0` on lit pixels. AtmosphericFog modulation `fogAmount *= fogResponse`
> produced visible halos at lit/unlit transitions (cube silhouettes, object
> edges, SSR reflections).
>
> **Fix:** light-pass shader writes `vec4(0.0, 0.0, 0.0, 1.0)` instead of
> `vec4(0.0)`. With opaque-light-pass REPLACE alpha blend, `srcAlpha=1` →
> `newA = 1.0`, preserving the AmbientPass-encoded matprops alpha nibbles
> (fogResponse | dofMask) in every lit pixel. RGB is unchanged because the
> additive RGB blend with `srcRGB=0` still adds 0.
>
> **Why not modify the blend state instead?** Attempted: lambda-override on the
> matprops attachment to set `srcAlphaBlendFactor=ZERO, dstAlphaBlendFactor=ONE`.
> Result: the entire framebuffer rendered as a uniform fog blob — geometry color
> never reached the final image. Root cause unconfirmed (possibly pipeline-cache
> hash mismatch or unexpected interaction with color attachment writes). The
> shader-level fix is more surgical: no pipeline-state change, no side effects.
>
> **Same root cause as the Translucent Normal MRT issue above**, but a different
> symptom path. The normals attachment also writes `vec4(0.0)` in light passes
> and theoretically loses `roughness+metalness` from alpha in lit pixels; SSR/RTR
> appear to work anyway (likely reading the AmbientPass normal value before
> light passes overwrite, or not depending on alpha). Not fixed here.
>
> **Future:** if a material ever needs a per-pixel non-`1.0` matprops alpha
> (e.g., HUD with custom fogResponse/dofMask), the light pass write must emit
> the AmbientPass alpha value instead of the hardcoded `1.0` — currently
> `LightGenerator::materialPropertiesExpression()` hardcodes alpha nibbles to
> 15 (full), so this constraint is dormant.
>
> **Files involved:**
> - `Saphir/Generator/SceneRendering.cpp` (~line 461): light-pass matprops write
> - `Saphir/LightGenerator.cpp` (`materialPropertiesExpression()`): AmbientPass alpha is hardcoded `1.0`
> - `Vulkan/GraphicsPipeline.cpp:configureColorBlendState()` (~line 668): opaque light-pass alpha=REPLACE

---

## Resources / Loaders

### Every file reader goes through Base::IO; the loaders check a path before their library opens it (2026-10-18)

A FIFO without a writer blocks an open forever (base `caution-points.md` § IO, 58d232e / f712604): a path that comes
from data (a scene, a store, a resource index) could freeze a loading thread and then the shutdown. The engine's own
readers open through `Base::IO::openInputFile()`: `PlaylistResource`, `SoundfontResource`, `TextureCache`,
`WADLoader`, `SharingServer::fileSHA256()`. The loaders whose library opens the path itself check it first with
`Base::IO::isReadableRegularFile()`: FBX (`ufbx_load_file`, three calls), glTF (`fastgltf::GltfDataBuffer::FromPath`),
USD (`lightusd::io::MMapFile` — the `open()` before the `mmap()` blocks); the video `Recorder` checks its target with
`isWritableTarget()`. Found on the way: `WADLoader` resized its buffer to `tellg()` — -1 for an unknown size, a 2^64 - 1
allocation and an abort — and never checked its read; `TextureCache` turned the same -1 into 2^64 - 1 bytes, defeating
its bounds: both through `Base::IO::fileSizeFromStream()` now. The fixed system paths (/proc, /sys, /etc, pci.ids:
`SystemInfo`, `StorageInfo`, `SerialPort`) stay direct opens, said at each site. `Core.openFiles()` (and a drop) only
ever passes regular files (`IO::fileExists()`; its message says "does not exist or is not a regular file" since
2026-10-18). Verified 2026-10-18: doom-loader (WAD), world-lobby (USDZ), animation-debug (FBX), sponza (glTF), the MIDI
playlist through its SoundFont — loaded, 0 refusal, 0 VUID. Validated on macOS (PARANOID 0 warning; Sponza, the Paladin
FBX, the tinyusdz cube.usdz mmap path and a .usda, 0 VUID) and Windows (MSVC 0 warning; FBX, glTF, the SoundFont, a
download, a screenshot and a RushMaker recording through the new checks, 0 VUID); WorldLobby.usdz is absent on both
(data, not deployed there).

### A failed dependency leaked its whole chain — fixed 2026-10-01 (triad 7a)

> [!CAUTION]
> A copy of DamagedHelmet with ONE corrupt JPEG (or a KTX2 that libktx refuses) rendered NOTHING and leaked to shutdown:
> 20 `VUID-vkDestroyDevice-device-05137`, VMA "Some allocations were not freed", "device smart pointer still have 14
> uses". Two causes: the async manual creation (`Container::getOrCreateResource()`) left a resource whose function
> returned false in `Unloaded` forever (its parents waiting), and no failure path ever told the parents nor released
> the strong child ↔ parent links. Now every failure propagates (`ResourceTrait::releaseLinksAfterFailure()`), the
> parents answer `onDependencyFailed()` (textures take their type's default data), and the same assets render with the
> default texture in place, 0 VUID. Contract: `docs/subsystems/resources/04-development-patterns.md` § When a
> dependency FAILS. Test assets: a copy of a sample with one image zeroed (`b[20:4000] = 0`) — never the sample itself.

### A JSON file with the wrong SHAPE aborted the engine — fixed 2026-09-30 (triad 6c)

> [!CAUTION]
> **jsoncpp's library throws, and every read sits in a `noexcept`: the wrong type, the wrong range or the wrong root
> is a SIGABRT, not an error.** Reproduced with `Core.openFiles()` (= a dropped file): a root array `[1, 2]`
> (`isMember()` on an array), `"Position": ["a", "b", "c"]` (`asFloat()` on a string), `"GridDivision": -1`
> (`asUInt()` out of range). Now: every read goes through `FastJSON::getValue()` / `FastJSON::asValue()` (nullopt on a
> wrong type, an out-of-range integer, a non-finite float) and every root-parse site checks `isObject()` —
> `ResourceTrait::load(path)` (every resource file), `DefinitionResource`, `Core` (store index, scene definition), the
> grounds, `Resources::Manager` (indexes), `Net::Manager` (cache index), `Settings::readFile()`; a store entry that is
> not an object is refused by `BaseInformation::parse()`. Rule and census method: emeraude-base `docs/error-handling.md`
> § JSON.
>
> A scene definition's INVALID value (owner ruling 2026-09-30) warns and takes the key's default, as if absent:
> `Boundary` (finite, > 0), `GridDivision` (1-1024, default 64), a Visual `Scale` (finite, > 0), the ambient `Color`
> (3 or 4 finite, none negative → white) and `Intensity` (finite, ≥ 0 lx), `Position` / `LookAt` (three finite numbers,
> else ignored), every other number finite. Before, `"Boundary": NaN` built a scene with a NaN octree, silently.

### A ground / terrain / grid JSON had no size bound (triad 7c, 2026-10-01)

> [!CAUTION]
> **A division read from a file is a memory request: cap it where it is read.** `GridDivision` of a vertex grid, a
> basic ground or a terrain, and a terrain's `GridClipTexels`, had no upper bound (an out-of-memory abort), and past
> 65534 the base `Grid` wrapped its point count (emeraude-base caution-points § VertexFactory). Now refused with the cap
> named: `VertexGridResource::MaxGridDivision` 4096 (vertex grids AND basic grounds: 16.8 M vertices),
> `TerrainResource::MaxGridDivision` 16384 (1 GiB of heights), `TerrainResource::MaxClipTexels` 4096 (default 2048); a
> scene definition's ground keeps 1024 (above). Also fixed then: `BasicGroundResource::load(json)` passed
> `DefaultGeometryFlags` (15) as the grid's UV MULTIPLIER and built its grid WITHOUT those flags — now the flags go to
> the constructor and the UV multiplier is 1.0 unless the `UVMultiplier` key sets it.
>
> To test a `Grounds/` JSON (none ships in the data stores): a scratch `--add-data-directory=<dir>` holding
> `data-stores/Grounds/<name>.json` = `{"Ground": {"Type": "BasicGroundResource" | "TerrainResource", "Data": {...,
> "MaterialType": "MaterialStandardResource", "MaterialName": "Grounds/Concrete001"}}}`, then
> `Core.ResourcesManagerService.loadResource(TerrainResource, <name>)` and `resourceStatus(...)`. ⚠️ The material type
> is the class id `MaterialStandardResource`, not `StandardResource`.

### Two files with the same NAME shared one resource namespace — fixed Sep 2026

> [!CAUTION]
> **A defect whose only symptom is a wrong NUMBER is the hardest kind to catch.** `GLTFLoader`'s
> per-asset resource prefix was the file **stem**, so
> `SunglassesKhronos/glTF-Binary/SunglassesKhronos.glb` and
> `SunglassesKhronos/glTF-Draco/SunglassesKhronos.gltf` — different geometry *and* texture encodings
> — shared `glTF:SunglassesKhronos/`, and the second load quietly served the first's cached
> resources. Nothing crashed, nothing looked wrong: the conformance bench simply reported **98.16 %
> of pixels differing, mean 39.28/255** where a clean session read **6.35 % / 0.10**.
>
> Fixed by keying on the whole path (`lexically_normal().generic_string()`, extension dropped). The
> contaminated scenario now reproduces 6.3451 %, bit-identical to the clean one.
>
> ⚠️ It hid because replacing a viewer scene unloads its resources first, so the ordinary path never
> collides. Reproducing it takes loading variant A then variant B **without the first scene being
> torn down** — which is what a manual `Core.openFiles()` followed by an automated run does.
>
> ⚠️ The key is the path **as given**, NOT canonicalised: a caller must be able to predict it without
> loading (projet-alpha's `Fox` skips a reload that way). The price is that two spellings of one file
> are two keys — pass an asset's path consistently. Details:
> `src/Scenes/Loaders/AGENTS.md` § *The resource PREFIX*.

### A bufferView-less glTF accessor reads as ZEROS, silently — the Draco trap (Sep 2026)

> [!CAUTION]
> **Adding support for a compression extension can turn a LOUD failure into a SILENT one.**
> Before `KHR_draco_mesh_compression` was declared on the fastgltf `Parser`, a Draco asset was
> refused outright (`Error::MissingExtensions`, one error line, zero nodes). Declaring it makes the
> file parse — and **every accessor of a Draco primitive carries no `bufferView` at all**.
> glTF § 5.1.1 then mandates that such an accessor "MUST be initialized with zeros; extensions MAY
> override", and `fastgltf::iterateAccessor` implements exactly that (`tools.hpp:746`): it emits
> `count` zero-initialised elements with **no error and no log**.
>
> A read site that is not routed through the decoder therefore yields positions all at the origin,
> normals at zero, indices all zero — a mesh collapsed to a point, with nothing in the log.
>
> **The fix is a hard guard, not care.** `readDracoAwareAttribute()` / `readDracoAwareIndices()` in
> `GLTFLoader.cpp` are the single gate; a bufferView-less accessor that Draco did not claim **fails
> the mesh** with an error naming the attribute. Never soften that into a warning, and never add a
> tenth read site that calls `fastgltf::iterateAccessor` directly.

> [!WARNING]
> **The meshopt design does not transpose to Draco.** `EXT_meshopt_compression` intercepts at the
> **buffer view** level, so a `BufferDataAdapter` serves decoded bytes transparently. Draco
> intercepts at the **primitive** level, and fastgltf only calls the adapter *after* resolving a
> bufferView — which a Draco accessor does not have. Writing a `DracoBufferAdapter` cannot work;
> it will simply never be called.

> [!WARNING]
> **`Attribute::accessorIndex` is NOT an accessor index inside `Primitive::dracoCompression`.**
> fastgltf reuses its generic `Attribute` struct for the extension's map, whose values are Draco
> **attribute unique ids**. Indexing `asset.accessors` with one reads an unrelated accessor — and
> the ids differ from primitive to primitive within the same mesh.

> [!NOTE]
> **Draco is lossy: do not use bit-equality as the pass criterion, and do not panic at a high
> local maximum.** Measured 2026-09-18 against the uncompressed variants at identical framing:
> `Box` usually comes out bit-identical (0 of 2 073 600 pixels) — but not always: the same run
> repeated shows an intermittent single-LSB residual on ~0.44 % of its pixels (max **1**/255),
> so treat one LSB as the CAPTURE's noise floor, never as a codec signal. `Avocado` differs on 10.3 % of pixels
> (mean **0.18/255**) and `CesiumMan` on 3.3 % (mean **0.11/255**) — a sparse scatter along
> silhouettes, background strictly identical. Tiny mean + high local maxima confined to edges is
> the quantisation signature. A **region** or a **block** of difference is not, and means a defect.
> ⚠️ Before believing any such comparison, check the comparator discriminates at all: two
> *different* models must come out far apart (58.5 % of pixels, mean 95.6/255 here). And make sure
> the second asset has actually finished loading — a screenshot taken mid-swap compares a frame to
> itself and reports a perfect match for the wrong reason.

### Critical: Resource getOrCreateResource Lambdas Run on Loading Threads — Capture By VALUE

> [!CRITICAL]
> The loader lambdas passed to `Resources::Container::getOrCreateResource()` may execute
> **asynchronously on the resource manager's loading threads**, after the calling scope has
> returned. Capturing a local buffer by reference is a use-after-free: symptoms range from
> "The manual loading function has return an error !" spam (garbage data failing validation)
> to hard segfaults. **Move buffers into the lambda** (`[pixels = std::move(rgba)]`,
> `[shape]`, `[geometry, materialList, ...]`). Caught while writing `Scenes::Loaders::WADLoader`
> (Jul 2026); GLTFLoader/FBXLoader already follow the rule — keep it that way.

### Fixed: an asset NAME was used as a resource identity — 18 meshes, 1 renderable (Aug 2026)

> [!CRITICAL]
> **The identity of a mesh, a material, a texture or an image inside an asset is its INDEX, never
> its name.** Neither glTF nor FBX imposes uniqueness on names. `GLTFLoader` and `FBXLoader` keyed
> every resource on `{prefix}{Category}/{name}`, so `getOrCreateResource()` handed the **first
> homonym to every later caller** — the second mesh named `Sphere` got the first one's geometry
> **and its material**. Silent: no error path, no warning, and the result is
> indistinguishable from an un-wired material feature.

**Measured on the Khronos conformance assets (2026-08-28).** `ClearCoatTest` ships **eighteen
meshes all named `ClearCoatSampleMesh`** bound to eighteen different materials; all eighteen cells
rendered material 0's red (linear ratio `1 : 0.045 : 0.029` against material 0's declared
`1 : 0.04 : 0.02`), and the `Base layer` / `Coated` / `Coating Only` columns showed no separation
because they were **the same renderable**. Also: `MetalRoughSpheresNoTextures` `Sphere` ×98,
`SpecularTest` `OneSample` ×20, `TransmissionTest` `Sphere` ×12 plus three genuinely different
materials all named `BlueTransWithMask`, `TransmissionRoughnessTest` two different **images** both
named `RoughnessGrid`.

**Fix:** every key goes through `Scenes::Loaders::buildResourceKey()` →
`{prefix}{Category}/{name}-{index}`, the bare `{index}` when the asset declares no name.
`USDLoader` already used that convention; the two others were aligned onto it.

⚠️ **Traps this one carried:**
- **It looks exactly like an un-wired extension.** The failures of `ClearCoatTest`,
  `TransmissionTest` and `SpecularTest` were charged to `KHR_materials_*` for three bench runs.
  Read what the asset DECLARES before charging a defect to a feature.
- **A control only exonerates what it exercises.** `MetalRoughSpheres` cleared "the IBL and the
  exposure" across two runs and could never have caught this: it carries exactly **one** material.
- **An unnamed item was already safe**, because the loaders fell back to the index. That is why
  `AnisotropyStrengthTest` and both iridescence models — whose meshes and materials are unnamed —
  are genuinely un-wired extensions and must NOT be re-attributed to this defect.
- **The colour space belongs in the key, the addressing does not.** `sRGB` comes from the USAGE
  (one image = an sRGB albedo here, a linear roughness map there), so one asset texture yields up
  to two engine resources (`-srgb` / `-data`) and the loaders' texture cache needs **two slots per
  index**. The wrap modes belong to the asset texture itself, so the old `-<U><V>` name suffix
  became redundant once the index was in the key.

**How it was verified**, because a loader-wide change needs a control and not just a nice capture:
a full-frame pixel diff of all 44 bench captures against the previous run, partitioned by whether
the asset carries duplicate names. Models with **unique** names: 32 captures, max delta
**≤ 2 / 255** — the change is a **bit-exact no-op** where it must be. Models with **duplicate**
names: 12 captures, max delta **243 / 255**, up to 15.1 % of pixels. `SpecularTest` has duplicate
names and came out at delta **0**, because its 24 materials declare identical
baseColour/metallic/roughness and differ only in an unread extension — change if and only if
predicted. Runtime consumers re-verified in `animation-debug` (zero VUID): the Fox through the
renamed `glTF:Fox/Mesh/fox1-0`, both Paladins through the FBX path.

Details: [`src/Scenes/Loaders/AGENTS.md`](../src/Scenes/Loaders/AGENTS.md) § *The resource key —
an asset name is not an identity*, and the numbers per model in
[`docs/subsystems/scenes-loaders/07-gltf-conformance-bench-results.md`](subsystems/scenes-loaders/07-gltf-conformance-bench-results.md).

### An IDENTITY default makes an unwired feature indistinguishable from a disabled one (Aug 2026)

> [!CAUTION]
> `KHR_materials_specular` and `KHR_materials_ior` were implemented **completely and spec-exactly
> on the GPU** — `LightGenerator.PBR.cpp:589-590` computes `dielectricF0 = ((ior-1)/(ior+1))²` and
> `F0 = mix(min(dielectricF0 · specularColor · specularFactor, 1), albedo, metalness)`, the material
> UBO carries the three slots, and `StandardResource` declares them for every material. The glTF
> loader never filled them. Because the defaults are the **identity** (factor 1, white, IOR 1.5 =
> glTF's own default), nothing looked broken: no warning, no black frame, no validation error —
> just a feature that quietly did nothing on every asset, for an unknown number of sessions.

**Why it hid so well.** An identity default is the right engineering choice — it makes an
un-declared extension a no-op — but it also removes every symptom of the wiring being absent. The
only way to see it is to read the two ends and check they meet: a setter that exists and is called
from nowhere is a signal, not a curiosity. `grep -rn setSpecularComponent src/` returned only the
declaration and its own definition, and that was the whole diagnosis.

**How it was confirmed** (2026-08-28, after wiring the factors in `GLTFLoader`): `SpecularTest`'s
four *factor* rows went from flat (axis spread ≤ 0.17 / 255) to monotone (2.36 to 3.35), the sphere
declaring `specularFactor 0` now renders **exactly 0**, and its three *texture* rows — which were
deliberately left unwired — came out **bit-identical**. That last part is the control: a change
that also moved the rows it must not touch would have been a different bug.

⚠️ **The corollary for auditing.** "The extension is enabled on the parser" and "the shader has the
formula" are each worth nothing alone. Check the full path — asset → loader → material UBO → codegen
— before recording a feature as present OR as missing. The bench item had guessed "wiring, not
implementation" for this one; nobody had verified the GPU end, so the estimate could have been off
by a full BRDF.

### A material component's sRGB decoding is decided by its VARIABLE NAME (Aug 2026)

> [!CAUTION]
> The colour space of a material texture is chosen by **string suffix**: a variable name ending with `Color` samples
> an sRGB texture, any other a linear one — so renaming a `Surface*` key, or picking a new one, silently changes how
> its texture is decoded. Since 2026-10-14 the JSON component REQUESTS that variant (`getStoreTexture()`) and every
> `StandardResource` texture setter REFUSES a texture of the other colour space (`Texture::hasExpectedColorSpace()`);
> see the next caution point.

It lines up correctly for `KHR_materials_specular`, which needs both behaviours from one extension:
`specularColorTexture` is sRGB-encoded per spec and lands on `SurfaceSpecularColor` (decoded);
`specularTexture` carries a linear factor in its **A** channel and lands on `SurfaceSpecularFactor`
(not decoded). That is luck reinforced by convention, not a mechanism anyone declared — treat the
suffix as load-bearing and re-read this rule before renaming either key.

⚠️ Related, and also decided elsewhere than where you would look: `Component::Texture::isOpaque()`
returns `!alphaEnabled()`, but **no material consults it** — `Material::Interface::isOpaque()` only
checks `requiresGrabPass()` and the `BlendingEnabled` flag. So passing `enableAlpha = true` to read
a data channel out of a texture's alpha (which `specularTexture` requires) cannot accidentally turn
the material translucent. `alphaEnabled()` is read nowhere outside the component today, and its
documented promise to "request a 4-channel texture" is **not implemented** — the sampled `.a` is
whatever the loaded image happens to carry (1.0 when it has no alpha, which is the identity here).

### A texture's colour space and normal map flip are its IDENTITY — never written on a shared resource (Oct 2026)

> [!CAUTION]
> `TextureResource::Abstract::enableSRGB()` / `enableFlipNormalMapY()` decide the GPU image, read ONCE by the upload,
> on a pool worker. They are set by the texture's CREATOR, in the creation function of
> `Container::getOrCreateResource*()`, before `load()` — and refused (an error, `false`) once the loading has started.
> A store texture in another usage is a distinct resource: `TextureResource::getStoreTexture(container, name,
> {.sRGB, .flipNormalMapY})` (`Name#sRGB`, `Name#flipY`). A material setter never writes them: it checks the colour
> space and refuses a mismatch (the default resource, a missing texture's stand-in, is accepted either way).
> ⚠️ A texture handed to a setter is therefore created with **`getOrCreateResourceSync()`**: the ASYNCHRONOUS
> `getOrCreateResource()` runs its creation function later, on a worker, so the setter would read the colour space
> before it is set and refuse at random. The synchronous form costs nothing there: the function only links an
> already-requested source (`load(image)`), decoded on the pool as before (the FBX / glTF / USD / WAD loaders, the
> image viewer and `getStoreTexture()` all do so since 2026-10-14).
> The normal map KIND joined them on 2026-10-20 (`enableNormalMap()`, `Usage::normalMap`, `Name#normal`; the loaders'
> `-normal` slot): it makes the texture BC5 (graphics § 39 § Block format per kind). Unlike the colour space, a texture
> missing it is not refused anywhere — it stays BC7 and renders the same (the shaders reconstruct Z for every format).
> The FULL RESOLUTION joined them on 2026-10-21 (`enableFullResolution()`, `Usage::fullResolution`, `Name#full`): a texture
> that is not a material's (a sprite, a light projection, the image viewer) never skips mip levels for the per-kind
> footprint settings (graphics § 39 § GPU footprint per kind).

Until 2026-10-14 the material component and every texture setter WROTE the colour space (and the JSON component the
flip) on the texture it was handed — a resource shared by name, requested asynchronously a line earlier. Three
defects followed: the last material parsed imposed its usage on all of them; a write after the upload changed nothing
(the vegetation albedo of `Scenes::Toolkit` and the flagstones of projet-alpha's `relief`, loaded synchronously, reached the GPU LINEAR every time); and a write
during the upload was a data race on a plain `bool`. The WAD loader showed it at its worst: it created its textures
linear on purpose, then `setAlbedoComponent()` rewrote them sRGB while both tasks ran on the pool — the format of a
Doom map depended on which finished first. Its textures are sRGB now, like every colour (owner decision 2026-10-14);
the map then read ~4× darker (decoded texels), so `WADLoader::FullBrightLuminance` went 2000 → 8000 nits on
2026-10-15 (measured A/B: the WADLoader doc, § *Re-anchored for sRGB textures*).

Proof (`normal-map-debug 4,2,0`, the pair mode: two materials on the store image `Walls/Bricks001-normal`, one
flipped, in one scene, under the TOP omni): two texture resources, `Walls/Bricks001-normal` and
`Walls/Bricks001-normal#flipY`; the as-authored quad shows the bright lip BELOW each groove (246-247 vs a 233 face),
the flipped one ABOVE it (243-247, 225-229 below) — each its own convention; 0 `VUID-`. Then all 38 projet-alpha
demos under the validation layer: 0 `VUID-`, 0 colour-space refusal (the sweep first caught the `relief` albedo above,
and a variant asked for a name absent from the store — which now answers as `getResource()` does).

### Fixed: the bitangent handedness did not exist, so mirrored UVs lit backwards (Aug 2026)

> [!CRITICAL]
> `ShapeVertex::biNormal()` was a bare `cross(normal, tangent)`, and
> `setTangent(Vector<4>)` **silently dropped its W**. That W is the **bitangent handedness** (±1),
> not a homogeneous coordinate: the bitangent is `cross(normal, tangent) * w`, and the sign is the
> only thing that distinguishes a **mirrored UV island** from a plain one. Every mirrored island in
> every asset therefore lit its normal map backwards. `GLTFLoader` compounded it by never reading
> the `TANGENT` accessor at all and always recomputing.

**Why it is so easy to miss.** Mirroring is invisible on the half of a model that is not mirrored,
and the defect never produces an error, a black frame or a validation warning — it produces a
*plausible* shading that is wrong only where the UVs fold. Mirrored UVs are ubiquitous in
production art (any symmetric character, vehicle or prop), so the blast radius is large and the
symptom is diffuse.

**Measured** on the Khronos `NormalTangentMirrorTest`, highlight angle per column over five
roughnesses: the two mirrored columns had a circular spread of **107.7°** and **102.9°**, deviating
−115.3° and −110.8° from the `Geometry` reference column (spread 0.3°). After reading the accessor
and carrying the handedness: spread **1.8°** and **1.3°**, at −7.8° and −12.1° — the same family as
the `Normal` column (−6.3°) that already passed.

**The controls that make it a proof, not a change:** the `Geometry` and `Normal` columns come out
**identical to the decimal** (they carry no mirrored UVs and must not move); `NormalTangentTest`,
whose asset declares no `TANGENT`, is **bit-identical on all three views**; the handedness defaults
to **+1**, so every other loader and every generated shape is a bit-exact no-op. On the three other
tangent-authoring assets there was no regression — `BoomBox` reads visibly crisper, its normal map
finally matching the frame it was authored against.

⚠️ **Two side effects worth knowing.**
- The read is **all-or-nothing per mesh**: the tangent computation runs over the whole shape, so a
  mesh where only some primitives declare `TANGENT` recomputes every one and logs it. Half authored
  and half computed would disagree at the seam.
- `sizeof(ShapeVertex)` went **80 → 84**, and `FileFormatNative` writes vertices as a **raw blob**
  of that size, so the native format version was bumped to 2 with no version-1 read path (the
  format had no users yet — owner decision). ⚠️⚠️ **A size change to `ShapeVertex` or
  `ShapeTriangle` with an unchanged format version is silent data corruption**: the reader's count
  validation can pass on a wrong stride. The size is pinned by a unit test so the failure is a red
  test rather than a corrupt file. Since 2026-11-26 the skinning and the triangles' colour and edge
  indexes are tables of the `Shape` (`ShapeVertex` 60 bytes, `ShapeTriangle` 40, `.ee3d` version 4;
  versions 2 and 3 are still read): emeraude-base `docs/subsystems/vertexfactory/02-architecture.md` § Shape.

### `Shape::build()` CLEARS the shape, and its callback is not handed the vertex colours (Aug 2026)

> [!CAUTION]
> `VertexFactory::Shape::build(callback)` begins with `this->clear()`, and the callback receives
> only `(groups, vertices, triangles)` — **not** `m_vertexColors`. So anything written into
> `shape->vertexColors()` **before** `build()` is silently wiped, and the colour vector is left
> EMPTY. The first write into it from inside the callback then indexes an empty vector: **segfault**,
> hit exactly this way while wiring glTF `COLOR_0`.

Size and fill the colours from **inside** the callback, through the captured shape, after the clear
has run. The trap is that the callback's parameters look like the complete set of what a shape holds,
and they are not: colours (and edges) live outside them.

⚠️ Related, same subsystem: a triangle's vertex-**colour** indexes are a list separate from its
vertex indexes — a face-varying attribute, which OBJ and FBX genuinely need — and they default to
`{0, 0, 0}`. A loader that fills `m_vertexColors` but forgets `shape->setTriangleVertexColorIndexes()`
(after the triangle's `emplace_back`, through the captured shape: since 2026-11-26 they are a table of
the `Shape`, no longer a member of `ShapeTriangle`) paints every triangle with colour 0, which renders as
a plausible flat tint rather than as an error. Formats whose colours share the position indexing (glTF)
must still set them, to the same values. The skinning likewise: `shape->setVertexSkinning(vertex,
influences, weights)` from inside the callback (glTF reads its joints and its weights in two passes, each
keeping the other half through `vertexInfluences()` / `vertexWeights()`).

### Fixed: the near plane was a CONSTANT, in four copies, and wrong in both directions (Aug 2026)

> [!CAUTION]
> `nearPlane = nearestObjectDistance / sqrt(1 + tan²(fov/2) · (aspectRatio² + 1))`. The formula is
> right; `nearestObjectDistance` was the **literal `0.1F`**, in **four hand-maintained copies** —
> `ViewMatrices2DUBO`, `ViewMatrices3DUBO`, `ViewMatricesCascadedUBO`, `SpotLight`. The last one
> even carried a comment claiming consistency with the first. Every scene got a near plane sized
> for a decimetre subject, ≈ 0.089 m, with no link to the camera or the content.

**Both directions are broken, and the one nobody looks at is the large end.**

- **Small subjects render NOTHING.** They sit inside the near plane. Measured: the Khronos
  `MetalRoughSpheresNoTextures` has a radius of 0.00035 m — **89 times inside it** — and the glTF
  bench could only get it to 5.5 % of frame height by pushing the camera away; `BoomBox` 14.1 %.
- **Large scenes lost depth precision.** The depth test was conventional, so a float depth buffer
  spent its precision near the near plane. 0.089 m against a kilometre-scale far threw that
  precision into the first ten centimetres: this was never a "small assets" bug, it was a scale-blindness bug.
  ✅ Closed on 2026-12-27: the depth of a view is reversed
  ([`60-the-reversed-depth-of-the-views.md`](subsystems/graphics/60-the-reversed-depth-of-the-views.md)).

The derivation is now one function, `ViewMatricesInterface::computeNearPlane()`, and the distance is
a camera property pushed through a defaulted `AbstractVirtualDevice::updateNearestObjectDistance()`
hook. Anything that says nothing keeps 0.1 m and is unchanged.

⚠️⚠️ **THE LESSON IS THAT ONE SCALE FLOOR IS NEVER ALONE.** Fixing the near plane did NOT fix
`+ModelViewer`, which held two more decimetre assumptions: the framing radius floored at `0.01F`
(re-framing every sub-centimetre asset as if it were a centimetre across — 28× too far for the model
above) and the orbit controller's lower distance limit at `max(radius * 0.05F, 0.01F)`, which
`OrbitController::setDistance()` clamps against. A magic 0.01 or 0.1 in a viewer, a controller or a
projection is a scale assumption; grep for the others before declaring a scale bug fixed.

⚠️⚠️ **THE VIEW MATRICES HAVE FOUR OWNERS AND NO COMMON HOLDER** — `Vulkan::SwapChain`,
`Graphics::SceneRenderTarget`, and the templated `RenderTarget::Texture` and `ShadowMap` each
hold their own `ViewMatrices2DUBO` (five until 2026-11-14, with the removed `RenderTarget::View`). A property that belongs to a projection has to be forwarded by
every one of them that carries a perspective. **And the one a scene camera actually connects to is
the SWAP CHAIN**, not `SceneRenderTarget`: implementing the forward on the latter alone left the near
plane at its default while the caller believed it proportional, and the two small conformance models
rendered ENTIRELY EMPTY. Only `ShadowMap` legitimately ignores it — a light's frustum has no subject.

⚠️⚠️ **`Camera::onOutputDeviceConnected()` IS THE FIRST PUSH A TARGET EVER RECEIVES.** Every camera
setter is guarded by `hasOutputConnected()`, and a viewer sets its camera up while building the
scene, i.e. while nothing is connected — so a value that is not also pushed from
`onOutputDeviceConnected()` is stored and never sent. That was the second cause of the same empty
frames, found only after instrumenting the near-plane computation and reading `nearestObject=0.1`
straight out of the log.

⚠️⚠️⚠️ **AND THE METHOD MISTAKE THAT LET BOTH THROUGH: a safety net was loosened in the same change
that needed it.** The glTF bench's `clamp_distance()` existed precisely to turn "this model would
render nothing" into a reported number — and it was made subject-relative in the SAME commit as the
engine change it was supposed to police. So it had nothing left to catch, and the failure arrived as
two silently empty captures instead of a warning. **Keep a guard absolute until the change it guards
is measured**, then relax it.

### Fixed: a sky test at `depth >= 0.9999` is a DISTANCE — about 890 m (Sep 2026)

> [!CAUTION]
> **The sky is the depth CLEAR value, exactly** — the background is drawn with the depth test and write disabled.
> Never a threshold "close to" it. ⚠️ Since 2026-12-27 that value is **`0.0`**, the depth of a view is reversed
> ([doc 60](subsystems/graphics/60-the-reversed-depth-of-the-views.md)): test `emNothingDrawn(depth)`. What follows was measured with the conventional
> depth of that time, where the sky was `1.0`; a threshold like `depth <= 0.0001` would be the same mistake today.

With a conventional depth (`LESS_OR_EQUAL`, `D32_SFLOAT`), `1 - depth ≈ near / z`.
With the default 0.089 m near plane (previous section), `0.9999` is crossed at **z ≈ 890 m** and
`0.99999` at **≈ 8.9 km**, so a threshold like that is a camera-distance cut, not a sky test.
Everything past it read as sky. `terrain` (2026-09-25) is where it showed: its volumetric clouds, at
1.5-2 km of altitude and several kilometres away, were drawn **over every mountain standing in front
of them**, because the march took the mountain for sky and ran to the far end of the box (captured
at the same pose before and after: the ridge now cuts the cloud bases, confirmed by the owner). The
owner also reported the clouds "sliding" as the camera moved. That was NOT this defect: the sliding
survived this fix, and its cause is the next section.

Eight sites held the threshold, all fixed the same day:
- `VolumetricMedia` (the march end);
- `AtmosphericFog` and `VolumetricScattering` (`isSky`: a far mountain got the SKY's fictive fog
  length, or none at all with sky fog off);
- `LensFlare` (0.99999: the sun showed through every mountain past 8.9 km);
- `VolumetricLight` (the `depthThreshold` parameter, which defaulted to 0.9999: far mountains
  emitted shafts);
- `SSContactShadows` (two sites) and `RTContactShadows` (they skipped every pixel past 890 m).

Every other effect (SSR, SSGI, SSAO, RTGI, RTR, RTAO, the GI denoiser, the depth of field) already
tested `>= 1.0`. D32 keeps a mountain distinct from 1.0 up to z ≈ near / 2⁻²⁴ ≈ 1500 km, so the
exact test is safe at any drawable distance.

⚠️ **A kilometre-scale scene is the only kind that shows it.** Every indoor bench and `forest` fit
inside 890 m, which is why the threshold survived. Judge an effect that separates sky from geometry
on `terrain`, with a mountain in front of the far thing.

### Fixed: the float inverse of the full view-projection made the clouds SLIDE (Sep 2026)

> [!CAUTION]
> **Never unproject through `(projection * view).inverse()` in float to get a world position or a
> ray.** Invert `projection * viewMatrix(readStateIndex, true, 0)` — the INFINITY view, same rotation
> and no translation — and unproject to an EYE-RELATIVE offset. Add the camera position afterwards,
> only where a world position is really needed.

**Symptom (owner, `terrain`, 2026-09-25):** "the clouds are not in sync with the render, they slide
when the camera turns or moves". A static camera shows nothing. Four hypotheses were checked and
cleared first:
- a frame of delay: none — clouds and terrain change on the same frame, 12 steps out of 12 in a
  RushMaker clip;
- a state-index mismatch: none — `m_preparedReadStateIndex == m_frameReadStateIndex`;
- two camera owners: no — `SceneRenderTarget` DELEGATES its view matrices to the swap chain,
  `mainRenderTarget()`;
- the cloud shadow map: snapped to its texels.

**Measurement that found it:** repeated `lookAt` steps recorded with RushMaker (the console runs
commands one at a time, so a `temporalCapture()` cannot straddle a camera move), then the image
shift of each region compared with a pure-rotation model. The terrain moved **1.00-1.03×** the
model; the clouds moved **1.46-1.71×**, identically on all 6 steps. A pure rotation moves near and
far alike, so that ratio is a defect, not parallax.

**Cause:** `VolumetricMedia` built its rays as `normalize((invVP * (ndc, 1, 1)).xyz / w -
cameraPosition)`, with `invVP` the float inverse of the full view-projection. That inverse carries a
translation of kilometres into a projection with near/far ≈ 1e5. The far point's `w` (1/far) is the
difference of two ±1/near terms, and the coefficient rounding distorts the whole screen smoothly —
differently at every pose. Reproduced on the CPU with emeraude-base's `Matrix<4, float>`: the ray
error is **±1-2 px at 1.3 km from the world origin and ±5-13 px at 7.8 km**, jumping between yaw
steps of 0.25°. With the camera-relative inverse it is 0.00 px at both positions. After the fix, the
clouds follow the model to within 0.1-0.2 px, like the terrain.

**Why only the clouds showed it:** the raster projects world → clip, which is well conditioned.
`AtmosphericFog` builds its rays from the camera basis, and SSR/SSGI work in view space.

**Five other passes had the same pattern for SURFACE positions, all fixed the same day**: RTR, RTGI,
RTAO, RTContactShadows and the GIDenoiser (whose frame UBO RTGI also reads, and which SSGI uses too).
- Members renamed `invRelativeViewProj` / `inverseRelativeProjViewMatrix`.
- The shader computes `worldPos = camera + relativePos`, and takes `normalize(relativePos)` /
  `length(relativePos)` where it used to subtract the camera.
- The camera position comes from `viewMatrices.position(readStateIndex)` instead of a float inverse
  of the view.

Their world-position error before the fix (engine `Matrix<4, float>`, worst case over a yaw sweep):

| camera distance to the origin | surface at 10 m | at 50 m | at 200 m |
|---|---|---|---|
| 1.3 km | 0.041 m | 0.187 m | 0.736 m |
| 7.8 km | 0.192 m | 1.138 m | 4.386 m |

**Measured impact, honestly:** a same-pose A/B of the old and new code on the traced lane (`terrain`,
sun frozen at noon with `--demo-options 100000,25`, sunny-16 pinned, 0 VUID in both runs) is
**identical except on the animated water**:
- spawn pose: forest band 0.05/255;
- 7.8 km from the origin, seen from 1 km up: 0.39/255 mean, all of it on the sea.

The distance-scaled biases of those passes (`bias * max(1, cameraDist) * grazing`) hid the error at
those distances. The gain is in the exactness of the ray origins (~0.5 mm instead of centimetres to
metres). It should show in motion, close to the ground, far from the origin — not measured.
⚠️ The foliage of `terrain` looked dark and flat on the traced lane: that was NOT this fix. The A/B
proves it was already so. The cause turned out to be the forests built UNLIT (projet-alpha `docs/caution-points.md`
§ *a visual's lighting state is now a REQUIRED argument*, fixed the same day).
`ViewMatricesInterface::computeFrustumCornersWorld()` has the same pattern, but it has **no caller**:
dead code, left untouched.

⚠️ **A precision defect of this kind is invisible on a screenshot and on every indoor bench**: it is a
plausible-looking distortion that changes with the pose, and it grows with the distance to the world
origin. Look for it in MOTION, on `terrain`, away from the centre.

### The cloud march: a distance LOD that works, and two dead ends (Sep 2026)

All measured on `terrain`'s 32 cumulus of 1-3 km: sun frozen at noon (`--demo-options 100000,25`),
sunny-16 pinned, same poses, GPU profiler, and a ZOOM on a far cloud base.

⚠️⚠️ **Zoom before trusting a mean.** The version with contour rings and the fixed one moved the far
clouds by the same mean |Δ| (0.32 vs 0.36/255, p99 2.0). Only the crop shows the rings.

**Where the cost is.** The sun march 6 → 2 steps saved nothing (4.83 → 4.71 ms at the spawn). The view
steps 64 → 32 saved 18 %.

**The distance LOD that shipped (`FarStepScale` 2, `viewStep()` / `viewStepLod()`):**
- The view step's ceiling grows from one base step to two with the distance (1.5 % of `t`).
- A step k base steps long reads the shape's mip log2(k), band-limited to the step: the step keeps the
  base step's ratio to its voxels at any distance.
- The skip channel is still read at mip 0 (an average of distances is not a distance). Empty at a
  coarse mip is empty at mip 0.
- Measured: 6.68 → 6.08 ms (−9 %) from above the deck toward the horizon, nothing at the spawn (the
  clouds are near).
- 4× saved no more (6.06 ms) and showed a dither weave: the static dither then spans 256 m.

**The terracing it first produced was NOT the step: the dither lost its PHASE at box entries.** A
longer step alone drew contour rings one step apart on the far clouds (2× and 4×). Band-limiting the
shape and quantising the skips did not remove them. The real cause:
- the march stopped EXACTLY on the entry of a box starting inside a step;
- the per-pixel dither is a phase along the ray, and every box entry re-aligned all pixels on the same
  sample positions;
- the clouds at the horizon overlap, so the far ones crossed several entries.

Dithering that entry like the first one removed the rings. The same fix applies at 1× too, where the
rings were too fine to see.

**Dead end — a pixel-footprint LOD has nothing to remove here.** Nothing of these clouds falls under a
pixel before ~20 km:
- a detail-noise cell is 31-94 m (`metresPerUnit / (4 × detailFrequency)`);
- a shape voxel is 8-23 m;
- a light-march step is 100-300 m;
- against 11 m per pixel at 10 km.

The detail noise already has 6 mips.

**Dead end — a directional sky ambient changes nothing.** The dome each side of the cloud faces was
tried per sample, then through a per-pixel five-direction "ambient cube" (Mitchell, McTaggart & Green,
SIGGRAPH 2006). The cloud colour came out identical to 0.1/255 (chroma 10.3 → 10.3), for +0.6 ms both
times. Why:
- a store sky's HUE barely varies with the direction. StormyDays irradiance is warm everywhere
  (R 1.00, G 0.82, B 0.52, ±17 % in level); BlueSky is blue everywhere (chroma 0.77);
- a lit cloud is dominated by the sun ~7:1 (92.6 klx at 5685 K against π × 4000 nits of sky).

The zenith read already carries the hue: the owner's "white blobs" on `terrain` are the sun.

**What shipped instead — `CloudVolume::Look::skyTint` (0-1, default 0 = physical):** the scattered light is
multiplied by the zenith irradiance's colour normalised by its brightest channel, so no channel is ever
boosted, and the tint follows the sky, which follows the sun course. On `terrain` (`CloudSkyTint` 1.0) the
clouds went from RGB 175/170/165 to 175/156/119 at the spawn (sunny-16 pinned, noon): a warm cloud matching
StormyDays. It is artistic — a blue sky makes blue clouds — so `forest` keeps 0. It rides in the free
`albedo.w` of the cloud block and costs a mix per sample.

### Fixed: a lighting input read by the fragment stage must be requested for the vertex stage by the SAME condition (Sep 2026)

The vegetation's baked occlusion (the vertex colour's alpha) is read by the LIGHT generator whenever the
renderable is vegetation (`hasVegetationWind()`). But the vertex stage requested the `svPrimaryVertexColor`
varying only when the WIND was on, and the wind also needs the instance-transforms set. The imposter bake
target has no such set.

The day the bake rig was made lit (2026-09-25, the unlit-forest fix), its ambient fragment shader read
`svPrimaryVertexColor.a` that no vertex stage wrote: "undeclared identifier", no program, no atlas. EVERY far
tree of `terrain` became invisible, and the measured "bright canopy" was the sand behind it.

Fixed in `SceneRendering.cpp`: the varying is requested when the wind is on OR when the light generator
declared the occlusion (`LightGenerator::hasVegetationBakedOcclusion()`).

⚠️ **Read the image before the numbers**: the canopy luminance jumped from 3 to 112, and it was the trees
being GONE.

### A UNIT that differs silently: glTF anisotropy rotation is radians, the engine's is turns (Aug 2026)

> [!CAUTION]
> `KHR_materials_anisotropy`'s `anisotropyRotation` is in **RADIANS**. The engine's is in **TURNS** —
> the shader computes `rotation * 2.0 * PI` — and `StandardResource::setAnisotropyRotation()`
> **clamps to [0, 1]**. Passing the glTF value straight through is therefore wrong by 2π *and*
> flattened to 1.0 for anything above one radian. Both failures are silent and produce a rotation of
> a plausible magnitude in the wrong direction, which is the hardest kind of defect to see.

The same shape appeared twice more the same week and is worth generalising: **a scalar crossing a
format boundary needs its unit checked, not its type.** `KHR_materials_iridescence`'s film
thicknesses happen to be nanometres on both sides — so they must NOT be converted, and "helpfully"
scaling them would break what currently works. The only way to know which case you are in is to read
both ends.

⚠️ **A spec default that was a placeholder.** While wiring iridescence, the film thickness in
`LightGenerator.PBR.cpp` read `mix(min, max, 0.5)` — the midpoint. The extension says the thickness
comes from the thickness texture's G channel and that **without that texture it is the MAXIMUM**. A
midpoint is a different interference colour at every angle and can never match a reference.

### ⚠️ Four metrics in a row can be confounded — say so instead of shipping the fourth (Aug 2026)

Wiring anisotropy and iridescence changed 6.6 % to 9.6 % of the pixels of the three models that
declare them, with clean controls at delta 0. What could NOT be produced was a numeric conformance
criterion, and each attempt failed differently:

- a **principal-axis aspect ratio** of the bright set cannot measure elongation when the highlight is
  a curved arc — a wrapped arc reads as compact;
- a **percentile threshold** (top 5 %) cannot survive the brightness change anisotropy itself causes:
  on a dark sphere the top 5 % is a large dim region, on a bright one a tight highlight;
- a **saturation average** over a crop that includes lawn measures the lawn.

⚠️⚠️ The 2026-08-27 anisotropy figures recorded in the bench item came from the first of those and are
**not trustworthy either** — a number in a document is not a measurement unless its metric was
validated against a case where the answer is known. When four attempts are confounded, the honest
deliverable is "the feature demonstrably acts, by this diff and this control; the criterion is still
missing", not the fourth number.

### ⚠️⚠️ Inside `load()`, a dependency is NOT loaded — never ask one about its content (Sept 2026)

`ResourceTrait::load()` implementations register dependencies with `addDependency()` and end on
`setLoadSuccess(true)`. At that point the dependencies are typically still loading: resource
creation goes through the thread pool, and `ResourceGenerator::shape()` says so in its own comment.
So anything `load()` reads *from* a dependency is a race.

It cost a whole row of a bench to learn. `MultiLayerMeshResource::load(geometryLODs, …)` validated
that every level of detail exposed the same number of sub-geometries, by calling
`subGeometryCount()` on each geometry it had just been handed. For a shape carrying two groups the
answer came back **1**, the load was refused, and four perfectly valid trees never appeared —
while the four built later in the same frame, having had more time, loaded fine. A race that
depends on how busy the pool is looks exactly like a random defect.

**The check belongs in `onDependenciesLoaded()`**, which the contract guarantees is called with
every dependency in the `Loaded` state. What `load()` may legitimately check is what it holds
itself: null pointers, list sizes, ceilings.

⚠️ **The same trap OUTSIDE `load()`: whoever has just asked for a resource holds one that is still loading**
(2026-11-28). `Scenes::Toolkit::generateRenderableInstance(geometry, material)` chose between `MeshResource` and
`MultiLayerMeshResource` on `geometryResource->subGeometryCount() > 1`, the geometry coming straight from
`ResourceGenerator::shape()` — a pool worker was filling its sub-geometries at that moment (ThreadSanitizer, macOS,
`city`: 3 and 4 reports in two launches, reader `IndexedVertexResource::subGeometryCount()`, writer
`Interface::buildSubGeometries()`). And the answer decided what was drawn. A two-group shape given ONE material,
three launches of the binary of before (Linux, Release, a temporary object in `light-and-shadow-debug`): twice the
count was read right, the mesh got one layer for two sub-geometries and was REFUSED ("structure ill-formed! There
is 2 sub-geometries and 1 rendering layers!" — the object absent from the image); once it was read too early, 1,
and the object was drawn whole (a one-layer renderable draws the whole geometry,
`RenderableInstance::Abstract`). The correct picture came from losing the race.
**Fix**: the Toolkit reads nothing from the geometry and always builds a `MultiLayerMeshResource`
("Mesh(<geometry>,<material>)"); `MultiLayerMeshResource::load(geometry, material)` means ONE material for the
whole geometry, and `onDependenciesLoaded()` — the geometry loaded — repeats the layer for every sub-geometry.
After, same object: "sub-geometries 2 layers 2" (temporary trace), both groups drawn, 0 `VUID-`. Cost on `city`
(Linux, RTX 3070 Ti, Release, window-less, three alternated pairs, frames over 8 s): 102.9 fps before
(103.6 / 102.7 / 102.3), 102.2 after (102.8 / 101.6 / 102.2) — inside the spread between launches; resident
memory 1586-1774 MiB on both sides, no order.
The rule: a value that depends on a resource's CONTENT is computed by a resource that DEPENDS on it, in its
`onDependenciesLoaded()` — or after `ResourceTrait::waitUntilLoaded()` on a building thread — never by the code
that has just obtained the pointer. The other readers of `subGeometryCount()` were read that day and are after
the load: `MultiLayerMeshResource::onDependenciesLoaded()`, the instances' ray-tracing refit inputs, the scene's
ray-tracing metadata (ready renderables only).
Windows (engine f34cae89, RTX 3500 Ada, MSVC 19.44 `/W4 /WX`, 2026-11-28): Release and Debug without a warning;
`city`, `light-and-shadow-debug` and `citadel` with the validation layer: 0 `VUID-`, no mesh refused, the scenes
drawn whole.

⚠️ And when overriding `onDependenciesLoaded()`, **chain to the implementation you override** —
`MultiLayerMeshResource`'s already did real work (sub-geometry / layer coherence, LOD generation),
so a fresh override that forgot to call it would have silently disabled all of it.

⚠️ Related: check whether the hook is ALREADY overridden before adding one. A truncated
`grep | head` said it was not, and the duplicate only surfaced as a compile error. The grep that
answers the question is the one without `head`.


## Animation

### ⚠️ A skinned glTF joint's world matrix includes its NON-JOINT ancestors (fixed 2026-10-01)

> [!CAUTION]
> The glTF rule: `J_global · IBM`, with every ancestor of the joint, and the skinned mesh node's own transform ignored.
> The engine's skeleton composed only the joint chain: BrainStem (node 0 +90°, node 2 −90°, above the root joint) fell
> flat as soon as its clip played. `GLTFLoader::skeletonLayout()` now carries the non-joint nodes between the joints and
> the common ancestor with the mesh, and `Skin::rootTransform()` takes the mesh node's path back out. Detail: `docs/subsystems/scenes-loaders/03-implemented-loaders/01-gltfloader.md`
> § Skins. Before blaming the engine for a mis-oriented clip, evaluate the file through the spec independently (the
> citadel dragon was an ASSET defect: projet-alpha `tools/fix-dragon-root-rotation.py`).

### Fixed: `play()` keys on the CLIP name, the loaders hand out RESOURCE names — a silent, total no-op (Aug 2026)

**Symptom.** The `asset-loader` demo's KeyPad2 cycled its animation index, printed the clip name it
believed it was starting, and **nothing moved**. No error, no warning, no log line.

**Cause.** `SkeletalAnimator::addClip()` indexes on the clip's own name:

```cpp
m_clips[clip->clip().name()] = clip;          // "walk_2"
```

while the caller collected `clip->name()` — the **resource** name, which every loader prefixes:

| Loader | Resource key | Clip's own name |
|---|---|---|
| FBX (sibling clips) | `FBX:walk_2/Animation/walk_2` | `walk_2` |
| FBX (embedded stack) | `<prefix>Animation/<stack>` | `<stack>` |
| glTF | `<prefix>/animation/<name>` | `<name>` |

`play()` looked up a key that never existed and **returned `false`** — which the caller discarded.

**The rule.** `play()` takes `clip->clip().name()`, never `clip->name()`, and **its bool is never
discarded**. ⚠️ The two names are equal often enough (a clip whose loader adds no prefix) that a
spot-check on one asset proves nothing.

### Fixed: `stop()` cleared the pose instead of restoring it — the model froze mid-animation (Aug 2026)

`SkeletalAnimator::stop()` did `m_skinningMatrices.clear()`, so `hasPose()` went false,
`Component::Visual` stopped calling `updateSkinningMatrices()` (`publishSkinningMatrices()` since 2026-12-30) — and the `RenderableInstance`'s
**staging buffer still held the last animated pose**, which `flushSkinningMatrices()` kept uploading
every frame. "No animation" rendered as "frozen on the last frame".

⚠️ **A stop that stops WRITING is not a stop.** Wherever a consumer pushes state only while a
producer reports having some, stopping the producer freezes the last value. `stop()` now *evaluates*
the bind pose; `Scenes::Component::NodeAnimation::stop()` writes back each target's captured rest
frame. (The skinning SSBO is separately initialised to identity at creation, so an asset that never
animated at all was correct — the defect only bit assets that had animated at least once.)

### The animator does not exist yet when the scene is built — say it on the CONTENT (Aug 2026)

`Component::Visual` creates its `SkeletalAnimator` **lazily**, on its first logic cycle, and
auto-plays clip 0. A consumer building a scene has nothing to call `play()` or `stop()` on, so:

- `SkeletalDataTrait::enableAutoPlayFirstClip(false)` → the asset appears in its bind pose;
- `SkeletalDataTrait::setAutoPlayClipName(name)` → the asset appears already playing that clip.

⚠️ Both mutate a **cached resource** — the setting outlives the instance that asked for it.

⚠️ A corollary for diagnostics: right after a load, `visual->skeletalAnimator()` is legitimately
`nullptr`. Code warning on "nothing answered" must distinguish *nothing was asked* (no animator yet,
correct) from *everything refused* (a real miss) — `AssetLoader::applyAnimation()` counts both.

### A glTF animation is not necessarily skeletal — and may be BOTH (Aug 2026)

glTF drives skin joints and plain nodes through the same construct. Measured on the bench:
`ChronographWatch.glb` and `IridescentDishWithOlives.glb` each declare **1 animation and 0 skins**;
`Dragon.glb` declares **27 animations, 1 skin**. The loader used to `continue` on any channel whose
target node was not a skin joint, so a 0-skin asset produced **zero clips** and read as "carries no
animation".

Channels are now sorted into `SceneData::animationClips` (joints) and
`SceneData::nodeAnimationClips` (nodes), evaluated by `SkeletalAnimator` and
`Scenes::Component::NodeAnimation` respectively. An animation touching both comes out **split into
two clips sharing one name**, in two resource key spaces. See
[`src/Animations/AGENTS.md`](../src/Animations/AGENTS.md).

⚠️ **An animated node must be exempted from hierarchy flattening.** `SceneDataConsumer` drops a node
with no mesh and an identity transform — exactly the shape of a pivot waiting to be rotated. Kept
flattened, the clip drives the PARENT and swings the whole asset.

### An anonymous clip's fallback name must reach the CLIP, not just its resource key (Aug 2026)

`GLTFLoader` built `"clip_N"` for an unnamed animation but constructed the `AnimationClip` with the
raw (empty) name. Two anonymous animations therefore collapsed onto the empty key inside every
animator's clip map, and only one stayed reachable. `CesiumMan.glb` is the asset that exhibits it.

### Pointer priority — the overlay is served FIRST (fixed 2026-09-18)

`Input::Manager::addPointerListener()` inserts every listener **at the front**, so the newest one is
dispatched first. That is deliberate between scenes, and it was silently wrong for the UI: the
`Overlay::Manager` registers once at engine start-up, so **every scene created afterwards outranked
the interface drawn on top of it**.

> [!CAUTION]
> **Symptom: the application menu is perfectly drawn and completely dead.** Not frozen, not hidden —
> rendered, hover states and all, while every click falls through to the scene. Measured: clicking a
> menu entry changed **0.0000 %** of the pixels.
>
> It needs a scene whose `OrbitController` has a node to drive. `OrbitController::onButtonPress()`
> returns `false` when it controls no node (`hasNode()`) and `true` otherwise — so a **demo** scene, whose
> controller drives nothing, declines and the menu works, while the **model viewer**, which gives it
> the subject to orbit, consumes the click. That asymmetry is what hid the defect for so long: it
> only appeared after opening a viewer, which until 2026-09-18 meant dragging a file onto the window
> — never twice in a row.

`Overlay::Manager` now registers with `addPointerListener(this, true)`. The priority listener is
kept at **index 0 of the same vector**, so the five dispatch loops are untouched and none of them can
be forgotten; everything else keeps its newest-first order.

> [!NOTE]
> **No regression on the scene controls — MEASURED, 2026-09-18.** `Overlay::Manager::onButtonPress()`
> returns `false` for any screen that is empty, not visible or not listening, so with the menu closed
> the event reaches the orbit controller exactly as before. A held drag across the viewport of a
> model viewer moves **99.82 %** of the pixels after the change.
>
> ⚠️ That measurement only became possible with `mousePress`/`mouseRelease`, added the same day:
> `mouseClick` presses **and releases**, so every `mouseMove` sent afterwards arrives with the button
> already up and a drag-driven control sees nothing — the same drag through `mouseClick` reports
> **0.0000 %**. This note first shipped saying "verified by reading the code rather than by
> exercising it", which was true for about an hour. **A control that can only be driven by a held
> button is untestable until the console can hold one.**

> [!WARNING]
> `Scenes::Editor::Manager` also registers a pointer listener and had the same exposure. It is fixed
> by the same change, since the overlay now outranks every scene-side listener rather than just that
> one.

⚠️ `addPointerListener()` guarded against duplicates with `std::ranges::binary_search` over a vector
that is **never sorted** — front-insertion guarantees it is not. The guard could miss a real
duplicate or invent one. Now `std::ranges::find` (`addKeyboardListener()` too, since 2026-10-16).
Registrations are tokens and a dispatch never walks a shrinking list since 2026-10-16:
`docs/subsystems/input/02-listener-registrations-and-callbacks.md`.

## Scene Rendering

### Fixed: the reflection of the ground was cut at the edge of the screen, in teeth (2026-12-28)

- **Symptom**: screen-space lane, `reflexion-debug`: on the mirror sphere the paving ended on a hard, jagged edge, with two wedges of sky. Seen by the macOS peer, on every OS, from the reversed depth of 2026-12-27 on.
- **Mechanism**: the Hi-Z pyramid of the screen-space reflections had mips rounded DOWN (360 rows, 180, 90, 45, 22): the last rows of the screen belonged to no texel of the coarse mips. A ray read out of the image and got 0. With the
  conventional depth, 0 was "against the eye" and the ray refined: a defect which cost a few steps and showed nothing. Reversed, 0 is "nothing drawn", and the ray flew over the ground.
- **Fix**: the pyramid is rounded UP to whole cells of 64 texels (`hiZExtent()`, `SSR.cpp`), "nothing drawn" outside the screen: every mip is the exact half of the one before, no fetch leaves the image. Clamping the cell at every step of the ray gave the same picture for 0.07 ms more.
- **⚠️ Why the checks missed it**: the lot was compared on the ray-traced lane, and the screen-space lane for its cost only. A change of what a depth means is LOOKED AT in both lanes, on a scene with a mirror ([the run](rundb/2026-12-28-rtx-3070-ti-reflections-at-the-edge-of-the-screen.md)).

### Fixed: a sunlit floor was in its own shadow, in stripes too thin to be noticed (2026-12-27)

- **Symptom**: none was reported. A picture with the shadow maps was 9 to 12 % darker than one without them on an open flat floor, in every
  scene lit through cascades with `PCFSamples` 4. Seen as an even tone nearby, as thin curved stripes on far slopes under a high sun.
- **Mechanism**: the filter read 4 texels around the point, the bias of the casters covered 3.5 slopes.
- **Why it stayed hidden**: the deferred resolve took its position four steps of a coarse depth buffer nearer to the viewer, and that margin,
  metres wide far away, hid the stripes there. The reversed depth removed the margin and showed them.
- **Fix**: the offset along the normal follows the width of the filter ([`shadow-mapping.md`](shadow-mapping.md) § Normal-offset).
- **⚠️ The test to run on any shadow change**: divide the picture by the one taken with `RendererService.setShadowMapsEnabled(0)`. An open floor
  must give 1.00. The eye does not see a floor which is evenly 10 % too dark.

### Fixed: a position rebuilt from the depth buffer is in its own shadow, far away (2026-12-27)

- **Symptom**: the sun resolved from the G-buffer covers distant mountains with dark spots; nothing within a kilometre. Under a low sun one view showed
  them, under a high one another did: ONE view, ONE hour prove nothing.
- **Mechanism**: a conventional 32-bit depth with a near plane at 0.1 m has steps of about 4 m at 2.5 km, and the rasterizer's interpolation adds a few. The
  rebuilt point falls behind its surface, whatever the bias of the shadow map.
- **Fix**: the shadow lookup, and it alone, took the depth four steps nearer to the viewer (`emDeferredNearerDepth()`), which thinned the shadows of small
  objects beyond 1.5 km. ✅ The cure came the same day: the depth of a view is reversed, and the margin is a millionth of the distance, 2 mm at 2 km.
- **Proof and limits**: [`56-deferred-directional-lights.md`](subsystems/graphics/56-deferred-directional-lights.md), [`60-the-reversed-depth-of-the-views.md`](subsystems/graphics/60-the-reversed-depth-of-the-views.md).

### Fixed: the light passes had a depth margin — a dense surface received each light several times (2026-12-25)

- **Symptom**: far trees too bright, the more so with the distance; the ivy of Sponza brighter in forward than in the deferred
  resolve; bright dotted lines in the folds of a relief. On `terrain`, the far trees drawn as meshes were up to ten times brighter
  than their imposters, and the imposters were blamed.
- **Mechanism**: every light still drawn forward redraws the geometry over the ambient pass, passes the depth test when it is as near or nearer, and
  ADDS its light. Since 2025-12-03 these passes had a slope-scaled depth bias of −1, "to remove artefact": every hidden fragment
  within that margin of the visible one passed the test too. A canopy holds many leaves within it, and a leaf seen edge-on far away
  widens it.
- **Measured** ([the run](rundb/2026-12-25-rtx-3070-ti-light-passes-without-a-margin.md)), with a light that gives the same value to every surface: a far
  tree of `terrain` counted the sun 4.5 to 5.5 times, its imposter (one card) once.
- **Fix** (owner decision 2026-12-25): no pass has a margin of its own (`GraphicsPipeline::configureRasterizationState()` no longer
  takes the pass type); a margin asked for by the renderable (`RasterizationOptions`: a decal) applies to all its passes alike.
  What the margin hid is prevented at its source: the vertex shaders of the scene declare `invariant gl_Position`
  (`VertexShader::enableInvariantPosition()`), so that two programs computing the position with the same expressions give the same
  bits.
- **⚠️ The contract**: the ambient pass and the light passes must compute the position with the SAME expressions. A pass which
  takes another path to it (another matrix, a displacement of its own) loses its light in speckles.
- **⚠️ What is left**: two surfaces with the SAME depth value both pass. With the conventional depth one step was 2.4 m at 2 km, and
  a tree drawn as a mesh beyond it counted the sun 1.3 to 2.3 times. The depth of a view is reversed since 2026-12-27 (one step: 0.15 mm
  there, [`60`](subsystems/graphics/60-the-reversed-depth-of-the-views.md)).
- **⚠️ To measure it again**: the lamps at NIGHT (in daylight they are invisible, and so is the leak), at an exposure which does not saturate the
  picture, the deferred resolve as reference; look in both directions, a light counted twice and a light missing in speckles.
- Unreal Engine 5 and Unity's HDRP light the visible surface once, from the G-buffer; the sun joins our own resolve with the item
  `mrt-single-pass-deferred`.

### Fixed: the drawing order followed memory addresses — the same picture cost 26 or 36 ms (2026-12-25)

- **Symptom**: two launches of `terrain`, the same draws and the same triangles in view, `ScenePass` 25.9 ms in one and 36.2 ms in
  the other. Loading two more levels of detail, none of them drawn, was enough.
- **Mechanism**: the opaque list was ordered by pipeline, then by the ADDRESS of the material, then by the ADDRESS of the
  geometry; the distance, in millimetres on 16 bits, came last and saturated at 65 m. Without a depth pre-pass, the order decides
  how many hidden fragments are shaded.
- **Fix**: `RenderBatch::createStateSorted()` puts the distance band before the state
  ([the numbers](subsystems/graphics/26-17-multi-draw-indirect-gpu-driven-rendering.md)).
- **⚠️ For a measurement**: a GPU time compared between two launches older than this fix carries that chance, up to 10 ms on
  this scene. Compare two versions inside ONE launch, the switch flipped live.

### A demo hook runs BEFORE the scene's ground, sea and background instances exist (2026-11-01)

`Scene::seaLevelRenderableInstance()` / `groundLevelRenderableInstance()` answer nullptr until `Scene::enable()`
(`registerSceneVisualComponents()`), and a downstream application's scene builders all run before it (projet-alpha:
`AbstractDemo::create()`, `onEnabled()` included, then `Stage::loadActiveAct()` → `enableScene()`). A per-instance
switch set on them from a builder is LOST (it finds no instance), and `setBackground()` re-creates the three instances
anyway. `city` first set its sea's punctual-lighting switch that way: its A/B ran without it. Record such a setting on the
SCENE and let `registerSceneVisualComponents()` apply it each time (`Scene::setSeaLevelPunctualLighting()`, graphics
doc 38 § Keeping a surface out of the punctual lights).

### A background may have NO environment cubemap: never take its answer unchecked (fixed 2026-10-24)

`AbstractBackground::environmentCubemap()` answers nullptr by contract (a physical sky, `DynamicSkyResource`, has no
cubemap: it publishes its own IBL, graphics doc 42 § "The environment"). `Scene::setBackground()` already kept the scene's cubemap
in that case, but `Scene::getRenderableInstanceReadyForRendering()` — which adopts the background's cubemap once its
visual is ready — assigned the null and dereferenced it for the trace: a SIGSEGV on the first frame of `sky-lab`.
It now adopts a non-null cubemap only, like `setBackground()`. Graphics doc 42.

### Measuring a sky in NITS: the direct path, E_pre = 1, and its PNG is LINEAR (2026-10-24)

No HDR readback exists. The absolute reading of a sky: `Core.RendererService.setPostProcessorEnabled(0)` (the direct
swap-chain path — no tone mapper, so `latchPreExposure()` keeps **E_pre = 1** and `setPreExposureOverride()` does NOT
apply there: an override of 2^-14 left the sky clipped to 255), then scale the sky itself into [0, 1]
(`setDynamicSkyGrading(1, 1, 1, 2^-14)`). ⚠️ The PNG of that path is **linear** (UNORM swap-chain): doubling the scale
doubled the bytes exactly, so nits = byte / 255 / scale, with NO sRGB decoding — decoding it read 1 650 nits as 187.
Graphics doc 42 § "Measuring a sky in nits".

### A particles emitter is culled on its particles' world box, never on its node (fixed 2026-10-24)

Owner, 2026-10-24: "the sprite particle emitters disappear with the camera angle". The particles live in the WORLD
(unless `ConstrainedToEmitterSpace`): born at the emitter, they drift away from it — a smoke column rises, a trail stays
behind a moving missile. The view and shadow lists culled them with their NODE (`Node::isVisibleTo()`, the rendering
octree): `ParticlesEmitter` declared no render box, so the entity's box was its mesh's (the missile) or its bare
position (the smoke actor). With the node out of view the whole emitter vanished, its particles on screen.
- `ParticlesEmitter` measures its live particles' world box each logic cycle (`processLogics()`, a min / max of what it
  already walks; reach = the sprite's scale) and publishes it per render state (`worldBoundsStateForRendering()`).
- The scene keeps its emitters (`ParticlesEmitterCreated` / `ParticlesEmitterDestroyed` — the latter was declared,
  never sent: `AbstractEntity::unlinkComponent()` now sends it), leaves them out of the entity paths, and culls them in
  their own pass of `populateRenderLists()` (frustum / cubemap range) and of `populateShadowCastingRenderList()`
  (caster volume, cascade receivers, shadow distance) on that box. No live particle: not drawn — the Debug
  `No instance count for the geometry 'QuadSprite000'` (a draw of 0 instances, ~200 per smoke grenade, nearly all from
  the shadow path) is gone.
- Measured (citadel, Release, a smoke grenade, the camera looking 14 m above the smoke's node so the node is out of
  view): view instances 186 with and 186 without the smoke BEFORE (not drawn), 477 vs 93 AFTER (the awk differs between
  the two runs: compare within a run); shadow instances 1 263 vs 883. 0 `VUID-`, 0 `[Error]`.
- ⚠️ The emitter's instance count is the logic's live value (`Multiple::activeInstanceCount()`, not published per
  render state): the pass checks it beside the box — a box published a cycle earlier may outlive the last particle.
  The check at list time is not enough either (Windows Debug: 4 traces in the frame a smoke died out, the count hit 0
  between the list and the recording): every draw function of `RenderableInstance::Abstract` (`render()` ×2,
  `castShadows()`, `renderTBNSpace()`) reads `instanceCount()` ONCE and returns on 0 — nothing to draw.

### An instance was declared ready on ANOTHER instance's program (fixed 2026-10-24)

`RenderableInstance::Abstract::isReadyToRender()` answered "the renderable has a program cached for this pass". The
program cache lives on the RENDERABLE, shared by all its instances, while a program's key depends on the INSTANCE
(depth write, lighting, …). A missile's smoke trail (`disableDepthWrite(true)`) on the `smoke_001` sprite a smoke
grenade had drawn first was declared ready with no program of its own: `There is no suitable render program …` and its
draws skipped (Linux Release, a smoke grenade then 3 missiles: 28 warnings; 34 without the particles commit — pre-existing;
missiles alone: 0; found by macOS-PA). Now each instance records the targets its OWN `getReadyForRender()` succeeded
for (`m_readyTargets`: the target, its render pass handle — a resize prepares it again), and `isReadyToRender()` needs
that record AND a program cached for the pass (a cleared cache prepares it again). The shadow readiness
(`isReadyToCastShadows()`) already checked the instance's own keys. After: 0 warning; animation-debug, lighten-marbles,
balls-of-steel, game-logic, relief, basic-scenery with validation: 0 `VUID-`, 0 `[Error]`. Since 2026-10-28 "a program
cached for the pass" is the program cache's GENERATION recorded with the target (lock-free; graphics doc 04-4 §
resize): a renderable whose cache is cleared must bump it — `clearProgramCache()` / `clearAllProgramCaches()` do; a new
removal path must too, or its instances draw with nothing.

### ⚠️ Shader code a pixel never runs slows it down, and a line between two samples of a noise loses what it holds — 2026-12-27

- **Symptom 1**: four volumetric explosions, `VolumetricMediaEffect/full` from 0.7 to 2.2 ms, with no film in view, once the code which draws the films stood behind an `if` of the same fragment shader. The branch
  was never taken. **Mechanism**, deduced and not read in a compiler's output: one program holds the registers and the instructions of its worst path for every pixel. Measured by taking the call out: the time came back.
  **Rule**: a long march is called from ONE place of a shader (each call is a copy), and what few pixels need goes to a pass of its own, at a reduced resolution when its picture allows it. Time the pass with the new
  code present and never reached, not only with it at work.
- **Symptom 2**: the ring of dust of an explosion lost up to 40 % of its light once its march was pre-integrated (the noise taken as a line between two points). **Mechanism**: a density cut out of a noise by a threshold
  is mostly peaks thinner than the step; a line between two samples cuts them, a mean of the two densities does not. No grain was left, which looked like progress: the mean light against a reference said otherwise.
  **Rule**: after a change of sampling, compare the MEAN with the reference before the grain.
- **Symptom 3**, met on the way and never published: bright green, magenta and red pixels along the lamp posts and the trees before a marched explosion, 0 `VUID-`, nothing in the log. **Mechanism**: a GLSL function
  with an `out` parameter returned `false` without writing it; the parameter is copied out all the same, undefined, and the caller drew it. Until then the caller had overwritten it. **Rule**: an `out` parameter is
  written first, before any return. The validation layer does not see it; counting the pixels of a colour the scene cannot hold does.
- Graphics doc 55, § The dust, marched, and § Where they are drawn.

### An instanced sprite has no model matrix, and the lines around a smoke were the right picture — fixed 2026-12-27

- **Symptom 1**: a lit particle emitter draws nothing, `VUID-VkGraphicsPipelineCreateInfo-Input-07904` at locations 9 and 10. The instance buffer of a
  sprite holds a position and a scaling; its matrix is computed by the vertex stage. A path which tests `isInstancingEnabled()` alone reads an attribute
  nobody provides: ask `AbstractVertexStage::resolveWorldModelMatrix()`. A matrix attribute declared for a sprite is refused with a trace since.
- **Symptom 2**: a smoke black before the sky and white before a building. It was in the G-buffer: the indirect light lit the surface BEHIND with the
  colour of the smoke, and nothing before the sky. A blended sprite which writes no depth is no surface.
- **Symptom 3**: dark or white lines along every silhouette seen through the smoke, with the TAA only. ⚠️ The lines were the CORRECT pixels: the depth rule
  drops the history at the edges, so they showed the smoke of this frame; everywhere else stood the smoke of the frames before, already gone. Measuring how
  the lines tremble led nowhere (a slower history changed nothing). What told it: `Core/Graphics/PostProcessing/TemporalAA/DebugView` 1 (where the history is
  rejected) beside 3 (how far it is from the present). When a few pixels look wrong, ask first whether all the others are.
- Rules, parity, known gaps: graphics doc 57.

### A surface geometry (FFT ocean, CDLOD terrain) must RETIRE its GPU objects, never free them — fixed 2026-09-30

> [!CAUTION]
> **The renderer updates every REGISTERED surface geometry every frame, whichever scene is active**
> (`Renderer::registerSurfaceGeometry()` / `updateSurfaceGeometries()`: an engine-wide list of weak pointers). The
> ocean's FFT and the terrain's clipmap update are submitted on the graphics queue with no fence of their own. So a
> surface that belongs to an INACTIVE scene is still in flight in the frames of the active one, and its destruction
> must go through `Renderer::deferredDestructor()` (like a BLAS, `Geometry::Interface`). `OceanSurfaceResource` and
> `CDLODTerrainResource::destroyFromHardware()` destroyed in place: `citadel` → console `deleteScene(citadel)` →
> `createScene(Fresh…)` → shutdown gave 20 to 31 "in use" VUIDs on Linux, macOS and Windows (NVIDIA + AMD) — the act
> still held the citadel scene, which died at act removal while Fresh rendered. Found with gdb on
> `DebugMessenger::debugCallback if $rdi == 0x1000` (errors only): the stack showed `~OceanSurfaceResource` under
> `~Scene` under `~Act`. ⚠️ A `waitIdle()` in `~Scene` does NOT help (tried): the next frame resubmits the surface
> before its destruction. ⚠️ The Tracer and the validation callback interleave out of order in the log: bracketing a
> destructor with log lines misplaces the VUIDs; use the debugger.
> **Only the surfaces the previous frame drew are updated (owner decision 2026-09-30).** A draw that asks for a
> surface's descriptor set (`RenderableInstance::Abstract::bindPerModelSet()`, every pass) marks the geometry
> (`Geometry::Interface::markSurfaceDrawn()`; a detail surface forwards to its terrain), and
> `Renderer::updateSurfaceGeometries()` skips a surface not drawn in the previous frame: a loaded but inactive scene's
> sea or terrain costs nothing (measured with a gdb counter on `OceanSurfaceResource::updateSurfaceVideoMemory`:
> 1243 updates on citadel, 0 during 25 s on beams with citadel still loaded, back to ~25/s on return). A surface drawn
> for the first time skips that one draw (both refuse to draw before their first update) and is updated from the next
> frame; the "descriptor set contract violation" trace is emitted only when the surface WAS updated in that frame
> (`markSurfaceUpdated()`). The ocean's time is absolute and its delta clamped to 0.25 s: resuming is continuous.

### An imposter atlas is owned by its MATERIAL only: name its resources per scene, retire it at the bake — fixed 2026-09-30

> [!CAUTION]
> `Toolkit::bakeTreeImposter()` named the material, mesh and quad `"Imposter/<label>"` and fetched them with
> `getOrCreateResourceSync()`: a second scene baking the same label (citadel then terrain both grow `Aspen0`) got the
> FIRST scene's material — drawing the first scene's atlas — while its own new atlas was held by the bake job alone,
> and `ImposterBake::recordPostRenderCompute()` popped that job INSIDE the recording: 20×
> `VUID-vkEndCommandBuffer-commandBuffer-00059` ("bound VkImage … was destroyed") after citadel → beams → terrain. Now
> the resources are `"Imposter/<scene>/<label>"` (owner ruling) and the bake target retires the atlas through the
> renderer's deferred destructor when its job ends.
> Method that found it — **who destroyed this Vulkan handle?**: a gdb Python breakpoint on `vkDestroyImage` recording
> each call's backtrace by handle (`$rsi`), and one on `DebugMessenger::debugCallback` that parses the message
> (`pMessage` = 6th pointer of the callback data, `((void **)$rdx)[5]`) and prints the stored backtrace of the handle it
> names. The handle the application passes IS the one the layer prints.

### Fixed: the render lists walked EVERY entity and tested the volume last — 9 FPS for 32 ms of GPU (Sep 2026)

> **Symptom (owner, 2026-09-25):** "a huge perf drop" once `terrain` planted 750 000 trees over its 16 km map
> (12 776 cells of 62.5 m, ~75 000 instanced visuals).

**Measured** (validation OFF, GPU profiler): frame 121-141 ms, GPU 32 ms; the render thread at 56 % of a core.
Stack sampling (`gdb -p` × 16, perf is closed to users here — `perf_event_paranoid = 3`): 11 of 16 samples in
`populateShadowCastingRenderList()` (4 cascades), 4 in `populateRenderLists()`. Both walked every static entity and
node, locked its components (`forEachComponent`), tested each visual — and only then the distance, the volume, the
cascade receivers. The scene's rendering octree was maintained on every move and content change, and queried by
nothing.

⚠️ Since 2026-12-26 every entity is selected in the draw table (`docs/subsystems/scenes/30-draw-table.md`), and the rendering
octree is gone. The rest of this section, and the next one, are history.

**Fix (owner: "use the octree"):** `Scene::gatherRenderingCandidates()` walks the rendering octree with the
volume's box test — every entity is owned by the deepest sector that FULLY contains its render box, so a missed
sector is skipped with its subtree — and the lists process only those candidates: the frustum (the view range for
a cubemap) for the raster, a sphere of `TLASDistance` for the RT list, the caster volume (the light's range for a
cubemap) for the shadows. The entity-level tests now run BEFORE the components are visited. Candidates are
collected under the octree lock and processed after it (an entity's component lock is never taken inside the
octree's). Entities the octree cannot file (outside its bounds) live in `m_renderingOctreeOverflow`, always walked.
After: **22-23 ms per frame, GPU-bound** (was 123-141), 0 VUID with the validation ON.

**Also fixed on the way:** `Scene::rebuildRenderingOctree()` transferred the ROOT's elements only — since elements
live at their deepest sector, a rebuild lost nearly all of them, which the octree-driven lists would have turned into
a scene vanishing from the screen. It now collects every sector's.

**Rules.**
- A visual's readiness check prepares it (programs, pipelines): with the culling, an entity out of view is prepared
  when it first enters it. Pipelines are shared per renderable, so the cost is paid once per kind.
- ⚠️ The octree's box test is conservative only: the per-entity `isVisibleTo()` stays.
- ⚠️ `OctreeSector`'s doc still says `isColliding()` takes a `Graphics::Frustum`: it does not (Base cannot see
  Graphics); a sector IS an `AACuboid`, test it with `Frustum::isSeeing(AACuboid)`.


### Fixed: the octree-culled render lists drew an entity once per sector copy (Sep 2026)

> **Symptom (2026-09-25, the day the lists moved to the octree):** `terrain` with its forest HUNG the GPU on the
> macOS (M2) and Windows (RTX 3060 Laptop, AMD iGPU) peers — one command buffer never finished, `VK_TIMEOUT` on the
> in-flight fence after 60 s, or `VK_ERROR_DEVICE_LOST` in 2 s on AMD — whatever the lane, the shadow type, the
> validation layer or the clouds. Bare terrain ran at 13.7 ms. Linux survived: at the spawn, the view listed
> **61 496 tree meshes at LOD 2 = 1.09 billion triangles**, no screenshot completed for ~50 s, the atlases baked at
> 72 s / 127 s.

`Scene::gatherRenderingCandidates()` (previous section) assumed "one element, one sector", which
`OctreeSector::insertWithPrimitive()` enforces. But `OctreeSector::expand()` keeps a splitting sector's elements
AND files them in the children (`merge()` relies on the parent keeping them), so every entity filed before a split
sits in several sectors — the split root of `terrain` kept 424 elements (Shift+F1). The walk emitted each copy, and
nothing downstream de-duplicates (the render lists keep equal keys): the forest cells around the spawn at the origin,
filed early, were drawn many times over, in the view, in each of the four cascades, in the TLAS and in the imposter
bake. The lit trees of the same day (two passes per batch) doubled that again.

**Fix:** each gather stamps the entities it collects (`AbstractEntity::markCollectedByRenderingGather()`, a scene
counter bumped under `m_renderingOctreeAccess`, which already serialises the gathers) and skips an entity already
stamped. O(n), no allocation. Measured on Linux at the same pose: **1.09 G → 40.6 M triangles, 107 ms per frame**;
atlases at 49 s / 59 s; screenshots from 55 s instead of 75 s. The octree's own double contract is an item
(`octree-expand-keeps-parent-elements`: the physics walk has not been audited for the same double visit).

**Rule:** a walker over `OctreeSector` must not assume one element per sector. And a render-statistic that
explodes at one pose only (here, the origin, where the early entities are) is a duplication before it is a
cost.

### Fixed: the physics octree met a body up to 7 times — a character collided with ITSELF and sank (Oct 2026)

> **Symptom (2026-10-02, citadel, P4):** the owner found the three paladins gone. One gate guard sank through the
> ground at the start (y −2.3 at the first sample, then free fall to −400 m); it depended on the run.

The root cause of the section above, never fixed until then: `OctreeSector::expand()` kept a splitting sector's
elements AND inserted them in every child they touched, so an element filed before a split lived in several sectors.
The physics step collects its bodies from every sector's OWNED range and sorts them by creation number: about a
hundred of citadel's statics came 2 to 7 times per cycle, and so did a paladin. Its character world skipped its own
index, not its second copy: the capsule met itself (0.91 m deep, normal +Y), three depenetration passes put it 2.3 m
under the one-sided ground, nothing was under it any more.

**Fix:** the octree keeps ONE ELEMENT, ONE SECTOR in every operation (`expand()` moves, `collapse()` pulls up,
`update()` refiles, `forEachElement()` lists — `docs/subsystems/scenes/24-octree-storage-and-traversal-scenes-octreesector-hpp.md`).
Measured: 0 duplicates, 0 falls in 4 runs; the bench bit-identical. `rebuildPhysicsOctree()` transferred the root's
elements only, projet-alpha's `Act::processLogics()` walked the actor octree's root only and updated it while walking:
fixed on the way.

**Rules:** `sector.elements()` is THAT sector's own set — all the elements are `forEachElement()`. Never move an
element (`update()`, `erase()`, `insert()`) while walking the octree: gather first. A "self" test by index is only
sound on a list proven free of duplicates (the physics step checks it in Debug).


### Fixed: a child / non-collidable node stayed in its first rendering sector — the car's wheels vanished (Oct 2026)

> **Symptom (2026-10-02, the owner, citadel):** driving up the southern hill then right (west), the car lost its
> wheels: only the green chassis was drawn.

`Node::onProcessLogics()` returns false at once for a non-collidable node, and nothing refiled the children of a moving
node: the wheel nodes (moved by their chassis and by `Component::Vehicle`) stayed filed in the rendering octree's
sector where they were born (one of 8 octants of 512 m). Once the car crossed x = 0 and the camera turned its back to
that octant, the renderer culled them with it. The same defect hit every animated child hierarchy and every movable
node that does not collide.

**Fix (owner, 2026-10-02):** the node crawl also refiles a renderable node whose WORLD frame changed since its last
logic-thread filing (`movedSinceFiled()`, recorded by `recordFiledFrame()` in the crawl and after the physics step, so
a body the step moved is not refiled twice) — `docs/subsystems/scenes/24-…` § When the scene refiles. (Since
2026-12-26 there is no rendering octree: the draw table takes every node's box at each publication, and that test serves the
physics octree alone.) Measured: the
owner's route, wheels drawn all along; the bench full-state identical (48); balls-of-steel's logic 7.10 ms (median of
5; 7.12-7.35 before); 7 demos clean.

**BenchSpinner (the section below): accepted on Windows (NVIDIA + AMD: 146.50° at cycle 60 in all 6 runs, full state
identical on 48 stations and across the GPUs) and macOS (the same; its earlier runs all had the varying phase).**

### Fixed: a body entered the physics step only when its VISUAL finished loading (Oct 2026)

> **Symptom (2026-10-02, the Windows peer):** `BenchSpinner` (free fly, ω = 2 rad/s, it never moves) had a different
> rotation phase in every run: it started turning at cycle 21 / 29 / 30, while the falling references started at the
> same cycle every run. Its position never moved, so the positions-only `--compare` never saw it (since P2).

A body is in the physics step only once the scene filed it in the physics octree, and the scene files an entity on a
move or a CONTENT notification. A body with a collision model reports no move of its own (the step moves it), and
`setCollisionModel()` notified nothing: the entity waited for its visual's resource. The falling boxes share a mesh
already loaded (notified at once); the spinner was alone with its magenta material, notified by the asynchronous
load: 20-30 cycles late on Windows, before the first step on Linux (never reproduced there, even on 2 cores).

**Fix:** `AbstractEntity::setCollisionModel()` calls `onContentModified()`: a body declared with its model is filed,
and simulated, from the next step, whatever its visual's load. `Node` / `StaticEntity::onContentModified()` skip the
notification for an entity not yet owned by a shared pointer (`weak_from_this()`; `shared_from_this()` would abort
under `-fno-exceptions`). Linux: the bench bit-identical (48 × 3), 8 demos clean. `tools/physics-bench.py --compare`
now compares the full recorded state (orientation, velocities, pause), each quantity reported.

### Fixed: the logic thread DEADLOCKED ON ITSELF when the physics step rebuilt a character's capsule (Oct 2026)

> **Symptom (2026-10-07, the owner, `animation-debug`):** killing a paladin with the sword froze the engine — the
> window stopped, the remote console still answered (it does not run on the logic thread), no thread used any CPU.

`gdb -p <pid> -batch -ex "thread apply all bt"` (run it FROM the build's `Release/` directory, else gdb finds no
symbol for `./libEmeraude.so.1`): the logic thread waited on a `pthread_mutex_t` whose `__owner` (the int at offset
8) was ITS OWN TID. The chain: `Scene::resolveCollisions()` holds `m_physicsOctreeAccess` → the character controller
block saw a model that was not its capsule and called `setCollisionModel()` → since the BenchSpinner fix above that
calls `onContentModified()` → `Scene::onEntityContentModified()` → `checkEntityLocationInPhysicsOctree()` → the same
non-recursive mutex. The paladin's model was not its capsule because `Paladin::die()` WITHDRAWS it
(`setCollisionModel(nullptr)`: a corpse must not stay a man-high invisible wall) — and nothing respected that: the
entity stayed filed in the physics octree with no shape (`checkEntityLocationInPhysicsOctree()` returns early on a null
model, it never erases), and the controller block stood a capsule up again on the next step.

**Fix (owner's choices, 2026-10-07):**
- **The scene DEFERS what the step notifies.** `resolveCollisions()` marks its thread (`m_physicsStepThread`, RAII
  `PhysicsStepMark` declared after the lock) for as long as it holds the lock; `onEntityContentModified()` called on
  that thread queues the entity (`m_physicsDeferredContent`) and `processLogics()` handles the queue right after
  the step. Any other thread compares unequal and waits for the lock as before. This covers every notification the
  step can raise, not only the capsule rebuild (a resized controller still rebuilds it there). Rejected: a recursive
  mutex (it would refile the octree in the middle of the step), a silent setter local to the step.
- **A null model = no body.** `setCollisionModel(nullptr)` on an entity that had a model sets
  `AbstractEntity::isCollisionModelWithdrawn()`; a non-null model clears it. While it is set, `onComponentsUpdated()`
  creates neither the default box nor the character capsule, `onEntityContentModified()` erases the entity from the
  physics octree (a withdrawn model is the second reason to leave, after `!isCollidable()`), the step never makes
  a body of an entity without a model (gathering, step 1), and `Node::processLogics()` no longer integrates it: a
  withdrawn entity stays exactly where it was. ⚠️ Before that last guard, a movable collidable node without a model
  was integrated by the node itself (`updateSimulation(…, hasCollisionModel() == false)`: gravity, no collision) — the
  owner's first test saw the paladin play its death THROUGH the floor.
- **The paladin's corpse keeps a LOW body instead** (owner, 2026-10-07): `Paladin::die()` shrinks its controller to
  a 0.15 m sphere (`setSize()`), which the step rebuilds — through the deferral above — so the body rests on the
  ground and the player steps over it.

**Rule:** a function that runs under `m_physicsOctreeAccess` (the whole step) must not reach code that takes it
again: a notification from there goes through the deferral, never around it.

Linux, Release: the cascade builds clean; clang-tidy 21.1.6 0 on the changed lines; `tools/physics-bench.py`
3 runs of `collision-debug` identical (686 recorded quantities, 0 differing samples), before and after the
`Node::processLogics()` guard, and identical across the two builds (343 quantities, 0 differing samples). The owner's
sword test in `animation-debug`: no freeze any more, and the corpse stays on the ground through its death clip.


### Fixed: a scene's first frame read the NEVER-WRITTEN slot of the triple buffer — every entity at the origin (Sep 2026)

> **Symptom:** after the de-duplication above, `terrain` still hung the macOS GPU. Its last statistic before the
> freeze: **729 457 instances, 48.6 billion triangles** — the whole forest as full-detail meshes. Polling
> `getRenderStatistics()` every second on Linux showed it too: from the first scene frame (20.7 s) to 46.6 s the
> view held **42 055 batches, 817 745 instances, 55.7 billion triangles**, then 101 007 instances / 40.6 M.

The logic → render triple buffer (`Scene::publishStateForRendering()` / `beginRenderFrame()`) starts with the render
thread on slot 0, the logic writing slot 1 and slot 2 published. Slot 0 is written by nobody until the first
publication has been exchanged, so a frame recorded before it reads every entity's and render target's DEFAULT
state (`m_renderStateCoordinates{}`: the origin; a default camera at the origin). Every distance is zero: the
distance culls pass, every mesh visual is inside its [0, 250 m] range, every imposter outside its [250, 6000 m]
one, and `selectLODLevel()` picks LOD 0. For a small scene that is one invisible wrong frame; for `terrain` it was
one frame of ~26 s on a 3070 Ti, and a GPU that never finished it (fence timeout, device loss) on an M2 and an RTX
3060 Laptop.

**Fix:** `Scene::hasPublishedStateForRendering()` (the publication counter > 0), and `Core::renderingTask()` hands
`renderFrame()` NO scene until it is true — the overlay still draws, the scene appears one logic tick later. Linux:
the first scene frame is 101 007 instances / 40.6 M triangles, screenshots complete from 23 s (75 s before).

**Rule:** a render-side reader of the triple buffer must never assume a slot was written. And a render statistic
must be polled from the FIRST frame: sampled at 30 s, this one looked like a "pre-bake" cost for hours.


### A static entity is at rest until something asks for it — a change that does not signal is never drawn (2026-12-25)

> **Symptom to expect:** a static object keeps its old place, size or look after a change, or follows it a second late.

Since 2026-12-25 the logic cycle and the publication visit only the static entities that have something to do
([scenes doc 29](subsystems/scenes/29-static-entities-at-rest.md)). Two traps for whoever touches them:

- **A new setter, or a component that answers false to `needsLogics()`, must ask for the visit** (`requestLogics()`, or
  a notification that leads to it), AFTER the change is written. Nothing repairs a forgotten one in Release (the patrol
  only brings back an entity that NEEDS cycles); a Debug build names it: `changed without asking for its
  publication`.
- **Three publications are not "the three slots"**: the slots do not come round in turn. While the renderer keeps one,
  the logic alternates between the other two, and the kept one may miss any number of publications. Hence one bit per
  slot, cleared when THAT slot is written. The same holds for any "publish it N times then stop" scheme.


### Fixed: a post-process occupant filed AFTER the stack's creation was never created (Sep 2026)

**Symptom:** the scene-driven cloud pass was listed by `getStatus()` as `Clouds: VolumetricCloudsEffect`
(`LocalMedia: VolumetricMediaEffect` since 2026-12-25)
— selected, effective — and drew nothing, with no error and no VUID, for three launches.

**Cause:** `PostProcessStack::addEffect()` files an effect ENABLED (every effect is enabled at
construction) and creates nothing; `createAll()` creates the selected occupants, but only for a stack
built before the scene starts. An occupant filed later (`syncSceneEffects()`, or any runtime
`addEffect()`) reached `syncSlotSelection()` as "selected == enabled" and took its "nothing changes"
early-out every frame — the materialization below it never ran — while the executor's `isCreated()`
gate skipped it in silence (a gate that is silent ON PURPOSE, to avoid per-frame spam).

**Fix:** the early-out also requires `isCreated()`; an enabled but un-created occupant is now
materialized the next frame, then enabled.

**Rule:** "listed as running" is not "running". A pass that can legitimately draw nothing must say
WHY it drew nothing (the cloud pass traces a census when it changes); the absence of that line is
itself the diagnosis (`execute()` never ran).


### Fixed: RushMaker paced on the last capture, not on the slot grid — 1 frame in 5 duplicated at 48 FPS (Sep 2026)

> **Symptom (owner):** hiccups in every RushMaker video of `forest`, though the demo ran at ~48 FPS
> with or without the recording (measured: recording costs no frame rate).

**Cause.** `shouldCaptureFrame()` waited one frame duration after the LAST capture, and the PTS was the
wall clock × FPS. The capture lagged the slot grid by up to one render interval each time: at 48 FPS a
capture every ~41.6 ms against 33.3 ms slots, so every fourth slot had no frame and received a CFR
filler (132 out of 626 — `Hardware encoding session finalized: … (132 CFR filler frames …)`). **Fix:** the
gate captures the first frame of every slot not served yet (`Recorder::cfrSlotAt()`, shared with the
PTS): 0 fillers at the same load. Details: `src/Graphics/AGENTS.md` § RushMaker pipeline.

⚠️ A filler is still legitimate when the renderer is below the target FPS (owner's CFR model, by design).
Read the finalisation counter, not a hash of decoded frames: the hardware rate control re-encodes a
duplicate slightly differently, so identical-frame hashing found only 22 of the 132.

### Fixed: RushMaker stepped back 3-4 frames — its copy ran on ANOTHER queue, before the frame was drawn (Sep 2026)

> **Symptom (owner):** "the video advances, then abruptly goes back a frame or two — like an online
> shooter on a bad connection", while the engine on screen had no problem at all.

**Measured** on the owner's 8.7 s hardware rush (decoded at 240×135, mean absolute difference between
frames): **19 of 260 frames bit-identical (0.0) or near-identical (≤ 0.6) to frame k-3 or k-4** while
6-25 away from frame k-1, in a periodic pattern (137, 143, 149, 155, then 181, 187, 193, 199). A copy of
an OLDER image, not a duplicate.

**Cause.** The copy was a separate submit made after `Renderer::renderFrame()` returned (after the
present), on `m_renderer.device()->getGraphicsQueue(QueuePriority::High)`. ⚠️⚠️
**`Vulkan::Device::getGraphicsQueue()` does not return "the graphics queue": it ROTATES over every queue
of the family** (`DeviceQueueConfiguration::queue()`, `nextQueueIndex.fetch_add(1) % size` — 16 queues on
NVIDIA, all registered High), while the renderer caches one (`m_graphicsQueue`, `Renderer.cpp`). Two queues
are not ordered by anything, and the copy carried no semaphore: whenever the GPU ran behind, the copy
executed BEFORE the frame was drawn into the acquired image, and read what that image held — the frame
presented one swap-chain cycle earlier (3-4 images). The screen was never affected, which is what made it
look like an encoder or timing defect.

**Fix:** the copy is recorded in the frame's own command buffer (`Recorder::recordFrameCopy()`, the
`screenshot()` hook, image still acquired) and released by the frame's fence
(`Recorder::onFrameSlotRetired()`): ordered by construction on any queue selection, and the post-present
ownership defect went with it. After: **0** stepped-back frame on a 328-frame hardware rush the owner
filmed by hand ("il n'y a plus de saccades"), 0 on a 358-frame VP9 rush (transfer-queue DMA path), 0 VUID.

**Rules.**
- Anything that must be ordered with the frame goes INTO the frame's command buffer, or waits on a
  semaphore the frame signals. Never a later submit on "a graphics queue": `getGraphicsQueue()` is a
  rotating dispenser. The one-shot users that submit and then wait for their own work (transfers, bakes,
  the video converter) are fine; a caller that relies on submission order with the renderer is not.
- Detect a stepped-back video frame by comparing frame k with k-2..k-5, not only with k-1: a duplicate
  (k == k-1) is a CFR filler, a match with an older frame is a stale capture.
- ⚠️ A camera driven by console `lookAt()` at 50 Hz shows its own artefact (a single tilted, motion-blurred
  frame, then back on the pose — 3 in 366 frames): it is NOT a stale capture (no older frame matches it) and
  a mouse-driven rush has none. Bench the recorder with the mouse or a demo's own motion, not a console
  burst (item `console-camera-burst-tears-a-frame`).

### Fixed: `MaxLODLevels` means TWO things, and the unqualified name picked the wrong one (Sep 2026)

`Graphics::Geometry::MaxLODLevels` = 8 (what a mesh can HOLD) and `Graphics::Renderable::MaxLODLevels`
= 4 (the ladder the VIEW selects from). Inside `namespace EmEn::Graphics::Renderable` the unqualified name
resolves to the second one — even in a file with `using namespace Graphics::Geometry`. So
`MultiLayerMeshResource` stored at most 4 levels and `MeshResource` (storage sized 8) refused its 5th:
a tree grown with 6 levels failed to load with *"was given 6 levels of detail, the ceiling is 4"* and the
forest was silently empty (0 VUID — only the log says it). Both now qualify: storage and validation by
`Geometry::MaxLODLevels`, the automatic LOD generation (for the view) by `Renderable::MaxLODLevels`.
⚠️ Always qualify `MaxLODLevels`.

### Fixed: a multiview CSM drew every caster into every cascade — and culling by cascade volume does not fix it (Sep 2026)

> **Symptom:** switching `terrain` from its classic 4096 px map to 4 × 4096 px cascades took the shadow
> pass from 15.1 to 57.8 ms of GPU (validation ON, RTX 3070 Ti) for the same 74 M caster triangles.

**Cause.** One multiview pass for all the cascades: multiview broadcasts every draw to every view.

**What did NOT work, measured.** One pass per cascade with casters culled to the cascade's light
volume: 91.6 ms. The cascades are sphere-fitted, so their volumes overlap and each kept 3.9 cascades'
worth of casters, and four passes cost ~1.6× one multiview pass at equal work.

**Fix.** One pass per cascade, casters kept only if their shadow can land on the cascade's RECEIVERS
(the camera-frustum slice between the cascade's splits, cross-fade band included), a terrain culled to
the cascade's caster volume: **34.7 ms**, 7 024 instances instead of 32 882. Details, the bounded-sweep
trade-off and the profiler lines: `docs/shadow-mapping.md` § *One pass per cascade*.

⚠️ **Traps.** Never cull shadow casters with the light's full frustum: the cast pass clamps depth, the
near plane must go (`Frustum::shadowCasterVolume()`). The cascades are geometry-bound — a lower
resolution saves 15 %, fewer caster triangles is the lever.

### Fixed: two state slots let the logic LAP the renderer — heavy content slid on the image while the camera turned (Sep 2026)

> **Symptom (owner, 2026-09-24):** on heavy scenes only, some objects seem to *slide* against the rest
> while the camera turns — the `terrain` forest, Sponza's central tree. No VUID, and a still camera
> looks perfect.

**Cause.** The logic → render hand-off had TWO slots. The logic publishes at a fixed 60 Hz and
alternated between them; the render thread latched one slot per frame and read it until the end of
the frame — each draw re-reads the view matrix and holds a POINTER to its node's published frame, so
the reads are spread over the whole recording. The logic's second publication inside one frame
therefore landed on the latched slot: every frame whose CPU recording outlasted a tick drew its early
batches with the camera of tick N and its late ones with the camera of tick N+2 (plus torn matrices:
the copy was a plain data race). The code documented the opposite — "stable for the whole frame, the
logic thread publishes to the other index".

**Measured** with the permanent instrument `Core.SceneManagerService.getStateSyncStatistics(true)`
(write generation per slot, bumped before the logic writes it, compared at the latch and at the
frame's end): **41-66 % of the frames overwritten on `terrain` (latch-to-end 23-29 ms), 11-16 % on
`sponza` (19 ms)**. After the fix: **0 %** on both, at the same load (1.6 publications per frame on `terrain`, 1.2 on `sponza`). Owner-validated on screen the same day, on both scenes: no object slides
on the others any more while the camera turns or moves under heavy load.

**Fix.** `RenderStateSlotCount` = 3 and a lock-free triple buffer: the logic writes its own slot and
EXCHANGES it with the middle one; `beginRenderFrame()` takes a fresh publication by exchanging its
slot with the middle one. See `src/Scenes/AGENTS.md` → Frame Synchronization.

⚠️ **Traps.**
- A frame rate above 60 FPS hides it completely; the symptom needs a CPU recording longer than one
  tick, which is why only the heaviest scenes showed it.
- "Camera in motion" is still a CLASS of causes: this one is a pure timing defect and is measured as
  such — the counter needs no camera motion at all. It also explained the owner's older report of
  shading "popping in and out" on Sponza while the camera moved (2026-09-13, "only on overloaded
  scenes"): gone with the fix, owner-confirmed, item deleted. Two RT-lane mechanisms remain
  camera-dependent BY CONSTRUCTION and are the next suspects if popping ever returns: the
  `IrradianceProbeVolume` is anchored on the camera's 1.5 m grid cell and RESETS one plane of probes
  at every cell crossing (re-converging over ~1 s at hysteresis 0.97, `m_resetPlanes`), and the RT
  denoisers (RTGI/RTAO/RTR) show the raw estimate on disoccluded pixels for a few frames.
- A console teleport produces ONE frame of velocity, and a screenshot takes ~1.5 s: a capture series
  after a move measures convergence, never a sub-second event. Measured on Sponza: from +3.3 s on,
  both lanes matched their settled frame within the noise floor.
- Never take the published index with a plain load again, and never size a state array with a
  literal `2`: use `RenderStateSlotCount`.

### A duplicate ENTITY NAME cost the whole node — `emplace` discarded it and the caller never knew

> **Symptom:** a loaded model renders with objects missing. No VUID, no warning, no failed resource
> — the geometry is simply absent, and every remaining object looks right.
>
> **Root cause:** `Scene::createStaticEntity()` did `m_staticEntities.emplace(name, entity)` and
> returned the entity **unconditionally**. `emplace` on an existing key is a no-op that DISCARDS its
> argument, so the caller received a live pointer to an entity that is not in the scene, attached
> its components to it, and the node never rendered. The scene's registry is keyed by name, and
> **neither glTF nor FBX makes node names unique** — so a collision is the normal case, not an edge
> one.
>
> **Measured (2026-09-14, owner-reported):** the Khronos `TransmissionTest` carries 22 mesh-bearing
> nodes under only **16 distinct names** — three of them are called `BlueTransWithMask`. The scene
> built **18** static entities (16 + the viewer's own two) and **two of the three blue spheres were
> missing from the grid**, along with one of the four column labels. After the fix: **24** entities,
> the 3×4 grid complete. The arithmetic is the diagnosis — count the entities against the asset's
> mesh-bearing nodes before looking at anything else.
>
> **Fixed in two halves:**
> 1. `createStaticEntity()` reads the `emplace` result, traces an error and **returns nullptr** on a
>    collision. It can no longer hand back an orphan.
> 2. `SceneDataConsumer` renames only the DUPLICATES (`<name>-<nodeIndex>`, the remedy
>    `buildResourceKey()` uses one level down). The first holder of a name keeps it verbatim, so
>    every entity that already resolved by name still does.
>
> ⚠️ **Same family as two defects already in this file** — the resource key built on an asset NAME,
> and `Material::Interface`'s component map where the second `emplace()` is rejected in silence.
> When something is missing and nothing is logged, look for a map keyed on a name the format does
> not make unique.
>
> **The node paths, fixed on 2026-11-14.** `SceneDataConsumer` also builds children with
> `Node::createChild()` — the hierarchy path and the flattened one, reached by a caller that passes a
> parent node (an application's asset root) and by `+ModelViewer` **only when the asset animates plain
> nodes** (static mode otherwise). `createChild()` refuses a name a sibling holds: the node, and in
> hierarchy mode its whole subtree, was skipped and `build()` returned false, so the viewer deleted
> its scene — the file did not open at all. Both paths now rename the duplicates as the static path
> does (`childNodeName()`: `<name>-<nodeIndex>`, the first holder verbatim), tested against the ENGINE
> parent's children, since a flattened pivot hands its children to its own parent.
> **Measured** (Debian 13, RTX 3070 Ti, Debug, validation layer loaded): `TransmissionTest` with one
> still node animation added (a scratch copy: no sample asset has both duplicate sibling names and a
> node animation — 3 of the Khronos samples have named sibling duplicates, none is node-animated),
> opened through `Core.openFiles()`. Before: 5 `The node name '…' is already used at this level !`,
> `the build failed`, `Unable to build the scene`, no scene left. After: `listEntities()` gives 22
> entities with a Visual component for 22 mesh-bearing nodes (`BlueTransWithMask`,
> `BlueTransWithMask-8`, `BlueTransWithMask-13`), the 3×4 grid complete in the image, 0 `[Error]`,
> 0 `VUID-`. A renamed duplicate that still meets a sibling of that very name is refused by
> `createChild()` and fails the build, as before.

### Fixed: IntermediateRenderTarget VK_DEPENDENCY_BY_REGION_BIT → stale-frame block corruption in motion (Jun 2026)

> [!CRITICAL]
> **Symptom:** with any framebuffer post-process effect enabled (RTGI, RTR, RTAO, volumetric light,
> bloom…), the image showed a grid of hard blocks arranged on a diagonal — looking like H.264
> macroblocks / "blocks from the previous frame". **Only visible while the camera moved**; perfectly
> stable (invisible) when static. Identical on every RTX card. Unaffected by GI sample count, the
> noise hash, or temporal accumulation — because it was **not** a shading/denoising artifact.
>
> **Root cause:** `IntermediateRenderTarget::createRenderPass()` declared its subpass→external (and
> external→subpass) dependency with **`VK_DEPENDENCY_BY_REGION_BIT`**. A by-region dependency only
> orders the SAME (x,y) framebuffer tile between the write and the subsequent read — valid only for a
> strict 1:1 passthrough. But every effect that consumes an IRT samples it **non-locally**: the
> bilateral blurs read a neighbourhood, the volumetric light marches radially, temporal reprojection
> reads a far reprojected UV. With by-region, a neighbouring/reprojected tile **may not be written
> yet** when sampled, so the read returns the previous frame's residual (the IRT loads with
> `LOAD_OP_DONT_CARE`, so old content lingers), in the GPU's diagonal tile order → oblique blocks of
> stale frame-N-1 content. Invisible when static (frame N ≡ N-1), visible in motion.
>
> **Fix:** drop `VK_DEPENDENCY_BY_REGION_BIT` from both IRT subpass dependencies (`dependencyFlags = 0`).
> A full (non-by-region) write→read dependency makes the **entire** write complete before any read.
> Fixes the whole framebuffer-effect class at once (shared IRT).
>
> **Takeaway:** `VK_DEPENDENCY_BY_REGION_BIT` is ONLY valid when the consumer reads the exact same
> pixel it processes. Any blur / gather / reprojection / radial read MUST use a full dependency.
> This class of bug reads "previous-frame blocks in a diagonal pattern, only in motion" — that is a
> read-before-write-complete **synchronization hazard**, not a shading artifact. Confirm with the
> Vulkan **Synchronization Validation** layer (it flags `SYNC-HAZARD-READ-AFTER-WRITE`).
>
> **File:** `Graphics/IntermediateRenderTarget.cpp::createRenderPass()`.

### Fixed: Bindless texture manager was not multi-scene — stale/freed slots on scene switch (Jun 2026)

> [!CRITICAL]
> **Symptom:** after loading two scenes and deleting one (even the inactive one), the log spams
> `[Error][BindlessTextureManagerService] Invalid raw descriptor info !` every frame.
>
> **Root cause:** `BindlessTextureManager` is a single global service, but scene code
> (`SceneMetaData`, light emitters, `Scene::enable`) registered textures **directly** into it
> and stored raw slot indices. `~SceneMetaData` never unregistered its slots, lights
> (`~AbstractLightEmitter = default`) never unregistered theirs, and nothing released a scene's
> slots on disable. The manager had no notion of which scene owned which slot, so a deleted
> scene left dangling descriptors that the per-frame refresh kept re-writing.
>
> **Fix — per-scene `Scenes::BindlessTextureSet` (the bindless analogue of `LightSet`):**
> - Each scene owns a `BindlessTextureSet` describing its textures and allocating its own
>   dynamic slots (from `FirstDynamicSlot`). Scene code registers into the **set**, never the
>   manager.
> - The manager only READS the **active** scene's set, via `syncTextureSet(set, sceneTimeMS)`
>   called by the `Renderer` each frame right after `Scene::prepareRender`. It writes the
>   descriptor table, performs the animated-texture per-frame view swap, and writes the
>   environment-cubemap reserved slot (engine-default fallback when the scene has none).
> - The manager's dynamic `registerTexture*/unregisterTexture*` and free-lists were removed.
>   `updateTexture*` (reserved-slot writes) stay for the Renderer (grab pass, default env, IBL).
> - Slots are scene-local → table capacity is the largest scene, not the sum.
>
> **Second pass — clearing the GPU descriptor table on scene disable (the `vkDestroySampler` part):**
> mirroring only the active set is not enough. When a scene stops being active (loading another
> demo disables the previous one), its descriptors stay in the **global** table until overwritten.
> A later `deleteScene` then destroys that scene's samplers/images while the descriptor set still
> references them → `VUID-vkDestroySampler-sampler-01082` ("currently in use by VkDescriptorSet")
> plus `Invalid texture descriptor info !` spam. Fix: `Scenes::Manager::disableActiveScene()` calls
> `BindlessTextureManager::clearTextureSet(scene.bindlessTextureSet())` under the exclusive lock,
> which overwrites each of that scene's freed dynamic slots with an engine-owned dummy (2D → dummy
> color-projection 2D, cube + reserved env slot → default cubemap). After that the leaving scene
> has zero descriptor references. **`clearTextureSet` does NOT waitIdle** — disable/switch stays
> hitch-free (the dormant scene's textures stay alive). ⚠️ The overwrite is NOT invisible to frames already
> submitted: UPDATE_AFTER_BIND lets a pending frame read the new descriptor (graphics doc 06-6 § Reserved Slots). The drain that protects destruction lives in
> `Scenes::Manager::deleteScene`: `device->waitIdle()` before `m_scenes.erase`, so a delete (active
> or inactive) is safe. **Known gap:** cube-array slots (animated cubemap gobos) have no
> engine dummy and are left untouched — rare, add a dummy cube-array if a scene uses them.
>
> **Files:** `Scenes/BindlessTextureSet.{hpp,cpp}` (new), `Graphics/BindlessTextureManager.{hpp,cpp}`,
> `Scenes/SceneMetaData.{hpp,cpp}`, `Scenes/Component/AbstractLightEmitter.{hpp,cpp}` (+ Directional/Point/Spot),
> `Scenes/Scene.{hpp,cpp}`, `Scenes/Scene.rendering.cpp`, `Graphics/Renderer.cpp`. See
> `src/Graphics/AGENTS.md` §6 "Bindless Textures Manager".

### Fixed: bindless table sizes were hardcoded — 5x over the device budget on macOS (Aug 2026)

> [!CRITICAL]
> **Symptom:** with the validation layers on, **no scene loads** —
> `VUID-VkPipelineLayoutCreateInfo-descriptorType-03022` / `-pSetLayouts-03036`, "sampler bindings
> count (4933) exceeds maxPerStageDescriptorUpdateAfterBindSamplers (1024)". The post-process stack
> fails first and takes the whole act down.
>
> **Root cause:** the five arrays were `static constexpr` (4928 `COMBINED_IMAGE_SAMPLER`
> descriptors) and the device limits were **never queried**. Full analysis, including why 4933 and
> not 4928, in [`docs/troubleshooting.md`](../docs/troubleshooting.md) → macOS / MoltenVK.
>
> **Fix:** `BindlessTextureManager::computeCapacities()` resolves the capacities at initialization
> from `PhysicalDevice::propertiesVK12()`. `Scene`'s constructor pushes them into its
> `Scenes::BindlessTextureSet` via `setCapacities()` — otherwise the set would hand out a slot beyond
> the table and the manager's bounds check would silently drop the texture.
>
> **Rule:** bound a slot index with `manager.maxTextures2D()` and friends, **never** with
> `DesiredMaxTextures2D`. The generated GLSL declares unbounded arrays
> (`Declaration::Sampler::UnboundedArray`), so capacities never leak into shader code — keep it that
> way. Startup logs the effective table; read it before blaming a missing texture on anything else.
>
> **Files:** `Graphics/BindlessTextureManager.{hpp,cpp}`, `Scenes/BindlessTextureSet.{hpp,cpp}`,
> `Scenes/Scene.cpp`.

### Fixed: Acceleration structure builder was per-scene via a global static (Jun 2026)

> [!CRITICAL]
> **Symptom (multi-scene):** reloading/deleting a scene caused BLAS/TLAS build errors and a GPU
> stall — geometries silently stopped getting their BLAS.
>
> **Root cause:** `Vulkan::AccelerationStructureBuilder` was created **per scene** (in
> `SceneMetaData`) and published through a **global static** pointer
> `Geometry::Interface::s_accelerationStructureBuilder`. But BLAS are built for **shared
> geometries** (which outlive any scene). Deleting a scene ran
> `setAccelerationStructureBuilder(nullptr)`, clobbering the builder the *active* scene still
> needed → `Interface::buildAccelerationStructure` saw null and skipped → geometries without BLAS
> → invalid TLAS instances → GPU hang.
>
> **Fix:** the builder is now a **single Renderer-owned instance** (`Renderer::m_accelerationStructureBuilder`,
> created at init when RT is enabled, exposed via `Renderer::accelerationStructureBuilder()` — since 2026-11-15 it
> lives in the renderer's ray-tracing sub-service: `Renderer::rayTracing().accelerationStructureBuilder()`).
> The global static was **removed**: `Geometry::Interface::buildAccelerationStructure` fetches the
> builder from `serviceProvider().graphicsRenderer()`, and `SceneMetaData` borrows it (non-owning)
> for TLAS / buffer addresses. The builder is stateless infra (command pool + fence + fps, mutex-
> guarded) and the BLAS it returns is owned by the geometry, so a single shared instance is safe.
>
> **Files:** `Graphics/Renderer.{hpp,cpp}`, `Graphics/Geometry/Interface.{hpp,cpp}`,
> `Scenes/SceneMetaData.{hpp,cpp}`, `Scenes/Scene.cpp`.

> [!IMPORTANT]
> **Systemic pattern (the five Jun 2026 fixes share one root):** a resource that is **shared or
> global** had its *ownership / lifecycle* wired **per-scene** (or via a global static):
> view-matrices on camera connect, bindless textures, the cached sampler, the AS builder — or a
> renderer-global service (the PostProcessor) that kept running after its scene was deleted. The
> engine was built and tested single-scene; multi-scene load/switch/delete exposes these. **Rule
> of thumb:** anything shared across scenes (samplers, pipelines, programs, layouts, the AS
> builder, the bindless table) is owned ONCE at the Renderer/device level; per-scene objects only
> *borrow* or *describe* (cf. `LightSet`, `BindlessTextureSet`). Avoid global statics for these —
> reach the owner through the renderer. Audit new singletons/statics against multi-scene teardown.

### Fixed: Texture resources destroyed the SHARED cached sampler (Jun 2026)

> [!CRITICAL]
> **Symptom (multi-scene):** deleting an inactive scene spammed
> `Invalid texture descriptor info` for EVERY texture of the *active* scene, plus
> `VUID-vkDestroySampler-sampler-01082`. Only a handful of distinct samplers were destroyed for
> dozens of broken textures — the tell-tale sign of a shared sampler.
>
> **Root cause:** samplers come from a **renderer-level cache** keyed by kind
> (`Renderer::getSampler("Texture2D", …)` → `m_samplers`), so every `Texture2D` shares ONE
> `Vulkan::Sampler`; the cache owns it and destroys it at renderer shutdown. But each texture
> type's cleanup (`Texture1D/2D/3D`, `TextureCubemap`, `AnimatedTexture2D`,
> `AnimatedTextureCubemap`) did `m_sampler->destroyFromHardware()` before resetting. When a few
> textures unique to the deleted scene unloaded (refcount 0), they destroyed the **shared**
> sampler from hardware — instantly invalidating it for every other texture still using it (and
> leaving the bindless descriptor set referencing a dead `VkSampler`).
>
> **Fix:** texture cleanup now only **releases its reference** (`m_sampler.reset();`) — it must
> NOT destroy a cache-owned, shared object. The cache (`Renderer::m_samplers`) remains the sole
> owner and destroys every sampler once, at shutdown.
>
> **Takeaway:** anything obtained from a shared cache (`getSampler`, and by analogy pipelines,
> programs, layouts) is reference-held, not owned — drop the smart pointer, never call
> `destroyFromHardware()` on it.
>
> **Files:** `Graphics/TextureResource/{Texture1D,Texture2D,Texture3D,TextureCubemap,AnimatedTexture2D,AnimatedTextureCubemap}.cpp`.

### Tooling: automatic GPU fault dump on DEVICE_LOST (Jun 2026)

> [!NOTE]
> **When you hit `VK_ERROR_DEVICE_LOST`, read the `DEVICE LOST (...) — GPU diagnostics follow:`
> block in the log first.** The engine now auto-dumps GPU fault info at every loss site
> (`Device::dumpDeviceLostDiagnostics`, called from `Queue`/`Fence`/`Device` — reported once per
> device). It combines `VK_EXT_device_fault` (faulting addresses; Mesa/AMD/Intel) and
> `VK_NV_device_diagnostic_checkpoints` (last GPU region reached; NVIDIA).
>
> **The checkpoint marker is the smoking gun** — it names the GPU command region that was executing
> when the device died, NOT the CPU call that observed the loss (which is almost always innocent).
> Markers are placed at `AS-build:begin/:end` and `transfer:image-layout-transition`. To blame a new
> region, drop a `Device::setCheckpoint(cmdBuf, "literal")` there (string literal only — read back
> after the loss). On the NVIDIA proprietary driver, `VK_EXT_device_fault` is **absent**, so
> checkpoints carry the diagnosis. See `src/Vulkan/AGENTS.md` → *GPU device-lost diagnostics*.

### A lost device stops the engine at once and cleanly — the device-lost latch (2026-10-11)

> [!CRITICAL]
> **`Vulkan::Device::isLost()` is latched by the first `VK_ERROR_DEVICE_LOST` observed anywhere**
> (`dumpDeviceLostDiagnostics()`: `Queue` submit / present / waitIdle / timeline waits, `Fence` wait / status,
> `Device::waitIdle()`). From then on `Queue` refuses every submit and present, `Fence` every wait and reset (return
> `false` at once, no Vulkan call: a reset of a pending fence is `VUID-vkResetFences-pFences-01123`), a timeline is
> "reached" (what waited for it may be destroyed), the renderer draws nothing (`beginFrame()` / `renderFrame()` return,
> the rendering thread idles), and the main loop calls `Core::stopOnDeviceLoss()` ONCE: the application is told
> (`onBeforeCoreStop()`, it may save) but cannot veto, exit code `Core::DeviceLostExitCode` (98, non-zero so a crash
> reporter keeps the incident). `vkDeviceWaitIdle()` is kept on the teardown (finite on a lost device, Vulkan spec
> "Lost Device"), destroying stays legal. Owner decision 2026-10-11 (fail fast, no recovery).
> Before: `beginFrame()` called `std::abort()` on any failed fence wait (immediate on a lost device; 60 s on a fence
> reset and never resubmitted), and `Core`'s "renderer unusable → stop()" never fired (`ServiceInterface::usable()`
> stays true after a loss) — and would have re-called `stop()` every cycle, popping the force-quit dialog after three
> vetoes. A fence that does not signal within `m_timeout` (60 s) is now treated as a loss too.
> Measured (Linux, fault injection at frame 300 of `default`, temporary code never committed): "The graphics device is
> lost …: the engine stops now (exit code 98)", exit 98, no abort, no hang; 42 finite load refusals from the scene
> still loading, no flood. Same injection on macOS (M6) and Windows (projet-alpha and a downstream CEF application):
> exit 98 in 5-7 s, no abort, no hang — and on Windows no `0xc0000409` any more at the end of the lost-device shutdown
> (the fail-fast measured on 2026-10-01 after a real AMD loss, when fences were still reset and resubmitted on the lost
> device; former item device-lost-shutdown-fail-fast, closed on this proof). A REAL loss on Windows was not reproduced
> on demand: if a `0xc0000409` ever comes back after one, capture its minidump (WER `LocalDumps`).

### The force-quit dialog waits 10 s; a dead display connection is no user's close (2026-10-22)

> [!CRITICAL]
> Measured in a downstream application's production crash reports (49 user force-quits, exit 99):
> - **≈ 35 were chosen 3 to 20 s after the first click on the close button**: three clicks in a row while the
>   application saved — or while its interface was frozen — opened the dialog at once. `stop()` now opens it at
>   `MaxStopVetoCount` vetoes AND `ForceQuitMinimumDelay` (10 s) since the first veto (owner decision); "Wait More" and
>   `cancelStopRequest()` reset both.
> - **9 (all Linux, Wayland) were no user's close at all**: a compositor protocol error killed the display connection
>   (`VK_ERROR_SURFACE_LOST_KHR`, `wayland-surface-lost-protocol-error`), and GLFW turns every event poll of a dead
>   connection into a close request (`wl_window.c`, `flushDisplay()` failing) — 60 per second, the three vetoes gone
>   in 32 ms, the dialog at once, "Force Quit", reported as a user's choice. `Window::windowCloseCallback()` now asks
>   `Window::isDisplayConnectionLost()` (`wl_display_get_error()`, resolved on GLFW's libwayland) and notifies
>   `OSLostDisplayConnection` → `Core::stopOnDisplayLoss()`: no dialog, exit code `DisplayLostExitCode` (96), a real
>   incident under its own code.
> - **The journal names the error since 2026-11-12** (`Window.linux.cpp`): libwayland's own log goes to the tracer
>   (`wl_log_set_handler_client()`, "[Wayland] libwayland: …", between `initializeNativeWindow()` and
>   `releaseNativeWindow()`; outside that window a message is dropped, never written to stderr), and the first time
>   `isDisplayConnectionLost()` sees the loss it traces "The Wayland connection is lost: protocol error <code> on
>   <interface>#<object>." (`wl_display_get_protocol_error()`, on `EPROTO`) or the errno. Before, 13 production
>   machines stopped with 96 and nothing said why (the protocol error went to stderr). ⚠️ Not exercised on Linux main: no
>   nested compositor here to provoke a protocol error; the production reports are the proof.

### The system's stop: termination signals and the Windows end of session (2026-10-11)

> [!CRITICAL]
> **`Core::requestSystemStop(reason)`**: the application is asked as for a normal stop (`onBeforeCoreStop()`, its own
> handshake may run), its veto only lasts `Core::SystemStopGracePeriod` (3 s, owner decision), then the stop proceeds
> with exit code 0 — the system ended the run, it did not crash (a downstream crash reporter must not report it). No
> veto counting, no force-quit dialog during a system stop.
> - **Linux / macOS**: `PlatformSpecific::TerminationSignalCatcher` (RAII, built at the start of `Core::run()`, AFTER
>   `CefInitialize()`, taken back by `reinstall()` before the main loop, reset after it) catches SIGTERM / SIGHUP /
>   SIGINT; the handler stores the signal in a lock-free atomic, the main loop takes it each cycle. Measured before: CEF's
>   own handlers ended the process at once on SIGTERM (no shutdown, the session left "abnormal") and ignored SIGHUP /
>   SIGINT. After: projet-alpha SIGTERM /
>   SIGHUP / SIGINT → clean stop in 0.77 s, exit 0; a downstream CEF application: its JavaScript acknowledged within
>   0.8 s, "Session closed normally".
> - **Windows**: no POSIX signal reaches a GUI process; `Window::windowProc()` (the GLFW procedure, now always
>   subclassed — the resize pause it also carries stays OFF) handles `WM_QUERYENDSESSION` (→ `OSRequestsToEndSession`
>   → `requestSystemStop()`, answers TRUE: refusing shows Windows' "preventing shutdown" screen) and `WM_ENDSESSION`
>   (→ `OSEndsSession` → `Core::onCoreSessionEnding()`, synchronous: the process may be killed as soon as it returns,
>   so the application records there what must survive). The original procedure is restored before the window is
>   destroyed.
> - ⚠️ **During the start-up too** (2026-12-22). The catcher was built just before the main loop: from `CefInitialize()`
>   to there, Chromium's handlers answered. SIGHUP / SIGINT were lost (still running 8 s later, 40 s on a heavy scene);
>   SIGTERM gave exit 0 but cut the run short (no engine stop, no `CefShutdown()`, journal not closed). Without CEF the
>   default action killed the process. Now `Core::run()` builds it first thing, and `reinstall()` takes the signals back
>   just before the main loop from any library that installed its own handler during the load. After: 12 signals out of
>   12 on a light scene (SIGTERM / SIGHUP / SIGINT, at two moments, to the process alone or to its whole tree), exit 0
>   with the complete shutdown, no helper left.
>   - The first cycle of the main loop serves the stop, so AFTER the load: 0.50 to 24.35 s after the signal over nine
>     scenes (the longest load ended 20.36 s after it).
>   - ⚠️ A start-up that hangs no longer dies from Ctrl+C or SIGTERM, even repeated (before, a second SIGINT or SIGHUP
>     killed it): use Ctrl+\ (SIGQUIT keeps its default action) or `kill -KILL`. A script that stops an instance which never
>     came up must escalate to SIGKILL.
>   - A REFUSED start-up: with a signal pending the refusal is only logged, without `onStartupRefused()` nor a dialog (exit
>     97 in 0.11 to 0.18 s). Without one, the previous handlers are back before the dialog: SIGTERM ends it at once, except
>     with CEF, whose handlers need the main thread the dialog holds (still running 8 s later, as before). The end of a
>     session reaches the dialog's own process too: 0.03 to 0.06 s.
>   - ⚠️ Exit 0 alone does not prove a clean stop: Chromium's SIGTERM handler gives it too. Look for `The system requests
>     the stop` and `Log file closed properly`. `docs/rundb/2026-12-22-rtx-3070-ti-termination-signal-during-startup.md`.
>   - macOS, the same day: 10 signals out of 10, the refused start-up only logged
>     (`docs/rundb/2026-12-22-apple-m6-termination-signal-during-startup-validation.md`). Windows has no such signal: its
>     stops and its refused start-up are unchanged (`docs/rundb/2026-12-22-rtx-3500-ada-termination-signal-lot-validation.md`).
> - ⚠️ **The signal reaches the helper processes too** (2026-12-22). The end of a session, `systemctl stop`, a task
>   runner signal the whole process TREE; the figures above are for a signal sent to the main process alone. The helpers
>   then died at once (their SIGTERM / SIGHUP were at the default action) while the application was stopping in order.
>   With CEF on Linux that ended the APPLICATION: the zygote is dead, no helper can be launched any more, Chromium counts
>   nine failed launches of its GPU process and calls `LOG(FATAL)` ("GPU process isn't usable. Goodbye.", `trap int3` in
>   the main thread, exit −5 / 133) — 9 times out of 9 on an RTX 3070 Ti, 0.3 to 1.5 s after the signal, so an idle
>   stop loses the race as well. macOS has no zygote: the helpers are relaunched and the stop completes (0 crash in 4),
>   without its web page. Fix: every child process that must outlive the stop calls
>   **`PlatformSpecific::acceptTerminationFromParentOnly()`** (a CEF helper: in `CefApp::OnBeforeCommandLineProcessing()`,
>   not in its `main()`, `CefExecuteProcess()` resets the handlers). It then obeys these signals from its parent only
>   (`si_pid`; ⚠️ never test `si_code == SI_USER`, macOS delivers 0). After: 14 tree-wide stops, 14 exits 0. A real CEF
>   renderer and GPU process ignore a third process's SIGTERM and end within 3 ms of the application's. Known
>   consequence: a `kill <helper>` typed by a person is ignored, `kill -KILL` is needed.
>   - ⚠️ **macOS forgets who sent a signal that had to WAIT** (it was blocked, or the process was stopped): `si_pid` is
>     then 0, for the parent's too. A filter that only compares `si_pid` with the parent ignored the parent's SIGTERM
>     1600 times out of 1600 on a stopped child. So 0 is obeyed on macOS (owner, 2026-12-22), and there only: Linux
>     keeps the sender (1200 out of 1200), its 0 is the kernel (Ctrl+C, a terminal closed) or a process outside the PID
>     namespace, never the parent.
>   - ⚠️ **Two identical signals that wait together become one**, on both systems: the parent's SIGTERM, sent within about
>     0.1 ms after a stranger's, is lost with it. No filter can see it; the parent must follow with SIGKILL after a
>     delay (Chromium does, 2 s after it releases a helper: `base::EnsureProcessTerminated()`).
>   - ⚠️ **PID 1 of a PID namespace has no default action** (Linux; a Chromium sandbox puts its helpers there): putting
>     `SIG_DFL` back and raising the signal again does nothing, the child then ignored even its parent. It ends with
>     `_exit(128 + signal)` there, as Chromium's own handler does. Tested with namespaces alone: the CEF testbed runs
>     without the sandbox.
>   - `docs/rundb/2026-12-22-multi-termination-signal-sender.md` holds the measurements.
> - ⚠️ **One signal is enough: a second SIGTERM during the shutdown cuts it short.** The previous handlers are back once the
>   main loop has ended (the application's own teardown runs with them). Two SIGTERM 0.1 s apart, paused or not: with CEF
>   exit 0 without `CefShutdown()` nor `Log file closed properly`, without CEF exit −15; 1 ms apart, both are caught and
>   the stop is complete. Two SIGHUP or two SIGINT with CEF: complete (Linux, 2026-12-22; not a regression, the engine of
>   before ends the same way on two SIGTERM).
> - **A paused engine takes a termination signal like a running one** (fixed on 2026-12-22). Until then the pause had a
>   loop of its own in `Core::run()`, which served neither a signal, nor the stop deadline, nor the console, and waited for
>   a window event without any limit: a session that ended during a pause ended in a SIGKILL. ⚠️ Never add a second loop
>   beside the main one: whatever it forgets to serve is lost for as long as it runs. Source-tree doc 02
>   § *The pause is a state of the main loop*.
> - **macOS "quit" Apple Event** (AppleScript `quit`, the end of the user session): AppKit's default handler called
>   `[NSApp terminate:]`, GLFW's delegate answered `NSTerminateCancel` and the engine then stopped on its own — the
>   sender got "User canceled" (-128) (macOS peer, packaged build, 2026-10-11). `Window` (macOS) installs its own
>   handler (`QuitAppleEventHandler`, `Window.mac.mm`, no GLFW change): the event is SUSPENDED, `OSRequestsToEndSession`
>   starts the system stop, and the reply ("done") is sent when the window is released at shutdown
>   (`releaseNativeWindow()`). Cmd+Q (the menu, `[NSApp terminate:]`) is unchanged.
>   ⚠️ **Only the end of the session is a system stop** (since 2026-10-22, owner decision): the event carries
>   `kAEQuitReason` (log out, restart, shut down) → `OSRequestsToEndSession`; a "Quit" from the Dock or an AppleScript
>   `quit` carries none → `OSRequestsToTerminate`, a normal `stop()` like Cmd+Q (vetoes, force-quit dialog, no
>   deadline), and is answered AT ONCE: only the session end is suspended. While a quit event waits suspended, macOS
>   delivers no other one — a Dock "Quit" clicked again on a frozen interface never counted as an attempt and never
>   reached the force-quit dialog (measured 2026-10-22, owner decision: every "Quit" counts). Consequence: an
>   AppleScript `quit` gets "done" at once, even if the user then cancels the quit. Measured before (macOS, a downstream application): the Dock's "Quit" was a system stop, a "save?" dialog
>   ate its 3 s, and "Don't save" ended the run through the expired deadline, cutting the JavaScript cleanup short.
> - **A system stop the application's USER cancels is cancelled** (`Core::cancelStopRequest()`, owner decision
>   2026-10-22): the deadline is disarmed, the veto count reset, and macOS's suspended "quit" Apple Event is answered
>   "user canceled" (-128) (`Window::cancelQuitRequest()`; a session end then says the application cancelled it).
>   Measured before (macOS, a downstream application): "Quit" from the Dock with an unsaved project, "save?" →
>   Cancel after more than 3 s (the modal blocks the main thread while the deadline runs) → "did not acknowledge the
>   system stop within 3000 ms: the stop proceeds", the project lost. An application that never answers is still
>   stopped at the deadline.
> - **A child process is waited for EINTR-safely**: the desktop commands (`runDesktopApplication()`,
>   `runDefaultDesktopApplication()`, Linux / macOS) use `PlatformSpecific::runProcessAndWait()` (`posix_spawnp()` +
>   `waitpid()` resumed on EINTR, bounded) instead of `reproc::run()`, which resumed neither its `poll()` nor its
>   `waitpid()`: "Failed to run a subprocess : Interrupted system call" on macOS for an `open` that had run (a handled
>   signal during the wait; `poll()` is never restarted, `SA_RESTART` or not). Proof (Linux bench, SIGALRM every 2 ms
>   without SA_RESTART): the plain wait fails at the first interruption, the resumed one ends normally after 150.
>   The ONLY engine path that runs `open` / `xdg-open` is the Shift+F5…F8 key release in `Core::onKeyRelease()` (settings
>   file, config, cache and user-data folders → `openTextFile()` / `openFolder()`); an unexplained `open` during a demo
>   load is such a key, typed or injected through the console (`keyPress` / `keyUp` carry modifiers) — macOS peer,
>   M6, 2026-10-11: a full `terrain` load with no input runs none, `keyPress(296, 1)` spawns one and it succeeds.
> - **A child process inherits NOTHING of the engine but its standard streams (2026-11-12, owner decision)**: a zenity
>   dialog started through `popen()` inherited the console and MCP listening sockets and kept both ports after the
>   engine was killed (the next launch could not bind them). Both sides are fixed: every engine and base socket is
>   made close-on-exec / non-inheritable at creation (base `Network::preventSocketInheritance()`: the base's
>   `HTTPServer` and `HappyEyeballs`, the engine's `RemoteListener` and `TCPServer`, acceptors and accepted
>   connections), AND every launch closes the rest in the child — `runProcessAndWait()` and the new
>   `runProcessCapturingOutput()` (stdout on a pipe; it replaces `popen()` in `executeCommand()` and the Wi-Fi scan)
>   spawn with `posix_spawn_file_actions_addclosefrom_np(3)` on Linux, `POSIX_SPAWN_CLOEXEC_DEFAULT` + the three
>   standard streams on macOS. Windows launches through `ShellExecuteW()` (no handle inheritance) and the sockets lose
>   `HANDLE_FLAG_INHERIT`. Proof (Linux, the video-memory stop's dialog on Xvfb): the ports owned by the engine only,
>   free once the engine is killed while the dialog lives; before, held by the dialog. ⚠️ `popen()` is not to be used
>   again (the child inherits every descriptor that is not close-on-exec, including a third-party library's).

### Fixed: BLAS builds raced buffer uploads across transfer queues → DEVICE_LOST at load (Jul 2026)

> [!CRITICAL]
> **Symptom:** intermittent `VK_ERROR_DEVICE_LOST` (`Xid 109 CTX SWITCH TIMEOUT`, checkpoint
> markers straddling `AS-build:begin/end`) while loading streaming-heavy scenes, with **zero**
> validation-layer errors. Probability rose with load-phase framerate (deterministic with the
> GI effect disabled) and streaming density (foliage) — the second, independent cause of the
> historical "intermittent Sponza DEVICE_LOST" (the first was the runtime-destruction
> use-after-free family, fixed by `Vulkan::DeferredDestructor`).
>
> **Root cause:** buffer uploads are submitted round-robin across the transfer family's
> queues (2 on the reference GPU), asynchronously. `AccelerationStructureBuilder::buildBLAS()`
> guarded against pending uploads by waiting `waitIdle()` on ONE `getGraphicsTransferQueue()`
> — itself round-robined. Whenever the vertex/index upload of the geometry being built sat on
> the sibling queue, the build read mid-DMA data: garbage triangles can stall the GPU's
> acceleration-structure unit past the kernel context-switch watchdog. Validation layers
> cannot see it (device-address reads, memory content).
>
> **Fix:** `Device::waitTransferQueuesIdle()` — waits EVERY queue of the transfer
> configuration (graphics fallback when no dedicated family) — used by `buildBLAS()`.
> **Rule:** never assume a `waitIdle()` on a round-robined queue covers a previously
> submitted operation; wait the whole family or track the operation's own fence.
>
> **Acceptance:** the two deterministic repros (GI disabled / GI 4 spp, glTF Sponza+extras,
> no frame cap — ~100% fault before) pass 6/6 clean.

### Fixed: GPU use-after-free on runtime destruction → intermittent DEVICE_LOST / segfaults (Jul 2026)

> [!CRITICAL]
> **Symptom:** intermittent `VK_ERROR_DEVICE_LOST` (kernel `Xid 109 CTX SWITCH TIMEOUT`,
> engine checkpoint marker `AS-build:begin`) while loading streaming-heavy scenes (Sponza +
> foliage extras), plus occasional SIGSEGV at load with validation errors
> `VUID-vkFreeDescriptorSets-pDescriptorSets-00309` (set freed while in use) and
> `VUID-vkDestroyBuffer-buffer-00922` (buffer in use by a descriptor set). Frequency depended
> on machine load (desktop compositor contention widened the race window).
>
> **Root cause:** several code paths destroyed GPU-visible objects **in place at runtime**
> while in-flight command buffers still referenced them:
> 1. `SceneMetaData`: when the RT instance list became transiently empty during streaming,
>    the live TLAS and every retired build request were destroyed immediately.
> 2. `SceneMetaData`/TLAS retirement: the retired-request deque was capped **by count**
>    ("keep at most 3"), not by elapsed frames — rebuild bursts under-covered the
>    frames-in-flight window.
> 3. `PostProcessor::configure()` relied on a mid-frame `vkDeviceWaitIdle()` before freeing
>    its descriptor sets and grab pass (GPU stall; proceeds on device-loss errors).
> 4. `Renderer::recreateSceneTarget()` destroyed the previous scene target **in place** when
>    the scene's post-process stack became ready (swap-chain-format target → HDR target):
>    its view-matrices descriptor set + UBO were freed while in-flight frames still used
>    them — the deterministic load-time segfault (`VUID-vkFreeDescriptorSets-…-00309` +
>    `VUID-vkDestroyBuffer-…-00922`, always the same early handles).
>
> **Fix:** central `Vulkan::DeferredDestructor` owned by the `Renderer` — frame-stamped
> retirement queue, drained after `framesInFlight` render ticks, flushed at terminate.
> All three sites migrated; the scene-target retirement vector was unified into it as well.
> **Contract:** any new runtime destruction of GPU-visible objects MUST go through
> `Renderer::deferredDestructor()`. See `src/Vulkan/AGENTS.md` ("Deferred destruction
> contract").

### Fixed: PostProcessor composited with no active scene → device lost (Jun 2026)

> [!CRITICAL]
> **Symptom:** deleting a post-processed scene (e.g. the `citadel` demo: SSR/RTAO/Bloom/FXAA…)
> crashed with `VK_ERROR_DEVICE_LOST` (SIGABRT in the fence wait). The validation log — once
> Vulkan objects were named (see `src/Vulkan/AGENTS.md`) — showed
> `VUID-vkCmdBeginRenderPass-initialLayout-00900` (PRESENT_SRC vs COLOR_ATTACHMENT) and
> `VUID-vkCmdDrawIndexed-None-08114` with `PostProcessorService-…-Descriptor` `uPrimarySampler`
> = imageView `0x0`.
>
> **Root cause:** the `PostProcessor` is a **renderer-global** service, enabled by the demo
> (`renderer.postProcessor().enable(true)`, `Builtin/AbstractDemo`) and **never disabled on scene
> delete** — so `isEnabled()` stayed true after the scene was gone. Both render paths then ran the
> final composite. `Renderer::renderFrameDirect` gated its in-place post-process block **only** on
> `m_postProcessor.isEnabled()`, regardless of the active scene: with no scene it did
> `recordBlit` + composite against a destroyed/null primary-sampler image (the deleted scene's
> effect output, e.g. `FXAASharpenOutput`) with an incompatible render-pass layout → broken
> command buffer → device lost.
>
> **Fix:** the composite only runs for an **active scene**. `renderFrameDirect`'s post-process
> block is gated on `scenePtr != nullptr`; the `renderFrame` dispatch takes the internal-target PP
> path only when `scene != nullptr`. With no scene, a scene-less frame falls through as a plain
> cleared (black) frame, exactly like a non-post-processed scene. `Scenes::Manager::deleteScene`
> also now holds the exclusive active-scene lock across `device->waitIdle()` + erase, so the
> render thread can't submit a frame referencing the scene while `~Scene` runs.
>
> **Takeaway:** a renderer-global service that *records GPU work* (not just holds resources) must
> **only run for the ACTIVE scene** — its inputs belong to a scene that may be gone. Mirror the
> active scene like the bindless table; never key the work on a "user enabled" master switch alone.
>
> **Files:** `Graphics/Renderer.cpp` (`renderFrame`, `renderFrameDirect`), `Scenes/Manager.cpp`
> (`deleteScene`). See [`multi-scene-resource-ownership.md`](multi-scene-resource-ownership.md)
> anti-pattern #5.

 ### Fixed: View-matrices freed on camera disconnect — render-thread use-after-free (Jun 2026)

> [!CRITICAL]
> **Crash signature:** segfault in `Vulkan::DescriptorSet::handle()` (`return m_handle;`),
> called from `RenderableInstance::Abstract::render()` →
> `renderTarget->viewMatrices().descriptorSet()->handle()`, on the **rendering thread**, when
> unloading a demo/scene after interacting with it.
>
> **Root cause:** each render target created its view-matrices GPU resource (UBO + descriptor
> set) on **camera connect** (`onInputDeviceConnected`) and **destroyed it on camera disconnect**
> (`onInputDeviceDisconnected` → `m_viewMatrices.destroy()`). The rendering thread synchronizes
> scene swaps only through `Scenes::Manager::m_activeSceneSharedAccess` (shared lock for
> render/logic, exclusive for scene enable/disable). Camera teardown reaches the swap-chain
> through a **different** channel — `CameraDestroyed` → `AVConsole::removeVideoDevice` →
> `disconnectFromAll` → `SwapChain::onInputDeviceDisconnected` — that does **not** take that
> lock. Destroying the primary camera while the scene was still active (e.g. projet-alpha
> `Stage::unloadActiveAct` resets the player Act *before* calling `disableActiveScene`) freed the
> swap-chain descriptor set under the render thread → `descriptorSet()` returned `nullptr` →
> crash.
>
> **Fix:** the view-matrices resource lifecycle now belongs to the **render target**, not the
> input camera:
> - Created in `RenderTarget::Abstract::createRenderTarget()`, destroyed in `destroyRenderTarget()`.
> - `onInputDeviceConnected` / `onInputDeviceDisconnected` overrides removed from SwapChain,
>   Texture, ShadowMap, View, SceneRenderTarget (base no-op used); camera connection only feeds
>   matrix **data** via `updateDeviceFromCoordinates()`.
> - The main `DescriptorPool` is now created **before** the swap-chain in `Renderer::onInitialize()`
>   (the swap-chain creates its view matrices at init time and needs the pool ready).
>
> **Files:** `Graphics/RenderTarget/Abstract.cpp`, `Graphics/Renderer.cpp` (init order),
> `Vulkan/SwapChain.{hpp,cpp}`, `Graphics/SceneRenderTarget.{hpp,cpp}`,
> `Graphics/RenderTarget/{Texture,ShadowMap,View}.hpp`. See
> [`docs/render-targets.md`](render-targets.md) → "View Matrices Lifecycle".

### Fixed: Scene Visual Components Null Check (Feb 2026)

> [!WARNING]
> **`m_sceneVisualComponents[0]` can be null when no background is set.**
>
> In `Scene.rendering.cpp:getRenderableInstanceReadyForRendering()`, the environment cubemap check previously assumed a background always exists:
> ```cpp
> // BUG: m_environmentCubemap is ALWAYS non-null (initialized from default cubemap)
> // but m_sceneVisualComponents[0] is null without a background → crash
> if ( m_environmentCubemap != nullptr && renderableInstance == m_sceneVisualComponents[0]->getRenderableInstance() )
> ```
>
> **Fix:** Added null check: `m_sceneVisualComponents[0] != nullptr &&`
>
> **Trigger:** Scenes without skybox/background (e.g. closed rooms with no `enableBasicBackground()`).
>
> **File:** `Scenes/Scene.rendering.cpp:1385`

---

### Fixed: `Node::destroyTree()` Did Not Recurse → Zombie Components on Child Nodes (June 2026)

> [!WARNING]
> **`Node::destroyChildren()` only did `m_children.clear()` — it did NOT tear down
> child subtrees properly.** `clearComponents()` (the ONLY path emitting component
> `*Destroyed` notifications: `PointLightDestroyed`, `CameraDestroyed`,
> `MicrophoneDestroyed`, `ModifierDestroyed`, `SpotLightDestroyed`) was therefore run
> on the SUBTREE ROOT only. Child nodes were destroyed by their default destructors,
> which never fire those notifications.
>
> **Consequence:** any registry that holds a `shared_ptr` to a component and releases
> it only on the `*Destroyed` notification — `LightSet` (lights), `AVConsoleManager`
> (cameras/microphones), modifier lists — kept the component alive as a **zombie**
> after its parent node was freed. The component's `m_parentEntity` reference then
> dangled.
>
> **Crash:** the rendering thread (`LightSet::updateVideoMemory` →
> `Component::Abstract::getWorldCoordinates` → `m_parentEntity.getWorldCoordinates()`)
> dereferenced the freed parent node → use-after-free → intermittent
> `pure virtual method called`. Reproduced with `Actor::Fire` (projet-alpha), whose
> `PointLight` sits on a child node and dies when the fire fades out.
>
> **Fix:** `Node::destroyChildren()` now recurses — `child->destroyTree()` for each
> child BEFORE `m_children.clear()` — so every descendant runs `clearComponents()` and
> emits its notifications before being freed. Registry removal happens synchronously on
> the logics thread under the registry's mutex, correctly serialized against the
> rendering thread.
>
> **File:** `Scenes/Node.cpp` — `destroyChildren()` (moved out of the header 2026-09-26).
>
> **Takeaway:** the logics/rendering threads run concurrently under a SHARED scene lock
> and are decoupled by double-buffering; the rendering thread must never outlive-read an
> entity. A `*Destroyed` notification that drives registry cleanup MUST fire on every
> teardown path, including deep subtrees — a destructor is not a substitute.

---

### Fixed: the camera styles' warm grades were hue rotations — Golden Hour came out green-cyan (Sep 2026)

**Symptom:** after the exposure fix, Golden Hour still clipped (0.8 % on Linux, 4 % Windows, 10 % macOS)
and read "teal/cyan, not golden" (macOS peer). Measured on `forest` against Normal: sky 70/119/167 →
36/104/123, clouds 138/144/156 → 164/190/189 — green-cyan, no orange at all.

**Audit of the 14 styles (owner-requested), intent in the preset comments against the measure:** every
style whose comment says WARM (Golden Hour, Super 8, Analog 80s, the four VHS/Satellite) implemented the
warmth as a `ColorGrading::setHue()` ROTATION (+0.04 to +0.12 rad YIQ), which turns every hue by the same
angle and adds no orange: they read green (Golden Hour dTint +9.6, Super 8 +2.3) or unchanged. Blue Hour
(-0.14 rad) was cool by luck but its 0.9 gamma and -0.03 brightness crushed 6.5 % of the frame. Super 8,
"muted contrast", had 61 of luma deviation against Normal's 47. The contrast step hard-clamped at 1.

**Fix (owner decisions 2026-09-26):** `ColorGrading::setWhiteBalance(kelvin, tint)` (linear-light gains
from the Planckian locus, 6500 K = identity, luminance kept) and a SOFT SHOULDER (knee 0.9) replacing the
clamp. The eight styles re-calibrated with no hue rotation: Golden Hour 3800 K (contrast 1.15, bloom 0.15 at
0.7), Blue Hour 10500 K (gamma 1.0, brightness -0.01), Super 8 4500 K (contrast 0.95), VHS/Satellite 5600 K,
Analog 80s 6000 K. Measured on `forest`: Golden Hour dWarm +20.1, clouds 196/165/122 (gold), channels at
255 0.25 % → 0.013 %, 0 % pure white (Windows peer, brighter cloud cores: 1.69 % → 0.137 %, every one
of them the RED channel alone — a saturated warm highlight, not a white; Super 8 0.142 %, same pattern); Blue Hour dWarm -9.0, crush 6.5 % → 1.6 %; Super 8 dWarm +8.1, dTint
-1.0; VHS/Satellite/Analog clouds near neutral and slightly warm (dWarm +1.3..+1.6).

⚠️ Golden Hour's sky reads teal (59/84/87): what a warm white balance does to a blue sky (the "teal and
orange" look). A +0.12 magenta tint barely moved it and doubled the channels above 250: not kept.

⚠️ **Method traps:** (1) a global green/magenta metric is confounded by SATURATION — a desaturating
style reads "magenta" on a green forest; judge the hue on a neutral cloud. (2) `game-logic` cannot bench a
style's colour: its actors and lamps move between captures. (3) "≥ 250 in one channel" is a saturated
colour, not a white; count the channels AT 255 and the pixels with ALL channels ≥ 254. (4) BANDING is
judged on full-resolution pixels, never on a downscaled view: two sessions reported "strong concentric banding" in
Golden Hour's sky from contact sheets / the image viewer, and the full-resolution census found none (longest run
of identical values 4 px, no run ≥ 10 px; Normal's clean gradient steps by 1 level at a time). Posterization = long
flat runs separated by steps ≥ 2 that the grain cannot hide.

**Files:** `Graphics/Effects/Style/ColorGrading.{hpp,cpp}`, `Graphics/Photometry.hpp`
(`linearColorFromTemperature()`), `Scenes/EffectsToolkit/StylePresets.cpp`, `CameraPresets.cpp` (Super 8).

---

### Fixed: the model viewer listed a node animation and never played it (Sep 2026)

**Symptom (owner-reported):** the `ChronographWatch`'s second hand did not move on the space bar,
while the notification read `Animation 1/1: Anim_0`.

**Cause:** `ModelViewer` called `SceneDataConsumer::build(sceneData, scene)` with no parent node, which
is STATIC mode: every mesh becomes a static entity with its world frame baked, and the consumer drops the
node clips (`The asset carries node animations, which STATIC mode cannot play`). The viewer still
collected their names, so the cycle announced a clip that nothing could evaluate. It was never a
regression: node clips exist since 2026-08-29, the cycle since 2026-08-31, verified on skinned assets
only — a skeletal clip plays in both modes because its animator lives in the Visual component.

**Fix (owner decision):** node mode for an asset that carries node animations only — built under a
`ModelRoot` node (`ModelViewer::ModelRootNodeName`), framed on that subtree's render boxes; every other
asset stays static. Measured: rest 0 % pixels moving, playing the hand moves, OFF 0 %. 0 VUID.

⚠️ **Method trap:** "Animation 1/1" proves the clip was LISTED, not that anything evaluates it. Diff two
frames 5 s apart, AFTER the notification toast has faded (it alone moves ~10 % of the frame).

**Files:** `Scenes/Viewers/ModelViewer.{hpp,cpp}`.

---

### Fixed: every wide-aperture camera style overexposed — the metering could only move the ISO (Sep 2026)

**Symptom (owner-reported):** the KeyPad5/6 camera styles "became overexposed and useless" once the
lights, the ray-traced and the screen-space lanes were recalibrated. Measured on `forest` (one sweep of
the 14 presets): High Quality 31.6 % of pure white pixels, Retro 8-Bits 60.7 %, VHS → Pure Signal a mean of
246/255; Vintage B&W, Super 8, Golden Hour and Blue Hour showed a huge white disc with grey corners (the
overexposed frame under the vignette — not a broken effect).

**Cause:** the auto-exposure moved the SENSITIVITY alone (ISO 100-12800, aperture and shutter fixed as
"creative controls"), and a style sets an aperture but never a shutter. `forest`'s daylight is EV100 ≈ 14.3
(metered 1/308 s at f/8 ISO 100), so at the player's 1/125 s every camera sat at the ISO floor and could not
close down: f/8 +1.3 EV, f/4 +3.3, f/2.8 +4.4, f/1.8-1.9 (+ their EV bias) +5.8. Before the recalibration the
scenes were dim enough for the ISO to have room. Retro 8-Bits additionally switched the tone mapping OFF
(`HDR = false`), i.e. the raw luminance, clipped to white whatever the exposure.

**Fix (owner decisions 2026-09-26):** APERTURE PRIORITY — `ToneMapping::resolveExposure()` lets the
metering shorten the SHUTTER once the ISO sits at its floor, down to `Camera::FastestShutterSpeed`
(1/8000 s); the dark end is unchanged (ISO ceiling at the authored shutter, which never slows). The
readback reports `meteredShutterSpeed()`, and the motion blur scales by `FrameContext::shutterSpeed`
(the effective speed) instead of the authored one. Retro 8-Bits keeps its tone mapping. Measured after:
0-0.8 % clipped pixels on every preset (the 1-bit Bitmap is 45 % white by design), mean 55-142/255;
`game-logic` at night unchanged (ISO 12800 at 1/125 s).

⚠️ **`forest` itself was 1.3 EV over** until this fix (mean 165 → 115/255 at the spawn): a look judged
before 2026-09-26 on a daylight demo was judged on a clipped frame.

⚠️ **Method trap:** the metered ISO sat at exactly 100 for every preset — a value AT a bound is a
saturation, not a measurement. `getStatus()` now prints `ISO … at 1/… s`, and the ImGui panel flags the
bright bound as ISO min AND fastest shutter.

⚠️ `CameraStyle::HDR` still defaults to `false`: a custom style that forgets it renders the raw luminance
(projet-alpha's Bitmap style sets it).

**Files:** `Graphics/Effects/Camera/ToneMapping.{hpp,cpp}`, `Graphics/Effects/Camera/MotionBlur.cpp`,
`Graphics/IndirectPostProcessEffect.hpp` (`FrameContext::shutterSpeed`), `Graphics/PostProcessor.cpp`,
`Scenes/Component/Camera.hpp`, `Scenes/EffectsToolkit/CameraPresets.{hpp,cpp}`.

---

### Fixed: the PostProcessor grab exposed mips nobody wrote — whole frame 00FF00 on macOS (Sep 2026)

**Symptom (macOS peer, MoltenVK):** with no scene effect running — `bypassSceneEffects(1)` (KeyPad4) or
`setLightingMode("None")` on `game-logic` — the frame lost its red and blue channels (R/G/B 0.0/10.9/0.0);
on `forest` under the bypass it was solid 00FF00. `ToneMapInput` held 3 686 400 NaN (every texel) while
`SceneColour` held none. Linux/NVIDIA never showed it.

**Cause:** the PostProcessor's `GrabPass` carried a full colour mip chain (view `levelCount` = every level,
sampler `maxLod` = the chain) while `PostProcessor::recordBlit()` writes level 0 ONLY. The chain's first
effect samples that image directly whenever no scene effect ran before it; the depth of field's
half-resolution setup (`texture(colorTex, vUV)`) has an implicit LOD of about 1 and read the unwritten level —
NaN on MoltenVK, spread over the frame by the gathers. With any overlay effect upstream the chain input is a
single-mip combine target, which is why it stayed hidden. MotionBlur's reconstruction showed a smaller version
on the fast-moving sprites (reading, not measured).

**Fix (owner decision: the generic one):** `GrabPass(bool colorMipChain)`; the PostProcessor builds its grab
with `false` — image, view and sampler at ONE level, so no reader can reach a level nobody writes. The
refraction grab (the Renderer's, whose `recordBlit()` generates the chain) keeps its pyramid. A local
`textureLod(…, 0)` in the DoF setup had proven the attribution (macOS peer).

⚠️ A resource whose view exposes more than its writer fills is a trap for EVERY implicit-LOD reader, present
and future: size the view to what is written, never patch the readers one by one.

**Files:** `Graphics/GrabPass.{hpp,cpp}`, `Graphics/PostProcessor.cpp`.

---

### Fixed: KeyPad4 broke every lit shader — the direct path had lost its view matrix (Sep 2026)

**Symptom (owner-reported, `game-logic`):** KeyPad4 (then `PostProcessor::enable(false)`, the
renderer's master switch) and every lit instance failed to compile its ambient pass for the
swapchain: `'viewMatrix' : no such field in structure 'pcMatrices'`, 132 failures in one run. Then
`[Warning][AbstractEntity] Removing automatically a component from entity 'Building…'`: the failure
latched the instances broken and their `Visual` components were DELETED — pressing KeyPad4 again
brought the post-processing back, not the city. Since 2026-11-15 (`ea6ea425`) a failed program refuses its
instance for that render target only and never removes a component: `docs/subsystems/graphics/04-4-caching-architecture.md`
§ A failed program refuses its instance for ONE render target.

**Cause:** since `52f642f9` (2026-09-22, double-sided normals turned toward the viewer) the LIT
ambient pass always synthesizes `NormalViewSpace`/`PositionViewSpace`, i.e. `svModelViewMatrix`. But
`SceneRendering::isAdvancedRendering()` still granted the ambient pass separate V and M matrices only
for a normals MRT attachment or normal mapping. The post-process path ALWAYS carries the normals
attachment, which hid the gap; on the DIRECT path (no scene target, no MRT) the program was built with
a VP-only push-constant block and the vertex stage read `pcMatrices.viewMatrix` from it.

**Fix:** a lit ambient pass is always advanced (`return this->isLightingRequested();`). No change on the
post-process path, which already took that branch. Measured: 0 compile error, 0 VUID, KeyPad4 twice
restores the scene.

⚠️ **The direct path is NOT a "no effect" picture** in a photometric pipeline: the exposure and the tone
mapping live in the chain, so it draws a raw luminance clipped to white (statues and fire blown out, 160
FPS against 21). KeyPad4 now calls `PostProcessStack::bypassSceneEffects()` instead — scene slots off,
the sensor kept (owner decision 2026-09-26). `PostProcessor::enable(false)` stays as a renderer
diagnostic; a path nobody exercises rots, and this one did for four days unnoticed.

⚠️ **Method trap:** a program-generation predicate keyed on an ATTACHMENT is tested by the one path
that always has it. When a shader stage starts consuming a new variable, grep the predicates that
choose its inputs (`isAdvancedRendering()`, the push-constant block of
`Generator::Abstract::declareMatrixPushConstantBlock()`) and exercise the path WITHOUT the attachment.

**Files:** `Saphir/Generator/SceneRendering.cpp` — `isAdvancedRendering()`.

---

### Fixed: a node removed by `destroyChild()` stayed DRAWN and TRACED forever — `game-logic` 54 → 202 ms after one explosion (Sep 2026)

> [!WARNING]
> **`Node::destroyChild(name)` was a bare `m_children.erase()`**: no `SubNodeDeleting`, no
> `destroyTree()`. And `destroyChildren()` tore every descendant down WITHOUT announcing it, so the
> scene — which erases from its octrees exactly the node carried by `SubNodeDeleting` — only ever
> erased the TOP of a removed subtree. The rendering octree holds its elements by `shared_ptr`:
> everything below stayed filed there.
>
> Harmless while the render lists walked the node tree. **Since 2026-09-25 the render lists and the
> TLAS are built from the rendering octree** (`gatherRenderingCandidates()`), so an orphan is drawn
> AND traced. (Until 2026-12-26: the draw table takes what the node tree publishes, and an orphan is in no list. It
> would still stay in the physics octree, and its components in their registries.)

**Symptom (owner-reported, `game-logic`):** "everything becomes extremely slow once I press X", plus
"two bright dots stay where the explosion happened". `Actor::Explosion` retires its fireball with
`baseNode()->destroyChild("Sprite")`: the 60 m alpha-tested sprite quad (radius 30, 10 m in front of
the spawn) stayed on screen frozen on its last frame — the two dots are its last embers — and stayed
in the TLAS, where every ray crossing it runs the alpha test.

**Measured** (GPU profiler, RTX 3070 Ti, 2880×1620, RT lane, validation ON, 0 VUID), before X → 30 s
after X:

| Pass | Before X | After X, defect | After X, fixed |
|---|---|---|---|
| Frame | 54 ms | 202 ms | 21 ms |
| `RTREffect/trace` | 28.8 ms | 136.8 ms | 2.6-5.5 ms |
| `RTGIEffect/trace` | 11.4 ms | 47.5 ms | 2.7 ms |
| `IrradianceProbes` | 1.1 ms | 3.8 ms | 0.4 ms |
| `ScenePass` / shadow maps | 5.5 / 1.1 ms | 5.4 / 1.1 ms | 5.7 / 0.9 ms |

The raster and the shadow maps never moved; the CPU stayed idle (no thread above 10 %). Only the
ray-traced passes grew — the signature of something added to the TLAS, not of a light or of physics.

**Other victims of the same bare erase:** `Actor::Drone` removes its `effects` node, which carries
the shadow-casting `DronePulse` point light — it stayed in the `LightSet` as a zombie whose parent
dangled (the June use-after-free above, through another door) and kept rendering its cube shadow
map; `asset-loader`'s subject cycle removes `AssetRoot` the same way, so the previous file's
hierarchy stayed drawn under the next subject; the console `destroyNode()`.

**Fix (owner decision: ONE contract, in `Node`):** `destroyChild()` runs the `trimTree()` teardown —
`SubNodeDeleting(child)` → `child->destroyTree()` → erase → `SubNodeDeleted(this)` — and
`destroyChildren()` announces EVERY child with `SubNodeDeleting` before tearing it down, so every
descendant, at any depth, leaves both octrees (the physics one alone since 2026-12-26). The notification reaches the scene through each
ancestor's forwarding (`Node::onUnhandledNotification()`), which only relays a node still present in
its parent's children map: announce and tear down FIRST, clear the map LAST. No new lock order:
`trimTree()` already reached the same scene handler under `m_sceneNodesAccess`.

⚠️ **Method trap:** "the slowdown starts with the explosion" pointed at the explosion's light, its
shadow maps or its physics push. The per-pass A/B named none of them in one run — read
`Core.RendererService.getGPUTimings()` (profiler key `Core/Graphics/GPUProfiler/Enabled`, read at
launch) before suspecting a subsystem. And a node count that does NOT drop after deaths is not proof
of a leak: the orphan is invisible to `listNodes()`, it lives in the octree only.

**Files:** `Scenes/Node.cpp` — `destroyChild()`, `destroyChildren()`; `Scenes/Node.hpp`.

---

### RESOLVED: Sub-pixel projection jitter raced the single-buffered view UBO (Jul 2026)

**Symptom.** With TAA enabled, a **perfectly static camera** produced a visibly vibrating
image — in a static interior scene (Sponza), starting on the very **first** rendered frame,
before any temporal history existed.

**Why code review could not find it.** Every verifiable path read correct: jitter sign, the
`prepareFrameJitter` → UBO/SSBO upload → record → `archiveStateAfterRendering` ordering, the
scene/swap-chain view sharing (`setSourceViewMatrices`), the SSBO staging *and* upload inside
the same `prepareRender`, `ClipPositionCurrent` deliberately independent from `gl_Position`,
and `stageEntry()` falling back to the current model matrix on the first frame. A CPU trace
of the two view-projection matrices, each stripped of its own frame's jitter, reported
`maxAbs(A - B) == 0` on **683 consecutive frames**. Static reasoning therefore concluded
"the velocity must be exactly zero" — and it was wrong, because the race is between a CPU
write and a GPU read of the **same** memory, which no amount of source reading reveals.

**Root cause.** The jitter was written into the projection matrix of the **single-buffered**
view UBO (see `src/Graphics/AGENTS.md` § 16 Rule 4). Scene shaders on the advanced-matrices
path build `MVP = ubView.projectionMatrix * pcMatrices.viewMatrix * model`, so the raster
could use frame N±1's jitter while the velocity outputs subtracted frame N's jitter (read
from the correctly per-frame `InstanceTransforms` SSBO header).

**Diagnostic signatures — reuse these.**
- **Residual proportional to the image gradient** `|∇I|` (a gradient-magnitude-looking
  difference map) means the image is being **displaced** sub-pixel, not noised. Noise does
  not correlate with gradients; ghosting is confined to silhouettes.
- **Velocity uniform across every depth** in the frame ⇒ it is a **constant in NDC space**,
  so it cannot be camera motion (which is depth-dependent through parallax). For a static
  camera the only NDC constant available is a jitter delta.
- A **single bilinear tap** used to "unjitter" the current frame is correct only to first
  order — its barycentre is exact (`(1-d)(n-d) + d(n+1-d) = n`), so its error is a
  phase-varying *blur* (∝ Laplacian), never a displacement. If you measure a displacement,
  the unjitter tap is not your culprit.

**Measurement method (works without RenderDoc).** Park the camera, take N screenshots
several seconds apart, and compute the **per-pixel temporal peak-to-peak** over the series;
compare A/B with the feature off. Amplitudes measured here, in 8-bit luma units:
TAA off `0.11` mean / `2.4` p99.9 → TAA on `2.1`–`3.8` mean / `56`–`99` p99.9. **Always run
the same configuration twice** — two identical runs differed by ×1.85 here, and any
conclusion inside that envelope is noise. Isolate terms by forcing them out one at a time
(`prevUV = vUV` kills the reprojection; `alpha = 1` kills history and reprojection entirely,
leaving only the current-frame term — that is the configuration that reproduces a
first-frame vibration). Emitting a buffer *as the resolved colour* turns a screenshot into a
buffer visualisation; a channel carrying a boolean (`isnan`, `> epsilon`) survives tone
mapping intact, raw magnitudes do not.

**Resolution (applied 2026-07-25).** The jitter is now a **per-draw push constant**
(`PushConstant::Component::ProjectionJitter`, a `vec2` after the pushed view/view-projection
matrix) applied to `gl_Position` alone:

```glsl
gl_Position = MVP * vec4(position, 1.0);          /* every matrix is UNJITTERED */
gl_Position.xy += pcMatrices.projectionJitter * gl_Position.w;
```

A push constant is recorded per draw, hence per-frame **and** per-render-target by
construction — shadow maps, RTT and cubemaps push zero because only the main view sets a
jitter. Nothing else changed conceptually: `ViewMatrices2DUBO::updateVideoMemory()` no longer
writes a jittered projection, `archiveStateAfterRendering()` archives the **clean** one, the
`InstanceTransforms` SSBO header lost its `projectionJitters` member (144 → 128 B), and the
velocity clip positions need no subtraction at all.

**The invariant to preserve: NO matrix ever carries the jitter.** It is the whole reason the
velocity outputs are correct, and it is easy to break — two code paths bake a CPU-computed
matrix into their push constants and must therefore stay jitter-consumers only (they output
no velocity): the MVP fallback and the 132 B advanced fallback (the former MDI variant, the third one, was
removed on 2026-12-16) (which, having no room
for a jitter member, is simply rasterized unjittered — assumed limit).

**Lockstep is not optional.** The push block layout is declared in
`Saphir::Generator::Abstract::declareMatrixPushConstantBlock()`, read in
`VertexShader::isProjectionJitterPushed()`, and written in `RenderableInstance::Unique`/
`Multiple`. Adding the member to a branch without updating the two others is a *silent*
defect when the shader reads uninitialized push memory (no validation error), and a hard
`glslang` error (`'projectionJitter' : no such field`) when the shader reads a member the
generator did not declare — that second failure mode is how the miss got caught here, on the
`RenderableInstanceSimplePassVertexShader` (the classic VP-pushed path). Grepping the
generated GLSL for declaration-vs-use is the cheap exhaustive check (see
`ShowSourceCode` in the measurement doc).

**Residual after the fix** (same protocol, Sponza, static camera): `0.29` mean / `12.9` p99.9
with TAA on, against `0.11` / `2.4` with TAA off — a factor ~8 better than the broken state.
Follow-up measurement corrected the reading of that gap: with ray tracing disabled the raster
is **bit-stable** (peak-to-peak exactly `0.000` with TAA off), so the `0.11` was the RT
effects' own temporal noise, not a floor. On that clean bench the TAA residual is `0.195` on
Sponza and `0.021` on a plain box room — **content-driven**, not a leftover of this race. See
the TAA sections of this document for the state of the art applied to the resolve (measurement-neutral at the
8-bit capture floor). That `0.195` was inspected and judged acceptable to the eye by the owner
on 2026-07-25 — it is the ACCEPTED baseline of a converged TAA on this content, not an open
defect.

> **Takeaway:** a value that becomes frame-varying silently promotes its container to
> Rule 1 (per-frame copies). The jitter did not break TAA by being wrong — it broke TAA by
> being *new frame-varying data in an old shared buffer*, and it took the rest of the
> motion-vector chain down with it, including consumers (RTGI) whose own history validation
> hid the damage instead of reporting it.

### A velocity buffer has a floating-point noise floor — do not amplify it (Jul 2026)

**Symptom.** The motion blur, whose shutter angle multiplies the per-frame velocity, turned a
perfectly static camera into a whole-frame shimmer as soon as the angle was allowed above 1.

**Mechanism.** The velocity output is `(current.xy / current.w) - (previous.xy / previous.w)`,
and the two clip positions come from two DIFFERENTLY COMPUTED matrix products — the current one
from a pushed view-projection, the previous one from the SSBO header. Mathematically equal on a
static camera, they are not BIT-equal: the rounding leaves ~1e-7 NDC, i.e. ~1e-4 px. Harmless
until something multiplies it: a 1/60 s exposure at 500 fps is a shutter angle of 8.3, and a
64 px tile then spreads whatever crossed the gate over a 192x192 px neighbourhood — the whole
frame.

> **Takeaway:** any consumer that AMPLIFIES the velocity must gate on the **raw per-frame**
> magnitude, before its own scale factor, not after. A post-scale threshold moves with the
> amplification and will always be crossed eventually. Sub-quarter-pixel motion per frame is
> below the raster's own precision, so a dead zone there costs nothing real.
>
> Corollary for measurement: a probe that reports "nothing above 0.5 px" does NOT license
> "nothing above 0.06 px". Ask the probe the question you actually need answered.

**Fix.** `MotionBlur`'s horizontal reduction rejects raw velocities below
`Parameters::deadZonePixels` (0.25 px) before applying the shutter angle.

### A STRUCTURAL matrix mismatch does not cancel on a static camera (Jul 2026)

**Symptom.** With a perfectly frozen camera, the velocity buffer was exactly zero everywhere
except one trapezoid at the top of the screen, carrying a smooth NDC-position-like gradient up
to ~0.3 NDC — the sky, seen through Sponza's translucent skylight glass.

**Two wrong diagnoses before anyone measured.** Both sessions blamed the *translucent pass*,
because the glass and the sky occupy the same screen region and translucency is a plausible
culprit (blend state, write masks, draw order). Reading the generated GLSL showed the
translucent path was byte-identical to the opaque one. The actual discriminator took one
minute: a **boolean velocity probe** (emit `length(velocity) > 1e-6` as the resolved colour,
`return` early) drew the offending surface as a shape — and the shape was the sky, not the glass.

**Root cause.** Renderables using the infinity view (`isUsingInfinityView()`) build their
CURRENT clip position from the pushed **translation-free** view, while their PREVIOUS one came
from the `InstanceTransforms` header, which only carried the **regular** previous
view-projection. The two matrices differ by the whole camera translation.

> **Takeaway:** a temporal artefact does not imply a temporal bug. `velocity = f(current) -
> f(previous)` cancels on a static camera **only if both endpoints use the same function**.
> When two code paths pick their matrices independently — one per-draw from a push constant, the
> other per-scene from a buffer — the mismatch is structural and survives any amount of
> camera stillness. Audit the PAIR, not the history. (Same session, same lesson twice: the
> jitter race above was the temporal variant of this, this one is the structural variant.)

**Fix.** Carry both forms in the header (`previousViewProjection` +
`previousViewProjectionInfinity`, at no size cost — the CURRENT view-projection that used to sit
there was read 0 times by the generated GLSL) and select with a generator flag that is part of
the program cache key. (The historical root `TODO.md` entry "Infinity-view renderables wrote a
garbage velocity" was its origin; that file is gone — open work now lives in `docs/todo/`.)

---

### Skinned Meshes: Three Traps Paid For On The Same Dragon (Aug 2026)

All three were found on the `reflexion-debug` animated dragon (projet-alpha) and fixed in the
engine. Symptoms first, because that is how they will come back:

**1. Whole-body lighting flicker on animation frames (shadow mapping ON only).**
The shadow map holds the ANIMATED mesh depth (the shadow pass skins), but
`LightGenerator::generateVertexShaderShadowMapCode()` computed `PositionLightSpace` /
`DirectionWorldSpace` from the raw `Attribute::Position` — the BIND POSE. Sampling the animated
shadow map at bind-pose positions self-occludes the whole body on any pose far from bind, so the
model collapsed to the ambient term, deterministically per pose. **The shadow term must be
evaluated at `skinnedPosition`** whenever `vertexShader.isSkinningEnabled()` — all 8 generation
sites now go through the `localPosition` expression. Measured before/after with a 10-capture
burst on the dragon crop (dark-pixel fraction 38-81 % bimodal → 47-62 % continuous).

**2. Skinning SSBO was a single copy written by the logic thread.**
`updateSkinningMatrices()` used to `writeData()` immediately from `Visual::processLogics()`
while the GPU read the same buffer for in-flight frames — the per-frame SSBO rule
(`framesInFlight()` copies) applied here too. Now: the SSBO holds one ALIGNED section per frame
in flight (`minStorageBufferOffsetAlignment`), one descriptor set per section, the logic thread
only stages, and the render thread uploads ONCE per frame at first bind
(`flushSkinningMatrices()`, deduplicated on a monotonic frame cursor set by the Renderer). ⚠️ That staging was
ONE buffer behind a mutex until 2026-12-30: safe, but outside the render state slots — a frame took whatever pose
was the newest when it recorded its first draw, one cycle ahead of the body it drew it on when the logic had
published meanwhile (1.9 % of the uploads on `animation-debug`, a light scene; it grows with the length of a frame).
Nobody saw it on a body alone; a sword held by a node would have left the hand. The pose is published in the slot
of its cycle now (`publishSkinningMatrices()`), without a lock. The
invariant that matters: every pass of a frame (shadow, ambient, lights, TBN) binds the SAME
section.

**3. Skinned visuals were culled on a volume that never followed the animation.**
Wings vanished at the screen edge. The frustum culling reads the entity's collision-model AABB
(or the bare position without one). Fix: `SkeletalAnimator` recomputes a model-space joints AABB
at every pose update; `Visual` expands it by a per-axis "flesh margin" measured ONCE on the
asset (bind mesh box vs first joints box) and publishes `ComponentBoundariesModified`; the
entity refreshes the collision model SHAPE only (`refreshCollisionBoundaries()` — not the full
`updateEntityProperties()`).
⚠️ **Half of it was lost when the culling moved to the published render extent (2026-11-16), found
on 2026-11-22**: a frame culls on the extent published from the entity's RENDER box, and that box
was rebuilt by `updateEntityProperties()` alone — `ComponentBoundariesModified` refreshed the
collision shape, which the culling reads only for an entity without a render box. A beam whose
points moved (a reused laser trace) was drawn only while the box of its first shape was in view.
The notification now also rebuilds the render box (`refreshRenderBoundaries()`: the cheap subset,
nothing published nor refiled when the box is the same) and the scene filed the entity again in
its rendering octree, whose sector of the old box culled it too (since 2026-12-26 there is none: the next
publication carries the new box to the draw table).
Rule: **a component whose drawn shape changes notifies `ComponentBoundariesModified`, and the
entity answers for BOTH volumes.**

> [!CAUTION]
> **GENERAL RULE — a signal fired from inside an iteration must be DEFERRED (twice lived,
> same day, Aug 2026).** The engine walks its collections under non-recursive mutexes; any
> callback fired DURING such a walk that re-enters the collection (directly or through a
> handler) self-deadlocks the calling thread. Pattern: the signal sets an atomic/dirty flag,
> a well-defined point OUTSIDE the lock consumes it.
> 1. `notify()` from `Component::processLogics()` runs UNDER `m_componentsMutex`
>    (`AbstractEntity::processLogics()` holds it while calling each component) —
>    `ComponentBoundariesModified` sets a dirty flag consumed at the END of processLogics.
> 2. `Scene::signalOnDemandRenderTargets()` fires from
>    `getRenderableInstanceReadyForRendering()`, i.e. INSIDE the Renderer's render-to-textures
>    loop which holds the render target list mutex — walking the lists there froze the render
>    thread (black screen). Atomic flag consumed by `Scene::beginRenderFrame()`.

### Fixed: an unused bone influence read the skinning matrices out of bounds (Nov 2026)

A vertex carries four influence slots; a slot it does not use is `-1` on the CPU side (base `ShapeVertex`), with a
zero weight. The base wrote that `-1` as it was into the vertex buffer, and both skinning shaders — the generated
vertex stage (`Saphir::AbstractVertexStage`) and the compute pass that mirrors the pose for ray tracing
(`Graphics::SkinnedGeometryProcessor`) — read the FOUR matrices whatever their weight, at `influence × 2` (the
buffer interleaves {current, previous}): `bones[-2]`, 128 bytes before the bound range.

- **The picture was right, which is why it lived**: the matrix read is multiplied by a zero weight. But the read
  itself is outside the range the descriptor binds — for the first per-frame section of the buffer, before the
  buffer: bytes of another allocation. Undefined without `robustBufferAccess`, and not only in theory: a pattern
  that reads as an infinity or a NaN there gives `0 × Inf = NaN`, a NaN skin matrix and a vertex that vanishes.
- **Only the GPU-assisted validation sees it** — the standard layer reports 0 VUID on the same run:
  `VUID-vkCmdDrawIndexed-storageBuffers-06936` and `VUID-vkCmdDispatch-storageBuffers-06936`, "(set = 1, binding = 0,
  index 0) access out of bounds. The descriptor buffer size is 26496 bytes, 8832 bytes were bound, and the highest
  out of bounds access was at [4294967231] bytes" (-65: the last byte of `bones[-2]`). Recipe: the usual
  `--set-vk-layers=VK_LAYER_KHRONOS_validation` plus the environment
  `VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_GPU_ASSISTED_EXT`.
- **Fix (owner decision, 2026-11-16): the vertex buffer names matrix 0 in an unused slot** — base
  `Shape::writeInfluenceToVertexBuffer()`, the one place every loader goes through. The shaders keep their code and
  state the precondition (every influence >= 0); no guard per vertex. The `-1` stays the CPU convention.
  ⚠️ A new producer of skinned vertex data that does not go through `Shape::create(Indexed)VertexBuffer()` owes the
  same contract: an index >= 0 in every slot, a zero weight on the unused ones.
- **Proof** (Linux, RTX 3070 Ti, Release, window-less, `global-illumination` with its skinned character, 10 s,
  GPU-assisted validation): 40 messages before (20 per VUID — the layer stops repeating a message), **0 after**,
  exit 0. Base test `VertexFactoryShape.anUnusedInfluenceSlotIsWrittenAsMatrixZero` (it read `-1` before).
- **Peers' round 14 (2026-11-16, engine 1d35ce56 + base e1249de):** macOS (Apple M6, MoltenVK) and Windows (RTX 3500
  Ada, MSVC 19.44) pass the base test and draw `animation-debug` with every character in an animated pose that
  differs between two captures — no bind pose, no vertex pulled to the origin —, the same statistics as Linux
  (22 / 61198 | 21 / 61186), 0 VUID.

### Fixed: the NodeCrawler stale-local trap — it compiled with ZERO warnings (Aug 2026)

`Scenes::NodeCrawler< node_t >` lost its returning accessor: the API is now
`bool fetchNextNode()` + `const std::shared_ptr< node_t > & currentNode()`, where it used to be
`std::shared_ptr< node_t > nextNode()`. Every one of the **12 call sites**
(`Scene.cpp` ×2, `Scene.entities.cpp` ×5, `Scene.rendering.cpp` ×5) kept the local it used to
assign from the old form:

```cpp
// BROKEN — compiles, zero warnings, wrong on EVERY iteration
const auto currentNode = m_rootNode;      // leftover of: while ( (currentNode = crawler.nextNode()) != nullptr )
while ( crawler.fetchNextNode() )
{
    currentNode->doSomething();           // ALWAYS THE ROOT NODE
}
```

The loops ran the correct NUMBER of times and operated on the root node every time:
`processLogics()` ran N times on the root, `findNode()` could only match the root, the statistics
counted the root's children N times, camera/microphone detection inspected the root only, and the
five rendering crawlers would have rendered nothing node-attached.

**Two rules that follow:**
1. **Never cache the crawler's node in a local.** Call `currentNode()` in the loop body.
2. **The iteration NEVER yields the base node** — `while ( crawler.fetchNextNode() ) { ... }` walks
   DESCENDANTS ONLY. `currentNode()` is the base node before the first fetch and `nullptr` after
   the last, so a caller needing the base node processes it BEFORE the loop (the two converted
   `do/while` sites in `Scene.entities.cpp` are the reference pattern).

**Validated at runtime on the `animation-debug` demo (Aug 2026):** node-attached visuals render and
animate correctly. That witness is decisive, not merely reassuring — with the stale local the
crawlers only ever saw the ROOT node, so node-attached meshes rendered **not at all**. Seeing them
render *and* animate therefore proves the five rendering crawlers (`Scene.rendering.cpp`) **and** the
`processLogics()` crawler are repaired.

⚠️ `doom-loader` remains a **weak target** for this and must not be used as the witness: the level is
a `StaticEntity` (the `m_staticEntities` path does not use the crawler at all) and its only `Node` is
the player, which carries no visible mesh. Any future regression check needs a demo with
node-attached visuals. Full contract: [`src/Scenes/AGENTS.md`](../src/Scenes/AGENTS.md)
§ "Node Tree Iteration — NodeCrawler Contract".

### Fixed: the physics broad phase re-hashed every inherited pair once per leaf — 23 ms logic tick on 121 nodes (Sep 2026)

**Symptom:** `logicsTask : 22.8 ms` printed on virtually every cycle of projet-alpha `game-logic`
(121 nodes, 138 static entities). The owner attributed it to the Aug 26 two-state synchronisation
commits. `perf` said otherwise: the logic thread was CPU-saturated, **99 % in
`Scene::resolveCollisions()` phase 2**, `unordered_set< uint64_t >::insert` alone ≈ 57 %;
`publishStateForRendering()`, the node logic and the actors were under 1 % together.

**Cause:** since the one-sector storage invariant (`9a95a50f`, Aug 2026), `forLeafSectors()` handed
each LEAF the full ancestor chain, and phase 2 paired ALL candidates in EVERY leaf, relying on a
pair hash set to deduplicate. An inherited × inherited pair (anything straddling a split plane:
player, walls, crate at the origin) was re-hashed once per leaf below it — 7 260 unique pairs at
most, an estimated ~200 000 hash inserts per tick.

**Fix:** `OctreeSector::forEachSector()` visits every sector that OWNS elements (inner nodes too)
and the callers apply the pairing contract — `owned × owned`, `owned × inherited`, nothing else —
which produces each geometrically possible pair exactly once. The hash set, `createEntityPairKey()`
and the never-called `detectCollisionInSector()` are gone. Phase 1 handles each movable once at its
owning sector and reaches the subtree statics with `forTouchedSector(aabb)`, closing a hole where a
body straddling two leaves ignored the statics of the second one. **After:** ≈ 1.3 ms of CPU per
tick (12× less), zero warnings, zero VUID, base suite 2045/2045.

⚠️ **Traps for the next profiler:** on a hybrid CPU (P-cores + E-cores) `perf report` percentages
are weighted by *cycles* across two PMUs and misled here (they showed the render thread at 40 % and
the saturated logic thread at 7 %) — count **samples per thread** (`perf script --tid` folded), a
thread at 999 Hz × 15 s = 15 000 samples is saturated. `perf report --children` on a DWARF capture
of a 170 MB binary takes >10 min; `perf script --tid <tid> -F ip,sym,dso` folded with a 20-line
script is the fast path. `perf_event_paranoid` is 3 on this workstation by default (the owner
lowers it to 1 on request).

### Fixed: `[Warning][OctreeSector] Element 'ACTOR_…' is not part of the octree !` on every explosion (Sep 2026)

**Symptom:** the warning on every runtime-created actor that died (explosions, fires) on
`game-logic` — 60 to 90 per run. Visually everything was correct: the actors appeared, lived and
left the scene. The message names the actor's BASE NODE (it carries the actor's `ACTOR_…` name), not
the actor itself: the warning never came from the `Act` actor octree, whose add/remove traces all
found their element (measured by instrumentation before touching anything).

**Cause:** `Scene::onNotification(SubNodeDeleting)` and `Scene::removeStaticEntity()` erased the
dying entity from the PHYSICS octree unconditionally, while `checkEntityLocationInPhysicsOctree()` only
inserts an entity there when it is collidable WITH a collision model and a valid AABB. An explosion
or a fire has no collision model — never inserted, hence "not part of the octree" at removal.
`OctreeSector::erase()` warns by default when the root finds nothing.

**Fix:** both removal paths erase from the octrees unconditionally — the physics one alone since 2026-12-26 — (a membership predicate can have
changed since insertion, and a stale membership keeps the entity alive through the octree's
`shared_ptr`) and pass `warnWhenMissing = false`: absence is legitimate there. The warning stays
where the caller asserts membership (`Act::removeActor()`).

⚠️ **Method trap:** two octrees print the same `[OctreeSector]` tag and the element names collide
(actor ↔ its base node). Before reasoning about a "double removal", instrument the SUSPECTED path
and check the warned id appears in its traces — here it never did, which pointed at the other octree
in one run.

### Fixed: a removed light destroyed its hardware on the logic thread while the render thread iterated the set (Sep 2026)

**Symptom (of the fix in progress):** `pure virtual method called` on the render thread,
`renderLightedSelection()` → `PointLight::touch()` → `Component::Abstract::getWorldCoordinates()`,
the moment a barrel exploded on `game-logic`.

**Cause:** `renderLightedSelection()` locked the light-set mutex **per render batch**, around the
ambient and every light pass — i.e. while recording command buffers — and the logic thread took
the same mutex every tick in `updateCSMCascades()` (one futex block per tick, measured). Replacing
the per-batch lock by a once-per-call SNAPSHOT exposed what the lock had been hiding by accident:
`Node::destroyTree()` → `LightSet::remove()` → `destroyFromHardware()` ran synchronously on the
LOGIC thread, so a frame holding the snapshot dereferenced a light whose node was destroyed, and
whose shadow descriptor set and shared-UBO element were freed while frames in flight still read
them — that second half predates the snapshot and was never protected by the lock.

**Fix:** (1) `AbstractLightEmitter::touch(sphere, readStateIndex)` reads position and radius from
the published block of the latched slot — the render thread never reaches a light's parent entity.
(2) `LightSet::remove()` RETIRES the light (erased from the sets, stamped with the render frame
counter); `destroyRetiredLights()` runs from `Scene::beginRenderFrame()` behind the in-flight fence
and destroys, on the render thread, the lights retired more than `framesInFlight()` frames ago.
(3) `updateCSMCascades()` copies the CSM lights under the mutex and refits outside it.
**Rules:** never hold a shared mutex while recording; a snapshot keeps a COMPONENT alive, not its
entity; GPU resources die behind the fence, on the render thread. Full contract:
[`src/Scenes/AGENTS.md`](../src/Scenes/AGENTS.md) § "LightSet & Background-Derived Lighting".

### A lazily-created resource MATERIALIZES ITSELF at the first resize (Sep 2026)

> [!CAUTION]
> **Symptom:** the post-process stack keeps both lighting lanes resident but creates only the
> selected one. It works — until the window is resized, after which every alternative reports
> `created` and the memory saving is gone. Nothing in the resize path mentions laziness.
>
> **Cause:** `PostProcessStack::resizeAll()` iterated every resident effect and did
> `effect->setCreatedFlag(effect->resize(w, h))`. `resize()` **destroys then creates**, so calling
> it on a never-created effect *is* a creation, and the line right after raises its flag. The
> laziness evaporated on a gesture that has nothing to do with it.
>
> **Rule:** any per-object lifecycle sweep — resize, reload, revalidate — must skip what was never
> created, and the "created" flag must be the one thing that decides. Fixed by an
> `if ( !effect->isCreated() ) { continue; }` guard, with the symmetrical fixes in `createAll()`
> (creates only what is selected) and `destroyAll()` (destroys only what exists — `destroy()` on
> an effect that never ran `create()` releases members it never assigned).

### An automatic fallback on a WARM-UP condition defeats the laziness it was paired with (Sep 2026)

> [!CAUTION]
> **Symptom:** the ray-traced lane runs, exactly as selected — and yet all three screen-space
> effects report `created`. Measured on Sponza the day the lazy residency landed.
>
> **Cause:** `Renderer::isRayTracingReady()` (since 2026-11-15: `PostProcessStack::FrameCapabilities::rayTracing`) is false for the first frames of **every** scene (the
> TLAS is built asynchronously) and it **cannot distinguish "not yet" from "never"** — it is a
> null/created test on the current TLAS plus a non-empty descriptor-set check, nothing more. A
> fallback that fires on the first stalled frame therefore materialized the whole alternative lane
> on every single launch, seconds before the traced one took over.
>
> **Rule:** a fallback keyed on a condition that is *transiently* false at startup needs a grace
> period, not a debounce — `PostProcessStack::FallbackGraceFrames` (120, ~2 s) — chosen long enough
> that a warm-up never trips it and short enough that a scene genuinely without ray-traced geometry
> still recovers. And ⚠️ **verify it by reading the state, not the picture**: the frame looked
> perfect in both cases, because the correct lane *was* the one running. Only `listEffects()`
> showed the wasted allocation.

### A "nothing changed" early-out that also skips the REPORTING makes a correct system look broken (Sep 2026)

> [!CAUTION]
> **Symptom:** `listEffects()` marked TAA as selected but not running, on a frame that was visibly
> anti-aliased; `getStatus()` printed `ToneMapping: off` on a visibly tone-mapped frame.
>
> **Cause, twice over.** (1) `syncSlotSelection()` recorded the effective occupant *after* its
> `if ( effective == enabledEffect(slot) ) continue;` early-out, so a slot whose selection was
> already correct on the very first frame never reached the store and reported "nothing here" for
> the whole session. (2) The four camera-owned slots carry no selection at all — the camera
> materializes them — and reading them from the selection indices reported them off.
>
> **Rule:** state an observation on **every** path, including the one where nothing changed; and
> when a subsystem has two ownership regimes, the reporting needs two readers, not one. A report
> that contradicts the image is worse than no report — it is the thing a future session will trust
> over its own eyes.

### A setting that another setting DOMINATES should not exist — and until it goes, default to "Auto" and speak (Sep 2026)

> [!CAUTION]
> **Symptom:** the settings file reads
> `Core/Graphics/PostProcessing/LightingLane: "RayTracing"` and the frame is rendered in screen
> space. Nothing in the log, nothing on screen. Owner report, 2026-09-10, on the first settings
> reset after the post-processing tree was reorganised.
>
> **Cause:** `Core/Graphics/RayTracing/Enabled` — a *different* key, in a *different* section
> (since **deleted**, see the epilogue) — defaulted to `false` and dominated the lane choice: with
> it off the ray-traced lane was never made resident, so `installLightingFamily()` started on
> screen space. A settings reset took it back to `false` while the post-processing key kept saying
> `RayTracing`, so **a freshly written file was self-contradictory out of the box**.
>
> **Two rules, both learned here:**
> 1. **A key that another key can override must not default to a concrete value.** Default it to
>    `"Auto"` — resolve against what the machine actually offers — so a generated file can never
>    contradict itself on any machine. A fixed default is a claim about a state you do not control.
> 2. **An EXPLICIT request that cannot be honoured must be traced**, naming the dominating key and
>    its current value. And only an explicit one: `"Auto"` is a policy, not a request, and warning
>    on the default trains the reader to ignore the warning.
>
> ⚠️ Naming the key well is not a substitute for either. This key was *deliberately* named
> `LightingLane` rather than `EnableRayTracing` precisely to avoid being confused with the device
> switch — the confusion happened anyway, on the very next reset, because the failure was silent.
> A good name helps someone who is already looking; a trace is what makes them look.
>
> **Epilogue, same day: the dominating key was DELETED** (owner decision). Two settings that
> express the same intent, one silently overruling the other, is a defect of the *schema*, and the
> two rules above are only the mitigation. What made deletion possible was checking what the key
> actually gated:
> - ⚠️⚠️ **The documentation of it — written the same morning, by the same hands — was wrong.** It
>   claimed the key gated the `SHADER_DEVICE_ADDRESS | ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY`
>   usage flags on every VBO/IBO, `createRTDescriptorSet()` (the sub-service's `RayTracing::createDescriptorSets()` since 2026-11-15, started on the device AND the lane) and the descriptor-pool AS entry. All
>   three are gated on `Device::rayTracingEnabled()` — **pure hardware**, since the RT extensions
>   are requested from `physicalDevice->supportsRayTracing()` without consulting any setting
>   (`Instance.cpp`). That false claim was then used to argue against changing the key's default.
>   **Grep the consumers of the accessor before describing what a setting controls**; a settings
>   key and a capability query that AND together at every call site look identical from the call
>   site and are not.
> - Its one real job — creating the `AccelerationStructureBuilder` — moved onto the key that was
>   already expressing the intent. ⚠️ That makes the lane a **launch** decision: a BLAS is built
>   when a geometry loads and cannot be added later, so a runtime switch to the traced lane is
>   refused rather than silently rendering nothing.

### The GPU profiler lists its scopes in command-stream order, whatever frame a scope first appeared in (Oct 2026)

`GPUProfiler::accumulate()` appended a label seen for the first time at the END of its flat list, each entry carrying
only its own depth: a scope absent from the first harvested frames (`DeferredLights` before a light is resolved,
everything after a `getGPUTimings("reset")`) was printed after `FinalComposite`, and its depth read as a child of it
(macOS peer, M2, `labyrinth`; reproduced on the M6 by `setDeferredPunctualLights(0)`, `getGPUTimings("reset")`,
`setDeferredPunctualLights(1)`). **Fix:** a new label is inserted after the furthest entry of the same frame's previous
records. A lower sample count on such a scope is normal: it exists only in the frames that recorded it.

### Not reproduced: a terrain drawn before its PerLight descriptor set exists (0 in 20 launches, 2026-11-24, its item closed)

Seen by the Windows peer on 2026-10-02 (RTX 3060 Laptop, `--disable-cef`, validation layers off), once in three
launches of `lighten-marbles` — and twice that day on NVIDIA during the physics validation: four errors right after
the terrain was created and before the 'Moon' cubemap loaded, on `TerrainSceneFloorDetailWindow` and
`TerrainSceneFloor`:

```
[RenderableInstance] Descriptor set contract violation: the sealed pipeline layout declares the 'PerLight' set,
but the renderable instance cannot provide it. The draw call is skipped.
```

The draw is skipped: no crash, no VUID, and the next launches were clean. It read as a load-time race — the
terrain's renderable instance drawn before the scene's lights give it its per-light set — and the engine item
`lighten-marbles-perlight-descriptor-race` kept it until 2026-11-24 (engine 74beadf5): **0 time in 20 launches**,
8 on Linux (RTX 3070 Ti, the layer loaded) and 12 on Windows (RTX 3500 Ada: six without the layer as on the day it
was seen, six with it), the terrain and its detail window loading before the cubemap in every journal.

⚠️ Which change removed it is not known, and the Windows machine is no longer the one of 2026-10-02. **If that
message comes back, it is this race**: reopen it with the launch count and the device, and look at which side is
late — the renderable instance's per-light resources, or the light set's.

## Shader/GLSL Pitfalls

### A GLSL local which hides another one gives no warning — every reflection under 5 cm was lost (2026-12-27)

- **Symptom**: a black line at the foot of anything standing on a polished floor, ray-traced lane.
- **Mechanism**: in the hit branch of the trace of `RTR`, a local `worldNormal` (the normal of the hit) hid the `worldNormal` of the reflecting surface. The test against
  self-intersections compared the normal of the hit with itself, true for every hit, and dropped them all under 5 cm. Introduced by the guard against degenerate normals (2026-09-13).
- **Rule**: glslang has no warning for it. In a long `main()`, a local of a nested block says in its name what it belongs to (`scaledHitNormal`).

### Light added before the blur of the reflections leaks over the outlines (2026-12-27)

- **Symptom**: the image of an explosion in a car body drew a red halo around the car, and blots along its edges.
- **Mechanism**: the gather of the reflections looks at no depth, and the combine divides by the gathered confidence. An ordinary reflection hides both; a light thousands of times brighter
  than its surroundings shows the first, and is multiplied by hundreds by the second where the confidence is close to zero.
- **Rule**: what is much brighter than the scene gets a blur of its own, which stops at the outlines, and is added after the division
  ([`subsystems/graphics/53-fire-and-explosions-in-the-reflections.md`](subsystems/graphics/53-fire-and-explosions-in-the-reflections.md)).

### The ambient-pass chain has ONE lighting model — three legacy legs were deleted as dead (2026-10-08)

GCC `-Wduplicated-cond` (paranoid warning set) found three unreachable branches in the ambient-pass `if / else if` chain
of `src/Saphir/LightGenerator.cpp`: a reflection + refraction glass blend and the reflective / refractive IBL legs that
followed. They were the NON-PBR legs ("Non-PBR Glass - legacy behavior", "IBL (non-PBR reflective, e.g. Standard)"),
shadowed since `1c1d94ba2` (2026-08-12) removed `m_usePBRMode &&` from the PBR branches, and obsolete since the
non-PBR material (`BasicResource`) is gone. They were deleted in `03608b66` (rendering byte-identical: they never ran).
⚠️ Do not resurrect them: the chain is ordered by quality tier only (high-quality legs first, then the low-quality
fallbacks), never by material model. The low-quality leg's own gap is item `low-quality-pbr-glass-loses-refraction`.

### A cache keyed by a bare hash serves one program for another — the renderer's program cache is exact now (2026-10-31)

`Renderer::m_programs` mapped a `size_t` (each generator's `computeProgramCacheKey()`, a boost-style `hashCombine`) to a
program, with no equality behind the hash; its only guard compared the material set layout, identical for the passes of
one layer. Every lit layer gets a program for EVERY pass type at load (`Scene.rendering.cpp`: directional, point, spot
shadow passes and the cascades), and the hash folds in the render pass handle — an address, so the collisions changed
from run to run. A temporary probe (each program is named `"RenderableInstance" + passType`) caught it on `city 32`:
`RenderableInstanceSpotLightPassShadowMap` drawn for `DirectionalLightPassCSM` (`CityBuildings6`, layer 8), the sun's
2D-array shadow view bound to a `sampler2D` — `VUID-vkCmdDrawIndexed-viewType-07752`, 1 run in 6 then 1 in 12; a cube
variant on macOS. `Saphir::Generator::ProgramKey` replaces the `size_t`: the bytes of every input, compared exactly (engine 607cca23;
the same sequence clean on the three OS: Linux 12 runs, macOS 6, Windows 8 — 0 VUID, 0 program served for another pass;
Windows never showed the pre-fix VUID-07752, so its runs prove no regression there, not the fix).
⚠️ Never key a cache that SERVES an object by a hash alone; a hash only places a key. The pipeline cache followed
(2026-11-01): `Renderer::m_graphicsPipelines` is keyed by `Base::ExactKey` (`GraphicsPipeline::getKey()`, the base's
generic exact key, `ProgramKey` now an alias of it — base `docs/subsystems/source-tree/27-exact-key.md`). A/B against
the bare-hash build, alternated, 3 runs each, Linux RTX 3070 Ti, validation layer loaded: `city` 396 pipelines built /
7830 reused, `sponza` 176 / 6998, on both builds in every run, 0 VUID, 0 `[Error]` — the same sharing, so no collision
was hiding there. The peers at engine 0c15dca6 / base e87b53f: Windows (RTX 3500 Ada, MSVC /W4 /WX) the same
396 / 7830 and 176 / 6998, 2 runs each; macOS (M6, MoltenVK, no RT lane) city 396 / 5415 twice, sponza 176 / 4613 on
three warm-cache runs — its first, COLD-cache run gave 172 / 4175 (90 slow pipeline creations in the 10 s before the
shutdown: the counters count what was requested by then, so compare them on warm runs only). 0 VUID everywhere.
The last ones followed (2026-11-01): `Renderer::m_samplers` (every field of the create info, the floats by their bits)
and the `m_variants` of `CombinePass` / `DenoisePass`. Those two are looked up ONCE A FRAME per group: their key is a
member rebuilt with `Base::ExactKey::reset()`, which keeps its storage (no allocation once it reached its size). It
holds every input of the generated shader, the GLSL snippets included — the old signature saw only the prefixes, the
sampler count and the needs, and relied on a snippet being a function of those — plus, for the denoise pass, each
target's format and the group's extent. A/B against engine 8c538fc6 (bare hash there), one-off shutdown traces in both
builds, alternated, 3 runs each, Linux RTX 3070 Ti, layer loaded: `city` 15 samplers, 3 combine and 2 denoise variants,
`sponza` 14 / 1 / 1, the pipelines unchanged (396 / 7830, 176 / 6998), the same on both builds in every run, 0 VUID,
0 `[Error]`. The two `Physics::Manager` maps (`m_pipelineLayouts`, `m_computePipelines`, `size_t`-keyed) were never
filled, only cleared: removed (owner). No cache of the engine is keyed by a bare hash any more. Found on the way: both passes set a variant's pipeline BEFORE its descriptor sets and uniform buffers, and serve a variant whose pipeline is set — a failure in between left a variant served the next frame with EMPTY per-frame vectors, indexed by the frame index. The pipeline now joins the variant last. After that change (and `DenoisePass` reusing the multi-target `createFullscreenPipeline()`), one more alternated pair each: `sponza` 14 / 1 / 1 and 176 / 6998 again, `city` 15 / 3 / 2 with 402 pipelines built / 8340 reused on BOTH builds — the city's pipeline counters moved between the two sessions while A and B stayed equal in every pair; 0 VUID, 0 `[Error]`. Probable cause, the WALL CLOCK: `city` builds its sun from `PhysicalSky::realTimeClock()` (projet-alpha `City.cpp`), so a load at another hour is another scene (street lamps and night materials at night, sun shadows by day). Every load agrees: Linux 07:35 → 396, Linux 07:46 → 402 (sunrise on 2026-11-01), macOS 03:14 → 396, macOS 10:39 → 402, Windows 03:20 → 396, Windows 10:45 → 402. The journals show the scene differing: every 396 load logs `Celestial clock 'CitySunClock': sunset (…)` with the sun below the horizon (Linux 07:35: sun direction y = -0.010; Windows 03:20: street lamps `lit`), every 402 load logs no such line (sun up, lamps `out`). Not isolated further (no load with the clock pinned: the scene has no switch for it). Peers at engine 67ce7661 / base e9b5a9e: macOS M6 city 402 / 5885 (three loads), sponza 176 / 4613 unchanged; Windows RTX 3500 Ada city 402 / 8300 (three loads), sponza 176 / 6998 unchanged; AMD RADV Renoir (Mesa 26.0.8, ScreenSpace lane, forced in a settings copy) city 402 / 5885 at 10:56, sponza 176 / 4613 — the same counts as the macOS ScreenSpace lane; 0 VUID everywhere. ⚠️ Compare `city`'s pipeline counters only between loads made minutes apart (alternated A/B), never against a number from another session.

### An exact key still serves the wrong object when an input is a name, an address or missing (2026-12-23)

**Symptom**: no error, no `VUID-`; an object drawn with another one's state (a wireframe ground drawn filled, a sprite with
the depth state of the instance prepared first). `Renderer::m_programs` stores the program WITH its pipeline for the
whole run. ⚠️ Key an object by its `cacheIdentity()`; add the pipeline states as well as the GLSL inputs. A Debug build
reports a wrong hit: `served the wrong program`. [`pipeline-caching-system.md`](pipeline-caching-system.md) § *Identities*.

### A generator never spells its own model-view-projection matrix; a `mat4` varying takes FOUR locations (2026-10-31)

The TBN debug view (`TBNSpaceRendering`) failed to compile for EVERY instanced renderable (Windows-PA and Linux,
projet-alpha `city 32` + `SceneManager.enableTBN(1)`: 426 programs refused, the trees, their imposters and the street
props without their tangent frame). Two defects, the second hidden by the first:
- its instanced `flat out mat4` took `getNextShaderVariableLocation()` — ONE location — so the next varying overlapped
  it (glslang "overlapping use of location 1"). A matrix varying reserves its columns: `getNextShaderVariableLocation(4)`
  for a `mat4`, `(3)` for a `mat3` (the vertex stage's TBN matrices already did);
- it read the view-projection matrix from the VIEW BLOCK, which no longer has it (it is pushed now).
The fix removed both at the root: the generator projects through `AbstractVertexStage::modelViewProjectionMatrixExpression()`
(Saphir doc 05) and passes clip-space vectors, no matrix varying at all. ⚠️ A generator that writes its own matrix
expression breaks silently on the next change of where a matrix lives — only the programs of that generator fail, at
the first time a renderable asks for them.

### Read the GENERATED GLSL — a variable computed and never used is two subsystems never connected (Aug 2026)

The engine writes its shaders. When a rendering feature looks half-present, the fastest instrument
is the generated source, not the C++ that emits it:

```jsonc
// ~/.config/LNIsle/projet-alpha/settings.json
"Core/Graphics/Shader/EnableSourceCodeDump": true,
"Core/Graphics/Shader/EnableBinaryCache":    false,   // ⚠️ MANDATORY
"Core/Graphics/Shader/EnablePipelineCache":  false    // ⚠️ MANDATORY
```

⚠️ **Both caches must be off.** A cache hit skips generation entirely, so the dump directory stays
empty or stale and you conclude the feature was never generated. The GLSL lands in
`~/.cache/LNIsle/projet-alpha/generated-shaders/<domain>/`. Restore the three keys afterwards.

**What it caught.** Transmissive glass rendered milky white. The tier was the obvious suspect —
grab pass or cubemap fallback? The dump answered in one grep: **28** scene-rendering shaders
contained `gpRefractedUV`, so the high-quality grab pass was running everywhere. But
`SurfaceTransmissionColor` was *used* in only **2** of them — the ambient passes. The other 26
sampled the grab pass, assigned the result to a `const`, and never read it again, adding an
albedo-based term instead. A dangling computation of that size is not a micro-optimisation
oversight: it is the signature of **two subsystems written against each other and never wired
together** — here the grab-pass generation in `Graphics/Material/StandardResource.cpp` and the
lighting composition in `Saphir/LightGenerator.PBR.cpp`. Grep the dump for a declared-but-unread
variable whenever a feature is "implemented" but invisible.

⚠️ Do not expect a warning from anywhere: the GLSL compiler dead-strips a pure texture fetch in
silence, glslang emits nothing, and the validation layers see a perfectly legal pipeline.

### `Location::Top` orders by EMISSION, so a generator that CONSUMES must run after the one that DECLARES (Aug 2026)

Two blocks of `StandardResource::generatePBRFragmentShader()` both emit at `Location::Top`, and the
order there is simply the order the C++ ran. Wiring `KHR_materials_volume`'s thickness map into the
grab-pass ray length put the consumer (the transmission block) **above** the producer (the texture
component block) and produced, at runtime:

```
ERROR: 0:132: 'SurfaceVolumeThickness' : undeclared identifier
```

⚠️ **The C++ compiles either way.** Nothing in the build, and nothing in the generator, notices that
a texture component is read before it is declared — only the launched engine says so, and only
because it prints the erroneous GLSL in full. Whenever a component's variable is consumed by another
generation block, check which of the two runs first, and leave a comment at the site saying so;
`ComponentType::VolumeThickness` now carries one.

### The fragment stage has NO view matrix — plan the space you work in before writing the maths (Aug 2026)

Writing a screen-space refraction in world space compiles fine in C++ and dies at GLSL compile time
with `'viewMatrix' : no such field in structure 'ubView'`. Three facts, all of them easy to assume
away:

- The regular View UBO (`Generator::Abstract::declareViewUniformBlock()`) carries
  **`projectionMatrix` but no view matrix**. For regular rendering the view matrix is a push
  constant.
- That matrices push constant is declared **`VK_SHADER_STAGE_VERTEX_BIT | GEOMETRY`** only.
  A fragment shader cannot read it.
- The **cubemap** View UBO does carry view matrices, but inside a per-face `instance[]` array indexed
  by `gl_ViewIndex`, a **vertex** input — so `ViewUB(..., true)` is a vertex-stage-only expression.

⚠️ The failure surfaces as a **runtime shader-compile error**, not a build error: the generator emits
the text happily. It is caught only by launching and reading the log — one more reason the engine
prints the erroneous GLSL in full.

The way out is usually to change space rather than to widen a push-constant range or grow the UBO
(both have engine-wide blast radius): **view space costs nothing extra** — the camera is the origin,
so the incident direction is `normalize(positionViewSpace)`, `projectionMatrix` alone finishes the
job, and the transform is rigid so world-space LENGTHS carry over untouched. See
`src/Saphir/AGENTS.md` § "Screen-space refraction is done in VIEW space".

### ⚠️⚠️ Editing an asset while the engine is running gives you the OLD one, silently (Aug 2026)

`Core.openFiles()` goes through the resource manager, which serves a **cached** material and
geometry for an asset it has already loaded this process. Regenerating
`VolumeAbsorptionProbe.glb` with a five-fold different thickness and re-capturing produced a
**byte-identical** image — max diff 0 — and the natural reading of that is "the change did nothing",
which sent the diagnosis down a wrong path.

**Restart the engine after touching a `.glb`**, and make the first check a diff against the previous
capture: if it is exactly zero, suspect the cache before suspecting the change. A real no-op is
usually zero for a *structural* reason you can state in advance (a material that does not declare
the feature, a factor of zero); a zero you cannot explain that way is a stale load.

### ⚠️⚠️ A test can lose its discriminating power when you remove the defect it was measuring through

`VolumeAbsorptionProbe` (bench asset, three glass spheres: no volume / attenuation colour without
distance / colour **and** distance) used to separate its third sphere cleanly — green cap, measured
`(161,175,155)` against `(219,220,220)` for the two controls. After the transmission composition was
corrected the three came out **identical to within 0.5 of a code value**, and the probe now proves
nothing.

That is not necessarily a regression in the absorption. The green came from the *additive light-pass
term* — `albedo × beerAbsorption × radiance`, driven by a 100 000 lux key light — which is precisely
the defect that was removed. With it gone, the pixel is dominated by
`reflectedColor * fresnelDielectric`, and the transmitted term it should be discriminating is
sampled from a **near-black background** (the probe floats against dark trees), so absorbing 99 % of
almost nothing is invisible.

⚠️ The lesson generalises past this probe: **a control that discriminates through the defect stops
discriminating when the defect is fixed, and its silence then reads as a regression.** Before
declaring one, check what the criterion was actually measuring.

**Resolved 2026-08-29, and the second cause was in the asset, not the engine** — see the next entry.
The probe got the bright backdrop it needed AND a winding fix, and now reads
G/R = 0.993 / 0.993 / 14.717.

### ⚠️⚠️ Inverted triangle winding is INVISIBLE on a closed mesh — it shows up as Fresnel = 1 (Aug 2026)

`VolumeAbsorptionProbe`'s generated spheres had their two triangles wound the wrong way round. A
closed convex mesh looks **exactly the same**: back-face culling keeps the far side instead of the
near one, and a sphere is a sphere either way. Nothing in the geometry, the validation layers or the
log says a word.

What betrays it is the **shading**: the outward normal then points away from the camera, so

```glsl
NdotV = max(dot(reflectionNormal, -reflectionI), 0.0)   // clamps to 0 everywhere
F     = F0 + (1.0 - F0) * pow(1.0 - NdotV, 5.0)          // = 1 everywhere
```

A Fresnel term pinned at 1 means **total reflection and zero transmission**: the glass renders as a
dark mirror and no amount of work on the transmission path changes anything. Three separate
hypotheses were burned on the engine before the geometry was suspected — the grab pass, the render
lists, the composition — and all three were wrong.

⚠️ **Suspect the winding whenever a transmissive or refractive surface refuses to transmit while its
grab-pass sample is provably correct.** The check is one line: output `1.0 - F` and see whether it is
zero.

**The method that found it, worth reusing.** Bisect the shading expression by writing intermediate
factors straight to the fragment colour, packed three at a time into R/G/B and scaled into the
tone-mapper's range (`* 20000.0` here, since these are linear radiance values and an un-scaled
[0,1] factor tone-maps to black):

1. the raw sample — `fragmentColor.rgb = SurfaceTransmissionColor;` → read the panel exactly, so the
   grab pass was innocent;
2. the whole term — `transmittedLight * transmissionFactor * (1 - F)` → exactly 0;
3. its factors — `vec3(transmissionFactor, albedo.g, absorption.g) * 20000.0` → all non-zero, and the
   absorption already discriminated correctly;
4. what was left — `vec3(1.0 - F, ior / 3.0, F0) * 20000.0` → `1 - F` **zero** with a small F0, which
   is only possible if `NdotV` is zero.

Four builds, each answering one question. Guessing at the engine cost more than that.




### Push Constants: the 128-Byte Minimum Guarantee (Jul 2026)

> [!CRITICAL]
> The Vulkan spec only guarantees **128 bytes** for `maxPushConstantsSize`. NVIDIA exposes
> 256, but part of the AMD/Intel fleet exposes exactly 128 — a pipeline layout declaring a
> larger range fails to create there (`vkCreatePipelineLayout` rejects it).
> VALIDATION (2026-07-25): `Vulkan::PipelineLayout::createOnHardware()` now rejects any
> range above the DEVICE limit (hard error) and warns on any range above the 128-byte
> minimum guarantee. A min-spec warning in the logs is a portability defect to fix.

**Known state:**
- RTGI's former trace push constants were exactly 128 B; adding the previous-frame matrix
  for temporal reprojection forced the migration to a **per-frame UBO** (`FrameUBOData`,
  owned by `Graphics::GIDenoiser` since the Aug 2026 extraction).
  Use the same pattern for any effect whose per-frame data outgrows 128 B:
  `IndirectPostProcessEffect::getInputLayout(samplerCount, uniformBufferCount)` +
  `createPerFrameUniformBuffers()` + `updateUniformBufferData()`.
- **FIXED (2026-07-25, motion vectors B1):** the scene-pass `useAdvancedMatrices` path
  pushed **132 bytes** (view 64 + model 64 + frameIndex 4). With the `InstanceTransforms`
  SSBO (`SetType::PerSceneTransforms`), the non-instanced scene paths now push
  VP + frameIndex (classic) or V + frameIndex (advanced) = **68 B**; the model matrix comes
  from the per-instance SSBO entry (`gl_InstanceIndex`, slot in `firstInstance`). The 132 B
  block only survives as a fallback for scenes whose instance transforms failed to
  initialize. See `src/Saphir/AGENTS.md` § "InstanceTransforms SSBO Path".
- **FIXED (2026-07-25, B1 milestone 5):** the INSTANCED advanced/billboard block declared
  V + VP + frameIndex = **132 bytes**. It now pushes V (+ frameIndex) only — the shader
  recomposes VP from the view UBO projection × V (`prepareModelViewProjectionMatrix()`
  instanced branches; shadow instanced billboard included — the ShadowCasting vertex
  shader now declares the view uniform block for every instanced program). All scene and
  shadow push blocks are ≤ 128 B; the PipelineLayout creation-time validation keeps it so.

**Rule:** before adding ANY field to a push constant block, sum the struct size; at
> 128 B, migrate to a UBO/SSBO instead. Never rely on the 256 B NVIDIA limit.

**Verification traps:**
- ⚠️ A size guard (`static_assert(sizeof(Block) <= 128)`) proves nothing until it has been seen firing: add one
  `float` to the block, check that the build breaks with the guard's message, then remove the probe.
  `RTAO::TracePushConstants` ends exactly on byte 128 — zero margin.
- ⚠️ A quiet log does not prove an effect was created or ran: the RT trace programs are never named in the log. The
  positive proof is the effect's per-pass line in `Core.RendererService.getGPUTimings()` (e.g. `RTAOEffect/trace`
  with a non-zero sample count).
- A mask written to the scene colour for inspection still goes through exposure and tone mapping: normalise the
  capture (min/max) before reading it.

### GLSL smoothstep Undefined Behavior

> [!CRITICAL]
> `smoothstep(edge0, edge1, x)` is **undefined when `edge0 >= edge1`** per GLSL spec.
> On some GPUs this produces NaN, causing visual flickering/darkening.

**Affected pattern** (SSS wrap lighting):
```glsl
// WRONG — when sssIntensity = 1.0, this is smoothstep(1.0, 1.0, x) → UB
float sssWrap = sssIntensity;
float wrapFactor = smoothstep(sssWrap, 1.0, NdotLWrap);

// CORRECT — clamp to ensure edge0 < edge1
float sssWrap = min(sssIntensity, 0.99);
```

**Code reference:** `LightGenerator.PBR.cpp` lines 702, 716

### Clear Coat Normal: Do NOT Use Vertex TBN

The clear coat normal map must use a fragment-local tangent frame, NOT `ViewTBNMatrix`. Using vertex TBN causes:
- GPU hangs when base normal mapping is not active
- GLSL compilation errors (`svViewTBNMatrix` undeclared)

Use the same `cross(N, up)` pattern as anisotropy. See: `Saphir/AGENTS.md` (Clear Coat Normal section).

### Critical: World-Space Y Reconstruction from Depth (Y-UP)

> [!CRITICAL]
> **`cross(right, forward) = viewYAxis` (row 1 of view matrix). NOT `cross(forward, right)`!**
>
> When reconstructing world-space positions from depth using camera basis vectors,
> the camera "up" vector must be computed as `cross(cameraRight, cameraForward)`, not
> `cross(cameraForward, cameraRight)`. In a right-handed coordinate system with axes
> (right, viewY, backward):
>
> - `cross(right, forward) = cross(X, -Z) = +Y` → correct view Y axis
> - `cross(forward, right) = cross(-Z, X) = -Y` → **inverted**, causes Y-flipped reconstruction
>
> **Symptom:** Height-dependent effects (fog, height-based coloring) appear vertically
> inverted — e.g. fog disappears from screen bottom when looking up.
>
> **Note:** SSAO/SSR work in view space with relative positions, so the sign error
> cancels out. Only effects that need **absolute world-space height** (like atmospheric
> fog) expose this bug.
>
> **Code reference:** `Effects/Atmosphere/AtmosphericFog.cpp` — shader `cameraUp` computation

### Critical: Inscattering Light Direction Convention

> [!IMPORTANT]
> **When `setLightDirection()` takes the emission direction (sun → scene), negate it
> for inscattering `dot(rayDir, -lightDir)`.**
>
> The `dot(rayDir, lightDir)` product gives cosAngle = +1 when looking **away** from
> the sun (same direction as light travel), which is the physically correct forward
> scattering peak. But the **expected visual result** (UE5-style sun glow on the horizon)
> requires maximum inscattering when looking **toward** the sun.
>
> **Fix:** Use `dot(rayDir, -lightDir)` so the glow appears around the sun, not
> at the anti-solar point.
>
> **Code reference:** `Effects/Atmosphere/AtmosphericFog.cpp` — shader inscattering section

### Critical: Environment Cubemap Sampling Convention (RAW direction since Y-up)

> [!CRITICAL]
> **A world direction `D` samples any environment cubemap RAW — `D` itself, never a
> negated component.** The world is Y-UP and cubemaps are stored Y-up: nothing to
> compensate.
>
> ⚠️ **The old rule `vec3(D.x, -D.y, D.z)` is DEAD.** It was correct only while the world
> was Y-down (UP = -Y). Do not restore it from an old capture, an old comment, or this
> paragraph's history. Sites that must all agree: the skybox
> (`Material/Helpers.cpp` `checkPrimaryTextureCoordinates`), the material reflections
> (`StandardResource` bindless reflection GLSL), `LightGenerator`, SSR, RTGI, RTR,
> `IBLBaker`.
>
> **Symptom of a stray negation:** the sky is read upside-down — GI bounces tinted by the
> ground where the sky should be, ray-miss reflections showing the wrong hemisphere,
> and on the skybox itself the +Y/-Y faces swapped with the four side faces mirrored
> vertically. **Invisible on a near-uniform sky, and no assertion can see it.** The only
> detector is an axis-labelled cubemap on screen: `coordinates-debug` +
> `AxisDebug` (bright R=X+, G=Y+, B=Z+, Cyan=X-, Magenta=Y-, Yellow=Z-, same palette as
> the compass) — the face colour must equal the compass sphere colour in that direction,
> for all six. ⚠️ Looking at the nadir needs the camera BELOW the ground
> (`Act.setPosition(0,-30,0)`) or the ground plane masks the `-Y` face entirely.
>
> **What is NOT a defect:** each face displays **mirrored horizontally** relative to its
> stored pixels. Said properly: **a cubemap face stores the view of that wall taken from
> OUTSIDE the cube, looking inward** — the standard Vulkan cube-face mapping is left-handed
> while the world is right-handed (`screen-right = look × up`, measured). The engine does
> NOTHING at load: `CubemapResource::load(Pixmap)` cuts the 3×2 cross into six pixmaps and
> uploads them as-is. The equirectangular loader already bakes the convention in
> (`u = atan2(dz,dx)/2π + 0.5` reads non-mirrored on screen). Do not "fix" it with a
> negation at a sampling site — that would desynchronise the display from the IBL, which
> samples the same cubemaps.
>
> **Seam-continuity test — decides an asset's authoring convention numerically, no launch.**
> Under the hardware convention the four side faces form a closed ring whose seams are
> pixel-exact:
>
>     +X col 0 ≡ +Z col N-1    +Z col 0 ≡ -X col N-1
>     -X col 0 ≡ -Z col N-1    -Z col 0 ≡ +X col N-1     (rows correspond directly)
>
> An "authored from inside" (mirrored) set matches the SAME column pattern against the
> OPPOSITE neighbour (`+X col 0 ≡ -Z col N-1`, …). Compare the mean absolute difference of
> both pairings. Measured Aug 2026 over the 11 packed assets: 9 give **0.17–1.87** for the
> outside pairing against **6.22–56.85** for the inside one — the engine convention is
> confirmed by the content itself. Two are mute, and knowing why matters: `DNCity` reuses
> ONE image for both `+X` and `-X` (MAD 0.0), which makes the two hypotheses symmetric, and
> `AxisDebug` is flat colour per face. **A tie is a degenerate asset, not a failed test.**
>
> **Correcting an inside-authored asset:** flip each face tile horizontally **in place**.
> ⚠️ Never mirror the whole packed cross — that also exchanges the columns, moving faces onto
> the wrong axes. All six tiles take the same flip, poles included (`+Y`/`-Y` keep their top
> edge on the same axis, `-Z` and `+Z` respectively). `AxisDebug.Packed.png` was re-authored
> this way (Aug 2026) and is now correct: **its labels read BACKWARDS in an image editor and
> upright on screen. That is the correct state — do not "fix" the file.**
>
> ⚠️⚠️ **Reading a POLE capture: a pole face has no absolute on-screen orientation.** Its
> apparent rotation is set by the camera YAW, because looking straight up/down leaves the
> screen-up direction entirely to the body heading. A zenith shot taken while facing `-Z`
> shows `Y+` rotated 180° (`+⅄`) on a perfectly correct asset. **Never conclude from a pole
> capture without declaring its yaw** — shoot `lookAt(0,2,±100)` first, then the pole.
> Discriminator when in doubt, and it is exact: a 180° ROTATION preserves orientation
> (`Y+` → `+⅄`), a horizontal MIRROR does not (`Y+` → `+Y`, the `Y` staying upright).
> Getting this backwards turns a yaw artefact into a phantom asset defect.

### POM GPU Stress on Large Surfaces

Parallax Occlusion Mapping ray-marching is expensive at far distances, especially on large surfaces. The engine implements distance-based fade (default 8-18 m, per material through `setParallaxFadeDistances()`) and skips the march beyond it. See: `Graphics/AGENTS.md` (POM section).

### IRIDESCENCE TOOK THE BASE'S REFLECTANCE AGAINST AIR AS THE FILM-TO-BASE TERM (fixed 2026-09-22)

`evalIridescence()` existed twice (direct light, ambient pass) with `R23 = baseF0`, the base against AIR:
- a base with F0 = 0 gave R23 = 0 and an achromatic film;
- a base whose IOR equals the film's still reflected;
- there was no interface phase shift.

On both Khronos iridescence grids the colour sat in the wrong rows. The reference has it at LOW base IOR
and dark metal; ours had it at the top. Found by the macOS bench.

It is now ONE definition, `LightGenerator::declareIridescenceFunctions()`: Belcour & Barla 2017, as in the
Khronos glTF Sample Viewer (Apache-2.0). The base IOR is recovered from F0, the film-to-base Fresnel is
taken at the refracted angle, the π phase shifts are applied, and the spectral sensitivity is evaluated in
XYZ, then converted to Rec.709. Re-captured on Linux: the trend now matches the Khronos screenshots, with
0 VUID. ⚠️ The earlier bench verdict "the film sweep reads" judged the whole frame; judge a grid ROW by ROW
against the reference.

### A DOUBLE-SIDED BACK FACE REFLECTED AS AN UNTINTED MIRROR (fixed 2026-09-22)

Only the direct light turned the shading normal toward the viewer (`N = dot(N, V) < 0.0 ? -N : N`,
two-sided lighting, `5bec23db`). Every other normal kept pointing away on a back face:
- the environment normal: NdotV clamped to 0, the Fresnel pinned at 1, and F0 was lost. The back of
  `NormalTangentTest`'s gold plates reflected the sky with no gold, and the pink ones became mirrors;
- the ambient pass's IBL diffuse normal: the irradiance was read BEHIND the face;
- the G-buffer normal the post-process effects read.

It was found by the macOS bench and reproduced on Linux. Now every normal a term uses faces the viewer,
by the same rule (`faceforward(N, I, N)`, view vector `-I`). ⚠️ That rule was itself WRONG with a normal map
and was corrected on 2026-09-28 — see § Two-sided normals below: the side is the GEOMETRIC normal's. The environment normal is built ONCE by
`StandardResource::declareEnvironmentFrame()`: it was redeclared by seven sites, and it also mixed spaces
(`TangentToWorldMatrix[0..1]` is a VIEW-space frame, `NormalWorldSpace` a world one). It is now
`WorldTBNMatrix · n`, in world space end to end.

Measured on the glTF bench (Linux, ScreenSpace lane, 16 captures): only the two back views of the
double-sided tests move (12 % and 9 % of their pixels). Every front view is unchanged to 0.01/255. That
proves the old space mix was invisible from those FRONT poses (view ≈ world rotation), and bench poses
cannot vouch for it elsewhere.

### Two-sided normals: the SIDE is the geometric normal's, the sign goes on the perturbed one (fixed 2026-09-28)

Symptom: hard-edged near-black texel blobs on the `terrain` ground (`Grounds/Mud001`, normal + height maps), denser
toward the horizon. Reported by the macOS and Windows peers on 2026-09-25 (item
`terrain-ground-black-blobs-indirect-diffuse`, now deleted), reproduced on Linux: 2850 relatively dark pixels (255
blobs) in the near-ground crop of the spawn frame (`terrain --demo-options 100000,25,forest=false`) — **7** after the fix,
0 VUID.

Cause: the two-sided rule decided the side from the PERTURBED normal itself — `N = dot(N, V) < 0.0 ? -N : N` in the
light passes, `faceforward(N, I, N)` for the ambient pass's G-buffer normal, the same test for the environment normal
(`declareEnvironmentFrame()`). At a grazing view a normal-mapped texel legitimately leans away from the camera on a
FRONT face; the rule turned it upside down, so NdotL <= 0 whatever the light. Read on a blob pixel in a RenderDoc
capture: perturbed view normal (-0.017, 0.782, -0.623) turned into (0.017, -0.782, 0.623), while the geometric normal
faced the camera (dot with the view position -1.64). Now the three sites decide with the frame's third column
(`transpose(ViewTBNMatrix)[2]`, `WorldTBNMatrix[2]` — the geometric normal in both the vertex and the heightfield
paths, no extra varying) and apply the sign to the perturbed normal, as the IBL diffuse normal already did. That is
also what three.js and Filament do (a flip for the back face of a double-sided material, never from the texel).

What the bisect taught — every step that LOOKED conclusive and was not:
- ⚠️⚠️ **Disabling `Core/Graphics/ShadowMapping/Enabled` also switched the SUN off on `terrain`** (flat frame, no
  modelling, crop mean 98 → 41): the blobs "vanished" because every pixel lost the sun. A shadow A/B must first prove
  the light still lights.
- Not NaN: the overflow census counted 0 NaN / Inf over 399 frames (positive control PASS). The blob pixels carry
  the albedo's hue (18, 14, 7): a finite, sun-less value.
- Not shadow acne: `setShadowBias` 0.005 → 0.5 and `NormalOffsetScale` 1 changed nothing; the classic map (1 m texels)
  showed the same cm-sized blobs.
- Not the sun's height: identical counts at 45, 60, 75 and 90 degrees of elevation. The normal map's largest tilt is
  45.5 degrees, so no texel can face away from a zenith sun on a slope under 44 degrees — a light-independent,
  normal-map-dependent darkening is a VIEW-dependent one.
- The decisive steps: the material without its normal map (0 blobs), then RenderDoc pixel history (both terrain draws
  output exactly 0 at a blob pixel and pass the depth test) and a shader debug trace of that pixel.
  ⚠️ The build had RenderDoc OFF: a capture was triggered anyway through the replay module's target control
  (`EnumerateRemoteTargets` + `CreateTargetControl(...).TriggerCapture(1)`), no rebuild needed.

glTF bench, fix against the previous code (Linux, 12 captures): the double-sided BACK views of `NormalTangentTest`
and `NormalTangentMirrorTest` — the 2026-09-22 case — are unchanged (max 1/255); 0.3-0.5 % of the pixels move in the
grazing views (top-down, `BoomBox`, `ClearCoatTest` front): the rim of a bump leaning away from the camera is no
longer lit as if it faced it, and a spurious bright rim on a `BoomBox` edge is gone.
⚠️ Open question, not a regression: a texel facing away reflects a direction BELOW its surface (the green ground on
`NormalTangentTest`'s far rims). Engines fade that term (specular horizon occlusion, Jimenez et al., "Practical
Real-Time Strategies for Accurate Indirect Occlusion", SIGGRAPH 2016 course).

**⚠️ The smooth normal does not know the side either: the DRAWN FACET does** (2026-12-25). Symptom: black slopes along the crests of a
terrain, on facets well lit and seen from the front. Mechanism: the geometric normal is interpolated between the vertices; along a crest it
leans past the eye while the facet still faces it, `dot(N, V)` changes sign and the shading normal is turned over. Fix, at the three
sites (light passes, G-buffer normal, environment normal): the facet is `cross(dFdx(P), dFdy(P))`, and the normal is turned
only when it and the viewer are on two different sides of it, `dot(N, facet) × dot(facet, V) < 0` — the winding and the
sign of the derivatives cancel out.

Measured (RTX 3070 Ti, Release, former rule against this one, each compared with two launches of the same binary):
- glTF bench, 19 views, 0 VUID: `TwoSidedPlane` (5 views), the fronts and the backs of `NormalTangentTest` and
  `NormalTangentMirrorTest` identical to the bit; the black pixels along the folds of `SheenCloth` and at the
  foot of `DiffuseTransmissionPlant` are gone (0.02 % and 0.12 % of the picture).
- `terrain`'s trees, near and from the sky: below the noise of the wind, the same greens. `sponza`: 1.1 % of the pixels
  over 40 levels in the view of the cypress (0.02 % between two launches), its mean light +0.4 %; 0.03 % in the courtyard.
- Cost: 0.1 ms of `ScenePass` on `sponza` at 1280 × 720 (5.13 → 5.23, 1.58 → 1.68), read across two launches: no more is known.
- ⚠️ `NegativeScaleTest`'s back view differs by 0.05 % between two launches of ONE binary (the rim of a sphere sunk in a
  plate): not a reference.
- ⚠️ Not run: macOS, Windows, AMD. The run: [`rundb`](rundb/2026-12-25-rtx-3070-ti-two-sided-drawn-facet.md).

### A "BROKEN" POM WAS THREE DEFECTS AND ONE BAD TEXTURE (fixed 2026-09-22)

Owner reports, 2026-09-08 and 2026-09-22: the parallax "looks blown out" (*éclaté*). Three shader
defects and one data defect, each enough to produce it on its own:

1. **Wrong space.** The tangent-space view vector was `transpose(TangentToWorldMatrix) · (camera − P)world`.
   `TangentToWorldMatrix` is `NormalMatrix · (T, B, N)`, a VIEW-space frame: the march
   direction turned with the camera. Now `WorldTBNMatrix`. ⚠️ The name lies; read the synthesis
   (`AbstractVertexStage::synthesizeTangentToWorldMatrix()`) before using it on a world vector — the
   reflection-normal code still does, unattributed.
2. **The v sign.** `B` is the image's +Y (Khronos), i.e. DECREASING v: a tangent `(x, y)` is `(x, −y)` in UV.
   Verify with the relief read along ±X AND ±Z — a sign error on one axis shows raised along one and
   sunken along the other.
3. **Implicit derivatives in a per-pixel loop** — undefined; every march sample is a `textureGrad()` with
   the gradients of the undisplaced coordinates. Plus a bisection refinement: one linear step left the
   layers as visible slices.
4. **The texture.** ⚠️⚠️ `Grounds/Pavement005-height` is the photo's LUMINANCE (correlation 0.927 with the
   albedo): the correct shader extruded its granite grain into spikes. Measure a height map BEFORE judging
   the technique: correlation with the albedo luminance (a height is near 0), and the Frankot-Chellappa
   integral of the normal map (a coherent pair > 0.95, and its range IS the right `heightScale` in UV).
   `Pavement006` passes both (−0.001, 0.993, 0.021 UV).

Also removed: the layer count was a GLSL literal outside the program cache key (served stale through the
on-disk SPIR-V cache). It is a material UBO value. Bench: projet-alpha `relief`.

### A HARD-EDGED SPOT DIVIDED BY ZERO IN EVERY RASTER SHADER (fixed 2026-08-10)

The spot cone factor is generated as:

```glsl
const float epsilon = innerCos - outerCos;
const float spotFactor = clamp((theta - outerCos) / epsilon, 0.0, 1.0);
```

> [!CAUTION]
> **`inner == outer` is not a degenerate case — it is how a HARD CONE EDGE is expressed**, and it is
> exactly what USD's `shaping:cone:softness = 0` means, which is what **every fixture of an
> Omniverse Kit export declares**. `epsilon` is then **zero**: the division is `0/0` for fragments
> on the edge and `x/0` elsewhere, the result is **driver-dependent**, and it came back as a **pure
> black frame** on 25 correctly-placed 3750 cd ceiling spots — with no error, no validation message
> and a light set truthfully reporting all 25.

**The ray-traced path had always guarded it** (`RTR.cpp`, `RTGI.cpp`:
`max(innerCos - outerCos, 0.0001)`); the four raster generators had not. Fixed identically in all
four, which is the rule for this codegen — **a shading change must cover every generator, not just
PBR**:

- `Saphir/LightGenerator.PerVertex.cpp`
- `Saphir/LightGenerator.PerFragment.cpp`
- `Saphir/LightGenerator.PerFragment.NormalMap.cpp`
- `Saphir/LightGenerator.PBR.cpp`

**Diagnostic value**: this defect is invisible to every tool the project normally reaches for. No
Vulkan validation error, no shader compile warning, no log line — only pixels. When a light is
provably present in the light set and provably placed, and the frame is still black, **suspect the
generated cone/attenuation arithmetic before suspecting the light**.

### A radius of 0 DISABLES attenuation, it does not disable the light

`AbstractLightEmitter::DefaultRadius` is `0.0F`, and the codegen guards on it:
`if ( lightRadius > 0.0 )`. So a point or spot light with no radius has **no distance falloff at
all** — it is not dimmed to nothing, it reaches everywhere in its cone. `SceneDataConsumer` only
calls `setRadius()` when a loader declared a range (`LightDescriptor::range > 0`), so asset-imported
lights land in exactly that state. Worth knowing before blaming a radius for a dark scene: the
symptom of a zero radius is an **over**-lit room, never an under-lit one.

### Every line number of a GLSL error was wrong, and a cache entry whose name holds an `_` was never found (2026-12-23, FIXED)

- `ShaderManager::compile()` removed the empty lines of the preprocessed source BEFORE the parse: glslang then counted lines
  nobody could see, and `printCompilationErrors()` took its file number for a column. The empty lines go away from the
  printed source only.
- `extractHashFromFilepath()` wanted exactly one `_` in `<name>_<hash>.bin`. No generated shader has another one, so nothing
  showed it; `RTAO_Trace_FS` would have been compiled and written again at every launch, with an error line each time.

Details: `docs/subsystems/saphir/28-shader-sources-as-files.md` and `26-…` § Stage 2.

### The shader caches are ON by default — and what keeps that safe (Aug 2026)

Two caches and one dump sit on the shader path. Their defaults live in `SettingKeys.hpp`:

| Setting key | Default | What it actually is |
|---|---|---|
| `Core/Graphics/Shader/EnableBinaryCache` | **`true`** — flipped from `false` in Aug 2026 | the SPIR-V blob cache; skips glslang on a hit — **383 ms** on the demo below |
| `Core/Graphics/Shader/EnablePipelineCache` | `true` (unchanged) | the engine-side `VkPipelineCache` blob; the **bigger** win of the two — 5702 ms → 31 ms |
| `Core/Graphics/Shader/EnableSourceCodeDump` | `false` | **not a cache — a DUMP** (see below); renamed from `EnableSourceCodeCache` in Aug 2026 |

**Measured (2026-08-13, demo `material-debug` with all 10 options, RTX 3070 Ti, Release).** The
instrumented envelope is *source dump + cache lookup + glslang compile + `vkCreateShaderModule`*,
placed AFTER the in-memory hash lookup so it counts **cache misses only** — 232 shader modules:

| Binary cache | Total | Per module |
|---|---|---|
| OFF | 393 ms | 1.69 ms |
| ON, cold (writes the 232 blobs) | 391 ms | 1.68 ms |
| ON, warm (reads) | **10.3 ms** | **0.044 ms** |

**38× faster, 383 ms saved.** Writing the cache on a cold run is **free** (391 vs 393 ms = noise),
so there is no first-launch penalty to weigh against it. 0 residual `.tmp` files.

> [!CAUTION]
> **This cache is only safe because of its file HEADER. Do not "simplify" that header away.** A blob
> is valid only for the exact source AND the exact toolchain that produced it; hand a stale one to
> `vkCreateShaderModule` and you get a driver-level fault or garbage pixels, with no compile error
> anywhere to point at. That is why the cache shipped disabled until the header existed.
>
> Every field is validated **in full before a single byte reaches Vulkan**
> (`Saphir/ShaderManager.cpp`, `ShaderBinaryFileHeader` + `toolchainIdentity()`): magic, format
> version, source hash, shader stage, data size, FNV-1a content hash, and above all a **toolchain
> identity hash** — glslang version + SPIR-V generator version + client/target environment pair +
> engine version. Two structural checks follow: size a multiple of 4, and the SPIR-V magic word
> `0x07230203` in front. A rejected file is **deleted and the shader recompiled** — never repaired,
> never partially trusted. Writes land on a temporary path and are **renamed** into place, so a
> SIGKILL cannot leave a half-written blob behind.
>
> The toolchain hash is what makes a glslang upgrade *invalidate* the cache instead of silently
> poisoning it. It also carries the platform target pair: **macOS targets Vulkan 1.2 / SPIR-V 1.5
> while the other platforms target 1.3 / 1.6**, so a cache directory that travels between platforms
> rejects itself rather than mixing generations.

**The source code dump is NOT a cache — which is why it was renamed in Aug 2026.** Nothing ever
reads it back (the never-called `AbstractShader::loadSourceCode()` was removed on 2026-10-13), and the key it stores under
is a hash of the source itself, so it structurally cannot be one. It writes
`~/.cache/<app>/generated-shaders/`, one lazily-created subdirectory per generator
(`SceneRendering/`, `ShadowCasting/`, `PostProcessing/`, `OverlayRendering/`, `GizmoRendering/`,
`TBNSpaceRendering/`) so you can inspect what the generators produced. It is written BEFORE the
binary-cache lookup, so a cache hit does not suppress it. Enable it to *read* generated GLSL, never
to speed anything up — it stays OFF by default.

> [!CAUTION]
> **The Aug 2026 rename breaks existing settings, silently and by design.**
> `EnableSourceCodeCache` → `EnableSourceCodeDump`, and the directory `shader-sources/` →
> `generated-shaders/`. `Settings` has **no key-migration mechanism at all**: an existing
> `settings.json` keeps the old key as dead JSON, it is ignored without a warning, and anyone who
> had the dump enabled finds it **OFF** until they set the new key. The owner accepted the break
> because this is a debug facility defaulting to `false` — a key rename touching anything a user
> actually relies on would need a migration path first.

**Pipeline cache context** (`Vulkan::Device` owns the `VkPipelineCache`, `Graphics::Renderer` does
the disk I/O): 294 graphics pipelines on the same demo — driver cache active **33 ms**, driver cache
OFF **5702 ms**, driver cache OFF but the engine blob restored from disk **31 ms**. Factor **182×**,
for a 7.4 MB blob. The engine cache is what protects a cold machine, a driver update or a wiped
driver cache from a 5.7-second stall.

**What really drives load time is the VARIANT COUNT**, not the per-shader compile speed: a single
`material-debug` load generates **336 distinct SceneRendering sources** (265 fragment, 71 vertex).
Attack that number before micro-optimising the compiler path.

`--clear-renderer-cache` — renamed from `--clear-shader-cache` in Aug 2026 — wipes **three** on-disk
renderer caches: the SPIR-V binary cache, the pipeline cache, and the BC7 texture cache (see below).
An unknown switch is simply *absent*, so a script still passing the old name clears **nothing**, and
says nothing.

**Files:** `SettingKeys.hpp` (the three defaults), `Saphir/ShaderManager.cpp` (header struct,
`toolchainIdentity()`, write-then-rename), `Vulkan/Device.{hpp,cpp}` + `Graphics/Renderer.cpp`
(pipeline cache). Engine commits `56fabc9a` (binary cache hardening), `e583df40` (pipeline cache).
Contracts: [`src/Saphir/AGENTS.md`](../src/Saphir/AGENTS.md),
[`src/Vulkan/AGENTS.md`](../src/Vulkan/AGENTS.md).

**MoltenVK compiles the WHOLE restored blob inside `vkCreatePipelineCache`** (Oct 2026). With a cold Metal shader
cache (a macOS or driver update, a purge of `$(getconf DARWIN_USER_CACHE_DIR)<bundle id>`), restoring the 40.7 MB
all-demo cache took 113.6–114 s on an M6 (153 s on an M2) — on the MAIN thread until the restore moved to a worker
(`Renderer::m_pipelineCacheRestore`, two caches and one published handle:
[`subsystems/vulkan/18-…`](subsystems/vulkan/18-vkpipelinecache-the-driver-cache-the-engine-now-owns.md)). Three
consequences to keep in mind: a SHUTDOWN during that restore waits for the driver (it cannot be interrupted; owner
decision), never abandon it; a pipeline created meanwhile compiles cold on its own thread; and the restore cost
grows with the blob, not with the scene (sponza alone saves 4.8 MB) — the pruning item. `vkMergePipelineCaches`
does NOT recompile on MoltenVK (4–8 ms for the 40.7 MB cache), and its destination must be externally
synchronized: merge into a temporary cache, never into the published one.

### `disableOptimizer` is a SILENT NO-OP — glslang is built with `ENABLE_OPT=OFF` (Aug 2026)

> [!CAUTION]
> `Saphir/ShaderManager.cpp` sets `glslang::SpvOptions::disableOptimizer = true`, which reads like a
> deliberate performance decision somebody could flip to gain something. **It does nothing.** glslang
> in this build is compiled with `ENABLE_OPT=OFF`: `libSPIRV.a` contains **ZERO SPIRV-Tools symbols**
> (verified 2026-08-13), so the optimizer that flag would disable is not linked in at all. Setting it
> to `false` changes not one byte of the emitted SPIR-V — and emits no warning saying so.
>
> Making the flag meaningful would mean adding **SPIRV-Tools to the dependency cascade**, for no
> gain: desktop NVIDIA/AMD drivers fully re-optimise the SPIR-V they receive. Do not spend a session
> chasing a shader-optimisation win through this flag; measure the driver-side result instead.

### Flipping a default to ON runs a path nobody had ever run (Aug 2026)

Turning `EnableBinaryCache` on by default did not break anything — but it made the engine execute,
on every machine, code that until then only ran for whoever manually set the flag. Four defects
surfaced in a single fresh-install run, all of the same family: **an absent file or an empty path
is the NOMINAL first-launch state, and every one of these sites treated it as a failure.**

| Site | What it did on a first launch |
|---|---|
| `ShaderManager::readBinaryCache()` (then named `readCache()`) | Scanned the source-dump directory too. The dump is OFF by default, so its path is empty ⇒ `IO::directoryEntries("")` logged an error at **every** startup. It also indexed into `m_cachedShaderSourceCodes`, a member nothing ever read back — the loop was pure dead work. Both are gone; the function now returns early when the binaries directory is empty. |
| `ShaderManager::clearCache()` | Same empty-path scan, and `--clear-renderer-cache` runs whatever the settings say. Both loops are now guarded. |
| `Renderer::loadPipelineCache()` | Read `pipeline.cache` unconditionally ⇒ `IO::fileGetContents` logged an error on the one launch where the file is *supposed* to be missing. Now checks existence first and starts empty, silently. |
| `--clear-renderer-cache` | Erased the blob and the `.loading` marker unconditionally ⇒ an `IO::eraseFile` error per absent file. Guarded. |

> [!CAUTION]
> **A feature that ships disabled has an untested first-run path, and flipping the default is what
> executes it.** None of these were caught by the build (`-Werror` clean), by the unit suite
> (1967/1967), or by any warm run — only by deleting the cache directories and watching a genuinely
> cold start. When you enable something by default, **delete its state and run it cold**, then read
> the log for errors that are really just "nothing here yet".

Verified after the fixes: a fresh install and a `--clear-renderer-cache` run on a completely absent
cache both log **zero** errors (only the pre-existing, unrelated GLFW Wayland gamma-ramp one).

### `std::stoull` in a `-fno-exceptions` build terminates the process (fixed Aug 2026)

`ShaderManager::extractHashFromFilepath()` parsed the hash out of a cache filename with
`std::stoull`. The cascade builds with `EMERAUDE_DISABLE_EXCEPTIONS` **On** by default, so the
`std::invalid_argument` it throws on a malformed name had nowhere to go: a stray file named
`foo_bar.vert` dropped into the **user-writable** cache directory called `std::terminate` **at
startup**. Replaced with `std::from_chars`, which reports failure through a return value.

> [!CAUTION]
> The throwing `std::sto*` family is a **crash primitive** in this cascade, and the danger is
> proportional to how untrusted the input is — a cache directory the user can write to is about as
> untrusted as it gets. Prefer `std::from_chars` for every parse of external data.

### A cache key that LOOKED content-sensitive and was not — the BC7 texture cache (fixed Aug 2026)

The BC7 disk cache keyed its entries on `SHA256(resourceName | sourceFileSize | sourceModTime)`.
Nothing in that signature looks wrong, and the class documentation duly claimed "file size and
modification time". But the **caller** passed the **decoded pixel byte count** as `sourceFileSize`,
and `width * 1000000 + height` as `sourceModTime`. The key therefore reduced to **name +
dimensions**: repaint a texture without changing its size and the stale blob was served forever, no
error anywhere.

Fixed by making it content-addressed — `Base::Hash::FNV1a` over the **decoded pixels**, folded with
width, height and `colorCount` (`TextureCache::cacheKey()`). Correct by construction, and it needs no
plumbing through `ResourceTrait`. File format `Version` **1 → 2**.

> [!CAUTION]
> **Check what a cache key is FED at the call site, not what its parameters are NAMED.** A hash of
> the wrong inputs is indistinguishable from a hash of the right ones — same length, same
> distribution, no validation can catch it — and the only symptom is an edit that never takes effect.
> The parameter names, and the doc comment repeating them, actively hid the defect. Same discipline
> as the binary-cache header above: a cache is only as trustworthy as the identity it keys on.

**No migration concern:** the engine is pre-release, so there is no deployed version whose caches
would need converting. Worth keeping for whoever touches `cacheKey()` NEXT, though: changing a
content-addressed key scheme does not *invalidate* existing entries, it **orphans** them — their
filenames simply stop being produced, so they sit there unreachable. `--clear-renderer-cache` is the
remedy (**40** stale entries erased here when the key changed).

**What the cache is worth** (`material-debug`, all 10 options, RTX 3070 Ti, Release): cold cache
**231** mip-level compressions for **7705 ms** of BC7 compression; warm cache **0** compressions,
**0 ms**. That is ~7.7 s of load time — more than the `VkPipelineCache` (5702 → 31 ms) and about
twenty times the SPIR-V binary cache (393 → 10.3 ms). Zero compressions on the warm run is also the
proof that the content-addressed key is deterministic: every texture found its entry.

**On disk:** `~/.cache/<app>/texture-cache/`, extension `.bc7cache`. Documents claiming
`~/.cache/AppName/TextureCache/` are **wrong** — the code has always used `texture-cache`.

**Only one of the two BC7 paths touches this cache**, and which one runs depends on the **source**,
not on a setting: an `ImageResource` (PNG, JPEG, procedural) is CPU-encoded at load time and cached;
a `CompressedImageResource` (KTX2 / `KHR_texture_basisu`) arrives already block-compressed, is
uploaded verbatim, and touches neither bc7enc nor the cache.

**Files:** `Graphics/TextureCache.{hpp,cpp}` (`TextureCacheService`) and
`Graphics/TextureCompressor.{hpp,cpp}` (`TextureCompressorService`). Both were "a grouping of
statics" and are now real `ServiceInterface` sub-services: value members of `Graphics::Renderer`,
enrolled by `initializeSubServices()` (compressor **first** — the cache holds a reference to it),
terminated in reverse order with the rest, reachable as `renderer.textureCompressor()` /
`renderer.textureCache()`, both **const** references. All mutable static state is gone —
`bc7enc_compress_block_init()` now runs in `onInitialize()`, so no caller can reach a compression
method before the encoder is ready, and the static `initialize()` one had to remember to call (whose
omission only logged a runtime error) is deleted. `TextureCache::getOrCompress()` owns
lookup → compress → store, so `Texture2D::createFromPixelData()` no longer orchestrates
try/compress/store itself. The second migrated call site, `CompressedImageResource::load()`, does
**not** go through the cache: it calls `compressSingle()` on the compressor sub-service directly, for
its own procedural default payload only — which is why the "touches neither bc7enc nor the cache"
statement above still holds for every KTX2 texture that actually comes from disk.

> [!WARNING]
> **BC7 compression is NOT parallelised across blocks.** `compressLevel()` received a
> `Base::ThreadPool` and never used it; `compress()` and `compressSingle()` no longer take one.
> Compression is sequential per texture — the parallelism comes from the resource manager loading
> several textures concurrently on different workers. Any document claiming otherwise is false.

---

### A sound with no buffer used to kill the engine (fixed 2026-08-27)

(The names of 2026-08: since 2026-11-27 the contract `PlayableInterface` is merged into `SoundResource`, the member is
`m_currentSound`, and a source no longer has a streaming path — audio doc 16.)

`Audio::Source::play()` called `m_currentPlayableInterface->buffer()->identifier()` — and
`PlayableInterface::buffer()` returns **null while the sound resource is not loaded, or failed to
load**. The first collision of a scene whose sound was not ready dereferenced a null pointer inside
`AbstractObject::identifier()` (`this = 0x0`) and took the whole application down.

**Reproducer**: `--load-demo lighten-marbles`, ~10 s in, when the first marble lands
(`Marble::onCollision` → `SoundEmitter::replay` → `Source::play`). The demo is rarely started, which
is why a null-dereference survived there. `basic-scenery` and a launch without a demo were unaffected.

Both buffer paths (streaming queue and single buffer) now check for null and cancel the playback with
a warning. ⚠️ **A resource that is not ready is a normal state in an asynchronous loader — never
dereference what a resource accessor returns without checking it.**

### A pooled audio source came back dirty (fixed 2026-10-23)

The audio source pool (`Audio::Manager::requestSource()`) returned a source in the state its LAST user left it: an
`Ambience` channel's sources are relative to the listener, pitched, with short distances and a direct filter, and a
`SoundEmitter` drawing one afterwards configured only position, direction, velocity and gain — it played as a
relative, pitched, filtered sound. Invisible to every visual check and only after a scene change. The pool's deleter
now calls `Source::resetToDefaults()` (`Manager::releaseSource()`). ⚠️ **A shared, pooled object is reset where it
returns to the pool, never trusted to be configured by its next user.** Detail: `docs/subsystems/audio/14-soundemitter-one-shot-voices.md`.

## Build / Compiler

### ⚠️ MSVC Debug: `if constexpr ( IsDebug ) { return …; } return …;` is unreachable code — C4702 under `/WX` (2026-10-10, FIXED)

> [!CAUTION]
> The paranoid MSVC set (`/W4 /WX`, no `/wd4702` any more) was validated in Release only (2026-10-08): the **Debug**
> build then failed on C4702 in every TU including `IndexedVertexResource.hpp`, `RawIndexedVertexResource.hpp`,
> `VertexGridResource.hpp` (`useIndexBuffer()`: the trailing `return true;` is dead when `IsDebug` is true),
> `Scenes/Toolkit.hpp` (`generateEntity()`: `if constexpr (Node) return …; if constexpr (StaticEntity) return …;
> return nullptr;`) and `ShadowMap.hpp` (`createFramebuffer()`: the non-cascaded code after the cascaded branch's
> `return true;`), plus base headers (base `caution-points.md` § the paranoid MSVC set). **Rule:** a compile-time
> branch that returns is followed by `else` (`else if constexpr …`, the former fallback in the final `else`), never by
> more code. GCC and clang say nothing, and MSVC only reports what a TU instantiates: **scan the source** for an
> `if constexpr` block ending in `return` followed by more code, and **build Debug AND Release on Windows**, tests
> included, before calling the MSVC set clean — `IsDebug` / `NDEBUG` code differs per configuration.

### ⚠️⚠️ macOS: `-I/usr/local/include` compiled the engine against the Vulkan SDK's glslang, not the one it links (2026-10-08, FIXED)

> [!CAUTION]
> `cmake/SetupVulkan.cmake` added the Vulkan SDK's header directory as a raw `-I/usr/local/include`. A `-I` directory
> is searched BEFORE every `-isystem` one, so `<glslang/...>` resolved to the SDK's glslang **16.4** headers while the
> engine links the ext-deps glslang **16.5** library. `glslang::SpvOptions` gained a field in between
> (`optimizePerformance`): `Saphir::ShaderManager` built the 16.4 layout and `GlslangToSpv()` read it one field off and
> one byte past the object (undefined behaviour; harmless today only because every shifted field is `false` and the
> byte read past the object lands on `optimizerAllowExpandedIDBound`, which the disabled optimizer never consults). The same
> `-I` judged the SDK's headers and macros (`VK_MAKE_VERSION`, `VK_API_VERSION_1_3`, glslang's `ShaderLang.h`) as our
> code under the paranoid warning set. Fix: `-idirafter/usr/local/include` — still always searched (some sysroot
> configurations do not search it by default), but a system directory, after all the others. Found by the Ave Robustus
> II warning pass on macOS (AppleClang 21). **Rule: a third-party directory is never a raw `-I`; check which copy of a
> header a TU really includes when two installations exist (`clang++ -H`, or a `static_assert` on the version macro).**

### macOS: an explicit SDK sysroot, set by the TOP-LEVEL project before its first project() (2026-10-11)

With CMake 4 no `-isysroot` is passed by default, and Apple clang then adds a USER `-I/usr/local/include`, searched
before every `-isystem`: an installed Vulkan SDK's or Homebrew's headers there won over the external dependencies'
(measured: glslang and vulkan headers of a 1.4.357 SDK). So `CMAKE_OSX_SYSROOT` is set to `"macosx"` (resolved by
`xcrun`) BEFORE `project()` — in emeraude-base, emeraude-engine and every consumer. ⚠️ It is resolved only by the FIRST
`project()` of the build: set later (base/engine added after a consumer's own `project()`), the unresolved `"macosx"`
reached clang verbatim — "no such sysroot directory: 'macosx'", every standard header missing (macOS peer, a downstream
application, 2026-10-11). base and engine therefore set it only when they are the top-level project
(`CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR`); a consumer sets it itself before its first `project()`
(projet-alpha does). An IDE build directory configured before this rule keeps an empty sysroot and old `Vulkan_*`
entries pointing at `/usr/local`: reset its cache.

### macOS only: libc++ annotates `std::mutex` for `-Wthread-safety` — a hand-made `lock()` / `unlock()` pair fails (2026-10-08)

Apple's libc++ declares `std::mutex` as a thread-safety capability, so Clang's `-Wthread-safety` (paranoid set) follows
it on macOS — not on Linux (libstdc++ carries no annotation). `Vulkan::Device::lock()` / `unlock()` (a BasicLockable
interface over its mutex, used through `std::scoped_lock{*device}`) gave "mutex is still held at the end of function"
and "releasing mutex that was not held" in every TU including `Device.hpp`. Replaced by
`[[nodiscard]] std::unique_lock< std::mutex > Device::lockAccess() const` (a guard, never a manual pair — Ave Robustus
II, CP.20); the callers write `const auto deviceLock = device->lockAccess();`. A function returning a
`std::scoped_lock` would still warn (libc++ marks it a scoped capability that escapes the function); a returned
`std::unique_lock` does not.

### A clang-tidy `--fix` over several TUs applies a header fix-it once PER TU (2026-10-01, triad 11)

> [!CAUTION]
> Each TU that includes a header re-applies that header's fix-its. An idempotent fix (`isolate-declaration`) is
> harmless; a non-idempotent one is not. A base line `a * e - b * b` was found wrapped in ~90 parenthesis levels, which
> looks like a parentheses fix-it applied once per TU (21 more such lines: base item `runaway-nested-parentheses`).
> Run header fixes from ONE TU, and check `git status` for headers OUTSIDE the target module after any `--fix` run (the
> triad 11 run also edited four emeraude-base headers).

### A `std::unique_ptr` to a forward-declared type needs EVERY special member out of line — the constructor too (2026-10-01, triad 14)

> [!CAUTION]
> `VideoCaptureDevice` got a `std::unique_ptr< PlatformContext >` (the type defined in each platform source) with its
> destructor out of line but `VideoCaptureDevice () noexcept = default;` still in the header. Clang and MSVC instantiate
> the deleter for an inline constructor (the member cleanup), even `noexcept` under `-fno-exceptions`: every includer
> failed on the incomplete type (138 TUs on macOS, 139 on MSVC: C2027 / C2338 "can't delete an incomplete type").
> GCC does not, and Linux had no such member: the Linux build passed. Declare the constructor in the header and default
> it in the source, where the type is complete (engine `6ff4d476` broke, fixed by the next commit).

### clang-tidy's `readability-qualified-auto` fix-it breaks MSVC on a `std::array` iterator (2026-10-01)

> [!CAUTION]
> The fix-it turns `const auto it = std::ranges::find_if(anArray, …)` into `const auto *const it`: a raw pointer
> with libstdc++ / libc++, a CLASS (`_Array_const_iterator`) with MSVC, where the deduction fails (C3535, C2440, C2679).
> It broke the Windows build of engine `4e4bda64` (fixed `734b4422`). Never apply that fix-it to an iterator; review
> every `auto *` it writes. With `--fix`, also pass `--format-style=none` (otherwise clang-tidy reformats the lines it
> touches) and check `init-variables` (it initializes floats to `NAN` and adds `<math.h>`).

### Physics: the drag is integrated EXACTLY, and nothing divides by a speed or a depth that can be tiny (2026-10-01, triad 11)

> [!CAUTION]
> - The explicit quadratic drag (`dv = k v² dt`) went past a stop when `k |v| dt > 1` (a light, wide, fast body: a 1 g,
>   100 cm² particle at 40 m/s), reversed the velocity and reached `-nan` in 8 frames. `MovableTrait` and `Particle`
>   now use `Physics::getDragVelocityFactor()`: `|v'| = |v| / (1 + k |v| dt)`, the exact solution over the step, equal
>   to the explicit one at low speed (an 80 kg body at 5 m/s: 1e-6 apart).
> - Base `Vector / s` is NaN once `|s| <= epsilon` (not inf): an angular speed decayed by the drag (or a 1-ulp contact
>   depth) made a NaN rotation axis or contact normal, then a NaN orientation or position FOR GOOD. Test
>   `s > std::numeric_limits< float >::min()` and multiply by `1 / s`. Since 2026-10-05 the base `Vector` and
>   `Quaternion` scalar divisions follow IEEE 754 (a sub-epsilon divisor divides normally, an exact 0 gives ±inf or
>   NaN): the guard is still needed for a speed or a depth that reaches 0.
> - The inverse world inertia comes from base `Matrix::tryInverse()`: the former absolute singularity test left a small
>   body's tensor un-inverted (0.004 instead of 250).
> - The solver still re-applies restitution per iteration and over-corrects penetration: item
>   `physics-solver-restitution-and-position-correction` — closed on 2026-10-01: the physics overhaul P2 replaced that
>   solver (`docs/physics-overhaul.md` § 1b).

### Physics: the body properties set on an ENTITY are overwritten by its components — set them on the component (2026-10-01)

> [!CAUTION]
> `AbstractEntity::updateEntityProperties()` re-derives the entity's `BodyPhysicalProperties` from its components (the
> sum of the masses, the average of the other values, the LAST component's inertia tensor) on every component update —
> a component linked, removed, or its geometry finishing an ASYNCHRONOUS load. A
> `entity->bodyPhysicalProperties().setProperties(…)` is therefore silently replaced; `AbstractEntity.hpp` warns it,
> nothing enforces it. The toolkit's generators give the visual component its own properties: mass = volume × density,
> angular drag 0.5 (the contact, bounciness and stickiness 0.5 until 2026-12-17, is the surface's since: the next
> entry), and the IDENTITY inertia tensor whatever the mass and the size (`{}` is a default
> `Matrix< 3 >`, which is the identity; `Toolkit::generateCuboidInstance()`, `generateSphereInstance()`).
> - Measured on the `collision-debug` bench: a ball declared e = 1.0 on its entity bounced exactly like one declared
>   e = 0.5 (rebound / impact 0.48, the default), whatever the order of `setProperties()` and `enableVisualDebug()`.
>   Declared on the component (`built.component()->bodyPhysicalProperties()`): e_eff 0.998 and 0.494.
> - ⚠️ An identity tensor on a 10 kg, 1 m cube (whose real moment is 1.67 kg·m²) makes it spin 1.67× too easily.
> - Existing code that sets them on the entity (`collision-debug`'s `DynTopCube`) does not simulate what it declares.
> - Whether the entity-level setter should keep existing is a decision for the physics overhaul
>   (`docs/physics-overhaul.md`).

### macOS: a dynamic_cast in the engine to a class whose virtuals are ALL inline fails if the application built it (2026-10-02)

> [!CAUTION]
> A polymorphic class with no out-of-line virtual function has no KEY FUNCTION: its vtable and typeinfo are emitted in
> every image that constructs it, hidden by `-fvisibility=hidden`. When the APPLICATION builds the object (a
> `componentBuilder< T >()` in projet-alpha) and the ENGINE casts it (`std::dynamic_pointer_cast< T >`), libc++ on Apple
> compares the two type_info by ADDRESS (unique RTTI) and the cast answers nullptr; libstdc++ (Linux) and MSVC compare
> names, so it works there — the defect is macOS-only and silent. Met with `Component::CharacterController`: on macOS
> no walker was a character (`nm -m`: two "non-external" typeinfo copies, the framework's and the app's).
> - Rule: an EMEN_API polymorphic class must have ONE out-of-line virtual function (the destructor, `= default` in its
>   .cpp is enough).
> - The key-function audit (item `rtti-key-function-audit`, 2026-10-02 → closed 2026-12-15 by the owner, when the
>   cascade went RTTI-free by default; its option (B) — a key function in EVERY polymorphic class, then
>   `-Wweak-vtables` on clang — was never adopted). Census of 2026-10-12 (Apple clang, engine 9054be48): `-fsyntax-only
>   -Wno-everything -Wweak-vtables` over the 600 engine + base TUs of `compile_commands.json` found 83 sites — engine 70
>   (Vulkan 12, Saphir 8, Physics 7, Scenes 6, …), base 9 (`IO::ByteStream` / `FileStream` / `MemoryStream`,
>   `NameableTrait`, `Network::HTTPHeaders`, `Thread::TaskBase`, `Time::Elapsed::Abstract` / `CPUTime`,
>   `Time::Statistics::Abstract`) + 4 in Testing. Still worth knowing: without RTTI a weak vtable only costs size (one
>   copy per image and TU); a consumer that pins `EMERAUDE_DISABLE_RTTI=Off` and casts across the macOS boundary is
>   exposed again — the same command re-runs the census. `-Wweak-vtables` is clang-only (GCC rejects the option).
> - A tag check (`isComponent(ClassId)`) does not save a dynamic_cast that follows it. History (2026-12-15, RTTI removal
>   group B): no cast follows any more — `isComponent< T >()` compares the per-leaf `classUID()` (an FNV1a integer,
>   the same in every image) and `static_cast`s; the engine has no `dynamic_cast` left and builds without RTTI by
>   default (`docs/cpp-conventions.md` § No Run-Time Type Information).
> - ⚠️ The root cause is wider than key functions (2026-10-12): the next entry.

### macOS: typeid, std::any and dynamic_cast across the engine boundary — EMEN_API is default visibility on macOS (2026-10-12)

> [!CAUTION]
> The engine compiles with DEFAULT visibility; projet-alpha with `-fvisibility=hidden -fvisibility-inlines-hidden`
> (inherited from CEF's cmake, `cef_variables.cmake`). `EMEN_API` used to expand to nothing outside MSVC
> (`EMERAUDE_USE_FULL_EXPORTS` defaults to `${MSVC}`). So for every engine type whose typeinfo is emitted where it is
> used — a polymorphic class with no key function, and EVERY non-polymorphic type (a struct in a `std::any`, a trait
> such as `Renderable::SkeletalDataTrait`) — the application held a HIDDEN copy and the engine a visible one. On arm64
> clang marks the visible copy "non-unique" (bit 63 of the type_info name pointer) and leaves the hidden one "unique";
> libc++ compares by name only when BOTH copies carry the mark, otherwise by address — two copies, two addresses.
> Read on the real headers with the application's flags: bit 0 before the fix, 1 after (`SkeletalDataTrait`,
> `Geometry::GenerationParameters`, `Overlay::Surface`). Measured on an Apple M6 (macOS 27) with a dylib + executable built with exactly
> those flags and the real `emeraude_export.hpp`: cross-image `typeid(*p) == typeid(T)` and `std::any_cast< T >` FAILED
> in both directions; `dynamic_cast` (down-cast and cross-cast) worked only through the system libc++abi's name
> fallback, which depends on the macOS version (deployment target 12). `std::string`, `float`, `bool` pass: libc++
> exports their typeinfo. Linux (libstdc++ compares names) and MSVC are not affected.
> - **Fix (owner decision 2026-10-12)**: on `__APPLE__`, `EMEN_API` and `EMEN_LEAN_API` always expand to
>   `__attribute__((visibility("default")))` — the application's copies are then visible too and both images agree.
>   The same reproduction answers 1 everywhere. Linux and Windows expansions are unchanged.
> - `Renderable::Abstract` (a `dynamic_pointer_cast` target in `Scene`) got its key function (out-of-line destructor).
> - Still exposed: an UNANNOTATED type crossing the boundary in a typeid / `std::any` / dynamic_cast — emeraude-base
>   types above all (no base API by design, a static copy in each image). Annotate it, or keep the payload inside one
>   image. A payload mismatch logs "A notification payload is not of the expected type" (`Base::anyValue`).
> - Census tool: `nm -m <app> | grep __ZTIN4EmEn` lists the engine typeinfos the application defines itself.
>   ⚠️ `nm` shows the same "non-external (was a private external)" before and after the fix: the mark is in the data,
>   not in the symbol. Read it at run time: the second pointer-sized word of a `std::type_info`, bit 63.

### Physics: the contact is the SURFACE's — a body's friction / restitution is its entity's override or its material's, and a material is SHARED (2026-12-17)

> [!CAUTION]
> Friction, restitution and rolling resistance left `BodyPhysicalProperties` (owner decision 2026-12-17): the contact is
> `AbstractEntity::contactProperties()` — the entity's override (`setContactProperties()`), else the contact the
> physical material of its FIRST collider-shaping component declares, else `DefaultBodyContact` (0.5 / 0.5 / 0).
> - ⚠️ A graphics material is ONE instance per process (the toolkit's colours, every store material): a contact declared
>   on it changes every body drawn with it, in every demo loaded afterwards. A per-body feel is the entity's override.
> - ⚠️ An actor shaped by a store mesh with its mass in a `Weight` takes the MESH material's contact — until
>   2026-12-17 it took the average of its massive components (the weight's): the walkers, the player and the drone
>   carry an override since.
> - Proof that the refactor changed nothing: `physics-bench` identical to the cycle (the rundb run of 2026-12-17).
> Detail: `docs/subsystems/physics/20-physical-material-and-contact.md`.

### Physics: a triangle ground is a SURFACE — a body that crosses it in one step is pushed THROUGH it (fixed 2026-10-02)

> [!CAUTION]
> A sphere ↔ triangle (or box / capsule ↔ triangle) contact takes its normal from the side the shape's centre is on.
> At 60 Hz a body moving more than its half size per step (> 30 m/s for a 0.5 m ball) can end a step with its centre
> UNDER a ground triangle: the normal then points down and the solver pushes it on through. Measured in balls-of-steel
> (balls dropped from the scene's top, up to 66 m/s): 82 of 400 sampled balls under the terrain after 25 s, down to the
> lower boundary 167 m below, where they bounced back and hit the ground from underneath.
> - Fix: the ground is one-sided (`Physics::NarrowPhase::generateGround()` drops a contact that pushes a body down), a
>   body whose centre crossed it is put back on it before its contacts (`Scene::resolveCollisions()` step 1b), and a
>   fast body is swept along its motion (step 4b, continuous collision).
> - ⚠️ A sweep that STOPS a body must also stop its velocity: a ball held every step 5 mm short of a triangle the
>   contacts ignored kept its velocity, gravity added 0.16 m/s per step, and it left at 110 m/s.
> - ⚠️ A sweep must stop only a CROSSING (the centre ending past the surface): stopped by a tangential hit, a walker
>   sliding along a wall stayed frozen while its controller accelerated it to 369 m/s.
> - Probe: `Core.SceneManagerService.getGroundLevel(x, z)` against `getNodePhysics()` positions; bench stations
>   `BenchFastBall` / `BenchFastBox` (`collision-debug`, 95 m drops).
> - A wall or a thin solid still tunnels at those speeds: continuous collision is P5 (`physics-continuous-collision`).

### Physics: a surface is met TRIANGLE BY TRIANGLE — the triangle ahead answers at its near edge, a ghost contact (fixed 2026-12-18)

> [!CAUTION]
> A triangle answers a body as if it stood alone. For the triangle AHEAD of a rolling or sliding body the closest
> feature is its near edge, with a normal leaning back against the motion: on a flat run of triangles nothing stands
> there. Symptoms, on FLAT ground: a ball rolling at 5 m/s kicked upward 50 times, braked to 1.5 m/s and 16 m off its
> lane; a box sliding from 8 m/s stopped after 5.6 m instead of 23 m, pushed 4.6 m aside; a ball without spin
> bouncing over a grid line thrown sideways at its second bounce (+0.96 m/s on X and on Z); a small box landing
> at 1.8 m/s stopped dead and thrown up.
> - Fix: every site that meets a triangle of the ground or of a mesh hands the triangle's SURROUNDINGS to the
>   internal-edge rule (`Physics::TriangleSurroundingsInterface`; the five sites, the measurements and the comparison
>   with other engines: [`subsystems/physics/21-internal-edges.md`](subsystems/physics/21-internal-edges.md)).
> - ⚠️ **Replacing the normal is not enough for a ball**: the contact keeps its POINT, up to 14 cm ahead of the
>   centre of a 0.5 m ball; with the face normal there, the solver reads the ball's spin as an approach speed and
>   still kicks (+0.6 m/s in one cycle, 9 m of drift). A round body's contacts with one surface are judged together
>   and the ghost is DROPPED (`Physics::SurfaceContactFilter`).
> - ⚠️ **Dropping is not safe for a box**: a contact only one triangle reports is not always a face contact (a box on
>   its edge along a grid line sank through the ground when every unsupported contact was dropped; the two-pass
>   filter applied to boxes multiplied a sliding box's drift by 3.8). A box keeps one manifold per triangle, with
>   the corrected normal; since 2026-12-19 those of one surface are merged per direction, and a corrected box
>   contact is generated again along the face first — its projected depths had let a side contact take a real
>   corner's place ([`subsystems/physics/23-manifold-merge.md`](subsystems/physics/23-manifold-merge.md) § Traps).
> - ⚠️ **A mechanical-energy census does not see it**: a ghost contact redirects and brakes, it adds no energy
>   (largest gain in one cycle on the bench of before: 0.001 J/kg for the ball kicked 50 times).
>   Measure a lane, a height and a speed against the theory (`collision-debug` ROW 11: `BenchGroundRoll`,
>   `BenchGroundSlide`, `BenchRidgeBall`, `BenchRidgeSlowBall`).
> - ⚠️ **The point to judge is the triangle's OWN point** (`position − normal × depth / 2`), not the manifold's
>   point halfway between the two shapes: with a speculative gap the halfway point leaves the edge, the contact is
>   read as a face contact and a REAL convex edge loses its normal (the mesh rule before that date).

### A float range check written `v < MIN || v > MAX` lets NaN through (2026-10-01, triad 10b)

> [!CAUTION]
> Every comparison with NaN is false, so `value < MIN || value > MAX` accepts a NaN, which then reaches the API (75
> EFX setters handed it to OpenAL, which answered `AL_INVALID_VALUE`). Write
> `std::isnan(value) || value < MIN || value > MAX`. Do not write `!(value >= MIN && value <= MAX)` instead: it is
> correct, but clang-tidy's `readability-simplify-boolean-expr` flags it and its fix-it restores the NaN hole.

### A `weak_ptr` must never be hashed through a `shared_ptr` built from it — fixed 2026-10-01 (triad 6e)

> [!CAUTION]
> AVConsole's device sets were `std::unordered_set< std::weak_ptr< … > >` with a hasher that did
> `std::shared_ptr< T >(weakPtr).get()`: that constructor THROWS `std::bad_weak_ptr` on an expired pointer — an abort
> under `-fno-exceptions`. Proven standalone: libstdc++ caches the hash of a hasher that is not `noexcept`, so Linux
> survived a rehash by accident; with the same hasher `noexcept` (no cache) — and on MSVC, whose `unordered_set` never
> caches — inserting into a set holding an expired peer aborts. A set of `weak_ptr` is a
> `std::set< std::weak_ptr< T >, std::owner_less<> >` (owner-ordered, nothing hashed, an expired key stays valid; C++26
> brings `std::owner_hash`). The same pass found `disconnectFromAll()` nesting two device mutexes (use ONE
> `std::scoped_lock` of both, as `connect()` / `disconnect()` do) and firing events under them.

### ⚠️⚠️ Windows: an INCREMENTAL build after a layout change of an exported class corrupted the heap (Sep 2026)

**Symptom (Windows peer):** after pulling `8bb26496` + `3fd571a8`, which added members to the
`EMEN_API` class `PostProcessStack`, the incrementally rebuilt `.claude-build-release` (111 steps,
0 warning) crashed 2 times out of 2 with `0xc0000374` (`STATUS_HEAP_CORRUPTION`, `ntdll+0x1181f5`): once
7 s into the load, before any scene effect ran, and once at teardown. 0 VUID.

**Resolution:** the SAME sources rebuilt CLEAN (build directory deleted, 820 steps) ran 6 times out of 6
without a fault, 3 of them under a debugger with the NT debug heap. The likely cause is a stale object or
precompiled header on one side of the `Emeraude.dll` / exe boundary, still seeing the old layout. This is
supported, not proven: the clean build also added `/Z7 /DEBUG`, and 0/6 against 2/2 is a small sample.
Linux and macOS never showed it.

⚠️ **Rule:** on Windows, after pulling an engine commit that changes the MEMBERS (the layout) of an
exported class, rebuild the build directory CLEAN before believing a crash, and before bisecting one. A
heap corruption that appears right after such a pull, on Windows only, is a build artefact until a clean
build reproduces it.


### An ext-deps patch hunk that UPSTREAM absorbs as an OPT-IN option silently re-arms what it disabled

> **Symptom:** a feature that worked for weeks stops working after nothing in the cascade changed,
> and the error names a THIRD-PARTY source file. Measured case (2026-09-14): `world-lobby` refused
> to load on
> `composition.cc:LoadAsset():466 Unsafe asset path in composition: '../Source/Lobby/assets_Lobby.usd'`.
>
> **Root cause:** the behaviour was supplied by a local patch in
> `ext-deps-generator/patches/<lib>.patch`. Upstream later implemented the same thing — but as an
> **option defaulting to the restrictive value** instead of a relaxed default. The patch hunk then
> becomes a genuine conflict against the updated sources and is correctly dropped when the patches
> are re-verified (`ext-deps-generator` commit `1191c0e`, 2026-08-31, for tinyusdz). Upstream's
> feature is present, the consumer never opts in, and the restriction returns.
>
> **⚠️ The trap is that the patch file looks HEALTHY afterwards** — it applies cleanly, the library
> builds, `git status` in `repositories/<lib>` is clean, and the library checkout carries no local
> modification to inspect. Nothing anywhere says a capability was withdrawn.
>
> **How to diagnose, in this order:**
> 1. `git log -p --follow -- patches/<lib>.patch` in `ext-deps-generator` and look for **removed**
>    hunks touching the symbol the error names. A "re-verify the patches" commit is the usual one.
> 2. Grep the updated upstream sources for that symbol — an absorbed feature almost always survives
>    as a struct field or a setter (`allow_parent_relative_paths`, `set_*()`), with the old
>    behaviour reachable by setting it.
> 3. Check the **installed** headers under `ext-deps-generator/output/<triplet>/include/`, not only
>    `repositories/`. If the option is there, the fix is a call-site change and needs **no ext-deps
>    regeneration at all**.
>
> **⚠️ Fix it by SETTING THE OPTION, never by re-patching the library.** A re-applied patch is
> silently reverted by the next update; a call-site flag survives it and is visible in our own code.
> An absorbed feature is upstream telling us the behaviour is supported — take the supported route.
>
> **⚠️ An opt-in restriction can also fail SILENTLY where the patch used to fail loudly**, because
> the option often sits next to `error_when_*` flags that default to `false`. On the case above one
> demo option errored out while the other reported success with an empty stage. When a dependency
> update is suspected, **set the `error_when_*` flags temporarily** — it names the asset the strict
> path is dropping in one run, where three rounds of guessing had named nothing.
>
> **Reference:** [`docs/scene-loaders-usd.md`](scene-loaders-usd.md) § 11.7 (the full case),
> `src/Scenes/Loaders/USDLoader.cpp` (`USDLoader::load()`, the four flags).

### CMake must be RECONFIGURED after a source file is renamed, moved or removed (`GLOB_RECURSE`)

> **Symptom:** after a `git mv` or a deletion, Ninja fails with
> `<OldName>.cpp missing and no known rule to make it`, or keeps compiling a file that no longer
> exists.
>
> **Root cause:** the source lists are built with `GLOB_RECURSE`, which is evaluated at
> **configure** time and cached. A build alone never re-globs.
>
> **Fix:** re-run the configure step on the affected build directory before building
> (`cmake -S . -B <build-dir> …`, then `cmake --build <build-dir> -j$(nproc)`).
>
> ⚠️ The rule is usually remembered for **added** files; renames and removals break the build in a
> way that reads like a corrupted tree, which is why it is written here. Paid during the
> `PBRResource.cpp` → `StandardResource.cpp` rename of the material merge (Aug 2026).

### ⚠️⚠️ Half the engine is NOT globbed — a new file under `src/Net/` (and friends) must be ADDED BY HAND

> **Symptom:** the new `.cpp` compiles nowhere, the build looks clean for a while, then the LINK
> fails with `undefined reference to EmEn::Net::Whatever::method()` coming from
> `libEmeraude.so` — *not* with anything naming the file you added. Reconfiguring does not help,
> and neither does a clean rebuild.
>
> **Root cause:** `cmake/PrepareEngineSourceFiles.cmake` uses **two** mechanisms, and the entry
> above (`GLOB_RECURSE`) only describes one of them:
> - **Globbed** (reconfigure is enough): `src/Animations`, `src/Audio`, `src/Console`,
>   `src/Graphics`, `src/Input`, `src/Overlay`, `src/Physics`, `src/Resources`, `src/Saphir`,
>   `src/Scenes`, `src/Tool`, `src/Vulkan`.
> - **Explicit lists** (the file must be typed into the CMake): `src/Net`, `src/Help`,
>   `src/PlatformSpecific`, and everything else at the top of that file.
>
> **Fix:** add the header to `EMERAUDE_HEADER_FILES` and the source to `EMERAUDE_SOURCE_FILES` in
> `cmake/PrepareEngineSourceFiles.cmake`, then reconfigure.
>
> ⚠️ The reflex "a link error means a missing library" sends you looking in entirely the wrong
> place. Read WHICH symbol is undefined: if it is one you just wrote, the file never got compiled.
> Paid while adding `Net::APIClient` (Aug 2026).

### ⚠️ A third-party archive linked by RAW PATH propagates nothing — the order of `include(Setup*)` IS the link order

> **Symptom:** the engine's own `.so` links fine, then the **first executable** to consume it fails
> with `undefined reference to` symbols of a library nobody in the project calls — e.g.
> `simdjson::internal::to_chars(...)` referenced by `libEmeraude.so`, while no engine source
> includes simdjson at all. On projet-alpha the casualty is `projet-alpha-helper` (the CEF helper
> process), which is linked *before* the main executable — so the build dies at 88% on the target
> that has the least to do with the change.
>
> **Root cause:** most `Setup<Lib>.cmake` scripts in emeraude-base link an archive as a **raw file
> path** (`target_link_libraries(... "${EMERAUDE_EXT_LIBS_PATH}/lib/libfastgltf.a")`), not as an
> imported target. CMake then knows nothing about that archive's own dependencies and cannot order
> them: the static link order is simply **the order in which the `include(Setup*)` lines appear**.
> When an upstream bump moves a bundled dependency out into its own archive — fastgltf 1.x
> externalising simdjson (Aug 2026) — nothing in CMake notices, and the archive is never passed to
> any link.
>
> ⚠️ **The `--exclude-libs` list is NOT evidence that an archive is linked.** It is a generated
> inventory of every archive in the ext-deps directory (`HideThirdPartyExports.cmake`); seeing
> `libsimdjson.a` in it while the symbol is undefined is exactly the trap. Check the link line's
> **inputs**, not the flags.
>
> **Fix:** add the dependency's own `Setup<Dep>.cmake` and `include()` it **after** the library that
> needs it. Done for simdjson: `cmake/SetupSimdjson.cmake` in emeraude-base (it owns every Setup
> script, even for libraries it does not use itself), included right after `include(SetupFastGLTF)`
> in the engine's `CMakeLists.txt`. simdjson ships a real CONFIG package, so the imported target
> `simdjson::simdjson` also carries `SIMDJSON_EXCEPTIONS=0` — consistent with the project's
> `-fno-exceptions` — for free.
>
> ⚠️ Adding a Setup script changes the compile definitions of the whole engine target, so the next
> build recompiles everything. That is normal, not a symptom.

### PCH shifts GCC's inlining context → `-Wstringop-overread` false positives

With the shared STL precompiled header enabled (`EMERAUDE_ENABLE_PCH=ON`, applied to the engine
since the cascade-wide PCH wiring), GCC 14 can raise a **`-Werror=stringop-overread`** in
`<bits/char_traits.h>` (`__builtin_memcpy reading N bytes from a region of size 16`) on perfectly
valid `std::string` code. It is a known GCC false positive: the PCH changes how the STL headers are
pre-parsed, which shifts inlining decisions, and GCC's value-range analysis then mis-judges that a
string whose inferred length exceeds the 15-byte SSO buffer could still live in that inline buffer
during a move-construct.

- **Seen in:** `Saphir/LightGenerator.cpp::finalNormalViewSpaceExpression()` — a
  `std::string{"normalize("} + Keys::ShaderVariable::NormalViewSpace + ")"` concat (28-char result).
- **Wrong fixes:** silencing the warning (`-Wno-stringop-overread`, `#pragma GCC diagnostic`,
  `NOLINT`) — the project never disables warnings. Also note that merely rewriting `operator+`
  into `+=` does **not** help: the trip-wire is the move-construct on `return`, not the concat.
- **Correct fix:** make the buffer unambiguously heap-allocated so GCC cannot assume SSO — build the
  string into a local and `reserve()` past 15 bytes before appending. That removes the ambiguity the
  analysis chokes on, with no behavioural change.
- **Do not pre-emptively rewrite** other concatenations — fix sites as the compiler actually flags them.
- **Sibling variant in emeraude-base:** the same GCC bug family surfaces as `-Wstringop-overflow`
  (write, not read) under `_FORTIFY_SOURCE=2` rather than PCH, and there the `+=`-on-a-named-local
  rewrite *is* enough (no `reserve` needed). Full comparison of both triggers and fixes:
  [`dependencies/emeraude-base/docs/caution-points.md`](../dependencies/emeraude-base/docs/caution-points.md).

### An unqualified `TracerTag` in a service `.cpp` resolves to `ServiceInterface::TracerTag`

`ServiceInterface` declares a **public** `static constexpr auto TracerTag{"ServiceInterface"}`. A
service `.cpp` that also declares a namespace-scope `constexpr auto TracerTag{"MyService"}` does
**not** override it: inside member functions, unqualified lookup finds the *inherited class member*
first, so every `TraceInfo{TracerTag}` in that file logs under **`ServiceInterface`** while the
file-local constant sits unused. The traces are mislabelled and the log becomes unsearchable.

- **Detected by:** clang's `-Wunused-const-variable` — **Debug only**, because `-Wall`/`-Wextra` are
  in the Debug warning set and *not* in the Release one. It reads as a trivial "unused variable"; it
  is a real logging bug.
- **Seen in (fixed Aug 2026):** `Graphics/ExternalInput.cpp` (two traces logged as
  `ServiceInterface`), plus a genuinely dead `TracerTag` in `Graphics/Renderable/Abstract.cpp`.
- **Rule:** in a `ServiceInterface` subclass, trace with the class's own **`ClassId`**. Never
  introduce a file-local `TracerTag` in a service translation unit.

> [!NOTE]
> **Corollary worth its own habit:** Release does not enable `-Wall`/`-Wextra`, Debug does — with
> `-Werror`. A Release-only workflow lets Debug rot until it stops compiling entirely, which is
> exactly what had happened (6 translation units, 4 distinct causes) when this was found.

### PCH masks missing STL includes → build PCH-OFF to catch them

The cascade-wide STL precompiled header (`emeraude-base/cmake/STLPrecompiledHeaders.cmake`) force-includes
the whole STL hot-set (`<ranges>`, `<string>`, `<iostream>`, `<sstream>`, …) into every translation
unit. With `EMERAUDE_ENABLE_PCH=ON` this silently hides any TU or header that uses `std::…` without
including the right header — it compiles only because the PCH already pulled that header in. Flip the
PCH off and the same code fails: `'std::views' has not been declared`, `'ostream' in namespace 'std'
does not name a type`, `'std::stringstream' has incomplete type`, etc.

- The PCH is an **optimisation, not an include provider**. Every TU and header must `#include` what
  it uses, independently of the PCH hot-set.
- Build `-DEMERAUDE_ENABLE_PCH=OFF` periodically to catch these — **both configs must stay green**. A
  PCH-ON-only habit lets the debt accumulate invisibly. A CI lane enforces it:
  [`.github/workflows/pch-off.yml`](../.github/workflows/pch-off.yml) (engine, Release, PCH OFF, ubuntu-latest).
- 2026-07-13 audit fixed 45 such files: 42 × missing `<ranges>` (`std::views`/`std::ranges`),
  `Physics/SurfacePhysicalProperties.hpp` × `<iosfwd>`+`<string>`, and `Help/ArgumentDoc.cpp` /
  `Help/ShortcutDoc.cpp` × `<sstream>`. The engine now compiles clean with and without the PCH.

### MSVC caps a single string literal at ~16 KB → split embedded shaders into adjacent literals

Embedded GLSL shaders are stored as raw string literals (`static constexpr auto … = R"GLSL( … )GLSL"`).
MSVC enforces a hard limit of **16380 bytes per string literal** (C++ implementations are only
required to support 65536, and MSVC picks the low end). GCC/Clang/MinGW impose no practical limit,
so an oversized shader compiles everywhere *except* MSVC — the breakage is Windows-only and looks
misleading.

- **Symptom (MSVC only):** `error C2026: string too big, trailing characters truncated` (FR:
  *« chaîne trop grande, caractères de fin tronqués »*). The reported line is where the byte counter
  overflows mid-literal, **not** where the code is actually wrong — do not go looking for a bug there.
- **Seen in:**
  - `Graphics/Effects/Lighting/RTR.cpp` — `RTRTraceFragmentShader` grew to ~18 KB (fixed Jul 2026).
  - `Graphics/Effects/Lighting/RTGI.cpp` — `RTGITraceFragmentShader` grew to ~16.6 KB, split at the
    `computeDirectLighting()` / `main()` boundary into ~10 KB + ~6.7 KB halves (fixed Jul 2026).
- **Wrong fixes:** there is no warning to silence — C2026 is a hard **error**, and the project never
  disables diagnostics anyway. Do **not** move the shader to an external file just to dodge this
  (embedded shaders are the engine convention).
- **Correct fix (zero runtime cost):** split the literal into **adjacent** string literals — the C++
  standard concatenates them at translation time into one identical string. Close and reopen the raw
  literal at a clean boundary (between two GLSL functions):
  ```cpp
  static constexpr auto Shader = R"GLSL(
  … first half (< 16 KB) …
  )GLSL" R"GLSL(
  … second half (< 16 KB) …
  )GLSL";
  ```
  Pick the boundary so the concatenation reproduces the original bytes exactly (mind the newline that
  precedes `)GLSL"` and follows the reopening `R"GLSL(`).
- **Preventive:** when an embedded shader approaches ~16 KB, split it *before* it crosses the line —
  the other RTR shaders (`RTRBlurFragmentShader`, `RTRCompositeFragmentShader`) are still small but any
  shader that keeps growing will re-trigger this on the next Windows build.
- **A second limit, on the JOINED literal: 65535 bytes (2026-12-30).** Adjacent pieces only move the first limit:
  once concatenated, one string literal over 65535 bytes is MSVC's `fatal error C1091` and clang's
  `-Woverlength-strings` (from `-Wpedantic`, an error here: "string literal of length 89542 exceeds maximum length
  65536 that C++ compilers are required to support"). GCC says nothing, so the Linux build stays green. Met when
  the stack of the layered materials entered the programs of the rays: `RTRTraceFragmentShader` 89542 bytes,
  `RTGITraceFragmentShader` 76321 (they stood just under the limit before).
  - **Fix:** two `constexpr` constants (`…Head`, `…Body`), joined at run time where the module is built
    (`std::string{Head} + Body`, once per pipeline creation). Sizes after the cut: RTR 28742 + 60802, RTGI
    29004 + 47318, the probes' trace program 58223 in one piece.
  - **Guard:** each of those constants carries
    `static_assert(std::char_traits< char >::length(X) <= Effects::MaxProgramLiteralBytes, …)`
    (`Graphics/Effects/Shared/RTAlphaTestGLSL.hpp`), so GCC refuses what MSVC and clang would. A new long program
    gets the same assertion. The per-piece limit of 16380 bytes has no such guard (a piece is not an object):
    count the pieces of a file with a script before pushing for Windows.
  - ⚠️ `RTRTraceFragmentShaderBody` (60802) and the probes' program (58223) are the next ones to reach it.

### A GLSL MACRO holds exactly ONE raw string — cppcheck abandons the TU otherwise (2026-10-19)

The split above is fine in a VARIABLE. In a `#define`, it is not: a macro that continues after a multi-line raw string
with a literal or another macro name (`#define M R"GLSL( … )GLSL" OTHER R"GLSL( … )GLSL"`), expanded at namespace
scope, makes cppcheck 2.22 (simplecpp; 2.23-dev too) report a `syntaxError` at an unrelated line of another header and
skip the whole translation unit. GCC, clang and MSVC accept it — the standard lexes the raw string before the
directive. `EMEN_RT_SCENE_DATA_GLSL` (`Graphics/Effects/Shared/RTAlphaTestGLSL.hpp`) had that shape: RTAO, RTGI, RTR,
RTContactShadows and IrradianceProbeVolume were never analysed.

- **Rule:** each GLSL macro holds ONE raw string and ends with it; a composite macro only CHAINS macro names (a
  `#param` between them is fine). Check the concatenation is byte-identical (print both expansions and `cmp`).
- Details and the reduced case: `docs/static-analysis-ledger.md` § cppcheck.

### ⚠️ An `EMEN_API` class defined ENTIRELY inline in a header no engine TU includes does not link on MSVC (Sep 2026)

- **Symptom (MSVC only):** the CONSUMER fails to link — `LNK2019` / `LNK2001` on `__imp_` symbols of the class
  (its constructor, destructor and virtuals), then `LNK1120`. Linux and macOS link fine.
- **Cause:** a `dllexport` class is instantiated and exported only by a DLL translation unit that sees its
  definition. When nothing in the engine includes the header, `Emeraude.dll` exports nothing for it, while the
  consumer sees `dllimport` and calls the `__imp_` entries. GCC and Clang emit inline members on the consumer
  side, so they never notice.
- **Seen in:** `Graphics/Geometry/DisplacedGridResource.hpp` (engine `cf16fd26`, caught by the Windows session on
  2026-09-23: projet-alpha's `Relief.cpp` was the only includer).
- **Fix (the engine convention):** a real `.cpp` with the constructor and the virtuals out of line — like
  `VertexGridResource.cpp`. A `.cpp` that only includes the header also links, but hides the reason.
- **Preventive:** every new `EMEN_API` class gets its `.cpp`, even when it is small.

### ⚠️⚠️ `FetchContent`: a `SOURCE_DIR` you point at an existing checkout gets ERASED — and `MakeAvailable` builds the fetched project unless you tell it not to (Sep 2026)

> **Context:** RenderDoc stopped being a submodule (Sep 2026) — 219 MB of sources cloned by everyone
> for a debug option that is `Off` by default. `cmake/SetupRenderDoc.cmake` now fetches them with
> `FetchContent`, and only when `EMERAUDE_ENABLE_RENDERDOC=ON`. Two traps were paid on the way.
>
> **Trap 1 — reusing a local checkout.** Making FetchContent reuse a tree already on disk *looks*
> like `FetchContent_Declare(... SOURCE_DIR <path>)`. It is not: `SOURCE_DIR` hands the directory to
> the underlying ExternalProject **git-clone step, which deletes its source directory whenever the
> stamp file is missing** — that is, from every freshly created build directory. Here it would have
> taken `dependencies/renderdoc/build/` with it (240 MB, several minutes of compilation, the Python
> analysis module `renderdoc.so`). The correct mechanism is the cache variable
> **`FETCHCONTENT_SOURCE_DIR_<UPPERCASE NAME>`**, the only one that makes FetchContent *skip the
> download step altogether*, and the one CMake documents for exactly this use.
>
> **Trap 2 — fetching sources without building them.** `FetchContent_MakeAvailable()` calls
> `add_subdirectory()` on what it populated. For RenderDoc that means building the capture library
> and `qrenderdoc` inside our build tree, when all the engine needs is one header
> (`renderdoc/api/app/renderdoc_app.h`, MIT). The documented download-only idiom is to point
> **`SOURCE_SUBDIR` at a directory that holds no `CMakeLists.txt`**; `MakeAvailable` then populates
> the sources and skips `add_subdirectory()`. Verified with a throwaway repository whose top-level
> `CMakeLists.txt` was nothing but a `message(FATAL_ERROR)`: it never fired.
>
> **Where things are now:** the revision is pinned once in `cmake/RenderDocPin.cmake` (v1.46) and
> read by both consumers — `SetupRenderDoc.cmake` (the header the engine compiles against) and
> `BuildRenderDocPython.cmake` (which clones the same revision on demand to build `renderdoc.so`).
> A checkout at `dependencies/renderdoc` is picked up automatically; `-DRENDERDOC_GIT_TAG=<tag>`
> overrides the pin. Nothing at all is downloaded while the option stays `Off`.

### ⚠️⚠️ A RenderDoc capture NEEDS the validation layers OFF (and X11) — with both layers loaded, nothing is ever presented (Sep 2026)

> **Symptom:** `Core.RendererService.triggerRenderDocCapture()` answers *"frame capture triggered
> (captured on the next present)"*, the app runs, and **no `.rdc` file is ever written**. Reported
> as an unexplained capture-workflow problem since Jun 2026; here is the measurement.
>
> **Two independent causes, both mandatory to fix, measured on RenderDoc 1.43 AND 1.46 (identical):**
>
> 1. **RenderDoc has no Wayland support.** `renderdoccmd version` prints *"Windowing systems
>    supported at compile-time: xlib, XCB, Vulkan KHR_display"*. Under Wayland its layer does not
>    expose `VK_KHR_wayland_surface`; GLFW then reports *"Vulkan: Window surface creation extensions
>    not found"* and `WindowService` dies on `VK_ERROR_EXTENSION_NOT_PRESENT` before frame one.
>    Fix: `Core/Video/Window/GLFW/UsePlatform` = `"X11"` (XWayland).
> 2. **The Khronos validation layer and the RenderDoc layer are mutually exclusive in practice.**
>    Loaded together, every present is rejected: `VUID-vkCmdDraw-None-09600` (a descriptor's image
>    sits in `PRESENT_SRC_KHR` where the descriptor was written expecting `GENERAL`), then
>    `VUID-vkQueuePresentKHR-pWaitSemaphores-03268`, `VUID-VkPresentInfoKHR-pImageIndices-01430`,
>    and `[VulkanQueue] Unable to present an image : VK_ERROR_VALIDATION_FAILED_EXT`. RenderDoc
>    wraps the swapchain with its own usage flags and layouts; validation tracks what it saw.
>    No present ⇒ no capture, silently. Fix: `Core/Video/VulkanInstance/EnableDebug` = `false` for
>    the capture run only.
>
> **Term isolation (same binary, same X11 platform), the reason this entry is trustworthy:**
> | Layers loaded | Result |
> |---|---|
> | validation only | 0 error, frame presented, screenshot fine |
> | RenderDoc only | `.rdc` written (549 MB), 0 error, replayed: 90 draw calls, 18 dispatches, 55 render passes |
> | both | 6 validation errors, `VK_ERROR_VALIDATION_FAILED_EXT`, nothing presented, no capture |
>
> ⚠️ This is the **documented exception** to the project rule *"validation layers ON for any
> rendering verification"*: for a capture run RenderDoc IS the instrumentation, and the `.rdc`
> replays the commands actually submitted. Turn validation back on for every other verification.
>
> ⚠️ Do not conclude "the engine has a layout bug" from those VUIDs without redoing the isolation:
> the same code presents cleanly when the RenderDoc layer is absent.

## Platform-Specific

### Linux/X11: an external monitor freezes with the NVIDIA proprietary driver — not an engine defect

On Linux/X11 with the NVIDIA proprietary driver, an external monitor freezes while the dedicated GPU is in use. This is
the driver's behaviour (upstream report:
https://forums.developer.nvidia.com/t/external-monitor-freezes-when-using-dedicated-gpu/265406), and it is not
investigated as an engine defect. The item `x11-multimonitor-nvidia-freeze` stays parked until someone checks a
current driver.

### ⚠️ macOS: where the shipped resources are is answered by `FileSystem::resourcesDirectory()` ONLY (2026-10-26)

Inside a bundle the binary sits in `<App>.app/Contents/MacOS` and the resources (`data/`, `vulkan/`, a consumer's own
trees) in `<App>.app/Contents/Resources`. The rule "`../Resources` from the binary" was written four times (the
`data/` search, the Vulkan layer and driver lookups, and a consumer's `main()` + WebModule), and it is **wrong for a
bundle embedded in another one**: a CEF helper runs from `<App>.app/Contents/Frameworks/<Helper>.app/Contents/MacOS`,
where `../Resources` is the HELPER's own (empty) `Resources` — the `data/` search even tried to CREATE `data/` there,
inside a signed bundle. `FileSystem::resourcesDirectory(binaryDirectory)` is static (usable before the service, from a
`main()`), decides from the path alone (no OS switch, no knowledge of CEF) and returns the OUTER
`Contents/Resources` for an embedded bundle, the binary directory for anything that is not a bundle. Never rebuild
the path by hand: call it.

### macOS: a sleeping display is woken to start, and kept awake while the window is open (Windows too) (2026-10-11)

GLFW skips a sleeping display when it lists the monitors (`dependencies/glfw/src/cocoa_monitor.m`,
`CGDisplayIsAsleep()`): a launch while the display slept failed with "There is no monitor on the system !", exit 1.
Owner decisions 2026-10-11: `PlatformManager::onInitialize()` calls `PlatformSpecific::wakeDisplays()` before
`glfwInit()` (when EVERY online display sleeps: `IOPMAssertionDeclareUserActivity(kIOPMUserActiveLocal)`, polled every
50 ms up to 5 s, then released); and `Window` holds a `PlatformSpecific::DisplaySleepInhibitor` (an IOKit
`PreventUserIdleDisplaySleep` assertion, RAII) while it exists, setting `Core/Video/Window/PreventDisplaySleep`
(default **false** since 2026-10-11, owner decision: an application opts in by setting its own default before the
window exists — a downstream application left open must not keep the user's display awake). Proof on the M6 (macOS peer, engine fed169e5): `pmset displaysleepnow`, then an unattended launch →
"Every display was asleep : woken to create the window." 0.30 s after the launch, scene loaded at 1.74 s, exit 0;
`pmset -g assertions` lists "Emeraude engine: a window is open" during the run and nothing after; with the setting
false, no assertion. A 38-demo sweep ran with the display left to the engine.
A window-less run does NOT wake them (owner decision 2026-12-19, item macos-window-less-launch-wakes-the-displays):
it creates no window and lists no monitor (`Window::onInitialize()` returns before `checkMonitors()`, the monitor
getters answer their window-less values), so `PlatformManager::onInitialize()` skips `wakeDisplays()` when `-W` /
`--window-less` is present (a fourth local read of the switch, like `Window`, `Graphics::Renderer` and `Input::Manager`).
Proof on the M6 (Release, macOS 27.2.1, 2026-12-19, the only display asleep, read with `CGDisplayIsAsleep()`): the fixed
binary window-less keeps it asleep before, during and after the run, no "woken" line, scene loaded, exit 0, 0 VUID; the
unpatched binary window-less wakes it ("Every display was asleep : woken to create the window."); the fixed binary
WITH a window after `pmset displaysleepnow` still wakes it and finds "1 monitor(s)", exit 0, 0 VUID.
Windows (2026-10-11): the same `DisplaySleepInhibitor` holds a power request object (`PowerCreateRequest()` +
`PowerSetRequest(PowerRequestDisplayRequired)`, cleared and closed by `release()` / the destructor), chosen over
`SetThreadExecutionState()` because it belongs to the object, not to the calling thread. `powercfg /requests` needs an
administrator; `CallNtPowerInformation(SystemExecutionState)` does not, and reads `ES_DISPLAY_REQUIRED` (0x2) while a
request is held. Proof (Windows peer, RTX 3500 Ada, validation on, `default` demo): setting true, 0x0 before the launch,
0x2 during, 0x0 after the exit, "The display is kept awake while the window is open." in the log; setting false, 0x0
throughout; the unpatched engine read 0x0 with the setting true. Exit 0, 0 VUID in both runs. Linux: item
display-sleep-inhibit-linux.

### The engine never ends the process: a failed start is RECORDED, `main()` exits (2026-10-11)

Until 2026-10-11 `Core::Core()` called `std::quick_exit(2)` (`std::terminate()` on macOS, an abort and a crash report)
when `initializeBaseLevel()` failed: no destructor ran, the consumer's `main()` never got control back, and stdout was
lost. `--help` took that path too, so the help was never printed (exit 2, empty output). Owner decision 2026-10-11:
"a failure should exit the application correctly". Now the constructor sets `StartupMode::Error`; a consumer's
`main()` checks **`Core::startupFailed()` first** and returns `EXIT_FAILURE` (projet-alpha: the three `Boot/*/main.*`,
before CEF), and `~Core()` releases the primary services started so far. A consumer that does not check it is still
safe: `run()` refuses to start in `Error` mode and returns `EXIT_FAILURE`. `--help` is a successful start
(`showHelp()`). Proof (fault injection on Linux, the console service forced to fail): the Fatal trace, every primary
service "terminated gracefully", "Core level terminated", exit 1. The only remaining `std::terminate()` in `Core` is
the console's deliberate `HardExit` command.

### GLFW is woken only while it is initialized (2026-11-12, owner decision)

`Input::Manager::wakeUpEventsLoop()` (CEF asks for a main-loop cycle from its own threads: `Core::scheduleMainLoopCycle()`)
called `glfwPostEmptyEvent()` whatever GLFW's state, as "a harmless no-op" before `glfwInit()`. It was not: each call
traced `[Error] The GLFW library is not initialized` (9 lines in the teardown of a startup whose platform manager failed —
Windows peer, a locked Vulkan loader; one in a production journal of that failure), and it read GLFW's global state while
the main thread initialized or terminated it (a data race). Now `PlatformManager::postEmptyEvent()` posts only while GLFW
is initialized, under `s_GLFWAccess` (shared); `GLFWLibrary::initialize()` / `terminate()` take it exclusively. Proof
(Linux, the shipped loader removed to fail the platform manager inside `onInitialize()`): 0 such line, before a burst
caught under gdb from `ProjetAlpha::Application::OnScheduleMessagePumpWork`; a normal on-demand run unchanged, 0 VUID.
Windows peer (engine 91d825ab, a `vulkan-1.dll` held locked until exit, 3 runs): the named-lock error and exit 1, 0 such
line (9 per run before); macOS peer: AppleClang `-Wthread-safety` 0 warning on the guarded state.

### ⚠️⚠️ Threads start through base `Base::Thread` — a refused thread is a value, not an abort (2026-10-07)

`std::thread`'s constructor throws when the system cannot start a thread; under `-fno-exceptions` the process
aborted. Every engine thread now starts through `Base::Thread::start()` (base `docs/caution-points.md` § Threads) and
handles the refusal (owner policy): `Core::run()` ends the start-up with `EXIT_FAILURE` when the logic or the
rendering thread is refused; the `TracerLogger` writes SYNCHRONOUSLY (same format, nothing lost);
`Audio::ExternalInput::start()` / `start(path)`, `Audio::Recorder`, `TrackMixer`, `RemoteListener` (`isRunning()`),
`Graphics::Recorder` (studio and hardware sessions) refuse their feature with a trace and release what they had
set up; `executeCommandPumpingEvents()` blocks instead; `ParticlesEmitter::start(duration)` refuses a timed emission
whose timer cannot start (it would emit forever). `Notification.windows.cpp` has no thread any more: the icon is
removed by `SetTimer()` on the window's own thread (`DestroyWindow()` fails from another thread — the detached
cleanup thread leaked every message-only window), one id per notification (a fixed `uID = 1` failed `NIM_ADD` for a
second notification within 6 s). **Rule:** never `std::thread` in the engine.

### ⚠️ A glTF uri is DATA: it is confined to the asset's directory (2026-10-18, owner decision)

fastgltf's `LoadExternalBuffers` followed a buffer uri as written and the loader joined an image uri as
`basePath / uri`: an absolute uri (`std::filesystem::path::append()` REPLACES the base) or a `../../..` made the engine
read any local file as geometry or texture. `GLTF::parse()` no longer passes `LoadExternalBuffers`: it confines every
buffer and image uri (`IO::confinedPath()`, a scheme refused too) and reads the buffers itself (`IO::fileGetRange()`).
Red: fastgltf with the old options loaded `../../Box0.bin` and an absolute path; green: the engine refuses both, a
control loads, the 26 A/B models are byte-identical. **Rule:** every path written in a loaded file goes through
`IO::confinedPath()`, as the Ave Robustus rule says — a library's "external file" option is not a confinement.

### ⚠️ lightusd's StreamReader::read() succeeded on a SHORT read (2026-10-18, found by fuzz_usd)

`StreamReader::read(n, …)` returned the number of bytes it COULD copy — non-zero on a truncated stream — and the
crate reader tests it as a boolean (`if (!sr()->read(...))`, 87 call sites): a truncated USDC array was taken for a
complete one and parsing went on with zeros (a 1 KB file then declared 67 M paths and asked for 4.8 GB). Fixed in
ext-deps-generator `patches/tinyusdz.patch` (all or nothing), together with internal references to an ANCESTOR prim
(a composition cycle upstream did not refuse: exponential expansion). **Rule:** a third-party reader's "success" is
not evidence the data was complete — fuzz it through the engine's analysis (`src/Fuzzing/`), with an instrumented
build of the library (`LIB_<name>=` in `build-fuzzers.sh`) to see inside it.

### macOS DEFINES `TARGET_OS_IPHONE` (as 0): test its VALUE, never `defined()` (2026-10-04)

Apple's `TargetConditionals.h` defines `TARGET_OS_IPHONE` and `TARGET_IPHONE_SIMULATOR` on EVERY Apple platform, 0 on
macOS. tinyusdz's `io-util.cc` tested `defined(TARGET_OS_IPHONE)`, took its "non posix" branch on macOS, compiled
mmap out, and `MMapFile()` failed WITHOUT a message: no `.usdz` opened on macOS. Fixed in two places (owner,
option (c)): ext-deps-generator `patches/tinyusdz.patch` tests the value; `USDZArchive::open()` reads the archive
into memory when the mapping fails, saying why (a USDZ entry's byte range stays a file offset either way).
Validated on macOS M2 2026-10-04: the fallback alone imports texture-cat-plane.usdz ("read into memory") and its
image reloads from its archive range; with tinyusdz rebuilt through ext-deps-generator (a135bed, a LOCAL build) the
archive is "mapped" again. ⚠️ The PUBLISHED macOS dependency release predates the patch until the next release
(owner): until then macOS uses the in-memory fallback.

### ⚠️⚠️ The engine's `.mm` files were compiled WITHOUT ARC — written for it, they leaked everything (fixed 2026-10-01, triad 14)

> [!CAUTION]
> No `-fobjc-arc` reached the engine's Objective-C++ sources (only projet-alpha's CEF targets had it), while the code
> never calls `release`: every `NSAlert`, `NSUserNotification`, and the camera's session / output / delegate / queue
> leaked on each use. `cmake/PrepareEngineSourceFiles.cmake` now sets `-fobjc-arc` on every `.mm`, and each `.mm`
> refuses to compile without it (`__has_feature(objc_arc)`). A NEW `.mm` must carry the same guard.

### On MSVC, `std::filesystem::path::string()` is ANSI, and it throws outside the code page (2026-10-01, triad 14)

> [!CAUTION]
> `path::string()` converts the UTF-16 path to the ANSI code page: a character outside it throws `std::system_error`
> (an abort with exceptions off), and an accented character inside it becomes ANSI bytes that a UTF-8 → UTF-16
> conversion then turns into U+FFFD. Use `Base::IO::toU8String()` for a path that leaves the process (the shell, a
> log line), and the wide API (`GetModuleFileNameW`, `ShellExecuteW`) on the Windows side.
>
> Measured by the Windows peer (2026-10-01) from a Release copied under a folder named `Jérôme`: the CEF menu did not
> load (U+FFFD in its `file://` URL) and `FileSystem.getJson()` sent CP-1252 bytes the console client refused. Both
> fixed in triad 15. The remaining ~120 sites were removed by the rule C pass below (steps 1-3, 2026-10-12, verified on
> the three OS; the pass item closed 2026-10-13): no `path::string()` / narrow path conversion is left outside the
> allowlist of `tools/check-path-encoding.py`.
>
> Since triad 15, `IO::u8path()` / `toU8String()` / `toGenericU8String()` convert on Windows through the base's strict
> `String::utf8ToUTF16()` / `utf16ToUTF8()` (RFC 3629, U+FFFD for each invalid subpart or lone surrogate). The former
> `char8_t` route threw `std::system_error` (an abort) on invalid UTF-8, for example the CESU bytes jsoncpp produces
> from a lone `\udc00` in a JSON path, or on a filename with a lone surrogate (NTFS allows one).
>
> **Owner rule C (2026-10-12): both layers.** The code is correct WITHOUT any manifest (every site converts explicitly:
> `toU8String()` out, `u8path()` in, the wide / native string to a Windows or CEF API), AND the applications declare
> `<activeCodePage>UTF-8</activeCodePage>` as a second line of defence. Never rely on the manifest alone: a DLL cannot
> impose it, and an application that ships without it gets the ANSI code page back.
>
> Step 1 of the pass (Windows peer, 2026-10-12) removed the hard aborts, each measured with a Release copy and its stack
> from a Debug copy: `BaseInformation.cpp` (the LocalData path of every resource, at boot under a
> non-ASCII install directory; the stored path is now UTF-8 and its six `dataString()` consumers read it back through
> `IO::u8path()`), `Vulkan/Loader.cpp` (the loader path logs, at boot), `ResourceTrait::getResourceNameFromFilepath()`
> (the first cubemap load), `FileSystem`'s `operator<<` (`FileSystemService.print()`, under a non-ASCII cache or
> install directory), and projet-alpha's `WebView.cpp` (the CEF request-context `cache_path`, now `path::native()`) and
> Windows `main.cpp` (the `CefInitialize()` failure message). After it, a launch from `…\Ωmega-日本\Release`, with
> `--cache-directory=…\Ω-cache` or with `--cef-cache-directory=…\Ω-cef` exits 0, and every `print()` / `getJson()`
> reply is valid UTF-8.
>
> An ANSI `print()` reply was never dropped by the engine: jsoncpp (`emitUTF8`) writes the CP-1252 bytes raw, and the
> client `tools/emeraude_console.py` refuses the line as "not a response line" (a `UnicodeDecodeError` underneath) on
> stderr only.
>
> ⚠️ The Vulkan loader shipped with the application (LunarG 1.4.363) finds NO layer manifest in
> `<binary>\vulkan\explicit_layer.d` when that path leaves ASCII (`Jérôme` included): `VK_LOADER_DEBUG=layer` lists the
> right directory, then "Found no files", and `VK_LAYER_KHRONOS_validation` is "unavailable". The path reaches it
> intact; the loader most likely opens the directory with an ANSI API. Without the UTF-8 code page, a validation run
> from a non-ASCII install directory runs without its layer: check the `Insert instance layer` line.
>
> Step 2 (2026-10-12): projet-alpha.exe and its helper declare `<activeCodePage>UTF-8</activeCodePage>` (projet-alpha
> `docs/cef-integration.md`), and `PlatformManager` warns once at startup when `PlatformSpecific::getActiveCodePage()` is
> not `CP_UTF8`. Measured from `…\Ωmega-日本\` and `…\Jérôme\`: with the manifest, the layer loads again (0 VUID) and no
> warning; the same executables with `activeCodePage` removed (mt.exe) lose the layer and warn once ("The process code
> page is 1252, not UTF-8 (65001)"). ⚠️ The manifest HIDES per-site defects: with it, a `loadGLTF()` of a Ω path and
> a glTF whose texture name is accented both load, while they fail without it. Verify every per-site fix with an
> executable WITHOUT the manifest.
>
> Step 3 (2026-10-12), every remaining site of base, engine and projet-alpha (the convention: `docs/cpp-conventions.md`
> § "Paths and Text Encoding"), verified on copies whose `activeCodePage` was removed:
> - a `loadGLTF()` of a Ω path and a glTF with accented `.bin` / texture names load (they answered "does not exist" /
>   2 `[Error]`); an FBX under `…\Ωmega\` opens (ufbx takes UTF-8 names);
> - ⚠️ **fastgltf 0.9.1 aborted the process** on a glTF whose buffer uri percent-decodes to invalid UTF-8 (`%FF.bin`):
>   `Parser::loadFileFromUri()` hands it to `std::filesystem::u8path()`, which THROWS with MSVC (POSIX only answers
>   "file not found"). `GLTFLoader::load()` now refuses such an asset BEFORE fastgltf (buffers[] and images[] uris,
>   percent-decoded, `String::isValidUTF8()`), with a TraceError naming the uri (owner decision: this check, plus a patch
>   offered upstream);
> - ⚠️ base `TrustStore::applyCABundleFile()` ABORTED on a bundle under a non-ASCII directory (`path::string()` handed to
>   `load_verify_file()`): it reads the file through `IO::` and calls `add_certificate_authority()`;
> - the console and MCP replies are always valid UTF-8 (`docs/ai-runtime-control.md`).
>
> Step 3 verified on the three OS (2026-10-12): Linux — GCC builds the cascade, the base suite passes in Release and
> under ASan/UBSan, a 37-demo sweep with the validation layer gives 0 VUID, the guard on the Release + Debug databases
> gives 0 finding (10 allowlisted, with their reasons); macOS (M6) — 0 warning, the guard 0 finding (7 allowlisted);
> Windows — from `Ωmega-日本` and `Jérôme` installs with `activeCodePage` stripped from both executables: exit 0, the Ω
> glTF and BoxAccents load, the hostile glTFs are refused, the TCP / MCP replies are valid UTF-8, the CEF main menu is
> pixel-identical to an ASCII-install control run, the logs under non-ASCII file names decode as strict UTF-8, the guard
> on the MSVC databases gives 0 finding (4 allowlisted). Offering the fastgltf fix upstream is the one step left: item
> `docs/todo/fastgltf-invalid-utf8-uri-upstream.md`, files in `docs/upstream/fastgltf-invalid-utf8-uri/`.
> ⚠️ Fixing an abort uncovers the next one on the same path (under a non-ASCII install `BaseInformation.cpp`, then
> `Vulkan/Loader.cpp`, then `ResourceTrait.cpp` aborted in turn): re-run each repro until it exits 0, the stack from a
> Debug copy started under the debugger names the site.
>
> **clang-query traps (`tools/check-path-encoding.py`, clang-query 23):**
> - `anyOf()` INSIDE `hasCanonicalType()` silently drops the pointer / array branches: `Car.cpp`'s `path{ModelPath}`
>   vanished. Write one `hasType(hasCanonicalType(...))` per branch under an expression-level `anyOf()`.
> - std's `operator<<` (ostream, path) is a hidden friend in `std::filesystem`: `isInStdNamespace()` does not match a
>   nested namespace. Match every `<<` of a path except emeraude-base's `BlobTrait` overload.
> - A narrow string reaches a path without any constructor too: `p = text`, `p /= text`, `p += text`, `assign`,
>   `append`, `concat`, `replace_filename`, `replace_extension` (member templates): a separate matcher.
> - Every match is printed twice (`"<name>" binds here` and `"root" binds here`); a discarded `if constexpr` branch of a
>   NON-template function is still in the AST (IO's own POSIX branches: allowlisted); `--extra-arg=-Wno-everything` is
>   needed (clang-cl inherits `/WX`). A Release database does not see `#ifdef DEBUG` code: pass the Debug one too.

### ⚠️ A narrow `main()` gets an ANSI argv on Windows — `Arguments` reads the wide command line (2026-10-01, triad 15)

> [!CAUTION]
> projet-alpha's Windows entry point has been `main (int, char **)` since 0.6.51; before, it passed `__wargv`. The CRT
> gives that argv in the ANSI code page (é = `0xE9`), while the engine reads every argument as UTF-8: each path argument
> goes through `IO::u8path()`. A non-ASCII `--enable-log` / `--cache-directory` / `--settings-filepath` therefore
> failed: before triad 15 the `char8_t` conversion threw (an abort); since then the strict converter refuses it.
> `Arguments (int, char **, bool)` now replaces the argv on Windows with
> `PlatformSpecific::getUTF8CommandLineArguments()` (`GetCommandLineW()` + `CommandLineToArgvW()`), when that splits
> into as many arguments. An application can keep a narrow `main()`.

### ⚠️ A buffer's device address is only as aligned as its memory requirements — ask for more (2026-10-01, triad 15)

> [!CAUTION]
> `vmaCreateBuffer()` applies the `vkGetBufferMemoryRequirements()` alignment, which may be 4 (AMD, a host-visible
> buffer). A consumer of the device address can require more: the TLAS instance data must be 16-byte aligned
> (VUID-vkCmdBuildAccelerationStructuresKHR-pInfos-03715). Its misaligned address lost the device on AMD, intermittently,
> and never on NVIDIA. Use `Buffer::setMinimumAlignment()` before `createOnHardware()`, as `prepareTLAS()` now does. The
> scratch buffers instead over-allocate and round their address up to 256, which is also legal.

### ⚠️ On Wayland, `glfwSetWindowSize()` calls back the FRAMEBUFFER size only (2026-10-01, triad 15)

> [!CAUTION]
> GLFW 3.5 `wl_window.c` `resizeWindow()` emits `_glfwInputFramebufferSize()`, never the window-size callback: after a
> programmatic resize (the console `Window.resize`), `Window::state().windowWidth / windowHeight` kept the OLD size, which
> `getState()` reported and the exit save would have stored (measured: framebuffer 2400×1350, window still 1920×1080
> at a 1.5 scale). `framebufferSizeCallback()` now refreshes the window size with `glfwGetWindowSize()`. A new window
> callback must not assume GLFW fires both on every platform.

### ⚠️ The render thread reads the framebuffer size from `Window::publishedFramebufferSize()` ONLY (2026-10-01, triad 15)

> [!CAUTION]
> GLFW documents `glfwGetFramebufferSize()` as main-thread only (on Cocoa it is an AppKit view query), and windowless the
> render thread read `m_state` while the console `resize` wrote it (a torn width / height pair). The main thread now
> publishes the size through `Window::setFramebufferState()` (every framebuffer write: the callback, `resize()` windowless,
> `create()`, the fullscreen switches) into one atomic 64-bit pair; the swap-chain and `Renderer` read only that.
> A size of 0 (a minimised window on Windows) makes the render thread SKIP the frame: it used to wait in
> `waitValidWindowSize()` with no exit while holding the scene lock, which hung a quit and could deadlock a pausable
> application. `waitValidWindowSize()` is gone.
>
> The Vulkan surface comes from `glfwCreateWindowSurface()` only (`Window::createSurface()`). The native-code paths are
> removed, and with them the setting `Core/Video/Window/GLFW/EnableNativeCodeForVkSurface`: the XCB path passed a null
> connection (VUID-VkXcbSurfaceCreateInfoKHR-connection-01310), and the macOS one returned false without a trace. The key
> stays orphaned in an existing `settings.json` (projet-alpha never resets its settings), and nothing reads it.

### Fixed: without a scene, the Continuous loop rendered uncapped — a MAILBOX present never blocks (2026-10-13)

> [!CAUTION]
> `EnableVSync = true` with `EnableTripleBuffering = true` (both defaults) selects `VK_PRESENT_MODE_MAILBOX_KHR`: no
> tearing, but a present NEVER blocks — the loop runs as fast as the frame costs and the driver replaces the queued
> image. With a scene the frame cost bounds it; on the bare menu (Continuous mode, overlay only) Windows rendered
> ~4800 FPS (791 526 frames in 165 s), Linux/Wayland ~142 FPS on a 60 Hz desktop (the compositor throttles a little).
> Owner decision 2026-10-13: without an active scene the rendering loop is paced at `Core/Video/FrameRateLimit` when set,
> else at the refresh rate of the monitor holding the window's centre (the primary one otherwise, 60 Hz without any) —
> `Core::updateNoScenePacing()` (main thread, at start and on every window change; GLFW's monitor list is main-thread
> only), an absolute deadline per period in `Core::renderingTask()`. Scenes are NOT capped by it (FIFO, i.e.
> `EnableTripleBuffering = false`, or `FrameRateLimit` paces them). OnDemand mode is unaffected (it sleeps at rest).
> Proof (Linux, 60 Hz monitors, VSync off on a settings copy — Wayland has no IMMEDIATE, so MAILBOX): the bare menu
> 1 739 frames in ~31 s including start-up and shutdown (~60 FPS), against ~142 FPS before.
>
> ⚠️ **Two regressions of that first version, fixed 2026-10-14 (Windows peer, 165 Hz panel)**:
> 1. **A late frame restarted the deadline at `now + period`.** With a BLOCKING present (FIFO: Intel offers nothing
>    else) every frame ends a hair after its deadline, so a whole period of sleep was added ON TOP of the vertical-sync
>    wait: Intel 64.5 FPS on the bare menu instead of 147-165. Now a late frame does not sleep — the deadline restarts
>    from `now`.
> 2. **`FrameRateLimit` was applied twice.** It is the RENDERER's software limiter (`Renderer::applyFrameRateLimit()`,
>    every frame, scene or not); pacing on top of it halved the rate (30 set: NVIDIA 15 FPS, Intel 11). Now the loop's
>    own pace stands down (period 0) while `Renderer::isSoftwareFrameLimiterEnabled()`.
> Proof (Linux, 60 Hz, settings copies, validation on, 0 VUID): MAILBOX 60 FPS, `FrameRateLimit` 30 → 30 FPS, FIFO
> (`EnableTripleBuffering = false`) 60-61 FPS.
> Windows peer after the fix (165 Hz): NVIDIA bare menu 166 FPS, `FrameRateLimit` 30 → 30.0; Intel (FIFO only, ~148 FPS
> unpaced) **128-130 FPS paced against 146-150 unpaced — a ~13 % residual loss**: a frame that ends early sleeps to its
> deadline and its blocking present then waits one more vblank. Owner decision 2026-10-14, option (a): the pacing
> stands down while the present blocks — `Renderer::isPresentBlocking()` (FIFO, FIFO_RELAXED; never for a headless
> swap-chain), read by `Core::renderingTask()` on the rendering thread. MAILBOX / IMMEDIATE keep it.

### ⚠️ Drawing while the logic stands still: what broke the picture of a pause (2026-12-22)

> **Context:** a paused engine draws on demand (source-tree doc 02 § *Drawing during a pause*). A frame of a paused scene
> is not "the last frame again": each of these gave a wrong picture before the pause drew right.
> - **A clock of its own on the drawing side.** The ocean read `std::chrono::steady_clock::now()`: a menu opened then closed
>   during a pause, and the waves had moved (4.9 / 255 on average between two pictures of one pause, 0.01 since). What
>   belongs to the scene reads `Graphics::Renderer::animationTime()`; what the camera adapts (exposure, auto-focus) keeps
>   the frames' duration.
> - **The same clock after a stall** (2026-12-27, Apple M6). A frame which waited 4.1 s for shaders added 4.1 s at once: an explosion of 2.8 s fired meanwhile was over before its
>   first picture, and `BlastVolume.detonate` had answered "bursts". One frame adds a third of a second at most since (`Renderer::MaxAnimationAdvance`). To reproduce a stall: `SIGSTOP` the instance, wait, `SIGCONT`.
> - **A frame alone, without a publication.** The renderer reads published states only: a window resized during a pause
>   was drawn with the former projection. And ONE publication with the frames in flight is not enough: the exposure and the
>   temporal anti-aliasing need about 3 s to reach the picture the resume shows.
> - **A publication outside `Scenes::Manager::withLogicCycle()`.** A change made through `betweenLogicCycles()` holds the
>   cycle lock only, not the scene's: it would be published halfway.
> - **A scene published before its first logic cycle.** Not installed yet (octrees, extents, lighting): a demo loaded during
>   a pause then showed an over-exposed or half black picture. `Scene::hasPublishedStateForRendering()` keeps it off the
>   screen, and enabling a scene lifts the pause.
> - **`hasActiveScene()` asked while holding `Core::m_redrawMutex`.** It takes the scene's shared access, and whoever holds
>   the exclusive one may be inside `requestRedraw()`, waiting for that mutex.
> - **What the main thread writes at a key, read by a loop that did not run in a pause before.** ThreadSanitizer, on the
>   first pause drawn with the editor and the camera panel: the editor's state read by the logic thread with no access held,
>   an ImGUI screen's visibility in a plain word. Both races existed while running too; their protocols are in scenes doc
>   12's table.

### Fixed: a resize burst left the swap-chain at an intermediate size for good on Wayland — a lost update of its status (2026-10-14)

> [!CAUTION]
> `SwapChain::recreate()` (render thread) reads the published framebuffer size, rebuilds, then stored `Ready`
> UNCONDITIONALLY. A resize notified meanwhile (main thread: `setDegraded()`) was overwritten: the swap-chain kept the
> size of the previous step of the burst. On Windows / X11 the next present reports `VK_ERROR_OUT_OF_DATE_KHR` and heals
> it; on **Wayland** the surface takes the swap-chain's extent and never reports out-of-date, so it stayed wrong until
> the next resize. Measured (Linux, menu open, bursts of 20 `Core.WindowService.resize` ending at 1280x720): **6 of 70
> bursts** ended with the window at 1280x720 and every frame rendered at 1366x768, for 12 s and more.
> Owner decision 2026-10-14, (A) + (B):
> - (A) `SwapChain::publishReady()`: the end of every (re)creation is a compare-exchange `UnderConstruction → Ready`; a
>   `Degraded` set during it survives, and the next frame recreates at the new size.
> - (B) `SwapChain::degradeIfExtentIsStale()`, at the top of `Renderer::beginFrame()`: a READY swap-chain whose extent
>   differs from `chooseSwapExtent()` on the capabilities of its last recreation is degraded — the safety net Wayland
>   does not give. Same formula as the creation, so a size the surface cannot take never loops; a 0-px window and a
>   headless swap-chain keep their own paths.
> Proof (same bursts, validation on): **0 of 60** after; the race closed by (A) 42 times in that run (its trace "resized
> during the swap-chain (re)creation"), 0 `VUID-`.
> Windows peer (2026-10-14, NVIDIA + Intel, 2 × 15 bursts each, before the CEF fix): 0 VUID, no hang, and the STALE
> CEF MENU it measured for days (5/30 NVIDIA) was gone — on Windows that symptom WAS this lost update (the overlay
> kept a size the swap-chain never reached). macOS M6: 30/30 bursts at the right size.

### Fixed: a minimise killed the swap-chain for good on the Intel iGPU — the surface reaches 0x0 before the published size (2026-10-13)

> [!CAUTION]
> The guard above is not enough on its own. On Windows (Intel UHD / RaptorLake-S, driver 101.7088) a minimise makes the
> present report `VK_ERROR_OUT_OF_DATE_KHR` while `publishedFramebufferSize()` still holds the old size, but the surface
> already reports a 0x0 `maxImageExtent` (the Vulkan spec allows it on Win32). `chooseSwapExtent()` clamped the published
> size into that range: `vkCreateSwapchainKHR` with a 0x0 extent (VUID-VkSwapchainCreateInfoKHR-imageExtent-01689).
> `createBaseSwapChain()` then destroyed the old swap-chain (retired by the call anyway) but left `m_handle` holding it:
> every later recreation passed it as `oldSwapchain` and destroyed it again (VUID-VkSwapchainCreateInfoKHR-oldSwapchain-parameter,
> VUID-vkDestroySwapchainKHR-swapchain-parameter), and the window never drew again (no notifier, no menu re-commit).
> NVIDIA (596.58) never recreates while minimised, so it never showed. Fixed: `Renderer::recreateRenderingSubSystem()` also
> skips while the updated surface reports a 0x0 maximum extent (same ruling: frame skipped, swap-chain degraded, retried
> next frame), and `createBaseSwapChain()` creates into a local handle, so `m_handle` is the new handle or `VK_NULL_HANDLE`,
> never a destroyed one. Proof (Windows peer, validation on, main menu, minimise/restore through `WM_SYSCOMMAND`): Intel
> 16 VUID over 3 cycles before, 0 over 5 after; NVIDIA 0 before and after; the full resize / burst / minimise sequence
> (menu then labyrinth) 0 VUID on both, the menu re-committed at every size.
> A FAILED `recreate()` used to leave the status `UnderConstruction`, which nothing retried: the display froze until the
> next window event. Owner decision 2026-10-13: degraded, with a retry limit, then a stop. `Renderer::retryDegradedSwapChain()`
> puts it back to `Degraded`, retries at most every `SwapChainRecreationRetryInterval` (100 ms), logs the first failure
> then every tenth, and after `MaxSwapChainRecreationFailures` (30, about 3 s) consecutive failures sets
> `isSwapChainGivenUp()`: the main loop then stops the engine like a lost device (`Core::stopOnDeviceLoss()`, exit code
> 98, the application may save its data). A recreation SKIPPED for a 0-px window is neither a failure nor a success.
> Proof (Linux, fault injection — every recreation forced to fail): attempts 1, 10, 20 logged, the 30th gives up, the
> engine stops in order in 6 s, no TSan report; without the fault, the overlay stress recreates the swap-chain ~283 times
> with no failure.

### Fixed: every settings file kept the version and the date of its FIRST write (2026-10-01, triad 15)

> Reading a settings file puts its header keys (`WrittenByEngineVersion`, `WrittenByApplicationVersion`, `WrittenAtDate`)
> into the root store like any value, and `Settings::writeFile()` wrote the header FIRST, then the body over it: a file
> written by engine 0.9.42 on 2026-07-26 still said so after every save by 0.9.82. The header is now written after the
> body. The store keeps the values READ, on purpose: `Core::resetSettingsIfOutdated()` compares them with the build at
> startup. The date uses `localtime_r()` / `localtime_s()`, checked (`localtime()` returned nullptr on failure, which was
> dereferenced, and shares a static buffer between threads).

### `Window.resize` is bounded by the device and the monitor (2026-10-01, triad 15)

> A 17000 pt request became a 34000 px framebuffer on macOS, which the swap-chain clamped to 16384, and the render targets
> exhausted the GPU memory (device lost). `Window::maximumWindowSize()` = the device `maxImageDimension2D` divided by the
> content scale, and, when windowed, the largest monitor work area: the console refuses anything larger and names the
> maximum. The reply gives the REQUESTED size (GLFW applies it asynchronously, the OS may clamp it): `getState()` reads the
> size applied.


### Not reproduced: the live-resize crash of July 2026 (re-checked 2026-11-24, its item closed)

Seen on 2026-07-03 with projet-alpha's `liminal` loaded: a live `Core.WindowService.resize(1920,1080)` segfaulted
during the post-process stack recreation, and a launch with the window settings at 1920x1080 gave storms of
"descriptor set #0 not bound", then `VK_ERROR_DEVICE_LOST`. The engine item
`resize-or-non-native-resolution-crash` kept it "to verify" until 2026-11-24 (engine `develop` 94632582, Linux,
RTX 3070 Ti, driver 620.70.06): on `liminal`, `global-illumination` and `water-world` (both lighting lanes
resident), a window-less instance launched at 1280 × 720 with the validation layer loaded, five live resizes each
— 960 × 540, 1920 × 1080, 640 × 360, 2560 × 1440, back to 1280 × 720, five seconds apart. `getState()` gives the
size asked and `screenshot()` an image of that size every time: 0 VUID, 0 `[Error]`, 0 `[Fatal]`, exit 0.

⚠️ What that does NOT cover: a real window (a resize that comes from the compositor, Wayland or X11), a launch from
window settings of another size, Windows, macOS, an Intel device (the Intel resize-storm hang of 2026-10-14, closed
as not reproducible on 2026-12-19: Vulkan doc 12, its History). A crash met there is a new finding, not this one.

### Fixed: GNOME dropped the Wayland connection during a long load — a silent close, a 60 s stall, a crash at exit (Sep 2026)

> **Symptom (owner, 2026-09-25, `terrain` with its 16 km forest):** "the engine fell over" — the window froze
> ~60 s after the scene loaded, the application closed by itself, sometimes with a segfault at exit. Validation ON
> or OFF (engine item `terrain-forest-stalls-without-validation`, opened 2026-09-23 for the OFF case only).

**The chain, every link measured.**
1. The act is loaded ON THE MAIN THREAD, before the main loop (`Stage::loadBuiltInScene()` from
   `Application::onCoreStarted()`): ~9 s during which nothing polls the window.
2. Meanwhile the render thread draws the loading screen in MAILBOX (VSync + triple buffering) — nothing throttles
   it: **129 838 presents** in that window (`WAYLAND_DEBUG=client`, `wl_surface.attach/commit` +
   `wp_linux_drm_syncobj_surface_v1` points), ~13 000 per second.
3. The compositor answers each commit with a `wl_buffer.release` (8 bytes). The NVIDIA WSI syncs explicitly and
   does not read the socket; the main thread does, when it polls — and it does not.
4. GNOME's send buffer to the client is 1 MiB: `gnome-shell: WL: Data too big for buffer (1048576 + 8 > 1048576)`
   then `WL: error in client communication (pid …)` — **in the journal for all four runs**
   (`journalctl --user -b | grep "WL:"`). The traced run survived by a hair: 129 838 × 8 = 1 038 704 bytes.
5. The client is disconnected: the swap-chain never gets an image back (`vkAcquireNextImageKHR` waits its 60 s),
   GLFW's `handleEvents()` finds `flushDisplay()` failing and turns the dead connection into a close request for
   every window **without any error message** (`wl_window.c`), and the teardown runs on a dead display.

**Fix (owner: "be responsive to Wayland natively"):** the render thread reads the connection every frame,
`Window::drainDisplayConnection()` (`Window.linux.cpp`, a no-op elsewhere and under X11): a private, always empty
event queue makes `wl_display_prepare_read_queue()` always succeed, a zero-timeout `poll()` reads only what is
waiting, and `wl_display_read_events()` files the events into their own queues in memory — GLFW's are dispatched
by the main thread at its next poll, the driver's by the driver. Nothing is dispatched on the render thread.
libwayland is resolved with `dlopen(RTLD_NOLOAD)` on the module GLFW loaded (the engine never links it).
After: 0 `WL:` line, no close request, a start in 9 s with the validation ON and OFF.

**Rules.**
- ⚠️⚠️ On Wayland, **a thread that stops reading the display for seconds while presents run is a disconnection**,
  whatever it is doing — the loading screen's frame rate sets the delay (1 MiB / 8 B = 131 072 presents).
- ⚠️ A window that closes by itself: read `Core`'s stop trace first (`Stop requested by the window system (close
  request)` / `by the Escape key` / `by the console` / `the graphics renderer is no longer usable`, 2026-09-25), then
  the compositor's journal. A GLFW "close request" can be a dead connection.
- The ping: a main thread busy for the whole load answered the compositor's `xdg_wm_base.ping` late, and GNOME offered
  to kill the application after 5 s on every interaction (mutter's `check-alive-timeout`). Fixed downstream on
  2026-11-13: projet-alpha builds its act on a worker while the main thread waits in `Window::waitEvents()`, THE
  wait of the main loop (projet-alpha `docs/caution-points.md` § Core Application).

### Ray tracing: one sub-service, one frame value, one effect family — nothing of a frame is kept in the renderer (2026-11-15)

> The renderer used to keep a frame's ray-tracing state in members (`m_currentTLAS`, the RT descriptor set, a light
> count), set in the MIDDLE of a frame and read by anybody — the occupant selection at the START of the next frame
> read a structure the previous scene had destroyed (`heap-use-after-free`, ThreadSanitizer, one run in three). The
> owner refused a fix of the pointer: the ray tracing is now one system on the base's moulds (scenes doc 14 § *The
> session, the frame, the effect family*): `Graphics::RayTracing`, a `ServiceInterface` sub-service of the renderer
> whose `usable()` is "the session can trace"; `RayTracingFrame`, what ONE frame binds and hands to the chain in its
> frame context; `AbstractRayTracedEffect`, the family level of the four traced effects; ONE gate,
> `PostProcessStack::canOccupantRun()`.
> ⚠️ A new traced effect derives from the family and never tests `context.rayTracing`; nothing stores a pointer to an
> object a scene owns across frames; an object that belongs to a family is created, released and asked through that
> family's owner — never a pointer of its own in the renderer.

### The frame's view: an effect holds neither a state index nor a render target (2026-11-15)

> The renderer kept a COPY of the scene's read-state index (`m_currentReadStateIndex`), written in the MIDDLE of the
> frame and read back by 16 files. Whatever ran before that line read the previous frame's: the clouds' shadow map was
> marched on the clouds of a slot the frame had handed back (`Scene::recordCloudShadowMap()`), and the direct path
> without post-processing archived an older slot. The copy is gone: `Graphics::FrameView` reads the main target's view
> matrices at the slot the scene latched (`Scene::beginRenderFrame()`), the renderer makes one from the scene wherever
> a frame needs it (`Renderer::frameView()`), and the chain hands it to the effects in `FrameContext::frameView`
> (scenes doc 12 § *View Matrix State Index — Critical Trap*).
> ⚠️ A new effect reads the camera through `context.frameView` — never `mainRenderTarget()->viewMatrices()`, never an
> index-less overload (it reads the LOGIC state). ⚠️ A state the renderer copies from the scene has a write time, and
> everything before it reads the old one: do not add one — ask the scene, or pass a value made from it.

### A LoadFinished handler runs on the loading thread: it records, the logic thread acts (2026-11-15)

> `Resources::ResourceTrait` emits `LoadFinished` on the pool worker that completed the last dependency, and the
> observers run there. A scene component's handler does ONE thing: `Component::Abstract::recordResourceLoaded()`. Its
> `processLogics()` acts on it (`settleLoadedResource()` → its `onResourceLoaded()`), refreshes what it derives and
> notifies its entity, which derives its properties once after its component dispatch. ⚠️ A scene NOT enabled yet has
> no cycle: its builder calls `Scene::settleLoadedContent()` before reading an extent (the model viewer waited 5 s for
> nothing at every opening, 2026-11-17). A constructor computes first and subscribes LAST; nothing
> of a renderable (bounding volumes, scale, flags, layers, materials) is read before `isReadyForInstantiation()`. Scenes doc 12 § *A
> resource's load reaches a scene object on the logic thread* — ThreadSanitizer reported 3 to 7 races per run before.
> ⚠️ The same applies to an application callback a loader calls: `LoaderOptions::onMeshLoaded` receives resources whose
> creation functions still run on pool tasks (scenes doc 19): it reads identities, a declarative option configures.
> **2026-11-16**: the last two handlers follow it. A light's colour projection registered from the loading thread
> could stamp a render-state slot with the new generation and the old block: the picture changed from one launch to
> the next (102 to 108 nits metered over four launches of one scene, 104.0 to 105.2 after) — the light family now has
> ONE logic cycle, `AbstractLightEmitter::processLogics()` (final) with the hook `onProcessLightLogics()`. A sound
> emitter's awaited play starts in `processLogics()`; `stop()` and `clear()` cancel it.
> **2026-12-23**: the layers. Since 2026-12-17 an entity asked its mesh for the first layer's material as soon as it was
> linked, while a pool worker was adding that layer to a `std::vector`: a read of freed memory was possible, rare, at the
> load of a scene. ThreadSanitizer: 8 runs of 12 before, 0 of 12 after. Three readers tested nothing (scenes doc 12, rule 5).

### TSan on a machine whose display GPU runs the NVIDIA driver (2026-11-13)

> A ThreadSanitizer build of projet-alpha died at device creation on the NVIDIA driver 595.99.02 (`ThreadSanitizer:
> DEADLYSIGNAL`, a SEGV in a driver thread, then "nested bug in the same thread, aborting"), 133 s after launch, before
> the engine started: the driver is uninstrumented and its threads do not survive the runtime. Force a Mesa device in
> a settings COPY (`Core/Video/VulkanDevice/ForceGPU`, `--settings-filepath`): the AMD iGPU (RADV) on a hybrid laptop,
> `llvmpipe` anywhere. The run then starts in ~140 s and `Core.shutdown()` works; TSan's exit code is 66 whenever it
> reported something, the engine's own code is the journal's "User exit code". The reports of uninstrumented libraries
> (glycin, glib: ~127 on `default`) are noise to filter. The engine's own — five reports in that run, six members in
> all with the llvmpipe runs of 2026-11-15: plain state shared by the logic and rendering threads under the SHARED scene
> access — were fixed on 2026-11-15: scenes doc 12 § *Plain state shared by the logic and rendering threads* (the
> protocol of each, and how to choose one for a new datum).
> ⚠️ A ray-traced scene kills llvmpipe within seconds unless the two traced effects that fetch the hit triangle are
> disabled in the settings copy (the next section: a driver limit, and the two keys). A run that still ends on
> `SEGV … libvulkan_lvp.so` is readable — TSan writes its reports before the device dies — count the reports, do not
> trust its exit.
>
> **The recipe** (2026-11-15): `cmake -S . -B .claude-build-tsan -DCMAKE_BUILD_TYPE=Debug -DEMERAUDE_ENABLE_TSAN=On -G
> Ninja` (8 min on 8 cores), then `TSAN_OPTIONS="halt_on_error=0 detect_deadlocks=1 second_deadlock_stack=1
> log_path=<scratch>/tsan-report suppressions=tsan_suppressions.txt" ./projet-alpha --load-demo default --disable-cef
> --disable-settings-autosave --enable-log=<scratch>/journal.log --enable-remote-console=7780 --set-vk-layers=
> --settings-filepath=<copy>`.
> - **Which Mesa device**: `llvmpipe` works on any machine — `default` starts in 6 s with the window reduced to
>   960 × 540 in the same settings copy, and the suppression file the build copies beside the binary covers the driver
>   (`race:libLLVM*`, `race:libgallium*`); software rendering under TSan is slow, the main thread still answers. NOT
>   the Intel iGPU of a machine whose compositor runs on the NVIDIA GPU: the compositor refuses its buffers at the first
>   present and the instance loses its display (item `igpu-presentation-under-nvidia-wayland`).
> - **CEF does not start under TSan** (`free(): invalid size`, SIGABRT at the first browser subprocess): every run
>   takes `--disable-cef`, and what only a web screen triggers is out of its reach.
> - **What is not ours**: the reports whose stacks sit in uninstrumented libraries (glycin, glib, gio, pango, fontconfig,
>   pulse), and on llvmpipe ONE report per run inside OpenAL Soft: its playback thread (`ALSoftP1`) reads a buffer its
>   own allocator created on the main thread under `Audio::Manager::onInitialize()` — the allocation is the report's
>   "previous write". Suppressed since 2026-11-15 (owner decision; a tool configuration, not a silenced finding):
>   `race:^al::allocator<` in `resources/tsan_suppressions.txt`. ⚠️ OpenAL Soft is a static library INSIDE libEmeraude:
>   a module pattern (`libopenal*`) matches nothing, and a thread or `libpipewire*` pattern would also hide the engine's
>   own `TrackMixer` event callback, which runs on an OpenAL thread. Anchor on the third-party FUNCTION (`^` = the start
>   of the name; a pattern without it is a substring). With it the console scenario on `default` ends with 0 report and
>   exit code 0 (2 runs).
> - A large scene is slow to start (`terrain`: four minutes on llvmpipe, seven on RADV); a scenario that changes the
>   active scene through the console finds what a single load does not.

### The software device (llvmpipe, Mesa 25.0.7) gives a ray-query hit the identity of another instance — a driver limit (2026-11-16)

> **2026-12-24: STILL THERE with Mesa 26** (a first note of that day said "not seen", after one run per scene). With 256-bit vectors
> and every traced effect ON, `sponza` dies by SIGSEGV on 26.3.3 (2 of 2) and on 26.2.8 (1 of 1); under gdb the fault is the same:
> a `vpgatherqd` in a `llvmpipe-N` thread. `animation-debug` on 26.3.3 died in 2 runs of 15 (SIGSEGV, place not captured). Keep the
> recipe below. Run `docs/rundb/2026-12-24-multi-llvmpipe-shutdown-waits-for-the-frame.md`.
> ⚠️ A device of 4 lanes on Mesa 25.1 to 26.2 never traces at all: next section.
>
> ⚠️ **A shutdown that takes 30 s there is not a hang.** `vkQueueSubmit()` of llvmpipe blocks until the batch that signals the
> binary semaphore it waits for has been EXECUTED. The rendering thread therefore stays in `SwapChain::present()`, inside the
> scene's shared access, for the whole frame, and `Scenes::Manager::disableActiveScene()` waits for that frame: up to 36 s for a
> ray-traced one. Wait minutes, not seconds, before killing such a run, and look at the CPU time of the `llvmpipe-N` threads. The
> screen-space lane stopped in 0.5 s, and so did the RTX 3070 Ti.
>
> **Symptom.** A ray-traced scene on the Mesa software device (`llvmpipe (LLVM 19.1.7, 256 bits)`, Mesa 25.0.7,
> `libvulkan_lvp.so`) dies by SIGSEGV within seconds, in a `llvmpipe-N` rasterizer thread, inside the driver's generated
> shader code (a `vpgatherqd`, no symbol), 0 VUID before it. After the start line: `animation-debug` 0.8 s,
> `global-illumination` 1.0 s, `light-and-shadow-debug` 2.3 s, `game-logic` 8 s, `terrain` 15 s; `default` survives.
> Release, Debug, ThreadSanitizer and AddressSanitizer builds alike. It was first read as a skinning defect: the first
> four launches were skinned scenes.
>
> **What dies.** Only the two traced effects that FETCH THE HIT TRIANGLE — the indirect diffuse (`RTGI`) and the
> reflections (`RTR`). They turn a hit's (instance custom index, primitive index) into a row of the mesh table and three
> indices of that row's index buffer (`getMeshAccessor()`). The traced ambient occlusion, the contact shadows and the
> irradiance probes — which never read an index buffer through a hit — survive.
>
> **Measured** (`global-illumination`, the indirect diffuse alone, Debug under gdb). A temporary shader trap — a
> triangle whose three indices fall outside its row's index buffer faults at an address that encodes the hit — named,
> in four launches: custom index 2 with primitive 55, 13 with 72, 2 with 71, and 2 with 71 at a world height of
> 0.00 m. The rows named are 12-triangle boxes; the floor is the only 128-triangle mesh and the only surface at
> height 0: **the hit is on the floor and carries the identity of a wall.** The instance id the driver returns equals
> the custom index (one instance node gives both); the primitive index and the hit distance are the floor's.
> The same with the skinned instances kept out of the acceleration structure (so not the per-frame refit); with the
> floor kept out — every mesh left has 12 triangles — no fault in 300 s.
>
> **Why it is not ours.** The mesh table, printed at each change, is one table from the first frame to the fault
> (44 rows, `instanceCustomIndex` = the row). On the hardware device the same trap ran 300 s without firing, and the
> GPU-assisted validation reports no out-of-bounds access from the traced effects. An AddressSanitizer build on
> llvmpipe reports nothing of the engine before the fault (256-bit and 128-bit vectors).
> ⚠️ NOT located inside the driver. Its ray-query lowering (Mesa 25.0.7, `lvp_nir_lower_ray_queries.c`,
> `lvp_nir_ray_tracing.c`) copies the candidate's instance address when a hit is committed — right as written. The
> suspicion, unproven: the 64-bit instance address under the lane masks of the vectorized code (the 32-bit fields are
> right). One observation is left unexplained: glibc's `malloc(): invalid next size`, once, in a Debug run with 128-bit
> vectors (`LP_NATIVE_VECTOR_WIDTH=128`) during the scene's load — not seen again under AddressSanitizer. valgrind does
> not reach the first traced frame in 45 minutes.
> ⚠️ `LP_NATIVE_VECTOR_WIDTH` changes the device's NAME ("…, 128 bits"): a `ForceGPU` written for 256 bits then
> matches nothing and the run silently takes the hardware device — read the device line of the log.
>
> **On a hardware device** the same wrong identity would be a wrong normal or texture coordinate for one sample, never
> a fault; none was observed.
>
> **The recipe for a sanitizer run on the software device** (owner decision, 2026-11-16: a driver limit — no bounds
> check per hit in the shaders). In the settings COPY: `Core/Graphics/PostProcessing/IndirectDiffuse/Enabled = false`
> and `Core/Graphics/PostProcessing/Reflections/Enabled = false`. The ray-traced lane stays selected — the acceleration
> structures, the skinned refit, the traced ambient occlusion and contact shadows, the probes all run — and the five
> scenes above run and shut down cleanly (Release, 20 to 75 s each, exit 0). Under ThreadSanitizer (Debug, a console
> shutdown, engine 82c7efe0): `global-illumination`, `animation-debug` and `terrain` — its release included — 0 report
> and exit 0; `light-and-shadow-debug` and `game-logic` reach a clean engine exit and report states shared by the logic
> and rendering threads (fixed the same day: scenes doc 12), which is what the sanitizer is for.
> ⚠️ A scene whose acceleration structure holds ALPHA-TESTED or BLENDED instances needs a THIRD key,
> `Core/Graphics/PostProcessing/AmbientOcclusion/Enabled = false`: a candidate hit has its triangle fetched for the
> alpha test (`rtCandidateIsSolid()`), by the traced ambient occlusion too. Measured on `sponza` (Release): dead 8.3 s
> after the start line with the two keys, alive 40 s and a clean shutdown with the three (the contact shadows still
> traced). The sweep of the testbed's 40 scenes under ThreadSanitizer with the two keys (2026-11-16): 39 run and reach
> a clean engine exit, `sponza` dies.
> What only those effects execute stays out of a sanitizer's reach on a machine whose hardware driver does not
> survive the sanitizer.

### The software device (llvmpipe, Mesa 25.1 to 26.2) writes out of bounds when it builds an acceleration structure with 4 lanes — ray tracing is turned off there (2026-12-24)

> **Symptom.** On Linux arm64 the engine died of a SIGSEGV a few seconds after its start on `llvmpipe (LLVM 19.1.7, 128 bits)`
> (Mesa 26.2.8), in the driver's generated code, on the store of one float; 0 VUID before it; last line `The resource 'OverlayQuad'
> (IndexedVertexResource) has no more dependency to wait for loading !`. Seen first on a Raspberry Pi 5, whose own GPU the engine refuses
> (`The physical device 'V3D 7.1.10.2' is missing 'descriptorIndexing' feature !`; it also leaves 26 of the 55 Vulkan 1.0 features
> unadvertised), so that llvmpipe is the only device left.
>
> **Mechanism: Mesa, not the engine.** The driver sorts the leaves of an acceleration structure with a radix sort compiled for 8 lanes
> (`lvp_radix_sort_config`, `subgroup_size_log2 = 3`, in `lvp_acceleration_structure.c`), whatever the device has: 8 with 256-bit vectors
> (AVX2), 4 with 128-bit ones (every arm64 processor). With 4, the scatter pass writes at wrong addresses. In Mesa 25.1.0-rc1 to 26.2.8;
> absent from 25.0.7; Mesa 26.3.0 replaced that sort. No upstream report is needed.
>
> **Proof** (run `docs/rundb/2026-12-24-multi-llvmpipe-acceleration-structure-sort.md`): a standalone Vulkan program — one acceleration
> structure, not a line of the engine — crashes 40 times of 40 on the Raspberry Pi and 49 of 50 on x86_64 forced to 128 bits; on x86_64,
> the same Mesa with the three values set from the real width never does (50 runs), nor does 26.3.3 (50 runs).
>
> **The engine's answer** (owner, 2026-12-24): `Vulkan::PhysicalDevice::hasBrokenAccelerationStructureBuild()` — the llvmpipe driver id, a
> subgroup size other than 8, a driver version in [25.1.0, 26.3.0[ — makes `supportsRayTracing()` answer false. The ray-tracing extensions are
> not requested, the session takes the screen-space lane, even with `LightingLane = RayTracing`, and one warning says why. Every other
> device and every other Mesa keeps its ray tracing: the sanitizer runs on a 256-bit llvmpipe still cover the traced code.
> Unreal Engine skips the software devices when it chooses by itself (a reply on its forum, not checked further); whether this engine
> should is a separate decision.
> Validated on the Raspberry Pi 5 (SIGSEGV before, 4 runs of 60 s with exit 0 after, 0 VUID) and on x86_64 (run
> `docs/rundb/2026-12-24-multi-llvmpipe-ray-tracing-guard-validation.md`).
>
> **To reproduce an arm64 llvmpipe on x86_64**: `VK_DRIVER_FILES=<lvp_icd.json>` + `LP_NATIVE_VECTOR_WIDTH=128`. ⚠️ Also set
> `LP_NUM_THREADS=2`: with 32 rasterizer threads the defective build passes now and then, and one launch proves nothing.
> ⚠️ Not `LP_NATIVE_VECTOR_WIDTH=512`: on a processor without AVX-512 the engine dies within a second on 26.2.8, ray tracing off included (not
> analysed). The driver never takes more than 256 bits by itself (`lp_bld_init_common.c`), so no user meets it.

### The software device (llvmpipe) draws a line along the edges of a cubemap read with anisotropic filtering — a driver defect, nothing to change here (2026-12-24)

> **Symptom.** On llvmpipe, a line one pixel wide where two faces of the sky's cube meet: with the 85° field of view of `default` at
> 1280 x 720 and the camera along -Z, columns 247 and 1032, brighter or darker than its surroundings according to the picture. Also a row of
> bright dots near a corner of the cube. Seen first on a Raspberry Pi 5. A hardware device (RTX 3070 Ti) does not have it.
>
> **Mechanism: Mesa, not the engine.** `lp_build_sample_aniso()` (`lp_bld_sample_soa.c`) spaces its samples by the difference between the
> face coordinates of neighbouring pixels, taken AFTER each pixel was projected on its own face. Across an edge those coordinates belong to
> two faces: the difference is almost a whole face, and the pixel reads colours far away from its place. In 26.2.8, 26.3.3 and the `main`
> branch of 2026-12-24 (read, not run), the number of samples and the level of detail are right: they come from the derivatives
> `lp_build_cube_lookup()` computes for each face. In 25.0.7 the number of samples comes from the wrong difference too: the line is wider.
>
> **Proof** (run `docs/rundb/2026-12-24-multi-llvmpipe-anisotropic-cube-edge.md`): the line goes away with the anisotropy off, and with a Mesa
> 26.3.3 whose samples use the derivatives of the face (the patch is in the run file). Not reported upstream.
>
> **What to do**: for a clean picture on llvmpipe, `Core/Graphics/Texture/AnisotropyLevels` = 1 in a settings copy. ⚠️ Without it, never
> take a line on the edges of a cube there for a defect of the cubemap, of its conversion from a panorama, or of the engine.
> Not checked: AMD, Intel and Apple devices.

### Fixed: a buffer-less commit of the window surface from the main thread raced the driver's present — Wayland explicit sync (2026-11-13)

> **Symptom (owner, Ubuntu 26.04, GNOME 50.1 / mutter 50.1, NVIDIA 595.99.02 beside an AMD iGPU, libdecor 0.2.5 GTK
> plugin):** hovering the window's close button killed the application at once, every time: `[Wayland] libwayland:
> wp_linux_drm_syncobj_surface_v1#82: error 3: Release or Acquire point set but no buffer attached`, then the clean stop
> with exit code 96. The same error had been intermittent for months (engine item `wayland-surface-lost-protocol-error`:
> 1 run in 8, 2 demos in 37, 13 production machines) and never attributed.

**The chain, read in the protocol trace (`tools/wayland-protocol-trace.py`, libwayland 1.24 tags each request with its
event queue, which names the thread).** One frame, times in ms:

```
1035700.814            -> wp_linux_drm_syncobj_surface_v1#82.set_acquire_point(...)   NVIDIA WSI, inside vkQueuePresentKHR (rendering thread)
1035700.821            -> wp_linux_drm_syncobj_surface_v1#82.set_release_point(...)
1035700.832 {Default}  -> wl_surface#46.attach(wl_buffer#111)   libdecor-gtk redraws the title bar (a 1280x37 shm buffer)
1035700.851 {Default}  -> wl_surface#36.commit()                 libdecor_frame_toplevel_commit → GLFW libdecorFrameHandleCommit: NO buffer
1035700.859            -> wl_surface#36.attach(wl_buffer#93)     the driver's own attach, 8 µs too late
1035700.867            -> wl_surface#36.commit()
1035700.958 {Display}  wl_display#1.error(wp_linux_drm_syncobj_surface_v1#82, 3, "Release or Acquire point set but no buffer attached")
```

1. The presentation engine (the driver's WSI, inside `vkQueuePresentKHR()` on the rendering thread) sets the surface's
   two explicit-synchronization points, then attaches the buffer, damages and commits: five requests, 20 to 45 µs from
   the first point to the attach. libwayland serializes each request, never the sequence.
2. libdecor-gtk redraws the title bar and commits the toplevel surface on EVERY pointer motion over the header
   (`pointer_motion` → `draw_title_bar` → `libdecor_frame_toplevel_commit`; 17 call sites in the plugin, enter, leave,
   press, title and output changes among them). The toplevel commit is the client's callback: GLFW's
   `libdecorFrameHandleCommit()` → `wl_surface_commit(window->wl.surface)` with no buffer, on the main thread inside
   `glfwPollEvents()`. GLFW commits the same surface on its own on a configure, a show, a hide.
3. A main-thread commit landing between the points and the attach reaches mutter with points set and no buffer:
   `WP_LINUX_DRM_SYNCOBJ_SURFACE_V1_ERROR_NO_BUFFER` (the points live in the surface's pending state, validated at every
   commit: `meta_wayland_surface_explicit_sync_validate`), the connection is killed, every Wayland object with it.
4. At ~240 presents per second (MAILBOX) the surface is armed ~1 % of the time; the hover is "instant" because the
   pointer sends hundreds of motion events per second over the header, each one a commit. The intermittent losses
   "during desktop activity" are the configure commits buying the same lottery ticket.

Nobody is wrong alone: mutter follows the protocol, the driver sends its requests in order, GLFW and libdecor know
nothing of a presenting thread. The defect is the multi-threaded client: the SAME shape as Collabora's Zink / Firefox
race (2025-10-27, Mesa's present thread vs the browser's main thread) and Godot #93669 ("misuse of the protocol by
clients like us"). Only the engine knows both threads.

**Fix (owner decision 2026-11-13: a lock owned by `Window`, no GLFW patch).** `Window::lockNativeSurface()`, a
recursive mutex that owns nothing outside Wayland:
- the rendering thread holds it around `vkQueuePresentKHR()` (`Renderer::renderFrame()`) and the swap-chain creation
  and recreation (their protocol work on the surface);
- the main thread holds it around every GLFW dispatch (`Window::pumpEvents()`) and every
  Window method that commits (title, size, show, hide, iconify, restore, maximize, focus, monitor) — around GLFW's and
  libdecor's own work ONLY: since 2026-11-14 a GLFW callback records its event and the handlers run after the release
  (next section; the first version served them under the lock and hung on the close button);
- recursive, kept as such: since 2026-11-14 no handler runs under it, so nothing re-enters it any more (the force-quit
  dialog of `Core::stop()` used to pump the window again from inside the dispatch);
- `Window::waitEvents(timeout)` is THE wait of the main loop (`Input::Manager::waitSystemEvents()`) and of any
  main-thread wait that must keep the window alive: on Wayland it pumps under the lock, registers as a reader of the
  connection (`wl_display_prepare_read`, retried after a pump while the default queue holds events, bounded), `poll()`s
  the display WITHOUT the lock, `wl_display_read_events` / `cancel_read`, then pumps under the lock. The rendering
  thread's reader (`drainDisplayConnection()`) follows the same reader protocol as before. GLFW's own timers (key
  repeat, cursor animation) are not in that `poll()`: served at the next pass, at most the timeout away, so an indefinite
  wait is bounded to `WaylandIndefiniteWaitMilliseconds` (10 ms) on Wayland. Elsewhere `waitEvents()` is GLFW's wait.
- The libwayland entry points are resolved once by `initializeNativeWindow()` on the main thread, before the logic and
  rendering threads exist (they were resolved lazily on the rendering thread).

**Measured (2026-11-13, the same machine, `default`, validation layer ON):** before, 2 runs / 2 lost the connection
within seconds of the pointer reaching the close button; after, the owner hovered the close button and moved over the
title bar for more than a minute: alive, 0 `libwayland:` line, 0 `VUID-`, 0 `WL: error` in gnome-shell's journal,
clean `Core.shutdown()`.

**Rules.**
- ⚠️ On Wayland, **two threads never send requests to the same `wl_surface` without the lock**: a new present path, a new
  GLFW call that may commit (anything that changes the surface's state) goes under `lockNativeSurface()`; never a
  `glfwWaitEvents*()` under it (the wait would stall the presents), always `Window::waitEvents()`.
- A libwayland ≥ 1.23 trace names the committer: `{Default Queue}` is GLFW / libdecor on the main thread, an untagged
  request is the driver's (unnamed queue). `tools/wayland-protocol-trace.py --analyse` prints it for the judged commit.
- The first capture was lost to the tool's `@` regexes (libwayland now writes `wl_surface#36`): a capture tool is
  checked against the library's current output before a measurement is trusted, and a "clean" run with a dead client
  in the journal is a tool defect, not a result.

### Fixed: the close button hung the application on Wayland — a handler served under the native-surface lock (2026-11-14)

> **Symptom (owner, Debian 13, GNOME on Wayland, RTX 3070 Ti / NVIDIA 620.70.06, `terrain`, Debug, validation layer ON,
> the day after the lock above):** a click on the window's close button froze the application for good. The journal
> ends on `Removing the act 'terrain' ...`; no exit; SIGTERM ignored (the main loop turns it into a stop, and the main
> loop was the blocked thread). 1 run / 1. `Core.shutdown()` from the console stopped the same build in 3.7 s.

**The cycle, read in the hung process** (`gdb -p <pid>`, `thread apply all bt`):

| Thread | Holds | Waits for |
|---|---|---|
| main | the native-surface lock, taken by `Window::pumpEvents()` around `glfwPollEvents()` | the scene access, EXCLUSIVE: `libdecorFrameHandleClose` → `Window::windowCloseCallback()` → `notify(OSRequestsToTerminate)` → `Core::stop()` → the application's `onBeforeCoreStop()` → `Scenes::Manager::disableActiveScene()` |
| rendering | the scene access, SHARED (`withSharedActiveScene()`) | the native-surface lock, before `vkQueuePresentKHR()` (`Renderer::renderFrame()`) |
| logic | nothing | the announced writer (`waitForAnnouncedExclusiveAccesses()`) |

Read beside the stacks: the owner of `m_nativeSurfaceAccess` was the main thread's LWP, and the scene's
`pthread_rwlock_t` held `__readers = 10` (one reader, the writer-waiting bit) with `__cur_writer = 0`.

**Cause.** The lock above was taken around every GLFW dispatch, hence around every GLFW CALLBACK and around everything
a callback notifies: an observer or a listener that waits for the rendering thread there never returns. The close
request was the measured case. A key or a dropped file that loads a scene had the same shape, and so had
`Window::resize()`: on Wayland `glfwSetWindowSize()` calls the framebuffer-size callback back synchronously, under the
lock the method took. The console's stop was spared because it does not run inside the dispatch. Never in a release
(the lock landed after 1.3.0).

**Fix (owner decisions 2026-11-14: deliver after the dispatch; only where the lock is owned; typed events; one ordered
queue owned by the window; the next pump is the single delivery point).**
- On Wayland (`Window::isDeliveryDeferred()`) a GLFW callback only RECORDS. The window's callbacks push a
  `RecordedNotification` (`Window::raiseNotification()`); the input manager's push an `Input::Event`
  (`src/Input/Events.hpp`, through `Input::Manager::raise()` → `Window::recordInputEvent()`): plain values read IN the
  callback, so a click keeps the cursor position it had. One `std::vector`, its storage kept from one pump to the next:
  no allocation in steady state, pointer motion included.
- `Window::pumpEvents()` releases the lock, THEN `deliverRecordedEvents()` serves the observers (`notify()`) and the
  input manager (`Input::Manager::deliverEvent()`) in the order of the callbacks. A handler may pump again (the
  force-quit dialog of `Core::stop()`, an act built while the main thread pumps): the delivery goes on from the same
  queue. A side effect: such a nested pump no longer re-enters `glfwPollEvents()` from one of GLFW's own callbacks.
- An event recorded by a `Window` method that commits (`resize()`, `show()`, …) is delivered by the NEXT pump, at most
  ~10 ms away in the main loop — as on X11, where those notifications come through the event loop anyway. The window's
  STATE (`m_state`, the published framebuffer size) is still written in the callback itself.
- Elsewhere (X11, Windows, macOS, a window-less run) the lock owns nothing and a callback delivers at once, as before.
- Dropped files: the paths are copied in the callback (one set per event, kept by the manager) and checked / converted
  at the delivery — no file-system work under the lock.

**Measured (2026-11-14, the same machine, `terrain`, Debug, validation layer ON and proven loaded):** before, close
button: hung 1 / 1; after, close button: `Stop requested by the window system`, the act removed, `Core level
terminated`, exit 0, 0 `VUID-`, 0 VMA assertion, 0 `libwayland:` line. The console's stop: clean before and after.
On the final binary the owner dropped a file on the window first (a non-ASCII path, delivered: `Path dropped : …`),
then closed with the button: the same clean exit.

**The tool's reading (ThreadSanitizer, GCC 14.2).** A control program of the same shape — a recursive mutex and a
shared mutex taken in both orders by two threads, one after the other — reports `lock-order-inversion (potential
deadlock)` with the old order and nothing with the new one: the detector does see this shape, read side included.
Two engine runs (Debug + TSan, projet-alpha `default`, `--disable-cef`, the `llvmpipe` device forced — the NVIDIA
driver dies under TSan and the Intel iGPU cannot present to this compositor): the start, the act's build, 9 minutes of
rendering and a console stop; then a start and the window's CLOSE BUTTON (`Stop requested by the window system`, the
act removed, `Core level terminated`, exit code 0). Both: 0 lock-order inversion, 0 report naming `Window` or
`Input::Manager` (the 13 and 9 data races they did report are the logic / rendering family already filed and three
new items).

**Rules.**
- ⚠️ **On the main thread NOTHING runs under the native-surface lock but GLFW, libdecor and the record of an event**: no
  `notify()`, no listener, no file-system work. A lock taken around a dispatch is taken around every handler the
  dispatch reaches, and the rendering thread takes this one while it holds the scene access. It is the general rule
  (never emit while holding a mutex a handler may take) applied to a lock that looked local to the window.
- A new GLFW callback raises its event through `Window::raiseNotification()` or `Input::Manager::raise()`, never
  through `notify()` or a listener call.
- A stop from the console proves nothing about the close button: they reach `Core::stop()` from different places of
  the main loop. A teardown is checked through BOTH.
- Reading a hung instance: `gdb -q -batch -iex "set debuginfod enabled off" -p <pid> -ex "thread apply all bt"`
  **from the binary's directory** (the engine library and CEF are loaded by relative path: from elsewhere every engine
  frame reads `??`). `print this->m_nativeSurfaceAccess._M_mutex.__data.__owner` in the waiter's frame names the
  holder's LWP. A hung instance ignores SIGTERM: kill it by PID once the stacks are saved.
- **Peers (2026-11-14, engine `6ddb6f09`):** macOS (Apple M6, MoltenVK; Release and Debug, 0 warning with
  `-Wdocumentation -Werror`) and Windows (MSVC 14.44, /W4 /WX, Release and Debug, 0 warning) compile the non-const
  `pumpEvents()` / `waitEvents()` and the callbacks' records; `default` and `terrain` run with the validation layer
  loaded, exit 0, 0 `VUID-`, 0 `[Error]`. Off Wayland the delivery is immediate, as before. The close button and real
  keyboard / mouse input were not exercised there (nobody at those screens).

### Fixed: a dead Wayland display kept the main thread inside libdecor's reader loop (2026-11-14)

> **Symptom (2026-10-12 to 2026-11-14, every machine):** after a compositor protocol error the window was dead AND the
> application could no longer be driven or stopped: the console accepted `Core.shutdown()` and never ran it, a caught
> SIGTERM was never served, the main thread spun at 100 %. Test instances had to be killed; the gate ran them on X11.

**Mechanism (gdb, four samples).** On a display in error libwayland dispatches nothing more: `wl_display_dispatch_*`
returns -1 and leaves the queued events where they are. GLFW's `handleEvents()` starts with `libdecor_dispatch()`
(`wl_window.c:1400`), whose GTK plugin loops "prepare the read, else dispatch what is pending" on its own queue
(libdecor 0.2.2 and 0.2.5) — with one event left in that queue the loop never ends; GLFW's own loop has the same shape.
The main thread never came back from `glfwPollEvents()`, which it runs under the native-surface lock: the rendering
thread then waited for that lock too (`Renderer::recreateRenderingSubSystem()`).

**Fix (engine, no GLFW patch).** `Window::refuseDispatchOnLostDisplay()`: `pumpEvents()` and `waitEvents()` ask
`wl_display_get_error()` BEFORE each dispatch; on a dead connection GLFW is not called again, `OSLostDisplayConnection`
is raised once (`Core::stopOnDisplayLoss()`, exit code 96), and the wait becomes a plain sleep of its timeout — the
socket of a dead display is "ready" for ever, a `poll()` on it would spin. The main loop keeps its pace and serves the
console and the stop.

**Measured (Debian 13, mutter 48.7, the Intel iGPU forced: the NVIDIA-driven compositor refuses its first buffer, a
protocol error at every launch).** Before: the instance spun until killed (1 / 1 under `WAYLAND_DEBUG=1`). After, 3 / 3:
the error READ during an act's build, the connection reset during a build, the error read in the main loop with no
scene — each stops by itself in about 8 s, `Core level terminated`, exit code 96.

**Second lot, same day — an error that was READ is not SET.** `wl_display.error` is an event of the display's own
queue: a reader files it there, and the error is only SET when some queue is next dispatched. The engine has two
readers that never dispatch (`Window::waitEvents()`, the rendering thread's `drainDisplayConnection()`): after their
read `wl_display_get_error()` still answered 0, the test above let GLFW in, and the first dispatch was libdecor's,
inside its reader loop. **Control program** (libwayland-client 1.23.1, mutter 48.7; it provokes
`wl_surface.invalid_scale` on a surface of its own and reads the answer on a private queue, without dispatching):
after the read, `wl_display_get_error()` = 0; the loop "prepare the read, else dispatch what is pending" on a queue
holding one event then ran its cap of 1 000 000 iterations, each dispatch returning -1, the event never dispatched;
with the display's events dispatched first through an empty queue, the error reads 71 (`EPROTO`) before the loop.

- **Engine:** `Window::isDisplayConnectionLost()` first dispatches the always empty reader queue
  (`wl_display_dispatch_queue_pending()`): that dispatches the display's own events and nothing else. The close
  callback raises `OSLostDisplayConnection` once too (`m_displayConnectionLost`).
- **GLFW fork, third patch** (owner decision 2026-11-14, `docs/glfw-fork.md` § 1c): `handleEvents()` leaves — a close
  request for every window, what its failed flush already did — when the display is in error at the top of an
  iteration, and when `wl_display_dispatch_pending()` fails inside its own reader loop. It covers the error GLFW reads
  itself, between the engine's test and GLFW's own poll.
- **Measured:** 6 / 6 provoked losses (4 during `default`, 2 on the main menu) stop by themselves with exit code 96, in
  7.5 to 12 s (Debug); a normal run after the patch: 0 `VUID-`, exit 0. ⚠️ The binary with the first lot ALONE also
  stopped 6 / 6 (and 3 / 3 before): the application never showed this second shape here. It is proven by the control
  program, not by a hang of the application.
- ⚠️ **Still not covered, and only libdecor can cover it:** the error set by ANOTHER thread while the main thread is
  inside libdecor's own loop with events in its queue (`libdecor_plugin_gtk_dispatch()`, 0.2.2 and 0.2.5), that is
  between the engine's test and the end of that loop. A bounded loop there is an upstream matter, not reported (owner
  decision 2026-11-14).
- The test costs two libwayland calls per pump (a mutex, two empty lists).

### The renderer's sampler cache is shared by the loading threads and the rendering thread (2026-11-14)

> `Renderer::getSampler()` did its `find()` and its `emplace()` on `m_samplers` with no lock, under a class comment that
> said the caches were "written during initialization only". ThreadSanitizer (projet-alpha `default`, `llvmpipe`) caught
> the rendering thread looking a sampler up (`PostProcessStack::syncCameraEffects()` → `VeilingGlare::create()`) while a
> resource-pool worker inserted one (`AnimatedTexture2D::createTexture()` in `onDependenciesLoaded()`): a rehash under a
> reader is a crash or a sampler for the wrong key. **Fixed:** the whole lookup-or-create runs under
> `m_samplersAccess` (owner: a plain mutex — the function runs when a resource or an effect is created, never per
> frame); the caller's setup function runs BEFORE the lock. The report showed in 1 of 2 runs before, in 0 of 1 after:
> the proof is the lock, not the count. `m_programs` and `m_graphicsPipelines` got their own lock on 2026-11-28 (next
> entry).

### The renderer's program and pipeline caches are reached by three threads (2026-11-28)

> `Renderer::m_programs`, `m_failedPrograms` and `m_graphicsPipelines` carried no lock: "the Saphir generators run on
> the rendering thread". **Audited** with a temporary probe in the five accessors (`findCachedProgram()`,
> `cacheProgram()`, `hasProgramFailed()`, `rememberFailedProgram()`, `finalizeGraphicsPipeline()`) that traced every
> thread, and the call stack of every one that was not the rendering thread once it runs (projet-alpha, Linux, Debug):
> - the main thread BEFORE the rendering thread starts (`Overlay::Manager::onInitialize()`): alone, harmless;
> - the rendering thread, inside the shared access of the scene (instances, the final post-processing pass at every
>   frame): three demos, two scene switches, a lane switch and a bypass of the effects brought nobody else;
> - ⚠️ the MAIN thread while frames are recorded, with NO access held: a key that toggles the debug compass
>   (`Scene::toggleCompassDisplay()` → `Debug::Compass::create()`) and the key that toggles the editor
>   (`Scenes::Manager::toggleEditorMode()` → the three `Editor::Gizmo::*::create()`);
> - ⚠️ a scene-building thread (`Base::Thread`), for a scene that enables its compass while it is built
>   (`Scene::enableCompassDisplay()`), the previous scene still being drawn.
> The console's `toggleCompass` was already safe: it runs under the exclusive access of the scene, which excludes the
> frame. ThreadSanitizer (`llvmpipe`, the compass toggled three times, a scene with a compass loaded, a fourth
> toggle) did not report the caches — a rehash needs the two threads within its window — but reported what the same
> keys do to the OBJECT the frame reads: `Compass::isCreated()` read by `Scene::renderDebugOverlay()` against the
> main thread's `create()`.
> **Fixed** (owner: the lock AND the exclusive access):
> - `m_programCachesAccess` guards the three containers and the served retry count (`EMEN_GUARDED_BY`); the three
>   statistics counters are atomics. ⚠️ `finalizeGraphicsPipeline()` does NOT hold it while the pipeline is compiled
>   (milliseconds to seconds: the rendering thread must not wait behind another thread's compilation): two threads
>   asking for the same new pipeline may both compile it, and the second ADOPTS the cached one (its own is destroyed).
>   The same holds for a program: the first cached stays, `cacheProgram()` answers false to the second.
> - `toggleEditorMode()` takes the exclusive access of the scene itself, and `disableActiveScene()` closes the editor inside
>   its own (2026-12-22: it did so before taking it); an application's compass key does the same
>   (`Scenes::Manager::withExclusiveActiveScene()`), as stated on `Scene::enableCompassDisplay()`: on the ACTIVE
>   scene, under the exclusive access; on a scene still being built, any single thread.
> - Found behind the first report: `Compass::render()` and the three gizmos polled `geometry->isCreated()` at every
>   frame while a pool worker was still creating the geometry's buffers (`Vulkan::AbstractObject::setCreated()`, a
>   plain flag). They now ask the resource's ATOMIC status first (`isLoaded()`), which turns Loaded after the buffers
>   exist — the rule of the entry below.
> **Measured after:** ThreadSanitizer, the same scenario twice: 0 report (1 before, then 1 other after the first two
> fixes), exit 0. Release under the validation layer: the compass by its key and by the console, a scene with a
> compass loaded over another, the editor toggled three times (windowed): 0 `VUID-`, the compass on the picture.
> Windows (RTX 3500 Ada, MSVC 19.44 `/W4 /WX`), engine 0e6d1e02, 2026-11-28: Release and Debug without a warning;
> the compass by its key and by the console, a scene with a compass loaded over another, the editor toggled three
> times in a window: exit 0, 0 `VUID-`, no program remembered as failed.
> macOS (Apple M6, MoltenVK, Apple clang 21 with `-Wthread-safety -Wshadow-all -Werror`), engine 0e6d1e02,
> 2026-11-28: Release, Debug and the ThreadSanitizer tree without a warning (the `EMEN_GUARDED_BY` annotations are
> checked there); the same Release scenario and the editor toggled three times in a window: exit 0, 0 `VUID-`;
> ThreadSanitizer, the same scenario twice: 0 report.
> ⚠️ Not covered: what the editor's input handlers write while it is active (the gizmo mode, the selection) was not
> audited here. ⚠️ A warm-up of pipelines on the pool would compile the same pipeline twice when two jobs meet: give
> it its own "in progress" record, the lock alone does not prevent the double work.

### The local-data release pass asks the atomic status before anything else (2026-11-14)

> `ResourceTrait::releaseLocalDataIfIdle()` tested `!releasesLocalData() || !isLoaded()`. The pass walks containers
> that already hold resources another pool thread is still creating, and the virtual `releasesLocalData()` reads plain
> members their loader writes before it publishes Loaded (`ImageResource::m_encodedSource`, set "before load()" by the
> FBX / glTF / USD loaders): ThreadSanitizer, a write against a read. **Fixed** by the order — the atomic `isLoaded()`
> first — and stated as the virtual's `@pre`. An override may read, without a lock, only what the loader writes before
> the status becomes Loaded.

### Fixed: an animated texture missing at random after a scene change (2026-12-23)

> **Symptom**: no explosion, no fire in a scene that had them one launch before, and in the log
> `Unable to load the movie 'explosion002': frame 9 is 0x0 with 3 channel(s) but frame 0 is 128x128 with 4 !`.
> **Mechanism**: a movie SHOWS store images. A scene change purges them, unless a release pass is running at that moment
> (5 s after their upload, `ResourceTrait::releaseLocalDataIfIdle()`): its snapshot holds them. The new movie then finds
> them, and compared them without a lease while the pass went on emptying them. All released, the check passed (every
> frame 0x0); half released, it refused. The replacement failed too: the default movie had three channels, which no
> upload takes.
> **Fixed**: `MovieResource::checkFrames()` takes the leases first, and the default movie is RGBA (resources docs 03 § CPU
> Copies and 04 § *When a dependency FAILS*).
> **Proof**: the window lasts as long as a pass spends on these images, so 150 scene changes in Release showed nothing.
> Slowed to 20 ms per image with the debugger, Release on an RTX 3070 Ti: 3 launches of 3 lost one to three movies
> before, 0 of 3 after (`docs/rundb/2026-12-23-rtx-3070-ti-movie-frames-leased-at-their-check.md`, the method in its Setup).

### Fixed: a key made the closed editor create a gizmo, and the exit crashed (2026-12-24)

**Symptom**: a crash at the very end of the run, `vmaDestroyBuffer < Vulkan::Buffer::destroyFromHardware < ~IndexedVertexResource <
Gizmo::Rotate < Editor::Manager < Core`, once in a downstream application's production reports (macOS); with the validation,
`VUID-vkDestroyDevice-device-05137` first.
**Cause**. A keyboard or pointer listener listens from its construction (`KeyboardListenerInterface::m_enabled` is `true`), and the
editor registers in its constructor: closed, it answered Shift+T and Shift+R, and created the buffers of a gizmo. Only
`deactivate()` destroys them, and it does nothing for an editor that was never opened: they outlived the device.
**Fix**. The constructor switches both listeners off, and `setGizmoMode()` only stores the mode:
`activate()` had created the three gizmos already.
**Proof** (Linux): two Shift+R then an exit, exit code -11 and 2 `VUID-` before, 0 and 0 after; the same stack read in the core file.
**Rule**: an object that registers a listener before it needs it switches it off in the same place.

### Fixed: a shutdown while a capture is being written crashed (2026-12-23)

> **Symptom**: `screenshot()` answers `The capture did not complete in time: its files are still being written.`, the application is
> closed within the next seconds, and it dies (0xC0000005, SIGSEGV) after
> `[VMA] Assertion failed: m_pMetadata->IsEmpty() && "Some allocations were not freed before destruction of this memory block!"` and
> `VUID-vkDestroyDevice-device-05137`. Seen on Windows, 3 launches of 4 with an empty cache folder.
> **Mechanism**: a pool job writes the files and owns the staging buffers. `Renderer::onTerminate()` only called
> `FrameCapture::abandon()`, which ignores a capture being written; the job's handle waited in the destructor of the capture, a member of
> the renderer, destroyed after the device. The job then mapped, or released, a buffer of a destroyed allocator.
> **Fixed**: `FrameCapture::finish()`, called while the device is alive (graphics doc `10-9b`).
> **The lesson**: `TaskHandle::reset()` alone would have lost the file without a word: a job stopped before its start never runs.
> **Proof**: a clean run proves nothing, the write usually ends in time (6 launches of 6 on Linux, on 32, 4 and 2 threads). The job held by
> the debugger, before its start or at its first line: 4 launches of 4 crashed before, 6 of 6 exit cleanly after, every file whole
> (`docs/rundb/2026-12-23-rtx-3070-ti-shutdown-while-a-capture-is-written.md`, the method in its Setup). On an Apple M6 no debugger is
> needed: `water-world` on an empty cache folder, the capture 1.5 to 4 s after the start, 7 launches of 7 reached the wait and exited
> cleanly (`docs/rundb/2026-12-23-apple-m6-shutdown-while-a-capture-is-written-validation.md`). On the Windows machine that crashed, 4 of 4
> (`docs/rundb/2026-12-23-rtx-3500-ada-shutdown-while-a-capture-is-written-validation.md`).

### Fixed: a body took the density of a material still loading (2026-12-23)

> **Symptom**: a cuboid or a sphere of the toolkit, on a store material that declares a `"Density"`, weighed volume × 1000 kg/m³, the
> default. No store material of the testbed declares one: nothing showed.
> **Mechanism**: `generateCuboidInstance()` and `generateSphereInstance()` read the density once, right after `getResource()`, which
> answers while a pool worker reads the file. By reading, a data race on a plain `float` too.
> **Fix**: the body keeps its solid volume and the entity computes the mass again when the material is published
> (`BodyPhysicalProperties::setMassFromVolume()`; physics doc 20 § *The mass that follows the matter*). An authored mass wins.
> **The lesson**: a value DERIVED from a resource is derived where the end of its load is handled, never where the resource is asked for.
> **Proof**: a 0.5 m³ block on a material of 2417 kg/m³ stayed at 500 kg before, takes 1208.5 kg after
> (`docs/rundb/2026-12-23-rtx-3070-ti-mass-follows-the-material-density.md`).

### A render target with nothing to render is SUSPENDED, it is not "not ready" (2026-11-14)

> An imposter bake target is ready only while a job is queued; once its 20 atlases were baked (`terrain`), the renderer
> traced `The render-to-texture …ImposterBake_… is not yet ready for rendering!` at every visit for the rest of the
> scene's life (Debug), drowning a target that really is not ready. **Fixed with the existing contract**
> (`RenderTarget::Abstract::suspendRendering()`, until then honoured for the shadow maps only): the bake target is
> suspended from its creation and whenever its queue empties, resumed by `enqueue()`; `renderRenderToTextures()` skips a
> suspended target silently, before it asks for the readiness. Measured: 20 atlases baked, 0 such line (181 before).

### Device selection: MSAA does not need `sampleRateShading` (2026-11-14)

> `Instance::checkDevicesFeaturesForGraphics()` refused a device without the Vulkan 1.0 feature `sampleRateShading`
> whenever `Core/Video/Framebuffer/Samples` > 1 (its own comment: "Maybe incorrect assertion"). It was: multisampled
> rasterization is core and bounded by the framebuffer sample-count LIMITS, which `Device::checkMultisampleCount()`
> clamps the request to; `sampleRateShading` only enables SAMPLE shading, which the engine never turns on. The refusal
> is removed. A device is never refused for a setting the engine can lower; a mode that needs a feature requests it
> where it is used and disables the mode. First run with 4 samples since the default became 1 (`default`, RTX 3070 Ti,
> validation loaded): 0 `VUID-`, the same picture as with 1 sample — MSAA's supported scope and cost are item
> `msaa-supported-scope-and-status`.

### Wayland has no monitor gamma: `Window::setGamma()` does not call GLFW there (2026-11-14)

> Every Wayland launch printed `[Error][GLFW] Wayland: Gamma ramp access is not available` (`GLFW_FEATURE_UNAVAILABLE`:
> the gamma ramp is a privileged protocol, GLFW documents that its three gamma functions always fail there), because
> the window applies `Core/Video/Window/Gamma` at its creation whatever the platform. A run's `[Error]` count was never
> zero on Wayland. **Owner decision:** no call on Wayland, one Info line says the gamma is not applied (the settings
> and the numeric-pad shortcuts have no effect there). ⚠️ By reading, not verified: where a ramp exists `glfwSetGamma()`
> replaces the ramp of the whole MONITOR, in windowed mode too — a desktop calibration curve is gone while the
> application runs (GLFW restores it at termination).

### Fixed: the render thread waited on the compositor while holding the scene lock (Sep 2026)

Seen with the Wayland disconnect above, and a defect of its own: `Core::renderingTask()` called
`Renderer::renderFrame()` inside `withSharedActiveScene()`, and `renderFrame()` acquired the swap-chain image
there. Thread stacks during the stall (`gdb -p`, `thread apply all bt`): the render thread in
`vkAcquireNextImageKHR` → `drmSyncobjTimelineWait` HOLDING the shared lock, the main thread in
`Scenes::Manager::enableScene()` waiting for the exclusive one, the logic thread in
`waitForAnnouncedExclusiveAccesses()` behind the announced writer, the GPU at 35 W (idle). **Fix:**
`Renderer::beginFrame()` (the frame fence + the acquisition) runs BEFORE the scene lock, `renderFrame()` records and
submits inside it, `abandonFrame()` gives the image back when the frame is dropped (shutdown). The degraded
swap-chain recreation stays inside the lock (it reconfigures the scene target), and so does the deferred destructor
tick (a scene deletion retires resources under the exclusive access). Rule: **never hold a lock across a wait on an
external agent** (compositor, driver, GPU) — the timeout is the only thing that would ever release it.


### String Conversions on Windows

> **CRITICAL:** All UTF-8 ↔ Wide string conversions on Windows **MUST** use `Helpers.hpp` functions (`convertUTF8ToWide`, `convertWideToUTF8`). Do NOT create local wrappers with `MultiByteToWideChar`/`WideCharToMultiByte`.

**Files involved:**
- `PlatformSpecific/Helpers.hpp` — Declarations
- `PlatformSpecific/Helpers.windows.cpp` — Implementations

### Fixed: `std::filesystem::path` → `const char *` for a C library — encoding AND lifetime (Jul 2026)

Handing a path to a C library that wants a `const char *` has **two** independent traps on Windows.
Both were live in `Overlay/Manager.cpp` (`initImGUI()`), surfaced by the MSVC port.

**Trap 1 — `path::string()` is NOT UTF-8 on Windows.** `path::value_type` is `wchar_t` there, so
`path` has an implicit `operator std::wstring`, not `operator std::string`: assigning a `path` to a
`std::string` compiles on Linux/macOS and is a **hard error** on MSVC (`C2679`). The reflex fix,
adding `.string()`, compiles everywhere but converts through the **ANSI code page**, not UTF-8.
Most C libraries the engine feeds paths to expect UTF-8 — ImGui says so in its own source
(`imgui.cpp`, `ImFileOpen()`: *"We need a fopen() wrapper because MSVC/Windows fopen doesn't handle
UTF-8 filenames"*, then `MultiByteToWideChar(CP_UTF8, …)`). With `.string()`, any user whose profile
path leaves ASCII (`C:\Users\Sébastien\…`) silently gets a mangled filename and a lost `.ini`.

**Use `EmEn::Base::IO::toU8String(path)`** (`emeraude-base`, `IO/IO.hpp`) — on Windows a strict UTF-16 → UTF-8
conversion of the native string (`String::utf16ToUTF8()`, non-throwing since triad 15), `string()` on POSIX where
native bytes are already UTF-8. Its mirror is `IO::u8path(std::string)`
for the reverse direction. `toGenericU8String()` does the same with forward slashes.

**Trap 2 — never `.string().c_str()` when the callee STORES the pointer.** `path::string()` returns a
temporary `std::string`; `.c_str()` points into it; the temporary dies at the end of the full
expression. `io.IniFilename = m_iniFilepath.string().c_str();` compiles clean, warning-free, and
leaves a dangling pointer: ImGui keeps that raw pointer and dereferences it at
`ImGui::DestroyContext()` → `SaveIniSettingsToDisk()` (`imgui.cpp:4487`), i.e. at engine shutdown.
Read-after-free, garbage path, or crash — and nothing in the build says a word.

**The rule:** if the C API stores the pointer, a **member must own the bytes** for at least as long
as the API holds them. `Overlay::Manager` keeps `std::string m_iniFilepath` / `m_logFilepath`
(explicitly *not* `std::filesystem::path`, which cannot expose UTF-8 `char` bytes on Windows), fills
them once via `IO::toU8String()`, and hands ImGui `m_iniFilepath.data()`. The Manager outlives the
ImGui context — `releaseImGUI()` is called from `Manager::onTerminate()`.

`.string().c_str()` remains **safe** where the callee consumes the pointer within the call and keeps
nothing: `FBXLoader.cpp:264` / `:1526` (`ufbx_load_file`) and the two `Dialog/*.mac.mm` sites. Those
have no lifetime bug — but the two ufbx calls still carry **Trap 1** on Windows (ufbx expects UTF-8
filenames), so they should move to `IO::toU8String()` too. Not done yet; no non-ASCII asset path has
hit it.

**Trap 3 — never stream a `std::filesystem::path` into a trace.** `TraceError{…} << path` ends in MS-STL's
`path::operator<<`, i.e. `std::quoted(path.string())`: the ANSI conversion **throws** on a path the code page cannot hold,
and under `-fno-exceptions` that is a terminate — on Windows only, with a non-ASCII user profile or capture directory.
Stream `IO::toU8String(path)`. `Graphics/Recorder.cpp` streamed 13 of them (fixed 2026-10-08, with `_wfopen()` →
`_wfopen_s()` for the MSVC paranoid set, C4996). Grep a diff for `<< .*[Pp]ath\b` before pushing.

### Video Capture — macOS First-Frame Timing

AVFoundation's `startRunning` is asynchronous. The macOS `VideoCaptureDevice::open()` waits up to 3 seconds for the first frame via `std::condition_variable`. Without this, the first `captureFrame()` call would always fail.

**File:** `PlatformSpecific/VideoCaptureDevice.mac.mm:waitForFirstFrame:`

### macOS: a video data output scales to the session preset — `setActiveFormat:` alone does not set the frame size (2026-12-21)

On iOS, `setActiveFormat:` switches the session to `AVCaptureSessionPresetInputPriority` and the outputs follow the
device's format. **macOS has no such preset** (`API_UNAVAILABLE(macos)` in `AVCaptureSessionPreset.h`): the session
keeps its preset (`AVCaptureSessionPresetHigh` by default) and an `AVCaptureVideoDataOutput` whose `videoSettings` hold
no size SCALES every frame to it. Measured on the M6 with a USB camera: the active format set to 640×480 (read back as
640×480 once running), the frames 1920×1080. **Rule:** configure input, output and format in one
`beginConfiguration` / `commitConfiguration`, set `kCVPixelBufferWidthKey` / `kCVPixelBufferHeightKey` of the output to
the chosen format's size, set the active format last (under `lockForConfiguration`), and log the size of the first
`CVPixelBuffer`, never the request. Topic doc: `docs/subsystems/platformspecific/11-video-capture-system.md` § The
requested size; run `docs/rundb/2026-12-21-apple-m6-video-capture-requested-size.md`.

---

### Fixed: the shutdown hung for minutes on Windows — writer starvation on `std::shared_mutex` (Sep 2026)

**Symptom:** on Windows only, `Core.shutdown()` (or closing the window) took 24 s to over 3 minutes,
sometimes never ended: forest with the validation layer ON 121 s (NVIDIA 616.92), > 180 s (591.74),
> 184 s (AMD iGPU); ⚠️ and WITHOUT it too — > 180 s on 616.92 (killed): the 2.0 and 3.4 s first
measured validation-off were lucky draws. The validation layer AGGRAVATES it, it is not a
precondition. The default demo: 7.2 s. The window turned white and the log stopped after
`Removing the act …` / `Scene will use environment cubemap …`.

**Diagnosis (the Windows session, symbols + a StackWalk64 walker, 2026-09-24):** the main thread
waited in `RtlAcquireSRWLockExclusive` ← `Scenes::Manager::disableActiveScene` ← `deleteScene` ←
projet-alpha `Stage::unloadActiveAct` ← `Application::onBeforeCoreStop` ← `Core::stop`, for minutes;
the logic thread queued as a shared acquirer behind it; the render thread was NOT stuck — it kept
producing frames inside `withSharedActiveScene` (fence wait, record, present; on AMD 39 of 40 samples
inside `vkQueuePresentKHR`). MSVC implements `std::shared_mutex` as an SRWLOCK, documented neither fair
nor FIFO: when the last reader released, the writer was woken, but the render loop's next shared
acquire found the lock momentarily free and stole it first. The validation layer made the frame —
the time the shared access is held — longer, so the free window shrank, and the writer won by luck. Linux never
showed it: libstdc++'s `shared_mutex` is a `pthread_rwlock`, and glibc hands the lock to the waiting
writer.

**Fix (owner decision: a writer-preference gate):** `Scenes::Manager` counts the ANNOUNCED exclusive
accesses (`ExclusiveAccessAnnouncement`, built before the `unique_lock`, destroyed after it) and a
reader waits while one is (`src/Scenes/AGENTS.md` § Writer preference). Every exclusive path benefits,
the runtime scene switches included, on every OS. Measured after the fix, validation ON, 0 VUID:
Windows NVIDIA 1.8 / 1.5 / 1.5 s (1.5 s validation off), AMD iGPU 1.8 / 1.8 / 1.8 s — against 121 s
before on the same driver — and the teardown now reaches the Vulkan destruction
(`VUID-vkDestroyImage-image-01000` absent: the grab pass fix, never observable on Windows before);
a runtime scene switch from the menu completes in 2.8 s, load included; Linux 0.82 / 1.28 / 1.30 s.

⚠️ Observed with it, not changed: `Core::stop()` calls `onBeforeCoreStop()` — the whole act teardown —
BEFORE it clears `m_isRenderingLoopRunning`, so the scene is torn down under a live render loop.
⚠️ A re-entrant `withSharedActiveScene()` on the same thread is now a deadlock on every OS once a
writer is announced (it was undefined behaviour already).

### Fixed: the application froze for seconds or minutes under a heavy simulation — a saturated logic thread kept the main thread out (Dec 2026)

**Symptom** (`balls-of-steel balls=10000,lighting=false`, Release, i9-14900K, Linux): a console command that takes the scene exclusively
(`Camera.getActive()`) unanswered for more than 60 s in 3 launches of 6; the end of a scene load blocked 190 s in 1 launch of 18, 0.3 to
1.7 s in 4 others. The main thread also serves the window, the keyboard and `SIGTERM`: nothing answered.

**Diagnosis** (the hung process read ten minutes after its launch): the main thread in `pthread_mutex_lock()`, the owner of the mutex the
logic thread at 5 readings of 5, while cycles went on. `Core::logicsTask()` runs a cycle under `Scenes::Manager::m_logicCycleAccess` and
sleeps until the next one. A cycle over its 16.7 ms (180 ms here) leaves no sleep: the lock is released and taken again at once, before
the waiter the kernel wakes up. `std::mutex` promises no order: the same family as the SRWLOCK above, on the other lock, on Linux this time.

**Fix (owner decision: the simulation gives way):** an access announces itself before it queues, and the logic thread waits, before its
next cycle, until as many accesses have finished as were announced at that moment (scenes doc 08). A count and not "until none is left": a
thread that asks again and again would stop the simulation instead.
Measured (`docs/rundb/2026-12-26-rtx-3070-ti-saturated-logic-thread-lock.md`, idle machine): before, a command unanswered after 12 s in 4 launches of 6, and
one `SIGTERM` not served; after, 150 commands of 150 answered in 10 launches, the worst in 0.18 s, one cycle. macOS (Apple M6): 75 of 75, one cycle too, but the freeze was never seen there before the fix either
(`docs/rundb/2026-12-26-apple-m6-saturated-logic-thread-lock.md`). On Windows the application never stayed stuck, but one command
per launch waited 0.46 to 1.40 s; after the fix, 0.27 s at worst (`docs/rundb/2026-12-26-rtx-3500-ada-saturated-logic-thread-lock.md`).
⚠️ An IDLE machine is the worst case, a busy one hides the defect (nothing over 4.9 s with four instances at once).
⚠️ A faster simulation hides the defect too, it does not fix it (scenes doc 24, the index of 2026-12-26).
⚠️ To measure it: give each command a limit, end the instance by its PID and wait for its exit; an instance left behind spoils the next launch.
⚠️ A thread that releases a mutex and takes it again in a loop, without a wait between the two, shuts every other thread out of it. Ask
the question for each new loop.

### macOS coalesces every non-real-time timed wait by 5 to 8 ms: the logic loop ran at 44 cycles/s (Oct 2026)

`Core::logicsTask()` slept `sleep_for(period - work)`: every overshoot added to the cycle. On the Mac mini M6 (macOS 27),
a 16.7 ms wait overshoots by 5 to 8 ms whatever the call (`nanosleep`, `sleep_until`, `mach_wait_until`) and whatever the
QoS class (`USER_INTERACTIVE` included) — `forest` ran 44.1-44.2 scene cycles/s (M2: 43.5-45), the simulation at 73 % of
the wall clock. Only the Mach time-constraint policy removes it (standalone bench: overshoot median 0.012 ms).
**Fix:** an ABSOLUTE deadline (`sleep_until(nextCycle)`, a late wake-up shortens the next wait; a debt over 4 cycles is
given up instead of a burst; the paused time is not owed) plus, on macOS,
`PlatformSpecific::setCurrentThreadTimeConstraint(period, period / 2)` called by the logic thread on itself (a refusal is
a warning: the deadline alone still keeps the rate). ⚠️ Since 2026-12-26 a small separate thread holds that policy instead of the
logic thread: § *macOS took the fast cores from the whole process when a time-constraint thread overran its budget*. Measured: 604 cycles per 10 s × 3 = 60.00 cycles/s, the thread at
priority 97R in `ps -M`. ⚠️ A relative `sleep_for(period - work)` is wrong on every OS (Windows ran 56.3 cycles/s).
Linux (RTX 3070 Ti, `forest`, 2026-10-12, the deadline only): 600 / 600 / 601 cycles in 3 × 10 s = 59.96-60.08 cycles/s.
⚠️ Measure a tick rate with a COUNTER (`getNodePhysics().sceneCycle` over wall-clock seconds), never by eye; the physics
bench compares BY CYCLE (`physics-bench.py --compare`), so the rate changes its wall-clock pace, never its results.
⚠️ That policy holds only while the process is not put to sleep by App Nap: the next section.
**The render thread's frame rate limiter had the same defect (2026-12-20):** `Renderer::applyFrameRateLimit()` slept to a
deadline RELATIVE to the frame's start; window-less on the M6 the sleep overshot by 4.3-6.6 ms and a limit of 30 / 48 / 60
gave 25.7 / 39.2 / 48.9 FPS. Same fix, same rule (an absolute deadline from an integer frame index; the time-constraint
policy on the render thread while a limit is set): 30.0 / 48.0 / 60.0. Graphics doc 07-7.

### macOS took the fast cores from the whole process when a time-constraint thread overran its budget (Dec 2026)

**Symptom.** Apple M6, a saturated simulation (`balls-of-steel balls=10000,lighting=false`, Release): about four seconds after the launch the
whole process leaves the fast cores (0 % of its CPU cycles there, against 90 %), and a logic cycle lasts 700 to 900 ms instead of 135 to
140. It does not recover. `game-logic` in Debug: 13 cycles per second instead of 47.
**Mechanism.** The logic thread declared the Mach time constraint (a period of 16.7 ms, half of it as budget) for the precision of its waits,
and a saturated cycle overran that budget many times. Five policies compared (run `2026-12-26-apple-m6-logic-thread-policies.md`): with the
constraint, 3 launches of 3 leave the fast cores; without it, none. How the kernel decides is not documented.
**Fix (owner decision 2026-12-26):** `PlatformSpecific::CyclePacer`, a local of `Core::logicsTask()`. The logic thread takes the QoS class
"user interactive" (the fast cores, for a cycle of any duration); a small thread of the pacer, the metronome, takes the time constraint,
computes nothing and wakes the logic thread at each absolute deadline. A late cycle does not wait. Linux and Windows: a plain `sleep_until`,
no second thread. In the trial version of that run: 0.007 ms of deviation between two cycles on `city`, against 0.004 with the constraint on
the logic thread and 0.763 with the class alone. The code as written (run `2026-12-26-apple-m6-cycle-pacer.md`): 90 % on the fast cores and cycles of 151 ms
instead of 850 with 10 000 balls, the same 0.007 ms, no drift in five minutes; the same with a window (run `2026-12-26-apple-m6-cycle-pacer-with-a-window.md`).
⚠️ A time constraint is for a thread whose work ALWAYS fits in its budget. A thread that may compute for longer takes a QoS class, and another
one keeps the time for it.
⚠️ A thread that left the QoS classes cannot come back (`EPERM`, measured): choose once, at its start.
⚠️ A profiler or `footprint` brings the process back to the fast cores: read `proc_pid_rusage`.
Open: the rendering thread takes the same constraint when a frame limit is set (item `macos-saturated-logic-thread-on-the-slow-cores`).
Reference: Apple, Tech Talk 110147, *Tune CPU job scheduling for Apple silicon games*.

### macOS: App Nap demoted a window-less process after 30 s — the engine declares itself active (2026-11-22)

A process that shows no window and holds no power assertion is what App Nap is made for, and a window-less instance is
a FOREGROUND application to the system (`lsappinfo`). `runningboardd` registers it at its check-in (`Set AppNap state:
enabled:Y active:N … timer:Tier0`) and, exactly 30.0 s later, turns the nap on (`enabled:Y active:Y socket:Y disk:Y
priority:Y cpu:Y timer:Tier5`). The kernel then caps the WHOLE process at priority 4 (its 68 threads, `4T` in `ps -M`),
which withdraws the logic thread's Mach time-constraint policy and coalesces its timers: that thread sleeps 92 % of the
time (its `sleep_until` oversleeps by about 50 ms a cycle) and the simulation runs at a fifth of the wall clock until
the end — a car asked to accelerate for 2.5 s reached 1.7-4 m/s instead of 13. The shell that launched it stays at
priority 31.

**Fix (owner decision 2026-11-22: every run, with a window or without one):** `PlatformSpecific::ProcessActivity`
(`ProcessActivity.mac.mm`, ARC), an RAII token in the mould of `DisplaySleepInhibitor`, holds an NSProcessInfo activity
(`beginActivityWithOptions:reason:`, `NSActivityUserInitiatedAllowingIdleSystemSleep | NSActivityLatencyCritical`).
`PlatformManager` owns it: begun in `onInitialize()` before `glfwInit()` (the application checks in with the system
there), ended in `onTerminate()` after GLFW and the Vulkan loader, and by its destructor when the start failed. A
refusal is a warning, never a failed start. The journal says `The process is declared active to the system (no App Nap,
latency critical).` before GLFW's version line.

Measured by the macOS peer (Mac mini M6, macOS 27.2.1, a downstream testbed's city scene, validation layer on, sampled
every 5 s; the logic thread found by its policy and confirmed with `sample`; cycles counted from
`getNodePhysics().sceneCycle`, never wall seconds):

| Run | Process priority | Logic thread (`ps -M`, Mach policy) | Scene cycles per second |
|---|---|---|---|
| Window-less, before the fix | 97 until 30.0 s, then 4 | `97R`, policy 2 → `4T`, policy 1 | 59.9-60.0, then 11.7-16.9 to the end |
| Window-less + `-NSAppSleepDisabled YES` (the argument domain), before the fix | 97 | `97R`, policy 2 | 59.8-60.1 for the 90 s |
| Windowed, never frontmost (the session locked), before the fix, twice | 97 | `97R`, policy 2 | 59.6-60.4 for the 90 s |
| Window-less, WITH the activity | 97 for the 120 s | `97R`, policy 2 | 59.70-60.26 at each of the 22 samples |
| Windowed, with the activity (locked, never frontmost) | 97 for the 90 s | `97R`, policy 2 | 59.62-60.28 |

With the activity `runningboardd` writes ONE App Nap line for the process — the check-in's `enabled:Y active:N` — and
never re-evaluates it; before, the windowed runs were re-evaluated at 30 s too and stayed `active:N priority:N`. Both
runs with the activity: exit code 0, 0.34 and 0.47 s after `Core.shutdown()`, 0 `VUID-`; Release and Debug build with
0 warning under `-Wdocumentation -Werror`.

Verified again from the pushed tree (engine `53b0ecc6`, the same Mac): 97 / `97R` / 59.89-60.05 cycles a second from
35 to 60 s, the check-in App Nap line alone over the 94.7 s of the instance, and the frame rate with it — 54 to 59
frames a second in that scene, where the demoted process drew about 16.

**Windows has no such demotion** (Windows peer, 2026-11-22, RTX 3500 Ada, Windows 11, engine `53b0ecc6`, the same scene
window-less for 120 s, validation layer on): 59.95-60.06 cycles a second at every 10 s sample from 30 to 120 s, the
priority class NORMAL throughout, no power-throttling policy on the process (`GetProcessInformation(ProcessPowerThrottling)`,
which shows the explicit efficiency mode only — the rate is the evidence), about 1.05 cores of CPU, exit 0, 0 `VUID-`.
Linux neither (RTX 3070 Ti, the same scene window-less): 600 cycles in 10.00 s, 59.98 a second, from the 34th to the
44th second of the process.

⚠️ **The activity is invisible to `pmset -g assertions`**: no line names a window-less process, and a windowed one
lists the display assertion alone ("Emeraude engine: a window is open"). It is the "allowing idle system sleep" form:
the machine still sleeps on the user's idle timers. Its proof is the App Nap line that is NOT in `log show`
(`runningboardd`, `Set AppNap state`, the process id), and a cycle count taken past 30 s.
⚠️ **Every macOS window-less measurement older than 30 s and taken before 2026-11-22 is suspect** (timings, frame
rates, anything that waited in wall seconds — a slow frame rate also stretches every temporal effect, TAA and the GI
converge per FRAME). The "60.00 cycles/s" of the section above was measured over 3 × 10 s: it says nothing beyond 30 s.
A verification that waits counts CYCLES, never wall seconds.
Since 2026-12-26 the thread at `97R` is the metronome of the logic thread, no longer the logic thread itself (the section above).
Not proven: a frontmost window (the session was locked in every run), and whether the window or the display assertion
kept the windowed runs awake before the fix. Not chosen: `NSAppSleepDisabled` registered as a volatile default beside
`ApplePersistenceIgnoreState` (proven in the argument domain only) — a declared activity says what the process does and
asks for the timer precision with it.
Reference: Apple, NSProcessInfo § Managing Activities; "Energy Efficiency Guide for Mac Apps" § Extend App Nap.

## Vector::normalize() at any scale (2026-10-09, base `83878a5`)

Base fix: `Vector::normalize()` / `normalized()` refused every vector under ~3.5e-4 (an absolute epsilon); any non-zero
finite vector normalizes now, and `Vector::normal()` answers exactly zero for a flat triangle (base caution-points
§ Math, item `vector-normalized-absolute-epsilon`). Engine sites that leaned on "short → zero": the wheel's rolling
direction (`Scene.physics.cpp`, the projection of a UNIT vector: `lengthSquared() > 1e-6F`, not `> 0`). Judged safe on
purpose: `SphericalPushModifier` (a body near the centre is now pushed out instead of stuck; exactly at the centre:
no force, as before) and `CartesianFrame::lookAt` with target ≈ position (a distinct target gives an exact direction;
an identical one still gives zero). Runtime check (Linux, RTX 3070 Ti, window-less, validation ON, settings copy, port
7780): `geometry-generator` and `collision-debug` load, render and settle with 0 VUID; the only errors are the two
`No default page found` of `--disable-cef`.

## Vulkan Validation

### A loader message is traced at its own severity — and MoltenVK lacks the present rectangles (2026-11-10)

Since the "no direct stream access" lot (engine `b3fe29ff`) the debug messenger traces every message through the
Tracer, at the Vulkan message's own severity (WARNING → `[Warning]`, ERROR → `[Error]`): loader GENERAL messages that
were raw stderr text now count in a test instance's `[Error]` bar.

The first one it surfaced: on macOS (M6, MoltenVK) every run showed three loader ERRORs, "ICD associated with
VkPhysicalDevice does not support GetPhysicalDevicePresentRectanglesKHX" — `Surface::create()` and `update()` queried
`vkGetPhysicalDevicePresentRectanglesKHR` (device groups: several GPUs presenting one image) with no capability check,
and MoltenVK's ICD does not implement it. Nothing read the result (engine, projet-alpha, downstream consumers):
the query, `PhysicalDevice::getPresentRectangles()` and `Surface::presentRectangles()` were removed (owner,
2026-11-10). Device groups would bring it back BEHIND a capability check (API >= 1.1, the entry point resolved,
not a portability-subset ICD). A macOS test instance is the only proof: Linux and Windows never showed the message.
Proved by macOS-PA on engine `5b54312b` (default demo, layer loaded, a real window resize recreating the swapchain):
0 `VUID-`, 0 `[Error]`, three runs.

The 19 `[Warning]` left in that macOS journal were NOT MoltenVK's: 18 came from `checkDevicesFeaturesForGraphics()`, one
Warning per Vulkan 1.0 core feature the device lacks (sparse residency, `shaderFloat64`, `wideLines`…), on every
candidate device, refusing none (its `return false` were commented out). The scan is now a census: ONE Info line per
device, "does not advertise N of the 55 Vulkan 1.0 core features: …" (owner, 2026-11-10). A Warning about a device
feature now means a feature the engine REQUESTED and lost (`requestOptionalVK10/11/12` in `createGraphicsDevice()`,
naming the capability, e.g. "geometryShader … TBN space display unavailable"); a refusal is an Error.

### A drawn instance's or geometry's buffer destroyed in place (fixed 2026-10-24)

`VUID-vkDestroyBuffer-buffer-00922` ("currently in use by VkCommandBuffer") then the same `VkBuffer` in
`VUID-vkDestroyDevice-device-05137` at exit, three deterministic reproductions (Linux RTX 3070 Ti, macOS M6 / MoltenVK):
projet-alpha's missile going away (`RenderableInstanceMultiple-MultipleInstance??-VertexBufferObject`: its particles
emitter's per-instance VBO), `relief` + `setGround()` (`VertexGridResource-…-VertexBufferObject` / `IndexBufferObject`:
the replaced ground's geometry), and the shell built on a DEFAULT mesh (2026-10-07, not re-run: no console command
removes a static entity). Both owners destroyed their buffers IN PLACE while frames in flight drew them; they now
retire them (`docs/subsystems/vulkan/12-critical-deferred-destruction-contract.md`, the 2026-10-24 paragraph).
- ⚠️ **Name the buffer before guessing**: a Release build has empty identifiers (no debug name in the message); the
  Debug build names it (`setVulkanObjectName()`), which is how the instance VBO and the ground geometry were told apart.
- ⚠️ **`prepareSkinningResources()` does not reach every drawn instance**: the first fix, relying on it to know the
  deferred destructor, changed nothing — a probe counted 1 615 of 1 647 destroyed `Multiple` without it. An owner of GPU
  objects gets the destructor at construction.
- ⚠️ **Retiring after the renderer's termination** waited for `~DeferredDestructor()`, after the device: the queue is
  now CLOSED by `Renderer::onTerminate()` (`DeferredDestructor::close()`), a later retirement is destroyed at once.
After (Release, validation loaded): 3 missiles, `setGround()`, relief → citadel → relief: 0 `VUID-`, clean exit.

### A partial image update ran on the transfer-only family: FRAGMENT_SHADER barrier + a race with the frames (fixed 2026-10-11)

`ImageTransferOperation::transferRegion()` (the partial update of an already-sampled image: the staging overlay upload
of dirty-rectangle bands, `Image::writeDataRegion()`) recorded its `SHADER_READ_ONLY → TRANSFER_DST` barrier with
`srcStage = FRAGMENT_SHADER` on the TRANSFER command buffer and copied there while the graphics queue sampled the image:
`VUID-vkCmdPipelineBarrier-srcStageMask-06461` and `VUID-vkCmdDraw-None-09600`, on every GPU with a transfer-only
family (NVIDIA), never on a single-family one (Intel). Found by the Windows peer on a downstream application (69 VUIDs),
reproduced in projet-alpha on Linux (RTX 3070 Ti, `App/CEF/TextureUploadStrategy = staging`, 40 hovers over the menu:
20 + 20 VUIDs). Now the whole partial update runs on the PRIMARY (graphics) family in one command buffer: barrier,
copy, barrier, fence — 0 VUID on the same scenario. A transfer that touches an image the frames sample must stay on
the family that samples it; only a fresh image (no reader yet) may be uploaded on the transfer family.

### A full upload on the transfer queue overtook an older region upload on the graphics queue: a stale band (fixed 2026-11-03)

`Surface::uploadActiveBuffer()` sent a row band covering every row through the FULL upload (`Image::writeData()`,
transfer queue + graphics finalize) instead of the region one (`Image::writeDataRegion()`, graphics queue), "two
barriers for nothing". Nothing orders the two queues (`Image::recordPendingSubmission()` only defers destruction), so
a full upload submitted right after a region one could execute first: the older region then overwrote the fresh rows,
and they stayed stale until the next paint touched them. Seen on a downstream application as a translucent band of a
modal backdrop that had finished fading out, cut by a straight edge at the bottom of the next small repaint; traced
with one line per paint and per upload: `partial 101-1009` (old frame) → `full 0-1009` (new frame) → `partial 32-166`
(new) left rows 166+ old. A resident image (`SHADER_READ_ONLY_OPTIMAL`) now always takes the region path, whole image
included; `writeData()` only uploads a fresh image, which has nothing earlier to race.
The region path itself still rotated over the graphics queues: two region uploads stayed unordered until 2026-11-11
(the entry below).

### ⚠️⚠️ An upload was ordered before NOTHING: not its first draw, not the next write of the same object (fixed 2026-11-11)

An upload returns once SUBMITTED, on a queue picked round-robin, while the renderer draws on its own fixed queue; a host
fence wait orders the host only. On the Intel iGPU (one queue), `sponza --demo-options sun=animated` under Synchronization
Validation: 3/3 runs `SYNC-HAZARD-READ-AFTER-WRITE` (a 10 MB index buffer drawn after its `vkCmdCopyBuffer` on the same
queue with no barrier), the submit rejected, then a SIGSEGV; on a downstream application's web views (RTX 3070 Ti),
10 `SYNC-HAZARD-WRITE-RACING-WRITE` between two region uploads on two graphics queues. Now: every write of a buffer or
an image waits on the GPU for the previous writes of that object (`pendingWrites()` + `SynchInfo::waitsFor()`) and
publishes its point (`Device::publishUploadPoint()`); every reader batch (the renderer's four submissions, the AS
builds) waits for `Device::uploadFrontier()`, taken after recording. After: 0 hazard in every run. **A new GPU writer
publishes its point; a new reader batch waits for the frontier** — no message warns you otherwise, Synchronization
Validation aside. Engine `docs/subsystems/vulkan/25-uploads-ordered-before-their-readers.md`.

### ⚠️⚠️ A DEVICE_LOST with 0 VUID and `READ_INVALID addr=0x0` = a shader read through a NULL buffer address (2026-10-07, FIXED)

> [!CAUTION]
> The validation layers do not see a buffer-device-address read: a geometry without an index buffer left its RT mesh
> metadata's index address at 0 and the hit shaders read it. Method that found it in four runs: switch the
> `LightingLane` to `ScreenSpace` at launch (the loss vanished → RT), read which shader fetches through which address
> (`getMeshAccessor()`), then an A/B on the scene content (the two `RawVertexResource` entities). Fixed by an identity RT
> index list for non-indexed triangle lists (scenes doc 14, BLAS Building). **Every address written into an RT metadata
> table must be valid for every traced instance, or the instance must not be traced.**

### ⚠️⚠️ A frame which draws nothing traced the structure of an earlier one: DEVICE_LOST, 0 VUID (2027-01-01, FIXED)

> [!CAUTION]
> Symptom: exit code 98, `Xid 13 … MMU Fault` in a shader, last marker `frame:scene`, in a scene without a sky whose only ground is replaced. `Scene::prepareRender()` left before `SceneMetaData::rebuild()` when the VIEW had nothing to
> draw (the new ground still loading), so the top level of an earlier frame stayed bound, and the geometries it names **by address** were released after the frames in flight. No layer sees it. By reading, any way to an empty view had it: the last object
> in view destroyed, a camera turned away from a scene without a sky. Now the structure is rebuilt whatever the view holds, and `recordTLASBuild()` retires the previous one when the frame built none. **What a frame traces is what THAT frame
> built, or nothing; the deferred destruction protects the frames in flight, never an address kept longer.** Lost after 8 replacements before, 200 without a loss after, on each lane (run
> `docs/rundb/2027-01-01-rtx-3070-ti-structure-traced-after-its-geometries-were-freed.md`).

### ⚠️⚠️ An upload returns once SUBMITTED — a buffer / image released right after it was destroyed under the copy (2026-10-07, FIXED)

> [!CAUTION]
> `VUID-vkDestroyBuffer-buffer-00922` / `VUID-vkDestroyImage-image-01000` ("currently in use by VkCommandBuffer")
> during a LOAD, followed by the same count of `VUID-vkDestroyDevice-device-05137` at shutdown, is this: the
> `TransferManager` does not wait for its copies, and the object died before its copy ran. The 05137s are a
> CONSEQUENCE — the validation layer skips a destroy it rejects, so the object is still there at `vkDestroyDevice`.
> Found by a gdb breakpoint on `DebugMessenger::debugCallback` (the VUID is emitted synchronously inside the
> destroy call, so the backtrace names the releaser): `MultiLayerMeshResource::generateLODLevel()` on a pool thread.
> Fixed by queue timelines + `Device::destroyAfter()` (`docs/subsystems/vulkan/12-critical-deferred-destruction-contract.md`):
> citadel with automatic LOD, 40 VUIDs → 0. **An asynchronous writer of a buffer / image must track its submission
> (`SynchInfo::tracksCompletion()`) and record it on the object (`recordPendingSubmission()`).**
> Accepted on the three OS (engine 3c498654, 2026-10-07): macOS M2, Windows NVIDIA + AMD (the citadel teardown's 12
> VUIDs of 2026-10-02 gone, 0 / 6 runs).

### ⚠️⚠️ `onDependenciesLoaded()` ran TWICE at once — the second texture creation destroyed the first one's image (2026-10-07, FIXED)

> [!CAUTION]
> A validation error `vkBindImageMemory(): image is VK_NULL_HANDLE` (`UNASSIGNED-GeneralParameterError-RequiredHandle` —
> a `grep VUID-` does NOT count it) or `VUID-vkBindImageMemory-image-parameter`, during a texture-heavy load, rare
> (~1 run in 10). `ResourceTrait::checkDependencies()` decided under the lock that every dependency was loaded, then
> called `onDependenciesLoaded()` outside it WITHOUT changing the status: the last dependency's completion (pool thread
> A) and the resource's own `setLoadSuccess()` (pool thread B) both passed. Two `Texture2D::createFromPixelData()` on
> one texture: B's `m_image = std::make_shared< Image >(…)` released A's image while VMA was creating it. Now the
> finalization is CLAIMED under the lock (`m_dependenciesFinalizing`). How it was found: a temporary trap in
> `Image::destroyFromHardware()` when another thread was inside `createOnHardware()` of the same object, run under gdb
> (`thread apply all bt`): the destroyer's stack showed `createFromPixelData()` → shared_ptr release.
> Not re-run: the 2026-09-30 variant `VUID-vkCmdCopyBufferToImage-dstImage-parameter` (an upload recorded after its
> image was destroyed — the same double creation fits it) and the "20 heavy glTF loads then shutdown" teardown.

### A LOAD variant of a render pass must be IDENTICAL but for its load/store ops and layouts — subpass dependencies included (2026-10-04)

The deferred light resolve cuts the scene pass in two, and its first version resumed the translucent half in the
scene target's post-process LOAD framebuffer: `VUID-vkCmdDrawIndexed-renderPass-02684` ×20 per run, "dependencyCount
is incompatible between VkRenderPass … and VkRenderPass … (from VkPipeline), 2 != 0". The translucent pipelines are
sealed against the CLEAR scene pass (no subpass dependency); render-pass COMPATIBILITY ignores only the load/store
operations and the layouts (Vulkan spec, "Render Pass Compatibility"), so two extra dependencies make the passes
incompatible even though the rendering looked right. **Fix:** a RESUME variant built by the same function as the CLEAR
pass (`SceneRenderTarget::buildScenePass(renderer, true)`), synchronised by the caller's barriers. Since 2026-12-27 the
internal scene target has no other LOAD variant: the water and the glasses are drawn in the RESUME pass too
(`Renderer::resumeScenePass()`, graphics doc 59). ⚠️ The SWAP CHAIN keeps its post-process variant for the direct path — with
pipelines built for that very framebuffer; never draw a CLEAR-pass pipeline in it. Doc: [`subsystems/graphics/38-deferred-punctual-lights.md`](subsystems/graphics/38-deferred-punctual-lights.md).

### Fixed: a GPU download reserved a transfer operation forever — one leaked staging buffer per call (2026-10-04)

`TransferManager`'s reusable transfer operations are freed by THEIR OWN fence (`isAvailable()` = the operation's fence
is signalled; `setRequestedForTransfer()` resets it). `downloadImage()` reserved one, then submitted with a fence of
its own: the operation's fence was never signalled, so the operation and its image-sized staging buffer stayed
reserved for the engine's life, and the next transfer allocated a new one. Measured on citadel with
`writeImposterAtlases()`: 13 operations busy after 13 downloads; fixed, 4 operations and 0 busy after 36, the dumped
atlas pixel-identical. **A download (GPU → CPU) uses a temporary host-readable (`setHostReadable(true)`, CPU-cached)
buffer of its own** — `downloadImage()` and `downloadBuffer()` both — never a reusable upload operation. And unmap
before any early return: the staging buffer is destroyed right after.

### Fixed: the upload staging buffers were never released — 417 to 457 MiB kept after sponza (2026-10-12)

`TransferManager` keeps two pools of reusable transfer operations (buffer, image), each owning a host-visible staging
buffer. They only grew: an upload reuses an operation whose fence has signalled, otherwise it enlarges one or creates
one, and uploads are asynchronous — a load with many uploads in flight creates many operations, each enlarged to the
largest upload it served. Nothing released them before `onTerminate()`: 385 MiB after WorldLobby (macOS, 2026-10-04),
417 to 457 MiB after sponza on an Apple M6 (unified memory: RAM taken from the system), a single 480 MiB one after
citadel. **Fix** (owner decision 2026-10-12, `TransferManager::releaseIdleStagingBuffers()`, called by the renderer
after each frame fence): an idle operation larger than `StagingLargeBytes` (16 MiB) is released at the first frame
after its fence signalled, and every operation no upload reserved for `StagingIdleDelay` (5 s) is released; the
idle rule runs at most every `StagingReleaseInterval` (1 s). Sponza: peak during the load 418-457 → 280-290 MiB (the
bytes really in flight are 270 MiB), 0 MiB of staging 15 s after the load, upload time unchanged (4.2 s).
⚠️ Release only an operation whose fence has signalled (it covers both submissions of the two-family path), and only
under `m_transferOperationsAccess`: every use of the transfer command pools holds it. The pass takes it with
`try_to_lock` — it never makes the render thread wait for an upload.
⚠️ A failed `createOnHardware()` left its half-built operation in the pool: no fence, so never available, never
reused, never released, and its `bytes()` reported the size it failed to allocate (fault injection: 6 dead operations
"holding" 412 GB). It is now removed at once. Doc:
[`subsystems/graphics/37-gpu-memory-budget-and-report.md`](subsystems/graphics/37-gpu-memory-budget-and-report.md) § Staging buffers.

### Fixed: a 3D image uploaded ONE slice, and its mips filtered one slice (Sep 2026)

**Symptom:** the volumetric clouds' shapes (`Graphics::CloudShapeResource`, `VK_IMAGE_TYPE_3D`)
sampled as empty — no cloud, no error, **no VUID**.

**Cause:** `ImageTransferOperation::transfer()` copied `imageExtent.depth = 1` (and offset its layers by
`width × height`), so only slice 0 of a 3D image reached the GPU; `finalizeForGPU()`'s mip blit wrote
`z = 1` on both ends, and its `extent >> level` had no floor at 1 (a non-square 2D image's short axis
reached 0 before the long one finished its chain). A cloud keeps its first slice EMPTY (the growth
margin), so the whole volume read as air. Nothing in the engine had ever uploaded a 3D image: the
`Texture3D` resource depends on a `VolumetricImages` container that is not even registered.

**Fix:** the copy covers the full extent (depth included, layers offset by the whole slice stack);
the blit uses `max(extent >> level, 1)` on all three axes, depth included. A 2D image has a depth of 1:
its path is unchanged.

**Rule:** validation layers do not catch a copy that is merely SMALLER than the image — undefined
texels are legal. Verify a first-of-its-kind upload by reading it back or by seeing it, never by the
absence of VUIDs.

### Fixed: on macOS a blitted mip chain of a 3D image is squashed into its first half (2026-12-25)

**Symptom:** the volumetric clouds had no billows on the Apple M6: smooth, flat shapes, where every other machine
showed their relief. No error, **no validation message**; the shapes were the same on the CPU of both machines.

**Cause:** the levels were made by `vkCmdBlitImage`. For a 3D SOURCE, MoltenVK 1.4.2 (and its `main` branch, read that day)
normalizes the depth coordinate by the source image's extent at the DESTINATION's level (`MVKCmdBlitImage::encode()`):
half the right one. The first half of a level's slices holds the whole volume, the second half repeats the last slice,
and each level adds its error to the one before. The clouds read their self-shadow in those levels.

**Proof:** `forest`, opening camera, noise frozen, exposure pinned, sky zone, mean difference to the M6's picture (of 255):
31.51 for an RTX 3070 Ti, 2.59 for the same card with the fault reproduced in the upload. With the fix, 4.41 between the two machines, and
the NVIDIA picture unchanged: `docs/rundb/2026-12-25-multi-3d-image-mips-on-the-cpu.md` (2.9 ms of CPU per cloud shape at load).

**Fix:** the engine computes the levels of a 3D image itself (`Vulkan::Image::createFromVolume()`, over emeraude-base's
`PixelFactory::reduceVolume()`, an exact box mean) and uploads each one. `Image::writeData()` REFUSES a 3D image that has
several levels, so the wrong path cannot come back in silence.

**Rule:** 2D images and cubemaps are blitted right; a 3D image is never blitted from one level to another. A picture that differs on
one driver only, with the same CPU data and no message: reproduce the suspected fault on ANOTHER driver and compare; a
likely explanation is not a proof (the implicit mip level of the detail noise was suspected first, and was not it).


### Never assume a device capability — query it, and REQUEST it

> [!CRITICAL]
> Two distinct failures of the same reflex bit the engine in the same week, both silent, both
> macOS-only in their symptoms and both engine bugs:
>
> | What was assumed | Reality | Damage |
> |------------------|---------|--------|
> | Descriptor array sizes (4928 samplers) | MoltenVK caps update-after-bind samplers at 1024 | no scene loaded at all |
> | Enabling `VK_KHR_portability_subset` enables its features | they default to **disabled** unless the feature struct is chained | no direct lighting, no shadows, artifacts |
>
> **Querying is not enough — a feature must also be requested at device creation.** A capability the
> device advertises but the application never asks for is a capability the application does not
> have, and nothing tells you: the descriptor write is simply rejected and the descriptor stays
> unwritten. Full stories in [`docs/troubleshooting.md`](troubleshooting.md) → macOS / MoltenVK.
>
> Also remember the asymmetry between the two VUID families: the **non**-update-after-bind limits
> (`maxPerStageDescriptorSamplers`, 16 on MoltenVK) count only sets created *without*
> `UPDATE_AFTER_BIND_POOL_BIT`, while the update-after-bind limits count **every** set of the
> pipeline layout. Budget accordingly.

### The Synchronization Validation layer is NOT enabled — turn it on before hunting artifacts

> [!CRITICAL]
> The engine requests `VK_LAYER_KHRONOS_validation` but **never** requests its synchronization
> checks: there is no `VkValidationFeaturesEXT` / `validate_sync` anywhere in `Vulkan/Instance.cpp`.
> The startup banner tells you exactly what is armed:
>
> ```
> Current Validaiton Enabled:
>   - Core Checks
>   - Stateless Parameter
>   - Object lifetime
>   - Thread Safety
>   - Handle Wrapping        ← no "Synchronization"
> ```
>
> **Consequence:** a clean validation log proves nothing about synchronization. Race conditions,
> missing barriers and missing subpass dependencies are simply not looked for — on **any** platform.
> That is how the swap-chain hazard below survived unnoticed on Windows, Linux and macOS alike.
>
> **Rule: artifacts that look like memory corruption with a clean core-validation log are a
> synchronization hazard until proven otherwise.** Re-run with it enabled:
>
> ```bash
> VK_LAYER_VALIDATE_SYNC=1 ./projet-alpha …
> ```
>
> (`VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT` still works but is
> DEPRECATED since the 1.4.357 SDK, which says so at startup. Proof that it is on: the layer's
> `Current Validation Enabled` list includes **Synchronization**.)
>
> Two things to know when you do. The layer **rejects** the offending submit
> (`VK_ERROR_VALIDATION_FAILED_EXT`), so features that ride on a hazardous submit appear *broken*
> while it is on — the screenshot path is one of them, and that is a measurement artifact, not a
> regression. And its message IDs are `SYNC-HAZARD-*`, not `VUID-*`: a grep for `VUID-` will report
> "zero errors" while hazards are flying past.

### Fixed: swap-chain render pass had no subpass dependency at all (Aug 2026)

> [!CRITICAL]
> **Symptom:** frame-to-frame graphical corruption on macOS, with a perfectly clean core-validation
> log. Under Synchronization Validation, 10 ×
> `SYNC-HAZARD-WRITE-AFTER-READ: vkCmdBeginRenderPass writes to resource, which was previously
> accessed by vkAcquireNextImageKHR`.
>
> **Root cause:** `SwapChain::createRenderPass()` went straight from `addSubPass()` to
> `createOnHardware()` — **no `addSubPassDependency()` call**. Its colour attachment declares
> `initialLayout = UNDEFINED`, so beginning the pass transitions the acquired image, while the
> submit waits on the acquisition semaphore at `COLOR_ATTACHMENT_OUTPUT`. Without an explicit
> external dependency the implicit one uses `TOP_OF_PIPE`, which creates **no execution dependency**
> with that wait: the layout transition was free to run before the image was available.
>
> **Why only macOS showed it:** the bug is a spec gap on every platform. With
> `initialLayout = UNDEFINED` the previous contents may be discarded, so desktop drivers usually
> emit no real transition, or schedule it after the wait anyway — nothing to race. MoltenVK has to
> *emulate* render passes over Metal command encoders, so the transition becomes real work that can
> genuinely precede the wait. **Do not read "it works on Windows" as "it is correct".**
>
> **Fix:** an external dependency with `srcStageMask` covering the wait stages. An *execution*
> dependency is sufficient (`srcAccessMask = 0`): what must be guaranteed is the order between the
> semaphore wait and the transition, not a cache flush.
>
> **Verified:** 10 hazards → 0, no more rejected submits. **File:** `Vulkan/SwapChain.cpp`.

### Open: SwapChain::capture() writes to an image the engine no longer owns

> [!WARNING]
> `SYNC-HAZARD-WRITE-AFTER-PRESENT` — the capture path transitions a **presented** swap-chain image
> out of `PRESENT_SRC` to download it. A presented image belongs to the presentation engine until it
> is **re-acquired**; writing to it (a layout transition is a write) is illegal.
>
> **This is an ownership problem, not a timing one.** A host-side drain (`vkDeviceWaitIdle`) does
> **not** fix it — that was tried and reverted. Capturing `SceneRenderTarget` instead is not
> equivalent either: it holds the HDR buffer *before* tone mapping, so it cannot show what reaches
> the screen.
>
> **Correct fix (not implemented):** capture inside the frame, right after the post-process pass and
> **before** the present, while the image is still acquired — the console command would only arm a
> request and read the result on the following frame.
>
> **Impact today:** none outside Synchronization Validation, where the layer rejects the submit and
> the capture returns nothing. **File:** `Vulkan/SwapChain.cpp::capture()`.

### Fixed: Present semaphore was indexed by frame in flight, not by swap-chain image (Aug 2026)

`VUID-vkQueueSubmit-pSignalSemaphores-00067`, fired on the **first frames** and aborting the
submission with `VK_ERROR_VALIDATION_FAILED_EXT`. Surfaced the day the validation layers were
enabled **on Windows**; the same code had been running clean on Linux for a long time.

```
pSubmits[0].pSignalSemaphores[0] is being signaled by VkQueue ...
Most recently acquired image indices: 0, [1], 2, 0, 0.
Swapchain image 1 was presented but was not re-acquired, so the semaphore may still be in use.
```

That index list **is** the diagnosis: `0, 1, 2, 0, 0` is not a cycle. `vkAcquireNextImageKHR()`
hands back image indices in whatever order the presentation engine chooses — under MAILBOX
(selected on Windows for triple buffering) it repeats and skips freely, whereas under FIFO
(Linux/Mesa) it happens to cycle, which is exactly why the platforms disagreed.

The semaphore signaled by the frame submission and waited on by `vkQueuePresentKHR()` lived in
`RendererFrameScope`, i.e. **one per frame in flight**, selected with `m_currentFrameIndex`,
which advances `+1 % framesInFlight()`. `createRenderingSystem()` sizes the frame scopes from
the swap-chain image count, so the *counts* matched and hid the defect — but the *mapping* was
wrong. The frame slot eventually came back around and re-signaled the very semaphore that the
still-pending present of another image was waiting on.

> [!CAUTION]
> **Why a fence does not save you here.** The frame's in-flight fence proves the *submission*
> completed. It says nothing about the *present*: no fence observes the completion of a
> `vkQueuePresentKHR()` (that is precisely what `VK_KHR_swapchain_maintenance1` exists to add).
> The only proof that a present released its semaphore is the **re-acquisition of the image it
> presented**. Hence the asymmetry inside one frame:
> - **image-available** semaphore → **per frame in flight** (the image index does not exist yet
>   at acquisition time; the fence proves reuse is safe),
> - **present** semaphore → **per swap-chain image** (nothing but re-acquisition proves it).

**Fix:** `Renderer::m_presentSemaphores`, one semaphore per swap-chain image, indexed by the
value `acquireNextImage()` returned. `RendererFrameScope::m_renderFinishedSemaphore` is gone —
the wrongly-indexed primitive was removed rather than left available to be misused again. The
array is owned by the **rendering system** and not by `SwapChain::Frame`, so that it survives
swap-chain recreation: `vkDeviceWaitIdle()` does not retire pending present operations, so
destroying those semaphores on every resize would trade this VUID for a
destruction-while-in-use on the resize path.

**Second defect, same root, fixed in the same pass:** every early `return` placed *after* a
successful acquisition leaked signaled semaphores (and leaked the acquired image, which nothing
but a swap-chain recreation can give back). `Renderer::discardAcquiredImage()` now drains them
with an empty synchronization batch — `Queue::submit(const SynchInfo &)`, no command buffer, a
new engine contract — deduplicated because the caller may already have appended the acquisition
semaphore, signaling the fence back only when it had already been reset. It then declares the
swap-chain degraded. `getCommandBuffer()` can return a null pointer and was being dereferenced
unchecked at that same spot; it is now tested.

> [!TIP]
> **Index discipline.** In `renderFrame()` the acquired value is named `imageIndex`, never
> `frameIndex`. Anything addressed by it (framebuffer, colour image, present semaphore) uses it;
> anything belonging to the frame slot (fence, command pool, per-frame SSBOs and descriptors)
> uses `m_currentFrameIndex`. Equal counts do not make them the same number.

**Files:** `Graphics/Renderer.{hpp,cpp}` (`m_presentSemaphores`, `createRenderingSystem()`,
`discardAcquiredImage()`, `renderFrame()`), `Graphics/RendererFrameScope.{hpp,cpp}`,
`Vulkan/Queue.{hpp,cpp}` (sync-only `submit()`), `Vulkan/SwapChain.{hpp,cpp}` (`present()`
`@warning`). Contract: `src/Graphics/AGENTS.md` § 16 Rule 5.

---

### Fixed: ToneMapping auto-exposure readback — AdaptLum images lacked TRANSFER_SRC usage (Jul 2026)

Enabling HDR on a camera (`Component::Camera::enableHDR(true)`) produced a storm of validation
errors from the auto-exposure metering path — five distinct VUIDs, **one** root cause.

`ToneMapping` reads its 1x1 adaptation target back to a host-visible buffer every frame: it
barriers the image `SHADER_READ_ONLY_OPTIMAL` -> `TRANSFER_SRC_OPTIMAL`, calls
`vkCmdCopyImageToBuffer`, then barriers it back. All of that was correct. But the images came
from `IntermediateRenderTarget::create()`, which hardcoded
`COLOR_ATTACHMENT_BIT | SAMPLED_BIT` — **no `TRANSFER_SRC_BIT`**.

An image can only be transitioned to a layout its usage flags support, so the first barrier was
rejected, the tracked layout stayed `SHADER_READ_ONLY_OPTIMAL`, and everything downstream
cascaded off a stale layout:

| VUID | What it was really reporting |
|---|---|
| `VkImageMemoryBarrier-oldLayout-01212` | the ROOT CAUSE: `newLayout` incompatible with the usage flags |
| `vkCmdCopyImageToBuffer-srcImage-00186` | `srcImage` lacks `TRANSFER_SRC` usage |
| `vkCmdCopyImageToBuffer-srcImageLayout-00189` | declared `TRANSFER_SRC`, actual `SHADER_READ_ONLY` |
| `VkImageMemoryBarrier-oldLayout-01197` | the restore barrier's `oldLayout` matched nothing |

**Fix:** `IntermediateRenderTarget::create()` gained a defaulted `extraUsageFlags` parameter
(0 by default, so the other ~65 call sites are untouched), and `ToneMapping` passes
`VK_IMAGE_USAGE_TRANSFER_SRC_BIT` for its two adaptation targets.

> [!IMPORTANT]
> **Behavioural consequence:** the metered-luminance readback was invalid before this, so the
> auto-exposure loop was fed undefined data. It is now actually driven by the scene luminance —
> expect the exposure of an HDR camera to differ from (and be correct, unlike) the old one.

**Files:** `Graphics/IntermediateRenderTarget.{hpp,cpp}`,
`Graphics/Effects/Camera/ToneMapping.cpp:createEffect()`

---

### Fixed: transient compute descriptor pools missing FREE_DESCRIPTOR_SET_BIT (Jul 2026)

`VUID-vkFreeDescriptorSets-descriptorPool-00312`, fired by the IBL bake on every sky change.
`Vulkan::DescriptorSet::destroyFromHardware()` **unconditionally** calls
`DescriptorPool::freeDescriptorSet()`, so *every* pool whose sets are wrapped in a
`DescriptorSet` needs `VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT` — including the
short-lived ones that were meant to be thrown away whole.

Three pools were missing it: two in `IBLBaker` (the BRDF LUT bake and the per-environment
prefilter/irradiance bake) and one in `XRayAnalyzer`.

The failure also *looked* like something else: `DescriptorPool::freeDescriptorSet()` logged
`"Unable to allocate a descriptor set"` on the free path (copy-paste), so the symptom read as an
allocation failure. The message now says `free` and names the missing flag.

**Files:** `Graphics/Compute/IBLBaker.cpp`, `Graphics/Compute/XRayAnalyzer.cpp`,
`Vulkan/DescriptorPool.cpp:freeDescriptorSet()`. See `src/Vulkan/AGENTS.md`.

---

### Fixed: velocity G-buffer image and DoF focus targets lacked TRANSFER_SRC (Aug 2026)

Two more instances of the exact failure documented in the ToneMapping entry above (read that one
first — same root cause, same VUID cascade off a stale tracked layout):

- **`SceneRenderTarget` velocity image** (`SceneRenderTarget.cpp:createImages()`): it was the
  ONLY G-buffer attachment created without `TRANSFER_SRC_BIT` (color, normals, material
  properties, albedo and depth all had it), yet `PostProcessor::recordBlit()` copies it to the
  grab pass every frame like the others. An oversight from the motion-vectors work: the copy was
  added, the creation flags were not.
- **`DepthOfField` focus targets** (`DepthOfField.cpp:createEffect()`): the 1x1 rack-focus
  ping-pong targets are read back per frame with `vkCmdCopyImageToBuffer` (metered focus
  distance), but the `IntermediateRenderTarget::create()` call did not pass
  `VK_IMAGE_USAGE_TRANSFER_SRC_BIT` — the exact pitfall the `extraUsageFlags` parameter was
  added for, and which `ToneMapping` already did correctly for its twin AdaptLum readback.

> [!WARNING]
> On the NVIDIA driver both paths "worked" silently — the errors only surface with validation
> layers on. When adding ANY readback or image-to-image copy, grep the creation site for
> `TRANSFER_SRC` before assuming the copy is legal. Checklist: readback → `TRANSFER_SRC_BIT` at
> creation, out-of-render-pass barriers around the copy, restore barrier to the layout the next
> consumer expects.

**Files:** `Graphics/SceneRenderTarget.cpp`, `Graphics/Effects/Camera/DepthOfField.cpp`

---

### A screenshot after a fixed `sleep` is not comparable between runs (Sep 2026)

**A freshly loaded scene keeps moving for tens of seconds.** Exposure adaptation, temporal
accumulation (TAA, SVGF) and animation start-up all drift the image well after the first frame.
Measured on `reflexion-debug --demo-options=reflection=post-process`, mean luminance of one crop:

| capture instant | t~4s | t~8s | t~12s | t~16s | t~20s |
|---|---|---|---|---|---|
| mean luminance | 136.5 | 129.8 | 126.8 | 125.9 | 125.7 |

> [!CAUTION]
> ⚠️⚠️ **Two scripts whose delays differ compare two different moments of the scene.** A bench
> capturing at t~4s against a reference captured at t~8s shows a **uniform +7 offset over the
> whole frame** — which reads exactly like a rendering regression. That happened during the RTR
> UBO port: the "regression" was a capture-timing artefact of the measuring script, and the two
> renders were in fact identical. The reverse mistake is just as available: matching sleeps by
> luck and calling it a verified null result.
>
> **Use `tools/demo-capture-bench.py`**: it probes the image until the peak-to-peak spread of the
> last N probes falls under a threshold, then captures. Two runs then agree to **0.229** mean
> luminance instead of 7.171 — and by construction, not by having copied the same `sleep`.
>
> ⚠️ **Shoot the same-run control before reading any pixel diff** (`--control`). On a scene with
> an animated subject the noise floor is enormous: two captures of the SAME run of `reflexion-debug`
> already differ on **59.3 %** of pixels (mean 1.873). Without that control the noise reads as a
> broken render. Conversely, keep a known-different pair around to prove the metric still
> discriminates — a diff that cannot detect a real change is not evidence of "no change".

**Two traps inside the measurement loop itself:**

> [!CAUTION]
> ⚠️⚠️ **The engine names a capture with a unix timestamp in SECONDS**
> (`~/.local/share/LNIsle/<app>/captures/1788369068.png`). Two screenshots taken within the same
> second write the **same file**, the second silently overwriting the first. Code that identifies
> a capture by its path alone then reports "no capture produced" while the engine did write one —
> measured, and it aborted a bench run. Compare `(path, st_mtime_ns, st_size)`.
>
> ⚠️⚠️ **A convergence test on consecutive deltas latches onto false plateaus.** Exposure
> adaptation moves in steps: the luminance sits perfectly still for one probe, then jumps again.
> A pairwise criterion converged two runs of the SAME binary at 128.40 and 127.19 (a 1.2 gap)
> because one run saw `delta 0.000` followed by `delta 0.483`. Test the **peak-to-peak spread of
> a window** of at least 3 probes instead.

**Files:** `tools/demo-capture-bench.py`, `AGENTS.md` § "When you need to verify a rendering change"

---

### Fixed: RTR was dead on min-spec — 148-byte push constant range (Sep 2026)

`RTR::TracePushConstants` was **148 bytes**, above the 128-byte Vulkan minimum guarantee for
`maxPushConstantsSize` and the only block in the engine over the floor. On a device exposing
exactly 128 — part of the AMD/Intel fleet — `PipelineLayout::create()` returned `false`, so
**RTR was never created and every scene declaring it silently lost its reflections**. It read
144 bytes before `b32f22d8` added `coneScale`, so it had been over the floor for longer than that.

The engine had been printing it all along, on every RTR pipeline layout build:

> `A push constant range ends at 148 bytes, above the 128-byte Vulkan minimum guarantee ! This pipeline layout will fail to create on min-spec devices.`

**Fix:** the trace pass reads `TraceFrameUBOData` from a per-frame UBO at set 1 binding 5, with
the **member list and order unchanged** — the std140 offsets coincide exactly with the C++ ones,
verified member by member against the emitted SPIR-V, and pinned by 13 `static_assert`s. Not one
line of the shader body changed. Details and the offset table:
`src/Graphics/AGENTS.md` § *RTR followed, for a defect that was already live*.

> [!CAUTION]
> ⚠️⚠️ **The failure is invisible on this workstation and on every NVIDIA GPU.** NVIDIA exposes
> 256 bytes, so both of the owner's machines took the `TraceWarning` path and RTR worked. Only a
> min-spec device takes the `TraceError` + failed-layout path. **Verifying this class of fix here
> means reading the ABSENCE of the warning in the log, not looking at the render.**
>
> ⚠️⚠️ **`reflexion-debug` cannot be read with a pixel diff.** It carries an ANIMATED dragon, so
> two runs of the SAME binary already differ on **59.3 %** of pixels (max 221, mean 1.873). The
> pre/post-port delta measured 84.6 % / mean 1.150 — *below* the same-binary control. Shoot the
> control first, or the noise reads as a regression.
>
> ⚠️ **A UBO here costs nothing measurable.** `vkCmdPushConstants` ran once per draw, not per
> pixel, and the values are uniform across the pass, so both forms land in scalar registers.
> `RTREffect/trace` cumulative average over ~2500 frames: 0.521 ms before, 0.519 / 0.522 ms after.
> Untouched passes drifted more between runs (`ScenePass` 1.544 / 1.473 / 1.483). Do not use "it
> would be slower" as a reason to keep a block over the floor.

**Verified:** projet-alpha cascade builds, the 128-byte warning is gone, 0 VUID (RTX 3070 Ti),
emeraude-base 2045/2045.

**Files:** `Graphics/Effects/Lighting/RTR.{hpp,cpp}`

---

### Fixed: ContactShadows drew a FACETED shadow terminator — tMin used as a normal bias (Sep 2026)

**Symptom (owner report):** an "ugly shadowed staircase" across the top of the DamagedHelmet
dome — large, axis-aligned, right-angled steps, not noise. Reproduce with
`--load-demo=asset-loader --demo-options=asset=Models/DamagedHelmet/glTF-Binary/DamagedHelmet.glb`.

**Attribution, measured — three effects share that stack (RTGI, RTAO, ContactShadows), so it
was A/B'd, not assumed:** removing `ContactShadows` from the stack removes the staircase
entirely and nothing else changes. Then, term by term:

1. **Not the denoiser.** Its PCSS-lite blur radius scales with the hit distance
   (`cshdwRadius = maxBlurRadius * hitDist`) and early-outs below half a texel, so it is a
   pass-through on exactly the shadowed pixels. Forcing the radius to 0 left the staircase
   **unchanged** — the artefact is in the MASK.
2. **Not a screen-space grid.** The mask, visualised directly (`em_Color.rgb = vec3(shadow)`
   in the combine snippet), showed steps of 30–70 px where a half-res texel is 2 px.
3. **Self-intersection with the helmet's own triangles.** Raising the bias ×10 collapsed the
   staircase to a smooth curve.

**Root cause:** the bias was handed to `rayQueryInitializeEXT` as **`tMin`** — a distance along
the LIGHT direction — while the effect's own parameter was named `normalBias`. `normalTex` was
declared in the GLSL, bound by the renderer, written to the descriptor every frame, and
**never sampled**: the normal-offset machinery was never wired. At a terminator the light is
grazing by definition, so advancing along it never leaves the surface and the ray re-hits the
neighbouring facets — the terminator follows the MESH, which is what the staircase is.

Secondary, same pass: the depth was read with `texture()` at half resolution, where `vUV` lands
exactly on the corner of a 2×2 full-res block, so **every** pixel reconstructed its origin from
the average of four non-linear depths — a surface that does not exist.

**Fix (`Graphics/Effects/Lighting/RTContactShadows.{hpp,cpp}`), aligned on RTAO:**
`texelFetch` for depth AND normals; world position reconstructed from the FETCHED texel's centre
(not `vUV` — half a full-res texel apart); view→world normal via the inverse view rotation;
`rayOrigin = worldPos + worldNormal * adaptiveBias` with `tMin` a constant 0.001; adaptive bias
gaining RTAO's grazing term `min(1 / NdotV, 10)`.

**Numbers** (axis-aligned steps ≥ 4 px along the mask terminator, same camera pose):

| Variant | Steps ≥ 4 px | Flat boundary |
|---|---|---|
| before (tMin = bias 0.01) | **19** | 72.3 % |
| tMin raised ×10 — the trap | 2 | 47.8 % |
| **after (normal offset, bias 0.01)** | **0** | 47.9 % |

> [!CAUTION]
> ⚠️⚠️ **Raising `tMin` is not the fix, it is the trap.** It hides the staircase by skipping
> everything within the bias distance — including the near occluders a contact shadow exists to
> draw (peter-panning). The middle row above looks like a fix and costs the effect its purpose.
>
> ⚠️⚠️ **A binding that is declared, bound and written is NOT a binding that is read.** Every
> external sign said the normals were wired. Only grepping for the READ (`normalTex` appears
> once in the file, in its own declaration) showed the two halves were never connected. Compare
> against the sibling that works: `RTAO.cpp` samples it at line ~120.
>
> ⚠️ The push constants could not hold the inverse view rotation (132 bytes > the 128-byte
> minimum guarantee), so the pass moved to a per-frame UBO at set 1 binding 2. See
> `src/Graphics/AGENTS.md` § "ContactShadows reads its per-frame data from a UBO".

**Verified:** projet-alpha cascade builds, 0 VUID with the validation layers on, RTX 3070 Ti;
emeraude-base 2045/2045.

**Files:** `Graphics/Effects/Lighting/RTContactShadows.{hpp,cpp}`

---

### Fixed: RT post-process effects drew before the TLAS existed (Aug 2026)

During the first frames of a scene (the TLAS is built asynchronously) — or in a scene with no
RT-eligible geometry at all — the four RT effects (RTR, RTGI, RTAO, ContactShadows) still
recorded their trace passes:

- RTR/RTGI/RTAO bind set 0 from `Renderer::rtDescriptorSet()` **only if non-null**, then drew
  anyway → `VUID-vkCmdDraw-None-08600` (set #0 never bound), undefined behavior in the shader's
  ray queries.
- ContactShadows binds its own per-frame set but only WRITES the TLAS binding when the TLAS
  exists → `VUID-vkCmdDraw-None-08114` (descriptor never updated).

**Fix — contract improvement, single site:** `Renderer::isRayTracingReady()` (TLAS non-null,
created, RT descriptor sets allocated) joined the `requiresRayTracing()` skip gate in
`PostProcessor::executeIndirectPostProcessEffects()`. When not ready, RT effects are skipped for
the frame exactly like the existing device/settings gates: the chain forwards the previous
output, and the effects contribute from the first frame the TLAS is consumable.

> [!NOTE]
> The per-effect `if (rtDescSet != nullptr)` binds remain as defense in depth, but the chain
> gate is the contract: an RT effect's `execute()` can assume a consumable TLAS.
> **Since 2026-11-15** (scenes doc 14 § *The session, the frame, the effect family*) the contract is carried by the
> types: `Renderer::isRayTracingReady()` and `rtDescriptorSet()` are gone, the gate is the single
> `PostProcessStack::canOccupantRun()`, the frame's set travels in `FrameContext::rayTracing` (a reference inside) and
> the traced family binds it in ONE place (`AbstractRayTracedEffect::bindTraceSets()`), without a test.

**Files:** `Graphics/Renderer.{hpp,cpp}:isRayTracingReady()`,
`Graphics/PostProcessor.cpp:executeIndirectPostProcessEffects()`

---

### Fixed: SkinnedGeometryProcessor leaked its compute pipeline at device destroy (Aug 2026)

At shutdown, validation reported `VUID-vkDestroyDevice-device-05137` for a
DescriptorSetLayout + PipelineLayout + Pipeline trio, the engine reported 4 live references on
the device smart pointer, and — the giveaway — the wrappers logged
`"No device to destroy ..."` **after** `*** Core level terminated ***`.

`Renderer::onTerminate()` released the acceleration-structure builder, RT descriptor sets, MDI,
swap chain... but never `m_skinnedGeometryProcessor` (since 2026-11-15 the ray-tracing sub-service owns it and its `onTerminate()` releases all its parts — the trap below is closed by construction) (which owns the RT-skinning compute
pipeline + layouts). The unique_ptr survived until `~Renderer` — long after `m_device.reset()` —
so its Vulkan objects had no device to be destroyed against.

> [!IMPORTANT]
> **Rule:** every Renderer member that owns Vulkan objects MUST be explicitly reset in
> `Renderer::onTerminate()` (after the `waitIdle` + deferred-destructor flush, before
> `m_device.reset()`). Leaving it to the destructor is a guaranteed device-child leak. Symptom
> signature to recognize it instantly: `05137` at `vkDestroyDevice` + wrapper errors printed
> AFTER Core termination.

**Files:** `Graphics/Renderer.cpp:onTerminate()`

### Fixed: a descriptor set skipped at binding shifted every following set (Aug 2026)

`VUID-vkCmdBindDescriptorSets-pDescriptorSets-00358` then
`VUID-vkCmdDrawIndexed-None-08600`, on the **first frames only**, in the `reflexion-debug`
values `reflection=camera-once` and `camera-continuous` (the two probe-camera reflection modes — the modes that render the scene
into a cubemap **at scene build time**):

```
pDescriptorSets[0] being bound is not compatible with overlapping descriptorSetLayout at
index 1 ... layout has 1 total descriptors, but the bound one has 3 total descriptors.
... at index 2 ... has 3 total descriptors, but the bound one has 4928 total descriptors.
The VkPipeline statically uses descriptor set 3, but all sets 0 to 3 are not compatible ...
```

The count ladder **is** the diagnosis: 1 → 3 → 4928 is the skinning SSBO, the material and
the bindless array, each landing one slot too low. The recording code walked the sets with a
running `setOffset++` counter, so skipping ONE set shifted every set after it.

The skipped set was `PerModel` (skinning) on the animated glTF dragon. Its two conditions had
diverged:

| | Condition | Owner | When |
|---|---|---|---|
| Pipeline layout (sealed) | `SkeletalDataTrait::hasSkeletalData()` | the **renderable** | as soon as the resource is loaded |
| Binding | `hasSkinningResources()` | the **instance** | first `processLogics()` (LOGIC thread) |

A probe cubemap renders before the first logic tick, so the layout declared the set the
instance did not own yet. Two more traps compounded it: the program cache lives on the
**renderable** (shared by every instance), so a second instance of the same skeletal mesh was
declared ready on the first one's cached program and never created its own descriptor sets;
and `getReadyForShadowCasting()` is a separate entry point from `getReadyForRender()`.

**Fix** (`Graphics/RenderableInstance/Abstract.{hpp,cpp}`, `Scenes/Component/Visual.cpp`):

1. `prepareSkinningResources()` at the top of `getReadyForRender()` **and**
   `getReadyForShadowCasting()` — render thread, same instant as the layout sealing. Removed
   from `Scenes::Component::Visual` (which keeps the animator and the pose upload).
2. `isReadyToRender()` / `isReadyToCastShadows()` answer **false** while
   `isMissingSkinningResources()` — a renderable-level cached program never makes an instance
   ready on its own.
3. Every set is now bound at the index the sealed layout **declares**
   (`program->setIndexes().set(SetType::X)`), never at a running counter, in all three
   recording paths. A declared set with no resource drops the draw and reports once
   (`traceMissingDescriptorSet()`) instead of silently shifting the others.

> [!IMPORTANT]
> **Rule:** every descriptor set has TWO conditions — one at generation, one at binding — and
> they must be equivalent BY CONSTRUCTION. When one is a property of the renderable and the
> other a property of the instance, they will diverge. The full table lives in
> `@src/Saphir/AGENTS.md` § "Descriptor set binding contract".

**Reproduce:** `./projet-alpha --load-demo reflexion-debug --demo-options reflection=camera-continuous` with the
validation layers on; the errors fire in the first second, then never again.

**Files:** `Graphics/RenderableInstance/Abstract.cpp` (`prepareSkinningResources`,
`isMissingSkinningResources`, `traceMissingDescriptorSet`, the 3 binding paths),
`Scenes/Component/Visual.cpp:processLogics()`

### Fixed: a queue family release is a ONE-SHOT token (Aug 2026)

`VUID-vkQueueSubmit-pSubmits-02207` ×20 in `animation-debug`, each one killing its submission
with `VK_ERROR_VALIDATION_FAILED_EXT`:

```
contains a VkBufferMemoryBarrier that acquires ownership of VkBuffer 0xaa… for destination
queue family 0, but no matching release operation was queued for execution from source
queue family 1.
  → Queue submit failed ! → BLAS build command submission failed !
  → Unable to build the refit-able BLAS for skinned geometry !
```

Instrumenting `buildBLAS()` gave the answer in one line: the SAME vertex/index buffer pair
built twice, the first build succeeding, the second failing forever (retried every frame).
Two instances of the same skeletal mesh (the two foxes) each build their own refit-able BLAS
from the same source vertex buffer.

`BufferTransferOperation` recorded the ownership RELEASE at upload and left the ACQUIRE to
"whatever command first reads this buffer on the graphics queue" — while
`AccelerationStructureBuilder::buildBLAS()` recorded that acquire **unconditionally, on every
call**. The first consumer matched the release; every consumer after it acquired into the void.

**Fix** (`Vulkan/BufferTransferOperation.{hpp,cpp}`, `Vulkan/TransferManager.cpp`,
`Vulkan/AccelerationStructureBuilder.{hpp,cpp}`): both halves now live in the SAME operation,
in the two-step shape `ImageTransferOperation` already used — transfer queue copies and
releases (signals a semaphore), graphics queue acquires (waits that semaphore, signals the
operation fence). `buildBLAS()` records a plain memory barrier and no acquire at all.

> [!IMPORTANT]
> **Rule:** a queue family ownership transfer is a PAIR, and the pair belongs to one operation.
> Never leave the acquire to an unnamed "first reader" — nothing enforces "first", and the
> second reader is a validation error that costs you the whole submission. The invariant to
> hold on to: *once uploaded, a buffer belongs to the graphics family.*

**Bonus fact the fix exposed:** the raster path reads those same buffers on the graphics queue
and never acquired anything — it was relying on the ownership being transferred by someone
else. Pairing at upload time closes that hole too.

**Measured:** `animation-debug` goes from 20 validation errors to 0, both foxes get their
skinned BLAS (they now log twice instead of once), and terrain load time is unchanged
(6.89/7.10/6.89 s with the fix vs 7.09/7.09/6.88 s without — the extra graphics submission per
upload does not show).

**Files:** `Vulkan/BufferTransferOperation.cpp:transfer()`,
`Vulkan/AccelerationStructureBuilder.cpp:buildBLAS()`

---

### Fixed: the auto-exposure EMA had no sanitisation — one corrupt frame blew the screen white FOREVER (Aug 2026)

**Symptom (macOS only):** the tone mapping saturates to a blown-white frame and **never
recovers**. Toggling HDR off/on restores it, and looking at the sky breaks it again *suddenly*.
The auto-ISO readout in the physical-camera panel (Shift+F2) stays empty ("metering...")
indefinitely. Core validation and **Synchronization Validation are both clean**.

**Measured chain of causality** (do not re-derive it, these numbers are reproducible):

| Probe | Reading | Meaning |
|---|---|---|
| `adaptedLogLum` | `-9.203` = `log(1e-4)` exactly | the luminance chain measures **pure black** |
| resulting multiplier | `0.104 / 1e-4` = 1041, clamped | pinned against `maxExposure` -> white |
| `isnan/isinf(hdrColor)` boolean probe | 0 over the whole frame | the HDR input is **finite**; the scene is innocent |
| `isnan/isinf(adaptedLogLum)` | 1, flat, latched | the pollution is born **inside the chain** |
| `halfBits` of the history | `0x7E00` | a canonical quiet **NaN**, latched forever |
| `textureSize(inputTex,0).x` carried down the chain | **2320** instead of 2560 | a per-draw CONSTANT arrives corrupt: the chain samples **corrupt video memory** |
| `deltaTime` | 0.015-0.035 s throughout | innocent |

**Root cause — two independent defects, one visible failure.**

1. **The EMA is an infinite-impulse filter with no validity check.** A single non-finite sample
   poisons it permanently: `Inf - Inf = NaN`, and no weight ever removes a NaN. `resetHistory`
   guarded only the *first* frame after creation, which is exactly why recreating the effect
   (toggling HDR) "fixed" it every time. So a **transient** glitch became a **permanent** one.
2. **`clamp()` on a NaN is undefined and hardware-dependent.** On this path a NaN came out as the
   ISO **ceiling** — the brightest possible exposure — which is what actually painted the frame
   white. The failure direction was the worst possible one.

**Fixes (`Graphics/Effects/Camera/ToneMapping.cpp`):**

- The adaptation pass validates its measurement against a physical log-luminance window and,
  when it fails, **HOLDS the previous adapted value** instead of mixing it in. The exposure now
  shifts slightly during a glitch instead of being destroyed, and self-heals on the next good
  frame. A poisoned *history* snaps back rather than staying stuck.
- The saturation is a **NaN-deterministic select** instead of `clamp()`: an unusable measurement
  now lands on the ISO **floor** (dark, recoverable, highlights preserved) rather than the ceiling.
- The rejection is **counted and surfaced** (`ToneMapping::meteredRejectedCount()`, shown in the
  Shift+F2 panel) so the guard is a **detector**, not a mask.

> [!CAUTION]
> **Do NOT write this guard with `isnan()` / `isinf()`.** Metal is compiled with fast math, under
> which those intrinsics may be folded away — that is precisely how the NaN survived every
> existing guard on macOS. Use a **RANGE TEST**: every comparison against a NaN is false, so a
> bounds check rejects NaN and Inf *without* depending on finite-math intrinsics, and it
> additionally rejects finite-but-absurd values — which is what sampled corrupt memory actually
> looks like (see the 2320 row above). This applies to every temporal/accumulating buffer in the
> engine, not just this one.

> [!IMPORTANT]
> **A reduction pass must ask for an explicit LOD.** The luminance extract pass minifies (it
> reads a full-resolution HDR buffer into a half-resolution target), so `texture()` derives a
> mip level from derivatives — meaningless for a reduction, and a live hazard on a single-mip
> image. The whole chain now uses `textureLod(..., 0.0)`. (That chain is gone since 2027-01-02: the meter is a compute
> histogram of every texel, graphics doc 13-12 § 49. The rule stays for every other reduction.)

> [!WARNING]
> **This is a MITIGATION, not the root cause.** The `2320` measurement proves the luminance chain
> samples corrupt video memory, and the same corruption shows up as green blocks in the frame
> (reported since the photometry rework). Synchronization Validation is **verified active** — the
> positive control is the still-open `SYNC-HAZARD-WRITE-AFTER-PRESENT` on the screenshot path,
> which it does report — and **clean** on the render path, so the corruption sits below what the
> Vulkan layers can see: MoltenVK/Metal. Hunt it with Metal API Validation
> (`MTL_DEBUG_LAYER=1`, `MTL_SHADER_VALIDATION=1`), `MVK_CONFIG_DEBUG=1`, and an Xcode GPU frame
> capture (Xcode works on Metal, RenderDoc does not). **Do not re-investigate:** resolution and
> the downsample chain (identical at framebuffer 1280x720, the size Windows uses for the same
> window — macOS runs 2x Retina, 2560x1440), the descriptor writes (image/view/**sampler** handles
> and `imageLayout` byte-identical at both write sites), `deltaTime`, the portability subset (it
> IS enabled and its features ARE requested), and explicit-LOD sampling.

> [!IMPORTANT]
> **CONFIRMED MoltenVK-ONLY (Aug 2026).** The rejection counter this fix introduced was read from the
> SAME commit on both platforms: **~2 rejections per second on the Apple M2, exactly 0 on Linux after
> a full rebuild**. The engine's Vulkan usage and CPU-side logic are therefore sound — this is not a
> cross-platform bug wearing a macOS mask. The counter is also the **exit criterion** for the
> remaining work: the corruption is fixed when it stays at 0 on the M2, not when a screenshot happens
> to look clean. See [`docs/troubleshooting.md`](troubleshooting.md) -> "Blocky corruption on macOS".
>
> **CLOSED (Aug 2026):** the root cause the counter was pointing at is found and fixed — the
> post-process chain's reliance on `VK_SUBPASS_EXTERNAL` dependencies alone, a race in MoltenVK's
> inter-encoder translation. See the dedicated entry below ("chained post-process passes relied on
> EXTERNAL subpass dependencies alone"). The counter stays: it is the permanent regression metric
> for the post-process recording path.

**Verified:** `--load-demo=reflexion-debug --demo-options=reflection=camera-continuous` on an M2 goes from a fully blown
frame with no ISO readout to a correctly exposed one reporting `metered: ISO 199 | scene avg
1902.2 nits`, with `5 metered frame(s) rejected as implausible - held` counted rather than fatal.

**Files:** `Graphics/Effects/Camera/ToneMapping.{hpp,cpp}`, `Core.cpp` (panel readout)

---

### Fixed: the auto-exposure's EMA history was a half float — the meter froze in a frame-rate band (2026-12-06)

**Symptom.** The same static scene metered differently by machine, frame rate and history, each launch to the
digit: sky-lab at noon froze at 2 164 nits uncapped (~650 FPS), 2 981 capped at 390 FPS, 3 052 on a window (RTX 3070
Ti, 2026-12-03); 4 726 to 5 314 on Windows (2026-10-25). `setPreExposureOverride()` did not move it.

**Mechanism.** `ToneMapping`'s adaptation pass moves the adapted ln-luminance by Δ · (1 − e^(−dt · speed)) per frame
and stored it in the 1×1 AdaptLum ping-pong, `R16G16B16A16_SFLOAT`. Near ln L = 8 a half float's spacing is 2^-7:
any step under half of it rounds back to the previous value, and the EMA stops for good. The step shrinks with dt,
so the band widens with the frame rate (about ±1.8 in ln at 900 FPS, ±10 % at 47 FPS). A launch climbing from its
start transient froze at the first value where the step fell under that limit: 0.8 to 1.3 EV short of the target.

**Fix (`ToneMapping::create()`).** The two adaptation targets are `R32G32_SFLOAT` (red = the adapted ln-luminance,
green = the rejection flag); the CPU readback reads two floats (`Math::halfToFloat` left that path). Same 8 B texel,
same 8 B readback slot. The measurement chain (extract, reductions) stays `RGBA16F`: its rounding is per frame, never
summed.

**Proof.** Run `docs/rundb/2026-12-06-rtx-3070-ti-auto-exposure-dead-band-fix.md`: ten launches, 48 FPS and ~720
FPS, starting at noon or climbing from the night sky, all converge to 5 355.13-5 355.76 nits (0.012 %), 0 VUID.
The same protocol on the peers (2026-12-07): macOS, Apple M6 on MoltenVK, ~370 against ~41 FPS, 0.0065 % (run
`2026-12-07-apple-m6-auto-exposure-dead-band-fix.md`); Windows, RTX 3500 Ada, ~700 against 48 FPS, 0.0053 %, the
same 5 355 nits as Linux (run `2026-12-07-rtx-3500-ada-auto-exposure-dead-band-fix.md`).

**What it had cost.** The photometric series measured again with the fix (run
`2026-12-07-rtx-3070-ti-photometric-chain-after-dead-band-fix.md`): the scenes that ran fast had been metered too dark
and exposed too bright — the noon sky by 1.2 EV (image mean 165.8 → 117.0 / 255), the sea by 0.4, the GI bench by
0.3; the scenes under 50 FPS by under 0.03 EV.

**Residue.** Float32 has the same band, 2^-20 wide near ln L = 8.6: at ~700 FPS the step stops about 1e-4 relative
short of the target (Linux 5 355.13-5 355.25 uncapped against 5 355.76 at 48 FPS, Windows the same), about 0.0002 EV.
Negligible; it is why the uncapped readings creep and differ in the last digits from launch to launch.

> [!IMPORTANT]
> **An accumulated quantity is never stored in a half float**: an EMA, a running sum, a temporal history moved by a
> small per-frame weight. A half float bounds the range of a VALUE well (pre-exposure, `subsystems/graphics/
> 41-scene-colour-pre-exposure.md`) but not the precision of an INCREMENT: the smallest step that survives is the
> value × 2^-11, and a step shrinking with dt vanishes on a fast machine first. Store the history in float32, or
> prove the per-frame step stays above half the spacing at the highest frame rate.

**Files:** `Graphics/Effects/Camera/ToneMapping.{hpp,cpp}`

---

### Fixed: the tone mapping never declared requiresHDR — the HDR buffer vanished under it (Aug 2026)

**Symptom (found on macOS, latent everywhere):** un-ticking the LAST enabled effect that happened
to require HDR turns the whole frame into a **uniform grey/white framebuffer**, while HDR (tone
mapping) is still ticked. Which effect triggers it depends on what else is on — it was reported
first as "the bloom does it", then as "no, the motion blur does it", which is the signature of an
aggregate requirement rather than one effect's bug.

**Root cause:** the scene render target's colour format is chosen from the stack's AGGREGATE
requirement (`Renderer::recreateSceneTarget()` via `PostProcessor::cachedRequiresHDR()`), and that
requirement is re-evaluated every time the camera materializes or retires an effect
(`PostProcessStack::syncCameraEffects()`). `ToneMapping` inherited `requiresHDR() == false`, so the
HDR buffer was only ever held up by whichever OTHER effect was enabled — `VeilingGlare`, `MotionBlur`,
`TAA`, `SSR`, `SSGI`, `RTR`, `AtmosphericFog`, `LensFlare` or `VolumetricLight` all declare it.
Turn the last of them off and the scene target drops to the 8-bit swap-chain format underneath a
still-active tone mapper: photometric radiance of a few thousand nits clamps to 1.0 everywhere.

That is exactly the failure the on-demand chain in `Renderer::render()` was written to prevent —
its own comment says *"the raw photometric radiance reached an LDR swap-chain — pure white in
daylight, pure black at night"*. The guard existed; the effect that needs it did not ask.

**Fix:** `ToneMapping::requiresHDR()` returns `true`. Converting linear HDR radiance into a
display-referred image IS what the effect does, so it must pin the requirement itself.

> [!IMPORTANT]
> **Rule for every new effect: `requires*()` describes what YOUR pass reads, and nothing else.**
> Never rely on a sibling effect to hold a resource up for you. The set is aggregated and
> re-evaluated at runtime, so any requirement you leave undeclared is a resource that disappears
> the moment the user unticks something unrelated.

**Verified:** with bloom AND motion blur off, the log still reports
`Scene render target created (2560x1440, format: R16G16B16A16_SFLOAT)` and the frame is correctly
exposed, where it was a flat grey before.

**File:** `Graphics/Effects/Camera/ToneMapping.hpp`

---

### Fixed: shadow maps and render-to-texture kept BY_REGION dependencies (Aug 2026)

`IntermediateRenderTarget::createRenderPass()` carries a long CRITICAL note on why its
write->read dependency must **not** be `VK_DEPENDENCY_BY_REGION_BIT`. Two render passes were
missed when that was fixed, and both are consumed non-locally:

| Render pass | Consumed by | Why by-region is wrong |
|---|---|---|
| `RenderTarget/ShadowMap.hpp` | every lit draw, sampled with **PCF** | a PCF tap reads a NEIGHBOURHOOD, and from arbitrary world positions |
| `RenderTarget/Texture.hpp` | reflections / environment probes | a cubemap is sampled in ARBITRARY directions |

A by-region dependency only orders the *matching* framebuffer region, so a neighbouring tile may
not be written yet when it is read. All four dependencies (both directions, both files) now use
`dependencyFlags = 0`.

> [!WARNING]
> **Metal is genuinely tile-based, so MoltenVK HONOURS the region restriction** where desktop
> drivers quietly widen it. Expected symptom when it bites: oblique blocks of stale frame-N-1
> content in the GPU's tile order, worst during motion. This is why "it works on Windows" proves
> nothing here — the same warning as the swap-chain dependency entry above.
>
> **`reflexion-debug --demo-options=reflection=camera-continuous` exercises it hard:** that value is
> `CameraContinuous`, which re-renders the probe cubemap **every frame, six faces**.

**Files:** `Graphics/RenderTarget/ShadowMap.hpp`, `Graphics/RenderTarget/Texture.hpp`

---

### Reduction passes must sample with an explicit LOD (Aug 2026)

Generalised from the tone-mapping fix above and now applied to `VeilingGlare` as well (all 26 sample
sites: the 13-tap downsample, the 9-tap upsample tent, the material-properties fetch and the
composite).

Every sample in a post-process reduction chain is a **fixed-level read of a single-mip image**, so
the mip level is never something the shader should be deriving from derivatives. It is not
cosmetic: a downsample pass MINIFIES, which pushes the implicit LOD near 1, and on MoltenVK that
was measured returning **ZERO** on a single-mip image — the defect that made the luminance chain
meter a black scene and pin the exposure to the ISO ceiling.

**Use `textureLod(tex, uv, 0.0)` (or `texelFetch`) in any downsample/upsample/gather pass.** Plain
`texture()` is only appropriate where the read is genuinely 1:1 with the target.

**Files:** `Graphics/Effects/Camera/VeilingGlare.cpp`, `Graphics/Effects/Camera/ToneMapping.cpp`

---

### Fixed: skinned meshes collapsed on ~1/3 of the frames on MoltenVK — the skinning SSBO shared a VMA block (Sep 2026)

> [!CRITICAL]
> **On MoltenVK, a descriptor-referenced host-visible buffer must not share its VkDeviceMemory.**
> A VMA block is one `MTLBuffer`; MoltenVK tracks the Metal argument-buffer residency
> (`useResource:stages:`) per `MTLBuffer` from the stage flags of the LAST descriptor binding that
> referenced it (KhronosGroup/MoltenVK#1870, open). The skinning SSBO (VERTEX|COMPUTE) sharing a
> block with the instance-transforms SSBO (VERTEX) and the RT SSBOs (FRAGMENT) was left
> non-resident for the vertex stage on a random ~1/3 of the frames: every bone read zero, the
> whole Paladin — four Visuals and its cast shadow — collapsed to its origin, and the frame after
> it was fine again. The rate was decided at launch by memory placement (identical launches: 33 %,
> 25 %, 0 %, 17 %), which is why the Fox next to it never showed it and why Linux/Windows never did.
>
> **Fix:** `Buffer::setDedicatedMemory(true)` on the skinning SSBO when the device advertises
> `VK_KHR_portability_subset` (`RenderableInstance::Abstract::createSkinningResources()`): 0 % on
> 4/4 launches against ~2/3 of 22 launches without. **Two rules survive it:** (1) any macOS
> flicker bench needs SEVERAL launches — one clean run is a coin toss; (2) the discriminating
> experiment was `VMA_ALLOCATION_CREATE_DEDICATED_MEMORY_BIT` on every host-visible buffer, NOT
> the driver version (1.4.2 reproduced it), NOT a host/GPU race (`vkDeviceWaitIdle()` before the
> write still reproduced it), NOT the section index. Full story in
> [`docs/troubleshooting.md`](troubleshooting.md) → macOS / MoltenVK.

### Fixed: chained post-process passes relied on EXTERNAL subpass dependencies alone — a race on MoltenVK (Aug 2026)

> [!CRITICAL]
> **A `VK_SUBPASS_EXTERNAL` dependency is NOT a reliable inter-encoder barrier on MoltenVK.**
> The whole post-process chain (motion blur 4 passes, bloom 10, auto-exposure) had zero explicit
> `vkCmdPipelineBarrier` — every write→read ordering between back-to-back render passes rested on
> the IRT's external subpass dependencies. Formally correct Vulkan: core validation AND
> Synchronization Validation are clean, which is precisely why the defect was invisible to every
> Vulkan-level sweep. On Metal each render pass is its own command encoder, and MoltenVK's
> translation of those dependencies left the encoders racing on Apple M2.
>
> **Symptoms (the LAST two classes of the macOS blocky corruption):** displaced 64 px blocks
> around moving objects (motion-blur gather reading a partially-written NeighborMax tile image),
> green blocks (bloom chain reading uninitialized `DONT_CARE` memory), auto-exposure metering
> rejections (~2/s on M2, 0 on Linux, same commit).
>
> **The decisive measurement:** `MTL_DEBUG_LAYER=1` fired **no assertion** yet its serialization
> **suppressed the corruption completely** — a timing race below the Vulkan layers, proven in one
> run. (Metal API Validation validates encoder usage, but its overhead also serializes encoder
> scheduling — remember it as a *suppressor probe*, not only a validator.)
>
> **Fix:** `IndirectPostProcessEffect::recordFullscreenPass()` emits an explicit write→read image
> barrier (no layout change, `SHADER_READ_ONLY → SHADER_READ_ONLY`) after `endRenderPass()`.
> One site covers all 14+ chained passes; redundant and free on conforming desktop drivers.
>
> **Rules that follow:**
> - Any pass recorded outside `recordFullscreenPass()` whose output is sampled by a later pass
>   must emit the same barrier itself.
> - "Synchronization Validation is clean" proves the **Vulkan** level only. On macOS, always add
>   the `MTL_DEBUG_LAYER=1` suppressor probe to the diagnostic matrix: validation-clean +
>   suppressed-by-debug-layer = translation-level race, fix with an explicit barrier.
> - The regression metric is `ToneMapping::meteredRejectedCount()` — it must stay at 0 on the M2
>   after any change to the post-process recording path.
>
> **Verified:** counter pinned at 0 through an active session (camera motion, all effects on,
> no validation layers) where the pre-fix build accumulated 8 rejections within seconds; user
> confirmed zero visual glitches. **File:** `Graphics/IndirectPostProcessEffect.cpp`.

---

### Fixed: probe self-sampling is a GPU FAULT on Apple Silicon — the populate gate now auto-excludes (Aug 2026)

> [!CRITICAL]
> **A draw that samples the image it is being rendered into does not just glitch on macOS — it
> faults the GPU.** `basic-scenery`'s bronze sphere sampled its own environment probe while being
> rendered INTO that probe (the demo never called `excludeFromRendering()`). On Apple M2 the
> feedback draw triggered a GPU error/recovery: macOS discarded every in-flight command buffer
> (`kIOGPUCommandBufferCallbackErrorInnocentVictim` — the innocents die with the offender), MoltenVK
> reported `VK_ERROR_DEVICE_LOST`, and the engine limped through a cascade of secondary failures
> (`vkResetFences` rejected on the in-flight fence — "the fence must be destroyed", every later
> IRT/effect creation failing) into a segfault. On desktop drivers the same feedback loop merely
> reads stale texels, which is why the demo "worked" on Linux/Windows for months.
>
> **Diagnostic signature:** a burst of `VUID-vkCmdDrawIndexed-imageLayout-00344` ("layout
> SHADER_READ_ONLY_OPTIMAL doesn't match previous known layout COLOR_ATTACHMENT_OPTIMAL") on a
> sampler variable, immediately followed by `Lost VkDevice ... (victim of GPU error/recovery)`.
> The named sampler tells you WHICH texture; the layout mismatch tells you it is being sampled
> mid-render-pass. Everything after the device loss is noise — fix the trigger, not the cascade.
>
> **Fix (engine, two layers):**
> - `Material::Interface::samplesTexture(const Vulkan::TextureInterface *)` — a material can now
>   be asked whether any of its components samples a given texture (overridden by the Basic and
>   Standard resources).
> - `Scene::checkRenderableInstanceForRendering()` consults it and **auto-excludes** the instance
>   from Texture/Cubemap render targets its own material samples — no registration needed, the
>   manual `excludeFromRendering()` list remains for other cases. Cost is confined to probe
>   renders by a `renderType()` test.
>
> **After a `VK_ERROR_DEVICE_LOST` the engine fail-stops cleanly** (2026-10-11, § A lost device stops the engine
> at once and cleanly — no recovery, owner decision); a loss must still not be reachable through scene content in
> the first place.
>
> **Files:** `Scenes/Scene.rendering.cpp`, `Graphics/Material/Interface.hpp`,
> `Graphics/Material/{Basic,Standard}Resource.{hpp,cpp}`. See also
> `docs/reflection-pipeline.md` § 2.3 fix 4.

---

### Fixed: the directional shadow map lacked TRANSFER_DST — the shadow pass had stopped submitting (Aug 2026)

**Third and fourth instance of the same family** as the two entries above (AdaptLum, then
velocity/DoF) — but this one is the mirror image, `TRANSFER_DST` on a *write* rather than
`TRANSFER_SRC` on a readback, and it cost an entire feature rather than a diagnostic.

**Defect 1 — `RenderTarget::ShadowMap::createImages()`.** The depth image was created
`DEPTH_STENCIL_ATTACHMENT | SAMPLED` while the lines directly below it ran
`transitionImageLayout(UNDEFINED → TRANSFER_DST_OPTIMAL)` → `clearDepthImage(1.0F)` →
`transitionImageLayout(TRANSFER_DST_OPTIMAL → DEPTH_STENCIL_READ_ONLY_OPTIMAL)`. The clear was
introduced by `64f71ade`, whose own comment says *"exactly as `DummyShadowTexture` does"* — and
`DummyShadowTexture` **does** declare `TRANSFER_DST_BIT`. The flag simply was not copied over.

The cascade is the part worth remembering, because only the first VUID names the real fault:

1. `VUID-VkImageMemoryBarrier-oldLayout-01213` ×2 — both barriers invalid.
2. `VUID-vkCmdClearDepthStencilImage-pRanges-02659/02660` — the clear itself invalid.
3. The layers therefore never record the transition, so the tracked layout stays `UNDEFINED`.
4. `VUID-vkCmdDraw-None-09600` at submit → `vkQueueSubmit` returns
   `VK_ERROR_VALIDATION_FAILED_EXT` → `Unable to submit command buffer for render target
   'SunLightShadowMapSampler_…'`, **every frame, forever**. The render pass declares
   `initialLayout = DEPTH_STENCIL_READ_ONLY_OPTIMAL`, which can then never be reached.

**Defect 2 — `TransferManager::downloadImage()` had a fallback that could not work.** When the
source lacked `TRANSFER_SRC_BIT` it transitioned that source to `VK_IMAGE_LAYOUT_GENERAL` and
blitted it into a scratch image. `vkCmdBlitImage` requires `TRANSFER_SRC_BIT` on `srcImage`
(VUID-vkCmdBlitImage-srcImage-00219): **a layout grants a layout, never a usage**, so the path
was invalid by construction and only ever produced validation errors. It also captured the
scratch `shared_ptr` in a scope that ended before the submit. Deleted (−130 lines); the function
now refuses the image up front with a trace naming the missing flag, and
`RenderTarget::Texture` declares `TRANSFER_SRC_BIT` unconditionally on its **color** image
(never on depth — `TRANSFER_SRC` is the flag that costs depth-compression metadata on some
architectures, and nothing reads those depth images back).

> [!CAUTION]
> **A layout transition can never substitute for a missing usage flag.** Four occurrences in two
> months across both directions of transfer. The reflex, at the *creation* site: an image that
> will be cleared or copied INTO needs `TRANSFER_DST_BIT`; an image that will be read back or
> copied FROM needs `TRANSFER_SRC_BIT`. Grep the creation site before writing the copy.

> [!WARNING]
> **Every one of these four was silent on the NVIDIA driver.** This one had disabled directional
> shadows outright — the scene simply rendered without them, and nobody noticed until the
> validation layers were switched back on. Corrections landed over a period with the layers off
> are UNVERIFIED, whatever the screenshots showed: turn them on and reload before believing a
> rendering feature still works.

**Verified (Aug 2026, RTX 3070 Ti, Release + `VK_LAYER_KHRONOS_validation`):** `sponza` loads
with **zero** VUIDs and shadows are visibly cast again; `offscreen-rendering` +
`dumpRenderTarget("Security")` writes a correct 1024² PNG with zero VUIDs, exercising the
rewritten direct download path; `Core.RendererService.screenshot()` unaffected.

**Files:** `Graphics/RenderTarget/ShadowMap.hpp`, `Graphics/RenderTarget/Texture.hpp`,
`Vulkan/TransferManager.cpp`

---

### Fixed: the albedo attachment had TWO consumer families and one was forgotten — every metal lost its reflections (Aug 2026)

**Symptom.** Six white metal panels (roughness 0.1 → 0.6) facing an 8000-nit emissive band, RTR
alone in the stack: flat `95/95/95` on every panel, no reflected band at all — while the emitter
itself rendered at 217/255. Same on SSR. Nobody had reported it: on Sponza and the watch the metals
are small and the loss read as "a bit dull".

**Cause.** Commit `7bbb3cd7` (2026-08-29) made the albedo G-buffer attachment carry the DIFFUSE
albedo `baseColor·(1−metalness)·(1−transmission)` so the SSGI/RTGI combines would stop lighting
metals and glass as Lambertian sheets — a correct goal. Its author (this AI) grepped for the GI
combines' identifier (`emAlbedo`), found the two, and wrote "the only consumers are SSGI and RTGI".
The reflections read the SAME attachment under another name (`albedoTex`) as the metal Fresnel F0:
`F0 = mix(0.04, albedo, metalness)`. A metal now read `albedo = 0` → `F0 = 0` → Schlick ≈ 0
head-on → no reflection, on every metal, in every scene, for one day.

**Fix.** Two lanes for two readers: `.rgb` = the BASE colour again (exactly what RTR/SSR always
expected), `.a` = the diffuse weight `(1−metalness)·(1−transmission)` (the lane was written `1.0`
and read by nobody — zero cost, 8-bit linear); the GI combines apply `rgb * a`. Exact for both
families, including a FRACTIONAL metalness (the normals MRT only carries `round(metalness)`).
Contract: `src/Graphics/AGENTS.md` § "The albedo G-buffer: BASE colour in RGB, DIFFUSE WEIGHT in
ALPHA".

**Lessons.**
- ⚠️⚠️ **Before changing what an attachment CARRIES, enumerate its readers by the ATTACHMENT** —
  the binding (`context.albedo`, `requiresAlbedo()`, `needsAlbedo`, the sampler in every effect's
  descriptor layout) — **never by one consumer's variable name.** Two effects reading one image
  under two names is the normal case, not the exception.
- ⚠️ A regression of this kind is invisible on a showcase scene and obvious on a calibration
  scene: the `post-processor-effect-debug` bench (projet-alpha) found it on its FIRST capture.
  Run the bench after any change to a G-buffer contract.
- ⚠️ "Verified by grep" in a doc is a claim about the grep PATTERN. Record the pattern, or the
  list of readers, not the conclusion.

### Fixed: a primary camera on a STATIC ENTITY was overridden by the scene's default camera (Aug 2026)

**Symptom.** A demo declaring a fixed camera (`AbstractDemo::enableFixedCamera()` → `Toolkit::
generatePerspectiveCamera< StaticEntity >(..., primaryDevice = true)`) rendered a white-over-black
frame: the log said `New virtual video device 'FixedCamera_…' available` then `There is no camera
in the scene ! Creating a default camera ...` and connected `DefaultCamera_…` to the swap chain,
leaving `FixedCamera_… -> [NOT_CONNECTED]`. The default camera sits at the origin with the identity
orientation and no HDR: half the frustum inside the floor (black), the rest raw radiance (white).

**Cause.** `Scene::initializeBaseComponents()` decided whether the scene had a camera/microphone by
crawling the NODE TREE only. A component on a static entity was invisible to it, so it created a
`DefaultCamera` — `asPrimary()`, i.e. `PrimaryCameraCreated` fired AFTER the real one and the last
primary wins the video output.

**Fix.** The check inspects the static entities too (under `m_staticEntitiesAccess`). Side fix in the
same function: an early `return true` inside the crawl skipped `setEnvironmentSoundProperties()`
whenever the scene already had both devices — every scene with a player. It now runs unconditionally.

**Lessons.**
- ⚠️ A scene has TWO entity families (nodes, static entities); every scene-wide inspection must
  walk both. `Scene::onNotification` already dispatched both to `checkEntityNotification()` — the
  camera was correctly registered as a video device, then superseded.
- ⚠️ `PrimaryCameraCreated` = "the LAST primary wins". Anything that creates a primary device late
  (a default, a fallback) silently steals the output from what the demo authored.
- ⚠️ The three-frame test that found it: the fixed camera at the ethereal player's exact pose must
  give a bit-identical frame; injected keys (`Core.InputManagerService.keyPress(87, 0)` …) must not
  change it; a console `setPosition/lookAt` round trip must return to it bit-exactly.

### Fixed: the RTR glossy cone was a mip lookup — a kernel that is a texel is a kernel that depends on where the feature falls (Aug 2026)

**Symptom.** "Gros pâtés lumineux" on Sponza's rough surfaces; on the bench, the SAME roughness gave
a reflected band 164 px wide at row 775 and 135 px at row 792 — the band straddled a mip texel
boundary in one case and sat inside a texel in the other. The far/near comparison inverted for that
reason alone. And beyond roughness 0.3 the blur stopped growing: the pyramid had no coarser mip.

**Cause.** `textureLod(pyramid, uv, log2(width))` — the mip whose texel IS the kernel. A box the size
of the kernel, aligned to a grid, is shift-variant with the period of the grid; at LOD 4-5 that is
64-128 px. The uniform (screen-space) cone width of v1 hid this behind a second defect: it ignored
the hit distance, 2-3× too sharp for distant hits and blurring contact reflections that must stay
sharp.

**Fix.** Two steps, each measured on `post-processor-effect-debug`: the cone width per pixel from the
hit distance (v2 — formula right, pyramid now the limit), then a 24-tap Gaussian disk gather on a mip
2× finer than the kernel (v3 — kernel within 10 % of GGX up to r = 0.4, far/near 1.28-1.35 as
physics says, grain 1.5/255, +0.16 ms). Details: `src/Graphics/AGENTS.md` § "RTR glossy cone".

**Lessons.**
- ⚠️⚠️ **A prefiltered-mip lookup is not a filter of the requested width**: sample a mip FINER than
  the kernel and integrate over the kernel yourself. Measure any blur against the SAME feature at two
  grid positions before calling its width a property of the roughness.
- ⚠️ When a gather renormalizes by a gathered weight (confidence), the FINAL blend must use the
  pixel's OWN weight — otherwise every pixel whose kernel overlaps a "no data" neighbour dims.
- ⚠️ A truncated Gaussian is not the Gaussian: cut at 2 σ it loses 12 % of its second moment. Either
  cut wider or say what width you actually mean (FWHM here).
- ⚠️ The measurement instrument has limits too: the panel must be taller than ~4 σ of the widest
  kernel it is meant to read, and the differential LDR protocol runs out of levels on broad low hills.

### Fixed: big dark squares under Sponza's decals with RTGI — a blended quad owned the whole G-buffer albedo (Aug 2026)

**Symptom.** With RTGI on, Sponza's shadowed walls carried large dark rectangles; the ivy read as
a whitish haze. Owner report: "le RTGI seul défonce la scène avec des gros carrés sombres".
Reproduced at the default pose; `--load-demo sponza`, RTGI on/off A/B.

**Cause, three layers.** (1) `dirt_decal` is `alphaMode BLEND`, `baseColorFactor.a 0.35`, and
OMITS `metallicFactor` → glTF default **1.0**: the asset declares its dirt METAL. (2) The two-lane
albedo attachment (`.a` = diffuse weight `1−metalness`) made that a weight of **0**. (3) Translucent
materials wrote every G-buffer attachment with blending DISABLED (the flat-water fix, which the
normals need): the decal quad REPLACED the wall's albedo lanes over its whole extent, transparent
texels included → RTGI × 0 under every quad. The albedo lane was displayed on screen to prove it
(a temporary `em_Color = vec3(albedo.a)`): black rectangles exactly where the decals are.

**Fix.** A blended material writes `a = weight · opacity` and its albedo attachment is
alpha-blended by that lane; normals/matprops keep REPLACE. Two candidates were measured first:
write-mask 0 for blended materials killed the squares but took the ivy's GI away (its leaves are
BLEND too); the opacity-weighted blend keeps both right.

**Lessons.**
- ⚠️⚠️ **glTF defaults are data**: a material that omits `metallicFactor` IS metal (1.0). An asset
  that "looked fine" only did so because nothing honoured its metalness; the moment a path does
  (the diffuse weight), the asset's truth shows. Do not fix it in the loader (the import is the
  identity) — fix the asset, or accept what it says.
- ⚠️⚠️ **A per-attachment write policy is per SEMANTICS, not per pass**: normals want the top-most
  surface (replace), the diffuse albedo wants coverage (blend by opacity). One rule for all MRT
  attachments was wrong twice (alpha-weighted normals = flat water; replaced albedo = dark squares).
- ⚠️ When a value lane doubles as a blend factor (`SRC_ALPHA` reads the attachment's OWN source
  alpha), fold the factor INTO the lane (`weight · opacity`) — the blend then does the right thing
  for both readers.
- ⚠️ Displaying a G-buffer lane as the frame colour is the cheapest instrument there is; it settled
  in one capture what three A/Bs were circling.

**Same root, second face — the "gros pâtés flous partout" of the RTR report.** The decal quads
also REPLACED the wall's material-properties nibbles: reflectivity `max(metalness, 1 − roughness)`
= 1 over every dirt stain (metal by glTF default), and RTR rendered each stain as a blurred mirror
of the courtyard on matte stone. Fixed the same day: a blended material writes `a = step(0.5,
opacity)` into the (otherwise unused, always 1) alpha lane of the material-properties attachment
and that attachment blends by `SRC_ALPHA` — an exact per-fragment replace-or-keep of packed data,
no interpolation, no `discard`. Measured with the nibble displayed as the frame: 0.74 → 0.60 under
the decals, frame share above 0.7 halved (26.9 → 13.2 %); what stays is the asset's metal where
the stain is ≥ 50 % opaque. Normals keep REPLACE by design (top-most surface). Lesson: **a packed
lane cannot be blended, but it can be SELECTED — a binary alpha turns the blend unit into a
per-fragment write mask.**

**Open (todo item)**: blended materials are OPAQUE instances in the TLAS (GI/AO/shadow rays hit
the whole decal quad).

### Fixed: the lens flare shone through walls — the source's visibility was a frustum test, not a depth test (Aug 2026)

**Symptom.** Sponza: ghosts and halo with the sun behind the arcade ("il passe à travers la
géométrie", the owner disabled the effect).

**Cause.** `LensFlare::recordOverlayPasses()` derived `lightOnScreen` from the light's projected
position alone (in the frustum → 1, with an edge fade). Nothing ever asked the depth buffer whether
geometry stood in front of the source.

**Fix.** The ghost + halo pass probes the depth around the projected light (16-tap disk, 1.2 % of
the screen height) and scales the flare by the fraction of taps at the far plane. Details:
`src/Graphics/AGENTS.md` § "LensFlare — the source is probed in the depth buffer".

**Lessons — three traps met while proving it on the bench.**
- ⚠️⚠️ `Component::DirectionalLight::direction()` returns the light's **UBO lane**, filled on the
  first update: read right after creation (a demo's `onBuilding()`/`onEnabled()`) it says (0, 1, 0).
  Own the direction you created the light with, or read the entity's frame.
- ⚠️ `deriveLightingFromSky()` is ASYNCHRONOUS (it waits for the cubemap): at `onBuilding()` and
  `onEnabled()` the LightSet has no sun yet. A demo that needs the sun there creates it by hand on
  the manifest's direction (Sponza does), as the bench does.
- ⚠️ A sky manifest's `Stars[].Direction` may not point at the disc painted in its cubemap
  ("AutumnFieldPureSky": no disc at the manifest's direction on screen; "Forrest": the sun behind
  trees). A flare stimulus needs a disc AT the light's direction — measure, never assume the data.
- ⚠️ The flare's ghosts are copies of the THRESHOLD texture at displaced positions and its halo is
  a 0.6-frame ring around the light: a light at the frame centre puts the ring outside the frame and
  the ghosts over uniform sky, i.e. an invisible flare — aim off-centre to see anything.

### Fixed: `Screen` blending SUBTRACTED the background — an SDR operator on an unclamped HDR buffer (Sep 2026)

**Symptom.** In `game-logic`, the fire sprite rendered as a **black hole with cyan fringes**, but
only over the bright porcelain poussin behind it. A metre lower, over the dark ground, the very same
sprite rendered a correct orange flame. The boundary followed the *background's* silhouette, not the
sprite's — the tell that the destination, not the source, drove the failure.

**Root cause.** `BlendingMode::Screen` installed
`srcColorBlendFactor = ONE` / `dstColorBlendFactor = ONE_MINUS_SRC_COLOR`, i.e.
`result = src + dst·(1 - src)`. That is the SDR screen operator and it is **only defined for a
source inside [0,1]**. The scene attachment is an unclamped `VK_FORMAT_R16G16B16A16_SFLOAT` holding
absolute luminance in nits, and **Vulkan does not clamp blend factors on a floating-point
attachment** (it clamps them only for normalized formats). The sprite declared
`EmissiveStrength: 320`, so the factor became **-319** and the background was subtracted.

**Why it read as a COLOUR bug rather than a black one.** The factor is per channel. Measured on the
sprite's own 4-bit palette, linearised, times 320:

| Palette entry | sRGB | `src` (nits) | `1 - src` |
|---|---|---|---|
| flame edge | (117, 0, 0) | (55.9, 0, 0) | **(-54.9, +1, +1)** |
| flame body | (251, 100, 48) | (309, 41, 9.5) | (-308, -40, -8.5) |

An orange flame has **no blue**, so its blue factor stayed at `+1` while red and green went deeply
negative. Over a bright surface the red channel was annihilated and the background's own green and
blue passed through untouched: 2031 pixels measured at **R=11.4, G=164.2, B=167.2** — a *cyan*
flame — and 52.9 % of the flame body crushed to black. Over a dark background `dst ≈ 0`, the
negative term weighed nothing and the flame looked perfect, which is why this survived for so long.

**The fix.** `BlendingMode::Screen` is **deleted** — from the enum, `to_cstring()`, the
`GraphicsPipeline` switch and the JSON validator. `to_BlendingMode()` maps the legacy `"Screen"`
string to `Add` and `getBlendingModeFromJSON()` warns, so old manifests keep loading while telling
the author to fix them. The five affected sprites (`fire001`, `fire002`, `fireball001`,
`explosion002`, `nuke`) moved to `"Add"`. After: **2** such pixels left in the frame — both on a
genuinely blue material elsewhere — 0 % black, red back to 230, 0 VUID.

> [!CAUTION]
> ⚠️⚠️ **An operator defined over an SDR ratio domain has NO meaning in a nits buffer.** This is
> the general trap, and `Screen` was only its first instance. Audit any blend factor that reads the
> SOURCE COLOUR (`ONE_MINUS_SRC_COLOR`, `SRC_COLOR`, `ONE_MINUS_DST_COLOR`, `DST_COLOR`): those are
> ratios by construction, and this renderer feeds them luminances. `Multiply` (`ZERO`, `SRC_COLOR`)
> is the same family and is still present — it does not flip sign, but `dst·320` blows the
> destination up instead of darkening it, so it belongs on an LDR overlay, never on an emissive
> surface. Factors that read only ALPHA (`SRC_ALPHA`, `ONE_MINUS_SRC_ALPHA`) are safe: alpha stays
> in [0,1].
>
> ⚠️ **Only 2 of the 5 assets using `Screen` were actually broken**, and that is exactly why the
> mode looked healthy. `fireball001`, `fire002` and `nuke` declare no `EmissiveStrength` (so 1.0),
> stayed inside [0,1], and rendered correctly. A mode whose correctness depends on an unrelated
> scalar in the same manifest is not a mode, it is a trap. **"Other assets using it look fine" is
> not evidence that a mode is sound** — check the domain, not the sample.
>
> ⚠️ The three healthy sprites did change appearance slightly on migration: with `src` in [0,1],
> `Screen` is a touch darker than `Add` (`dst·(1-src)` vs `dst`). That is expected, not a
> regression.

**How it was localised without a GPU capture.** The whole diagnosis came from arithmetic on the
asset — `magick identify -verbose` prints a colour-mapped PNG's palette, so `src` was computable
exactly — and the pixel proof was a channel test on a screenshot: `B > R + 30 && G > R + 30`
counted the defective pixels and gave their bounding box. **No orange source and no additive or
alpha blend can produce a pixel at R=11 / B=167.** When a symptom is a colour, one channel
inequality over the frame is a sharper instrument than looking at it.

### Fixed: SSR darkened every participating dielectric — the Fresnel was on the colour, not in the composite weight (Sep 2026)

**Symptom.** On `global-illumination`, the screen-space lane made the floor "mirror the room" while
the ray-traced lane did not, and the owner read it as "the walls reflect the scene in screen-space,
RT is right, the walls are not reflective". The walls were innocent in both lanes: `GI_White` is
roughness 1.0, its reflectivity nibble is `max(metalness, 1 - roughness) = 0`, and both combines
gate on it (measured bit-stable at 191.71 across every screen-space variant). The surface that
moved was the **floor** — `enableBasicGround()` hands out the DEFAULT `StandardResource`
(roughness 0.5, metalness 0), nibble 8/15, roughness fade 1 in both lanes: a strong participant of
both, on a bench described as "white matte floor" (the demo now builds its floor from the walls'
own `GI_White` through `onSetupGroundLevel()`, same day — projet-alpha `src/Builtin/AGENTS.md` § 11).

**Root cause.** Same `mix(scene, data.rgb / confidence, confidence × intensity × reflectivity)`
in both combines, different confidences. RTR: `distFade × fresnel × roughnessFade` with the colour
premultiplied — a dielectric's weight is ≈ 0.04–0.06, so the substitution removes about what the
lobe reflects. SSR (`529b46c4`, Aug 2026, "smooth dielectrics participate"): the Fresnel multiplied
the COLOUR only, the confidence had none, and the output was not premultiplied while the combine
divides by the confidence as if it were. Net per pixel: `(1 - conf·I·R)·diffuse + F·I·R·refl` —
**≈ 43 % of the shading removed, ≈ 2 % of reflection added** on the roughness-0.5 floor. The
resolve's own comment defended it: "the Fresnel rides on the COLOR, never on the confidence — the
division cancels any weight folded into it". The division renormalizes the colour; the mix weight
IS the confidence. RTR proved the correct split all along.

Measured, same pose, same exposure (left wall as the exposure control), Rec.709 mean over the lit
floor crop:

| Lane | Reflections on | Reflections off | Δ |
|---|---|---|---|
| RayTracing (RTR) | 151.8 | 149.2 | **+2.7** |
| ScreenSpace (SSR), before | 109.5 | 129.8 | **−20.3 (−16 %)** |
| ScreenSpace (SSR), after | 131.3 | 129.8 | **+1.5** |

After the fix the SSR footprint over the whole frame is +0.15 of mean luminance with **0.0 %** of
pixels darkened by more than 5 (12.2 % before); walls, ceiling and mirror column are bit-stable
across the two builds, and the ray-traced lane is unchanged to the second decimal (its code did
not move — the regression control).

**The fix.** The SSR resolve computes the primary surface once (depth, normal, packed
roughness/metalness, view position, `F0 = mix(0.04, albedo, metalness)`, Schlick), splits the
Fresnel like RTR — `fresnel = max(F.rgb)` into the confidence, `F / fresnel` on the colour — and
writes the PREMULTIPLIED pair on both paths. The environment miss is now `envFallbackIntensity ×
fresnel × roughnessFade` and its cubemap sample is scaled by `FrameContext::skyLuminance` (new push
constant, block at 92 bytes): it used to inject a [0,1] value into a chain in nits, and to skip the
roughness fade the trace applies — a surface the trace refused to reflect on reflected the sky.

> [!CAUTION]
> ⚠️⚠️ **Two lanes that composite the same concept must weight the mix IDENTICALLY, or the same
> surface reads as two materials — and the wrong lane looks like the "reflective" one.** A
> darkening reads as a reflection when the removed shading is replaced by an image of the room.
> Any change to one composite goes to the other in the same commit; the bench is the default-
> material floor of `global-illumination`, RTR is the reference.
>
> ⚠️⚠️ **A participation mask change exposes every weighting defect downstream.** Before
> `529b46c4` a metalness-0 surface published `metalness × (1 - roughness) = 0` and never reached
> the combine, so the missing Fresnel weight was invisible. Widening who participates is the moment
> to re-measure how much each participant substitutes.
>
> ⚠️ **"The walls reflect" is a pose-dependent human reading — attribute by slot before believing
> the noun.** The attribution that settled it was cheap: one lane, full chain vs `disable(Reflections)`
> vs `disable(IndirectDiffuse)`, a signed per-pixel map (red adds, blue removes) and a per-region
> table with the exposure control included. Walls: zero. Floor: the whole footprint.
>
> ⚠️ A normalized cubemap value in the HDR chain is ALWAYS a defect (the AtmosphericFog rule, again):
> under a 17 000 lx sky the old SSR fallback was ≈ 1 nit, i.e. invisible, so it passed every
> sky-driven scene and only showed as a flat constant in a closed room.

**Verified:** projet-alpha cascade builds (0 warnings), `global-illumination` re-measured at the
same pose — see the table in `docs/reflection-pipeline.md` § 4.3 — 0 VUID.

**Files:** `Graphics/Effects/Lighting/SSR.{hpp,cpp}`. Docs: `src/Graphics/AGENTS.md` § SSR,
`docs/reflection-pipeline.md` § 3.1, 4.3, 4.4, 5.

### Fixed: SSGI kept the linear range fade RTGI had retired, and a 5 m range against 8 (Sep 2026)

**Symptom.** On `global-illumination`, the screen-space lane rendered the shadowed right wall at
**0.0** and the ceiling at 7.5 where the ray-traced lane read **84** and 28; the `IndirectDiffuse`
slot added +1.2 of mean luminance in one lane and +34.1 in the other. Read as "SSGI barely works
indoors".

**Root cause, two halves, neither of them the technique.** The screen-space lane's range default
(then `IndirectDiffuse/ScreenSpace/MaxDistance`) was **5 m** against 8 m for the ray-traced key —
in a 6 m corridor the opposite wall was out of range. And `SSGI.cpp` still faded every bounce **linearly from the surface**
(`1 - hitDist / maxDistance`), halving a bounce found at mid-range, while `RTGI.cpp` had replaced
that curve by a smoothstep over the **last fifth** only (Jul 2026), with a comment measuring the
linear fade at about a factor two of lost indirect energy on Sponza. The correction had landed on
one lane; the A/B then compared two ranges and two attenuations along with two techniques.

**Fix.** Same default (8 m) and the RTGI fade, verbatim, in `SSGI.cpp`. The owner's `settings.json`
carried the persisted 5 (projet-alpha never resets its settings) and was edited to 8. The same day
the owner closed the class of defect: every knob common to both lanes became ONE concept-level key
(`IndirectDiffuse/MaxDistance`, read by SSGI and RTGI alike — `src/Graphics/AGENTS.md` § *The
post-processing settings tree*), so two defaults can no longer drift.

> [!CAUTION]
> ⚠️⚠️ **A correction made to one occupant of a slot is a divergence until it reaches the other.**
> RTGI's fade comment even measured the linear fade *"against the screen-space path"* — the
> screen-space path was the reference for the gap, and kept the defect. When a slot has two lanes,
> the fix's checklist has two files.
>
> ⚠️ **A key with the same meaning and unit in both lanes carries the same default.** Otherwise the
> lane switch is not an A/B of techniques; it is an A/B of settings, and the shorter range reads as
> the weaker technique. (`ContactShadows` already followed this rule; `PixelDoubling` is the
> legitimate exception — it is not the same trade-off in both lanes.)
>
> ⚠️ The residual gap is structural and stays: an off-screen surface carries no light, and SSGI has
> no sky term on purpose. Do not chase it with a sky term or a longer range.

**Verified:** cascade builds, `global-illumination` re-measured at the same pose (numbers in
`src/Graphics/AGENTS.md` § *SSGI / RTGI parity*), 0 VUID.

**Files:** `Graphics/Effects/Lighting/SSGI.cpp`, `SettingKeys.hpp`.

### Fixed: the ray-traced reflections showed a world WITHOUT indirect light — the irradiance probe volume (Sep 2026)

**Symptom (owner report).** On `global-illumination`, the lit green column appeared **black** in the
mirror column under the ray-traced lane, not under the screen-space one. Half of the owner's
hypothesis was right — the omni sits 0.75 m behind the plane of the face the mirror sees, so no
direct light reaches it (`N·L < 0` everywhere on it) — and the other half was the defect: that face
is not black in the direct view, RTGI lights it (RGB (0, 65, 0) with the IndirectDiffuse slot,
(0, 0, 0) without), while the RTR hit shading had **no indirect term at all**: direct light with
shadow rays, the scalar ambient (0 in that box), the sky IBL × sky luminance (0, no sky), emission.
The reflected world was a world without GI; a sky-driven scene hid it behind the IBL term at the hit.

**Fix.** A world-space radiance cache the hits can query wherever they land, on screen or not:
`Graphics::IrradianceProbeVolume`, a DDGI irradiance probe field (camera-centred scrolling grid,
octahedral irradiance E/π and distance-moment atlases, Chebyshev visibility, infinite bounce through
feedback — `src/Graphics/AGENTS.md` § *The irradiance probe volume*). RTR adds
`diffuseAlbedo × probeIrradiance()` at every hit and drops the raster IBL diffuse leg there while
the volume runs (the probes integrate the sky with visibility). Measured, same pose, zero VUID: the
reflected face **0.07 → (0, 214, 0)**, stable over 90 s, the reflected ceiling black → 204; the direct
view unchanged at (0, 64, 0). Cost 0.27 ms on that scene, 0.69 ms on Sponza.

> [!CAUTION]
> ⚠️⚠️ **A screen history cannot light a hit behind the camera.** The RTGI multi-bounce used to
> (`historyFeedback()`, until 2026-09-12) reproject the hit into the previous frame — the face in this
> report is behind the camera and had no history. Only a world-space representation (probes, a hash
> cache, a surface cache) answers there, which is why RTGI now reads the same probe volume at every
> bounce hit (`probeFeedback()`). When a traced effect shades its own hits, ask where its indirect
> term comes from before trusting the reflection of anything lit by bounce light.
>
> ⚠️ **The rule "the reflection must match the raster" has TWO halves**: the shadow rays gave the
> direct half (Jul 2026), the probes give the indirect half. Sky-driven scenes never showed the
> missing half because the IBL diffuse at the hit stood in for it — an unoccluded sky, which is
> also why that leg is now switched off at the hit while the volume runs (it would count the sky
> twice).
>
> ⚠️ Three first-run defects, each with a caution in the AGENTS section: `#version 450` disables
> `GL_EXT_ray_query` in glslang (`'rayQueryEXT' : undeclared identifier`, pointing at a wrong line);
> the fragment-only stage flags of the RT and bindless set layouts refuse a compute pipeline; the
> `writeCombinedImageSampler()` helper writes the image's CURRENT layout (UNDEFINED at creation).
>
> ⚠️⚠️ **Two poses are two exposures: compare estimators at a PINNED exposure only**
> (`Camera.setExposure(<entity>, <camera>, aperture, shutterSeconds, iso)`). The first reading of this face — "mirror 214 vs
> direct 64, 107 vs 64 at one bounce, the probes 1.7× RTGI" — came from two auto-exposed frames and
> its single-bounce half had the wrong SIGN. At f/2.8 · 1/39 s · ISO 100 (2026-09-12, G channel):
> probe-fed RTGI **135** vs mirror **118**; RTGI single bounce with the probes recursive (the
> screen-history era, whose feedback added nothing off screen) 38 vs 116; everything single bounce
> 38 vs 30. RTGI's multi-bounce reads the probes since that day (`probeFeedback()` in place of
> `historyFeedback()`, `MultiBounce/Clamp` deleted): the 3× gap is closed, the two estimators agree
> within ~15 % with the traced side brighter (expected — one exact bounce refines an interpolated
> cache), and the probes sit ~20 % BELOW RTGI at one bounce. Residual ACCEPTED (owner decision
> 2026-09-12) as the price of a cache: no calibration, never scale either estimator to the other.

**Verified:** cascade builds (0 warnings), `global-illumination` measured at three poses and over 90 s,
Sponza 0 VUID, emeraude-base 2049/2049, GPU cost in the AGENTS section.

**Files:** `Graphics/IrradianceProbeVolume.{hpp,cpp}`, `Graphics/Effects/Shared/IrradianceProbesGLSL.hpp`,
`Graphics/Renderer.{hpp,cpp}`, `Graphics/BindlessTextureManager.cpp`, `Graphics/Effects/Lighting/RTR.cpp`,
`SettingKeys.hpp`.

### Fixed: a PARKED camera shimmered under TAA — the colour clip rejected valid history every frame (Sep 2026)

- **Symptom** (owner, `relief`): the far ground shimmers on a still camera on Linux, not on Windows. The
  Windows machine had `Core/Graphics/PostProcessing/TemporalAA/Enabled = false` (settings diff): no
  TAA, no jitter, no shimmer. Measured with `temporalCapture(16)` + `tools/temporal-analysis.py`: far
  band peak-to-peak 21.2/255, 61 % of its pixels > 8; with the jitter off, 0.3. NOT the lighting lane
  (RT 21.0 vs SS 21.2), NOT the resolution (1280×720 the same), NOT the velocity (probed exactly 0).
- **Cause 1**: the variance clip compared the history, the filtered accumulation of every jitter
  phase, with the RAW jittered 3×3 of the frame. On sub-pixel detail the two differ by construction,
  so the valid history was thrown away every frame.
- **Cause 2**: the Karis weights were fed NITS. `1/(1+L)` is `1/L` then, and a dark history texel
  sticks (dark seams appeared on the clouds once the clip was relaxed).
- **Fix**: the depth decides (`src/Graphics/AGENTS.md` § The TAA resolve): the history keeps its
  linear depth in alpha and is clipped only where that surface left the 3×3 depth range; the
  weights use the exposed luminance. Result 0.01 % of pixels > 8 (from 9.5 %), max 12 (from 163).
- ⚠️ A settings DIFF comes first when two machines disagree: the "Windows does not shimmer" lead was
  a disabled TAA, and an hour of GPU/driver hypotheses would have been built on it.

### Fixed: disabling TAA by selection left the projection JITTERING with nothing to resolve it (Sep 2026)

- **Symptom**: `Core.SceneManagerService.PostProcess.disable(TemporalAA)` on a parked camera, and
  the whole frame shimmers — the brick cube of `light-and-shadow-debug` moving on **64 %** of its
  pixels (peak-to-peak > 4/255 over 8 frames), the walls speckling.
- **Cause**: `PostProcessStack::requiresJitter()` asked every occupant of `m_orderedEffects` — the
  flattened slot table, which holds every RESIDENT occupant, selected or not — so a TAA that was
  filed but disabled still answered "yes", and `Renderer::prepareFrameJitter()` kept advancing the
  Halton sequence.
- **Fix**: the predicate also requires `isEnabled()`. Measured after: the direct cube 7.66 → **0.176**
  (the RT effects' own floor), the walls and the mirror floor **0.000**.
- ⚠️ **Methodology consequence**: any "TAA off" series taken through the console before 2026-09-13
  measured the RAW jittered frame, not a jitter-free one. The protocol in projet-alpha
  `docs/temporal-stability-measurement.md` §1 relied on a launch-time setting for that reason; the
  console switch is now equivalent.

### Fixed: the RTR trace sampled its hit textures at an UNDEFINED LOD — the shimmer in every textured reflection (Sep 2026)

- **Symptom** (owner, 2026-09-13, and already on Sponza 2026-08-30): a strong *fourmillement* on
  every surface receiving ray-traced reflections, with TAA on.
- **Measured first** (`light-and-shadow-debug --demo-options 0,1`, mirror floor, parked camera, RT
  lane, 8-frame peak-to-peak of 8-bit luma): the mirror floor reflecting the dark wall is stable
  at **0.004** in every configuration; the reflection of the static brick cube moves **0.65** mean,
  p99.9 **53**, against **0.008** with reflections off — ×80. With the jitter truly off the same
  reflection sits at **0.052**: the instability is 100 % jitter-driven. Its energy was on the
  mortar lines and the silhouette (correlation with the image gradient: displacement, not noise).
- **Cause 1, fixed**: `texture()` on the bindless hit textures inside divergent control flow, with a
  `hitUV` that is not continuous across a quad — implicit derivatives undefined, finest mip taken,
  minified textures point-sampled. Now `textureLod()` with a ray-cone footprint (Ray Tracing Gems
  ch. 20; see `docs/reflection-pipeline.md` § 3.2). Crop mean **0.65 → 0.44**, p99.9 **53 → 32**,
  interior of the reflected cube 0.131 with no pixel above 4.
- **Cause 2, fixed**: the half-res trace unprojected the half-res pixel centre with the depth of a
  full-res texel half a pixel away — a ray-origin bias along the view ray. Now the fetched texel's
  own NDC. ⚠️ Same pattern still in `RTAO.cpp` and `SSR.cpp` (`docs/todo/`).
- **Cause 3, fixed the same day (owner decision)**: what remained (75 % of the residual energy)
  was the reflected SILHOUETTE — the geometric edge aliasing of a half-res, one-sample trace under
  a half-pixel jitter, which TAA integrates for the direct image but only partly for a reflection
  it cannot reproject (the reflected content does not move with the reflector's velocity). No
  texture filter touches it. The RTR now accumulates its raw trace through the shared `GIDenoiser`
  in REFLECTION mode — history reprojected through the VIRTUAL point `P + V·hitT`, blended toward
  the surface path with the roughness, validated on the virtual distance, variance-clipped —
  before the blur and the pyramid. Crop mean **0.44 → 0.177**, p99.9 **32 → 2.0**, no pixel above
  16; one frame after a 0.3 m camera jump the reflection already sits where the new pose puts it
  (0.02 % of the region > 16). ⚠️ Never reproject a REFLECTION through the surface velocity
  alone — a mirror reflecting a static wall smears under camera motion when its history follows
  the floor; the virtual path is what makes the history land. Details: `docs/reflection-pipeline.md` § 3.2, `src/Graphics/AGENTS.md` § GIDenoiser.
- ⚠️ **Protocol lessons**: (1) `light-and-shadow-debug` carries ANIMATED content (the sprite, the
  palm) — a whole-frame or whole-floor statistic mixes their legitimate motion into the reading;
  measure on crops of a STATIC reflected object and check the crop with reflections off reads ~0.
  (2) Compare the reflection of an object with the object's own direct rendering under the same
  TAA: the DIRECT cube integrates to 0.52 with 0.09 % of pixels > 16, the REFLECTED one to 0.44
  with 0.64 % > 16 — the mean can look equal while the tail, which the eye reads as shimmer, is
  seven times heavier.

### Fixed (guard) / OPEN (root): 7x7 black squares on every glossy surface of the screen-space lane — a NaN in the colour buffer under an animated BLENDED sprite (Sep 2026)

- **Symptom** (owner, `light-and-shadow-debug` with the mirror floor, 2026-09-13): sharp, fully black
  **7x7** squares on the sphere and the palm trunk in SSR mode, at FIXED positions, appearing at a
  CONSTANT period; none on the ray-traced lane. Disabling SSR alone removed them; disabling SSGI,
  SSAO or the contact shadows did not. Commenting out the animated `pinup` sprite removed them too.
- **Chain, measured backwards from the shape**: a single NON-FINITE texel of the SSR resolve is
  spread by the separable bilateral blur (radius 2 on those roughnesses → **5x5**, a NaN passes
  every weight), mixed by the combine, then widened by one pixel on each side by the TAA's 3x3
  variance-clip statistics (→ **7x7**), and tone-mapped to black. The texel is non-finite because
  the SSR resolve read the scene colour at a hit on the sprite's quad — `pinup.json` is
  `BlendingMode: Normal` + `Lit: true`, a blended AND lit quad whose fully transparent texels still
  run the lighting pass and the blender: `dst · 1 + NaN · 0 = NaN`, so the colour buffer holds NaN
  wherever a transparent texel's lighting produced one. The animation frames move those texels —
  the period. RTR never sees them: it alpha-tests the sprite at the hit and shades the hit itself.
- **Guard (in place)**: `SSR.cpp`, the resolve rejects a non-finite reflected colour as a miss. A
  filter must never ingest NaN/Inf; this is the filter's own protection. ⚠️ **Its role in the
  disappearance is NOT proven**: after the owner invalidated the build and every cache, a clean
  rebuild with all the day's fixes AND the probes showed no square of any colour, sprite present —
  the probe would have painted any non-finite value reaching the resolve. Either one of the
  committed fixes removed the cause (the transfer → compute barrier is the only one that repairs a
  timing-dependent race, which fits a session-dependent symptom), or some intermediate CLion
  incremental rebuilds were stale and their verdicts wrong. Undecidable without a reproduction.
- **ROOT, OPEN — not reproducible since the clean rebuild**: `docs/todo/blended-lit-sprite-writes-nan.md`
  keeps the facts and the hypotheses (sprite lighting NaN; the `CutFrameAroundTranslucency` path,
  whose region a translucent's per-frame extent could drive). **The instrument is permanent**:
  `Core/Graphics/PostProcessing/DebugNonFinite = true` (relaunch) makes the SSR resolve paint WHICH
  input is non-finite — red = grabbed colour, blue = colour pyramid, green = trace data, magenta = the
  mix only — and the TAA paint in red any pixel whose 3x3 reconstruction holds one. The day the
  squares return: one key, one look, the guilty buffer.
- ⚠️ **Attribution lessons**: (1) this was NOT caused by the day's RTR/denoiser work — an A/B by
  `git stash` of the four files, rebuilt and looked at by the owner, kept the squares; three
  plausible mechanisms (a NaN-unsafe history test, a missing compute stage in the grab barrier, an
  fp16 overflow of the mirror's specular peak) were each fixed or tested and were NOT it. Only the
  live per-effect bisection on the owner's instance (`disable(<slot>)` one at a time) and the
  owner's own sprite removal named the carrier and the trigger. (2) The AI never reproduced it in
  320 captured frames: a NaN written through the blender depends on content the AI's runs did not
  have in the same state — do not read "not reproduced on my side" as "not there". (3) The 7x7
  measurement was worth more than any hypothesis: it is the arithmetic of two filters, and it ruled
  out the 8x8 compute-workgroup reading and the mip-texel reading.

### Fixed: the grab-pass publication barrier omitted the COMPUTE stage (Sep 2026)

- `PostProcessor.cpp` and `GrabPass.cpp` published the grabbed copies with
  `TRANSFER → FRAGMENT_SHADER | COLOR_ATTACHMENT_OUTPUT` while SSR reads the grabbed depth (Hi-Z
  copy) and colour (colour pyramid) in COMPUTE shaders — a transfer → compute hazard with no
  synchronisation. Fixed by adding `VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT` to both destination masks.
  ⚠️ It was suspected of the black squares above and it was NOT them (owner-tested); it stays as a
  correctness fix against the specification, with no measured visual effect.

### Fixed: a degenerate hit normal became a NaN shadow-ray origin — DEVICE LOST scaling with the light count (Sep 2026)

**Symptom:** Intel's Sponza lit by its own 22 wall lamps lost the device at the first frames
(`VK_ERROR_DEVICE_LOST` on the shadow-map submit, a `[device_fault]` block of
`INSTRUCTION_POINTER_UNKNOWN` addresses, no VUID); with 14 lamps it survived one run out of two,
with none it never failed. The frames that did render under the ray-traced lane were near black.

**Cause, named by GPU-assisted validation** (`VK_KHRONOS_VALIDATION_GPUAV_ENABLE=1` (⚠️ the former `VK_KHRONOS_VALIDATION_VALIDATE_GPU_BASED=GPU_BASED_GPU_ASSISTED` is SILENTLY IGNORED by the 1.4.357 SDK — measured on Windows and macOS 2026-09-25; check that `- GPU-AV` appears in the layer's enabled list; GPU-AV is unusable on MoltenVK, its instrumented shaders fail to translate to Metal)
on the launch, the only instrument that saw it): `VUID-RuntimeSpirv-OpRayQueryInitializeKHR-06351`,
*OpRayQueryInitializeKHR operand Ray Origin contains a NaN*, in the RTGI and RTR fragment shaders
and the probe-volume compute. The hit normal interpolated from the vertex buffer was degenerate on
some hits (`normalize(0)` = NaN), the shadow-ray origin `hitPos + hitNormal * bias` inherited it,
and every light in the loop traced one illegal query per bad hit — 22 lamps turned one bad hit
into 22 faults, which is why the count "mattered" without being the cause. NVIDIA answers a NaN
ray query with a device loss; the denoiser spread the NaN of the surviving frames into darkness.

**Fix (RTGI, RTR, `IrradianceProbeVolume`):** `getHitNormal()` returns `vec3(0.0)` on a degenerate
interpolation, the caller resolves a zero world normal to the ray-facing direction, and
`shadowRayVisibility()` returns *unoccluded* for a non-finite origin or direction. **Rules:** a ray
query operand is checked finite BEFORE `rayQueryInitializeEXT()`, always; a `normalize()` of data read
from a buffer is guarded; a device loss "that depends on the number of lights" is a per-light fault
multiplied, not a capacity — run GPU-AV before bisecting counts.

### An asset's lights can arrive with ZERO intensity — and one exporter zeroes them all (Sep 2026)

Intel's Sponza 2022 glTF (3ds Max 2024, Babylon.js exporter) declares 24 `KHR_lights_punctual`
lights with `intensity: 0.0` — the sun, the sky placeholder and the 22 lamps. Positions, colours
and the sun's orientation are exact, the photometry is gone, and no other format of the package
carries it (USD: no light prim; FBX: `Null` nodes). `SceneDataConsumer` now refuses a light without
energy instead of building a 0 cd point light with an UNBOUNDED culling radius (a null radius means
"reach everything", see `PointLight::touch()`). The values were written INTO the GLB with
`tools/gltf-lights.py` (100 klx for the sun, 100 cd per lamp — owner decision 2026-09-13); the
asset stays the authority, the demo writes no light.

### The Intel Sponza normal maps were DirectX-convention — the engine decodes Khronos (Sep 2026)

**Symptom (owner):** every mortar joint of Sponza's walls shaded as if lit from BELOW.
**Not** the tangent frame, **not** the Y-up flip, **not** the irradiance orientation (verified on
`coordinates-debug` under `AxisDebug`: the ground is tinted by the +Y face). **Measured on
`normal-map-debug`** (the quad under the TOP omni, exposure pinned): Sponza's `brickwall_01` as
shipped puts the bright lip of every groove ABOVE it (107 vs 102 below); with the green channel
flipped, BELOW (106 vs 103); the store's Khronos-standardised `Walls/Bricks001-normal`, below. A
curl test on the source PNGs (`corr(∂R/∂v, ∂G/∂u)`) has the opposite sign on Intel's files and
on the standardised store. **Cause:** 3ds Max bakes +Y down (D3D texture origin), the Babylon
exporter did not convert, and glTF mandates +Y up. **Fix in the DATA:** the 27 normal-map images
of `Sponza.ktx2.glb` were re-encoded from Intel's PNGs with the green channel inverted, same
recipe as the original (`ktx create v4.4.2`, UASTC quality 2, RDO λ 0.75, zstd 18, linear,
13 mips, RGB), the GLB repacked without touching anything else. **Rule:** a normal map carries no
metadata about its convention; when relief looks lit from below, put the texture on
`normal-map-debug` (`normal-map=brickwall` / `arch-stone-wall` / `col-1stfloor` Sponza, `bricks-control` = the Khronos
control) before touching the engine.

### Fixed: the reflection effects weighted the environment with a raw FRESNEL instead of the environment BRDF (Sep 2026)

Owner-reported: *"un blanc dégueulasse qui entoure toutes les aiguilles du cyprès"*. Sponza's cypress
rendered grey-white where it must be green, and switching the Reflections slot off made it green
again — in BOTH lanes, which is what proved the cause was the WEIGHT given to the reflection, not how
it is gathered.

**Root**: `RTR.cpp` and `SSR.cpp` weighted their composite with a raw Schlick Fresnel where the
split-sum requires the ENVIRONMENT BRDF — `F0 * A + B`, the integral of the specular BRDF over the
lobe (Karis, *Real Shading in Unreal Engine 4*, 2013). Schlick sends F to **1.0**
at grazing incidence. The alpha mask's EDGE texels carry an AUTHORED near-tangent normal (measured on
`Cypress_LF01_Spring_Normal.png`: mean Z **+0.272** at the edge against **+0.676** on the needle body,
and +0.980 under the transparent texels — a blend of the latter two cannot produce 0.272), so
`NdotV → 0` on every silhouette. A dielectric's F0 is a colourless 0.04, so `fresnelTint` is WHITE and
the reflection carries none of the leaf's green. Fixed with Lagarde's roughness-bounded form
(*Moving Frostbite to PBR*, 2014).

⚠️ **Environment term only** — the direct-lighting Fresnel uses `dot(H,V)` and must keep plain Schlick.

**Measured**, share of foliage pixels bright AND desaturated (the white rim), floor 0.9 %:
RT **71.15 % → 2.17 %**, SS **16.42 % → 2.98 %**; foliage saturation RT 8.45 % → 30.92 %.

⚠️⚠️ **It is not "reflections off"**, and that is the test that separates a correct re-weighting from
a lever: the stone KEEPS its reflection (34.39 against 28.15 with the slot off) while the foliage
stops being flooded. A smooth metal is untouched by construction (F0 = 1, roughness 0 returns 1.000).

⚠️⚠️ **The raster IBL path was already correct** — it goes through `IBLTexture::Role::BRDFLut`. Only
the reflection effects were not, so the raster and the reflections computed the same quantity two
different ways on the same surface. **When a value looks wrong, check whether another path in the
same engine already computes it correctly before deriving a correction for it** — three
physically-founded fixes in a row (roughness-bounded Fresnel, geometric specular antialiasing,
traced specular occlusion) each moved the number, 71 % → 51 % → 40 % → 28 %, while the real defect
was a MISSING TERM rather than a mis-tuned one.

⚠️ **A blunt global lever looks exactly like a fix.** Moving `roughnessFade` to
`smoothstep(0.2, 0.6, roughness)` dropped the rim from 51 % to 2.09 % and was confirmed by eye — while
dimming the reflection of every material under 0.6 roughness in both lanes (stone control's saturation
+27 %). Reverted; its only value was diagnostic.

### A number read from the settings file is a trust boundary — `Settings::getOrSetDefaultInRange()` (2026-10-01)

> [!CAUTION]
> **A quality knob is a GPU workload.** `DepthOfField/SampleCount = 100000` makes the gather shader run until the
> driver's timeout (device lost); `DepthOfField/MaxRadius = 1e9` overflowed its `int32_t` cast (UB); a view distance of
> 0 put the far plane below the near one; `RushMaker/MaxQueuedFrames = 10000` is an out-of-memory abort. Since the
> triad (7d-7f) such keys are read with `Settings::getOrSetDefaultInRange< T >(key, default, minimum, maximum,
> minimumExclusive)`: outside the range (a NaN, an infinity) it warns once — `'<key>' = <value> is outside [<min>,
> <max>] ! Using <default>.` — and returns the default; the file keeps what the user wrote. The ranges are named
> `Min…` / `Max…` constants beside the defaults in `SettingKeys.hpp` (owner ruling 2026-10-01: range, else default).
> Converted: `Core/Graphics/ViewDistance` (0, 1 000 000], RushMaker `VideoFramerate` [1, 240] and `MaxQueuedFrames`
> [3, 240], post-process `TemporalAA/Alpha` (0, 1] and `VarianceGamma` (0, 10], `MotionBlur/SampleCount` [1, 128] and
> `SoftDepthExtent` (0, 10], `Clouds/StepCount` [1, 512] and `LightStepCount` [1, 64], `DepthOfField/SampleCount`
> [1, 256], `MaxRadius` [1, 128] and `AutoFocusSpeed` (0, 100]. A new numeric key that drives a loop, an allocation or
> a cast takes the same call. Measured 2026-10-01: all twelve out of range in one settings copy → twelve warnings
> (sponza, terrain), the scenes render, 0 VUID.
> Triad 7g added the lighting counts and sizes (the float looks stay unbounded: a wrong one looks wrong, it cannot
> hang): RTAO `SampleCount` [1, 64] and `BlurRadius` [0, 16]; IndirectDiffuse (SSGI and RTGI) `SampleCount` [1, 64],
> `Denoiser/Iterations` [0, 8], `Denoiser/MaxAccumulation` [1, 1024]; RTR `Temporal/MaxAccumulation` [1, 1024]; SSAO
> `SampleCount` [1, 128]; ContactShadows `ScreenSpace/StepCount` [1, 128], `MaxBlurRadius` [0, 64]; SSGI
> `ScreenSpace/StepCount` [1, 128], `SkyVisibilitySliceCount` [1, 16], `SkyVisibilityStepCount` [1, 64]; SSR `BlurRadius`
> [0, 16]; IrradianceProbes `ProbeCountX` / `Z` [1, 64], `ProbeCountY` [1, 32], `RaysPerProbe` [1, 1024]. An OVERRIDE
> key (read with `get()`, the demo's value as the fallback: `VolumetricLight/SampleCount` [1, 256]) goes through the
> sibling `Settings::getInRange()`, which keeps the demo's value. Measured: the eighteen keys out of range on citadel
> (both lanes) and light-and-shadow-debug → one warning per site, 0 VUID.

### The application SAVES its settings on exit — restore a debug key AFTER the process is gone (Sep 2026)

`Core.shutdown()` writes the live settings back to `~/.config/LNIsle/projet-alpha/settings.json`.
Restoring a temporarily-changed key while the instance is still running is undone by its own exit:
`MipMappingLevels` and `DebugMaterialPropertiesLane` were each restored, then silently rewritten to
the experimental value by the shutdown that followed. **Stop the process first, restore second, and
verify by re-reading the file.**

### Overriding a private virtual that owns the GPU creation leaves the window BLACK (Sep 2026)

`Material::Interface::onDependenciesLoaded()` is private *because it IS the material's GPU creation*.
An override added on `StandardResource` to adjust flags replaced it without chaining: 133 materials
never created, 14 986 renderables failing with *"The PBR material '...' is not created ! It can't
configure the light generator."*, and a black window. The fix is the contract, not the call: a
protected `onBeforeCreation()` hook that `Interface` invokes before `create()`, which derived classes
override instead. **Before overriding a resource hook, check every class BETWEEN yours and the one
that declares it** — `StandardResource.hpp` carried no override, the base two levels up did.

⚠️ Disabling mipmapping globally (`Core/Graphics/Texture/MipMappingLevels = 1`) is a decisive
DIAGNOSTIC and never a measurement: it also sharpens every normal map, and the stone control moved
27.57 → 18.89 with its saturation 12 % → 20 %. When the control moves, read the image, not the table.

### ⚠⚠ A sub-geometry range indexes the INDEX buffer — the instanced bind used it as a VERTEX-buffer BYTE offset (Sep 2026, FIXED)

`Geometry::Interface::subGeometryRange(i)` returns `{firstIndex, indexCount}`. The engine says so
wherever it reads it (`Graphics/Geometry/Interface.cpp:246`,
`Graphics/RenderableInstance/Abstract.cpp:394`), and `buildSubGeometries()` builds it from
`group.first * 3` — triangles times three, i.e. **indices**.

`CommandBuffer::bind(geometry, modelVBO, subGeometryIndex, modelVBOOffset)` — the **instanced**
overload — passed `range[0]` straight into `vkCmdBindVertexBuffers` as the **byte offset of the
vertex buffer**. Three things were wrong at once: the wrong buffer, the wrong unit, and applied
twice, because `CommandBuffer::draw(geometry, subGeometryIndex, instanceCount)` already passes
`range[0]` as `vkCmdDrawIndexed`'s `firstIndex` and `range[1]` as its `indexCount`.

**Only INSTANCED, MULTI-SUB-GEOMETRY renderables were affected.** The non-instanced sibling
(`bind(geometry, subGeometryIndex)`) has always bound 0 and ignores its `subGeometryIndex` — which
is why `Component::Visual` content was fine and nothing in the cascade had ever hit this: the first
instanced multi-layer renderable was a procedural tree (bark layer + foliage layer) planted with
`Component::MultipleVisuals`.

**Symptom**: the geometry silently does not draw, and the validation layers name it exactly:

    vkCmdDrawIndexed(): Format VK_FORMAT_R32G32B32_SFLOAT has an alignment of 4 but the alignment
    of attribAddress (477) is not aligned in pVertexAttributeDescriptions[0] (binding=0 location=0)
    where attribAddress = vertex buffer offset (405) + binding stride (72) + attribute offset (0)

⚠️ **Read the OFFSET in that message, not the format.** `405` is neither 4-aligned nor a multiple
of the 72-byte stride — no legitimate vertex-buffer offset ever looks like that, and its value is a
first-INDEX. A VUID about attribute alignment is naming a bad **binding offset**, not a bad vertex
layout.

⚠⚠ **This is why the validation layers stay on.** With them off, 240 trees are simply absent and
every plausible explanation — culling, level of detail, the camera, a material — costs an hour
each. Graphics § 15e (`docs/subsystems/graphics/24-15e-octahedral-imposters-the-last-rung-of-a-tree.md`) has the imposter work; the demo that found it is
projet-alpha `forest`.

Fix: `src/Vulkan/CommandBuffer.cpp`, the instanced overload binds the geometry VBO at 0 and now
ignores its `subGeometryIndex`, like its non-instanced sibling.

### ⚠⚠⚠ One bind call, two identities — the state tracker followed only one (Sep 2026, FIXED)

`RenderableInstance::Abstract` skips a geometry bind when the state tracker says it is redundant
(`Abstract.cpp`, *"Bind geometry (VBO/IBO) only if it changed"*). The call it skips is
`bindInstanceModelLayer()`, and for an **instanced** renderable that call binds **two** vertex
buffers: the geometry's, shared by every instance of a renderable, and the instance's own **model
matrix buffer**, which is not shared at all. The tracker compared the geometry and the layer index
only.

The lighted render list is **state-sorted**, so the instances of one renderable arrive adjacent:
every one after the first had its bind elided and drew **with the first one's matrices**, landing
exactly on top of it.

**Measured** on the projet-alpha `forest` demo, counted from directly above the whole terrain:

| | entities | components | groves on screen |
|---|---|---|---|
| before | 44 | 132 | **4** (= 12 renderables / 3 per grove) |
| after | 44 | 132 | **44** |

⚠⚠ **It failed in complete silence.** Every entity was in the rendering octree, every component
was listed on its entity, no instance was broken, and not one error or warning was logged. The
scene graph was right and the frame was not, which sends you looking at culling, level of detail
and the camera — an hour each.

⚠️ **This is the SECOND time this exact class of bug has been fixed in that struct**, and the first
one is commented three lines above the new field: every light of a scene shares ONE descriptor set
and only the dynamic offset distinguishes them, so deduplicating on the handle alone made a single
light light the whole scene. **When one bind call carries two identities, tracking one of them
silently reuses the other.** Before adding anything to `RenderStateTracker`, ask what else rides on
the same call.

Fix: `RenderStateTracker::lastInstanceModelBuffer`, fed by a new virtual
`RenderableInstance::Abstract::instanceModelBufferHandle()` — `VK_NULL_HANDLE` by default, the
model VBO in `Multiple`. The non-instanced path binds no such buffer, so its redundant-bind
elimination is untouched.

### ⚠⚠ The shadow pass is recorded BEFORE every `prepareRender()` of the frame (Sep 2026, FIXED)

`Renderer::renderShadowMaps()` runs right after `Scene::updateVideoMemory()` and **before** any
`Scene::prepareRender()` — the main view's and the render-to-textures' alike. Anything a frame
stages inside `prepareRender()` therefore reaches the shadow pass **one frame late**, and anything
the shadow pass reads from a member written there belongs to the PREVIOUS frame.

That is what happened to the vegetation wind. `Scene::castShadows()` bound
`m_preparedInstanceTransformsDS`, written in `prepareRender()`, so at shadow time it held the
descriptor set captured on the previous frame: **another frame-in-flight slot**, outside this
pass's fence, carrying the previous frame's wind. A tree and its shadow swayed one frame apart, and
on the very first frame the member was still null and every vegetation shadow draw was skipped —
78 of the demo's 132 instanced components logging *"the sealed pipeline layout declares the
'PerSceneTransforms' set, but the renderable instance cannot provide it"*.

⚠️ **That error message is honest but its shape misleads.** It names a descriptor-set contract and
invites a search in `Saphir::Generator`; the divergence was neither in the generator nor in the
binding condition, it was in **when** the set became available. An item opened against it was
titled *"instanced vegetation casts no shadow"* and was **wrong**: the shadows were cast, from
frame 2 onward, from a stale buffer. Measured before believing it — a top-down capture shows the
ground shadow offset from each canopy in the sun's direction, which ambient occlusion (centred
under the canopy) never does.

**Fix**: the wind is staged and uploaded in `Scene::updateVideoMemory()`, which runs immediately
before the shadow pass; `Scene::castShadows()` fetches the CURRENT frame's descriptor set instead
of the prepared member. The previous view-projection half of the same header stays in
`prepareRender()` behind its primary-view guard — it needs a render target, the wind does not. The
`InstanceTransforms` upload is cumulative, so the later one still carries both.

⚠️ **Rule**: a per-frame value the SHADOW pass must see is staged in `updateVideoMemory()`, never
in `prepareRender()`. Same family as the `[ONE FRAME, ONE TRUTH]` latch in `prepareRender()`: a
frame must read one state, and a pass must read its own slot.

### ⚠⚠ A SPARSE cutout mask vanishes at distance under a FIXED threshold — whatever the mips do (Sep 2026, FIXED)

Symptom (owner, forest): far pines were bare trunks, full crowns up close; only the conifers. It is not
the LOD — forcing every tree to LOD 0 changed nothing — and not the geometry (the side opacity of the
crown is the same at every level). The needle card is 23 % opaque; a box-filtered mip of it averages to
0.23, a fixed 0.5 threshold drops the card whole. Castaño's coverage-preserving mips do not rescue it: a
2×1 or 1×1 level can only express 0 or 1, and 0 is the nearest to 23 %.

Fix: the HASHED cutout (`StandardResource::enableHashedAlphaTest()`, Wyman & McGuire 2017), on the mean
mips a box filter already gives. Two traps met on the way:

- ⚠️ Blaming the TAA, then the mips, then the preset density — each was measured and cleared before the
  real cause. **Force the suspected variable (LOD 0 here) and photograph at the owner's pose** before
  touching anything; the density change I made first made the pines barer, not fuller.
- ⚠️ A hashed threshold anchored on the WORLD position crawls under the wind: anchor it on the REST
  position (`svRestPositionModelSpace`). A per-primitive anchor (`gl_PrimitiveID`) is out: it needs the
  geometry-shader feature, which MoltenVK lacks.

Details and numbers: `src/Graphics/AGENTS.md` § Alpha Test and § Alpha COVERAGE.

### ⚠⚠⚠ The BC7 mip chain lost the MEAN of every texture — a bilinear resample is not a mip filter (Sep 2026, FIXED)

Symptom: distant pines rendered as bare trunks (owner, `forest` and `terrain`), and their imposter atlas baked bare
(1.9 % coverage). Not the LOD, not the alpha test, not the cache: the conifer with the BROADLEAF's textures was full
at 380 m, so it was the texture. `TextureCompressor` built each level with `Processor::resize(Linear)`, a display
resize that reads two pixels around ONE point per destination pixel, at x·(w−1)/W from the top-left corner — a 1 × 1
target is the corner pixel. Measured on the 23 % needle mask (1022 × 2048): mean 0.35 at 3 × 8, **0.001** at 1 × 4;
the broadleaf's mask (1024²) went 0.38 → 0.118 → 0.000. Every card small enough to sample the tail vanished, and
every texture of the engine had a wrong mip tail. Fix: emeraude-base `Processor::downsample()` (exact area-weighted
box filter, odd sizes included), `generateMip()` uses it, `TextureCache::Version` 3.
⚠️ Measure a mip chain OFFLINE on the real image before suspecting the shader: a 20-line probe gave the answer the
screenshots could not.

### ⚠⚠⚠ Holding a render-target list lock across its callback DEADLOCKED the logic and render threads (Sep 2026, FIXED)

Symptom (owner): `terrain` with its forest ran smoothly for about a second, then froze for good — the console
silent, no imposter atlas baked; the same forest without imposters (`imposters=false`) never froze. Thread stacks (gdb):
the LOGIC thread, updating the sun node under the node lock, reached `SkyFollowsSun` → `refreshAmbientLightProperties()`
→ `forEachRenderToTexture()` and waited for the texture-target list lock; the RENDER thread held that very lock in
`renderRenderToTextures()` → `prepareRender(imposterBake)` → `populateRenderLists()` and waited for the node lock.
Latent since the helpers existed: it needs a render-to-texture target that is PREPARED (the list was empty in
`terrain` until the imposter bake) and a logic-side caller of the list running under the node lock (an animated sun
refreshes the ambient every tick — a frozen sun almost never, which is why runs at `--demo-options 100000,25` passed).
Fix: `forEachRenderToShadowMap/Texture/View()` now SNAPSHOT the list under the lock and process it without
(`Scene::snapshotRenderTargets()`). Rule: never hold a container lock while calling back into code that takes other
locks — the `.claude/rules` "DEFER" rule, applied to locks.

### ⚠️ The imposter bake needs a COARSE LOD and a TRANSPARENT clear (Sep 2026)

Two faults of the first bake, both silent: the atlas was 100 % covered (the renderer's opaque clear colour was kept,
`ImposterBake` now overrides it with transparent black), and the aspen and pine views were nearly empty (baked at
LOD 0, whose cards fall under a pixel of a 128 px view; the camera now stands at 280 m so `selectLODLevel()` picks the
last level of the setting's ladder; since 2026-12-25 the bake holds it there, `Toolkit::bakeTreeImposter()`: the ladder of the
view goes further, and its levels bake a forest 2 to 4 % darker). Graphics `AGENTS.md` § 15e.

### Every logical device enables VK_KHR_portability_subset when advertised — the compute device too (Oct 2026)

The physics compute device (`Instance::getComputeDevice()`) was created with an empty extension list: on MoltenVK
`VUID-VkDeviceCreateInfo-pProperties-04451`, "Unable to find a suitable compute device", no physics acceleration.
`Instance::requestPortabilitySubset()` is now the ONE place that enables the extension AND requests every portability
feature the physical device reports; the graphics and the compute device creations both call it. Proof on the M6
(`Core/Physics/EnableAcceleration = true`, validation ON): `balls-of-steel` and `sponza`, 0 VUID, the
`PhysicsManagerService` and its `VulkanTransferManagerService` up. A new logical device creation must call it too.

### Logic time is a CYCLE COUNT; milliseconds and microseconds are derived from it (Oct 2026)

`WorldPhysicsUpdateCycleDurationMS< uint32_t >` is `1000 / 60` in integer arithmetic: **16**, not 16.67. Every timer that
added it once per logic cycle ran **4.2 % slow** (a `Sequence(15000)` lasted 15.6 s; ambience channels, particle
lifetimes, projet-alpha's explosion / fire / smoke lifetimes and grenade fuses likewise), and the microsecond step
(16666 for 16666.67) lost 40 µs per second in the scene, node and Core clocks and in the logic loop's deadline
(60.0024 cycles/s). Since 2026-10-12 every one of them COUNTS cycles and derives its time with `Constants.hpp`
`logicCyclesToMilliseconds()` / `logicCyclesToMicroseconds()` (exact, 64-bit, rounded down) and
`millisecondsToLogicCycles()` (rounded up), all `static_assert`ed (900 cycles = 15 000 ms). The logic loop recomputes
its deadline as `origin + N × 1/60 s`. ⚠️ Never add a truncated step, never a float accumulator (it drifts): count, then
derive. A grep for `CycleDurationMS< uint32_t >` / `< int32_t >` / `CycleDurationUS< uint64_t >` used as a step must
find nothing outside a definition.

### A mesh pipeline renders at most maxMeshMultiviewViewCount views: a cubemap shadow takes the vertex path (Oct 2026)

`VkPhysicalDeviceMeshShaderPropertiesEXT::maxMeshMultiviewViewCount` is separate from `maxMultiviewViewCount` and is 4 on
NVIDIA (RTX 3060 / 3070 Ti / 3500 Ada). `citadel`'s fire point lights render a 6-view cubemap shadow, and the landscape
detail window (a mesh-shading surface) compiled a MESH shadow pipeline for it: `VUID-VkGraphicsPipelineCreateInfo-renderPass-12325`,
then every frame "Unable to get ready for shadow casting" (2 515 error lines in a sweep run). Owner decision 2026-10-12:
`Saphir::Generator::Abstract::generateShaderProgram()` latches the mesh path OFF when the target renders more views
than that limit (`Vulkan::RenderPass::viewCount()`), before the cache key: the surface draws its flat grid there, like
on a device without mesh shaders; one Info line says so. Measured: `citadel` 2 VUID + 2 515 errors → 0 / 0, the
displaced cobblestones still drawn in the scene pass; `terrain` 0 VUID.

### Every RT storage binding is written, a stand-in when the scene has no buffer for it (Oct 2026)

The ray-query programs (RTGI, RTR, the probes' compute) statically use bindings 1-4 of the RT set. A scene whose light
set is DISABLED has no RT light buffer (`LightSet::initialize()` returns early), and the renderer only wrote binding 3
when `RTLightBuffer()` was not null: `doom-loader` (full-bright) gave 18 918 `VUID-vkCmdDraw/Dispatch-None-08114`
("never been updated"), harmless on NVIDIA because nothing was read (light count 0), but a driver may fault on it.
Owner decision 2026-10-12: `Renderer::m_RTStandInSSBO`, 64 zero bytes created with the RT set, is written into any of
bindings 1-4 the scene does not provide. Every RT storage block is a runtime-sized `vec4` array, so the stand-in reads
as an empty array (`lights.length() / 4` = 0 lights). Measured: `doom-loader` 18 918 → 0 VUID; `sponza` and
`global-illumination` (real buffers) 0 VUID. A new RT binding gets the same treatment.

### Sample counts are masks: intersect them, never take their minimum (Oct 2026)

`PhysicalDevice::getMaxAvailableSampleCount()` took `std::min(framebufferColorSampleCounts, framebufferDepthSampleCounts)`:
the numeric minimum of two BITMASKS. Colour {1, 2, 8} (0b1011) and depth {1, 2, 4} (0b0111) gave 0b0111 and its 4
samples, which the colour attachment refuses. `Device::checkMultisampleCount()` also passed any request at or below that
maximum through unchanged, even a count missing from a mask with gaps. Now `supportedFramebufferSampleCounts()` is the
AND of the two masks and `PhysicalDevice::highestSampleCountAtMost(mask, requested)` (constexpr, `static_assert`ed on
synthetic masks in `PhysicalDevice.cpp`) picks the highest supported count at most the request — the settings value
`Core/Video/Framebuffer/Samples` included.

### The TBN space display is gated on the device's geometry stage (Oct 2026)

On a device without `geometryShader` (MoltenVK) `coordinates-debug` still generated the TBN space program per instance and
per attempt: 417 "Unable to generate the TBN space program", 100 VUIDs (5 kinds × 20, the layer's duplicate cap), and a
`UNASSIGNED-Threading-MultipleThreads-Write` at `vkDestroyDevice`. **Fix:** `Device::geometryShaderEnabled()`;
`Renderer::isTBNSpaceRenderingAvailable()` is THE gate — `enableTBNSpaceRendering(true)` is refused with one warning,
`RenderableInstance::Abstract` never generates the program, the `enableTBN` console command answers an error. Proof on
the M6: 0 generation attempt, 0 VUID, 0 UNASSIGNED. The threading report was not a live race: Core (then) drained the pool
twice and joins the rendering and logic threads before the device is destroyed, the last failing compilation was long before;
it vanished with the failing `vkCreateShaderModule` calls.

**A geometry without a vertex tangent space is never retried either (2026-10-12).** On a device WITH the geometry stage
(NVIDIA, Linux), `enableTBN(true)` on `coordinates-debug` flagged all 13 instances, 11 of them on geometries without a
tangent space in their vertex buffer (sky box, boundary planes, bounding boxes, axes); each failure only logged, so every
frame tried again: 24 805 "Unable to generate the TBN space program" and ~99 000 `[Error]` lines in 20 s. Owner decision
(refusal a + b): the console command skips such an instance ("enabled on 2, skipped 11 whose geometry has no tangent
space"), and `RenderableInstance::Abstract::refuseTBNSpace()` turns a late discovery (a geometry still loading when the
flag was set: a warning) or a failed generation (an error) into ONE message, then `isDisplayTBNSpaceEnabled()` answers
false until `enableDisplayTBNSpace(true)` re-arms it. ⚠️ The refusal is its own `std::atomic_bool`, never a bit of the
flags: the render thread sets it while the main thread writes the (non-atomic) `FlagTrait` bits. Ask
`Geometry::Interface::tangentSpaceEnabled()` (the vertex buffer), not `surfaceProvidesTangentSpace()`. Proof (Linux,
validation ON): 0 TBN error, 0 VUID; the TBN lines drawn (TBN on vs off: 75 770 pixels differ, off vs off: 260).

## Related Documentation

- `@AGENTS.md` - Engine root context
- `@src/PlatformSpecific/AGENTS.md` - Platform-specific system details
- `@src/Graphics/AGENTS.md` - Graphics system
- `@src/Saphir/AGENTS.md` - Shader generation system

---

## Console / MCP

### ⚠️ jsoncpp is built WITHOUT exceptions: a type-mismatched read of client JSON calls abort() (Sep 2026)

- **What happens:** `JSON_USE_EXCEPTION=Off`, so jsoncpp's `JSON_FAIL_MESSAGE` is `assert` + `abort()`.
  `value.asString()` on an object, `value.get(…)`/`operator[]`/`isMember()` on an array or a string —
  every one of them KILLS THE PROCESS. On a network endpoint that is a one-request denial of service:
  `{"jsonrpc":{}}` would have stopped the engine.
- **Found:** reviewing the MCP server before its first build (2026-09-27); the first draft read
  `message.get("jsonrpc", "").asString()` and `params["_meta"].get(…)` straight from the client.
- **Rule:** read client JSON ONLY through `Console::MCP::member()` / `stringMember()` / `boolMember()`
  (`src/Console/MCP/Protocol.hpp`), or check `isObject()`/`isString()`/… before every access. Our own
  JSON (built by the engine) is safe. `tools/mcp-conformance.py` sends 16 malformed shapes and checks the
  engine is still alive after each.

### A console command may change the console tree: never keep a Command pointer across executions (Sep 2026)

- **What happens:** a command that switches scenes or unloads an act unregisters controllables — the
  active scene's `PostProcess` node, projet-alpha's `Act` — and destroys their `Command` objects.
- **Where it bites:** the MCP server runs a batch of queued `tools/call` in one main-thread pass with a
  tool list built at its start; the second call would have used a dangling pointer if the first one
  switched scenes.
- **Rule:** compare `Controller::consoleTreeRevision()` before using pointers gathered earlier, and
  rebuild (`Server::processPendingRequests()` does). The same revision drives
  `notifications/tools/list_changed`.

### The console tree is main-thread state; a network thread must never read it (Sep 2026)

- The TCP console and the MCP server both run their sockets on a network thread. The tree
  (`ControllableTrait`, `Command`) is only read on the main thread: requests are queued and executed in
  `Controller::poll()`, and the answer is handed back. The MCP server goes further — every socket
  operation happens on its own network thread (answers are `asio::post`ed there), so no socket is ever
  touched by two threads. `RemoteListener` writes from both threads and needs `m_writeMutex` for it.

### Windows reports a port held by another process as ACCESS DENIED, not "in use" (Sep 2026)

- **Seen:** the Windows peer's MCP server could not listen on `127.0.0.1:7778` — ASUS Armoury Crate
  (preinstalled on ASUS laptops) holds it with `SO_EXCLUSIVEADDRUSE`, which Windows reports as
  `WSAEACCES` ("access forbidden by its access permissions"), sending the reader toward permissions.
- **Now:** the MCP default port moved to 17778 (owner decision); a settings file written before keeps
  7778 (projet-alpha never resets its settings). `HTTPServer` (MCP) and `RemoteListener` add a hint to a
  refused bind: "another process holds the port" (`address_in_use`), "a privileged port, or, on Windows, a
  port another process holds exclusively" (`access_denied`), and the console names the setting to change. The
  engine keeps running; only that channel stays closed.
- **Since 2026-12-11** the engine's own listeners are exclusive on Windows too (`SO_EXCLUSIVEADDRUSE`, base
  `Network::setListeningAddressSharing`): a port held by another process WITHOUT exclusivity is then reported
  `WSAEADDRINUSE` ("address in use"), measured on Windows 11 with a plain Python listener; with the settings
  port, the MCP server falls back to a port the system chooses.

### An entity NAME is not an address: six actors each carry a `Head` (Sep 2026)

- **What happened:** the component commands resolved `entity` with `Scene::findNode(name)`, which returns
  the FIRST node of that name. Every projet-alpha actor builds a `Head` node (camera `Eyes`, `Ears`,
  `SoundEmitter`); on `animation-debug` there are six, so `Camera.setExposure(Head, Eyes, …)` drove
  whichever the crawl met first — not necessarily the rendering camera — and answered success.
- **Rule:** an entity is addressed by the shortest UNIQUE suffix of its node path (`ACTOR_…06/Head`), and
  an ambiguous address is refused with its candidates (`Component::resolveEntity()`, owner decision
  2026-09-27). `listEntities()` prints each `address`; `Camera.getActive()` answers the rendering camera's.
  Never add a console lookup "by name" that returns the first match.

### A console setter must refuse what the engine would clamp or ignore (Sep 2026)

- **What happens:** many engine setters silently adjust their input — `Camera::setSensitivity()` clamps to
  the ISO range, `ParticlesEmitter::setParticleGeneratedPerCycle()` to the particle limit,
  `AbstractLightEmitter::enableShadowCasting()` does nothing without a shadow map, `SoundEmitter::pause()`
  does nothing without a source. A command forwarding them answers "set to X" while Y (or nothing) was
  applied — a client (an AI) then reasons on a value the scene never had.
- **Rule:** read the setter's BODY before exposing it; a clamp or an early `return` becomes a refusal with
  the reason in the adapter. Each setter answers the component's new state, so a client sees what was
  applied.
- **Worse — a creation-time switch flipped live:** `enableShadowCasting(false)` on the `forest` CSM sun put
  the whole floor INTO shadow (mean 121 → 104 with the lighting family off, zero VUID). The cause written that day (the map
  still sampled) was wrong: the pass without shadow read a cascaded sun's block at the wrong offsets, and the sun lit nothing
  (fixed on 2026-12-24, `docs/shadow-mapping.md` § *One uniform block for every directional light*). Test a new setter on a real scene, both ways, before exposing it.

### A flat collision mesh had an INVALID box — `AACuboid::isValid()` refuses zero thickness (Oct 2026)

`Space3D::AACuboid::isValid()` requires `maximum > minimum` on EVERY axis, and `merge()` skips an invalid box. A flat
triangle mesh (a floor, a panel) has a box of zero thickness along its normal: built as an `AACuboid` it would be
refused — not inserted in the physics octree, never overlapping anything. `TriangleMeshCollisionModel` thickens its
boxes by 1 mm (`BoundsPadding`), and the base `TriangleMesh` keeps its node bounds as plain min / max vectors.
**Rule:** never build an `AACuboid` from data that may be flat (a plane, an axis-aligned triangle) without a padding.

### Third-party sources compiled inside the engine target are not judged by the paranoid set (Oct 2026)

Dear ImGui's `.cpp` files were compiled inside the engine target, so they received the cascade's `-Werror` paranoid
warning set (≈ 6 000 findings in upstream code). A per-source `-w` / `/w` silenced them, but on MSVC a per-source `/w`
on top of the target's `/W4` prints `cl : Command line warning D9025: overriding '/W4' with '/w'` for every such file
(7 lines per configuration, Windows-PA, 2026-10-10). Since 2026-10-11 ImGui is its own OBJECT library
`EmeraudeImGui` (`cmake/SetupPostSourcesImGui.cmake`), compiled with emeraude-base's
`EMERAUDE_THIRD_PARTY_COMPILE_OPTIONS` (the cascade's code generation options without the warning set, plus `-w` /
`/w`), and its objects are linked into the engine through `$<TARGET_OBJECTS:EmeraudeImGui>`. **Rule:** a vendored
source compiled into a cascade target goes into its own object library with `EMERAUDE_THIRD_PARTY_COMPILE_OPTIONS`;
never a per-source flag that contradicts the target's; the cascade's own code that calls it stays fully checked.

### Two profiles of rendering defaults: `EMERAUDE_RENDERING_HIGH_QUALITY_DEFAULTS` (Oct 2026)

Two sibling options follow the same mechanism (owner, 2026-10-11): `EMERAUDE_INFOS_DEFAULTS` (every `ShowInformation`
and `Core/Video/VulkanInstance/EnableDebug` true) and `EMERAUDE_CAPTURE_DEFAULTS` (audio / video capture and RushMaker
on). The three are applied by one `foreach` in the engine's `CMakeLists.txt` as PUBLIC compile definitions.

`SettingKeys.hpp` declares two sets of defaults for the rendering keys, selected by the CMake option
`EMERAUDE_RENDERING_HIGH_QUALITY_DEFAULTS` (Off by default; projet-alpha sets it On). A default only applies to a key
absent from the settings file, so a machine moves to the other profile by deleting those keys.

| Key | Off ("zero problem") | On (correct rendering) |
|---|---|---|
| `Texture/MinFilter`, `MagFilter`, `MipFilter` | `nearest` | `linear` |
| `Texture/MipMappingLevels` | 1 | 1024 (the whole chain, bounded by the image) |
| `Texture/AnisotropyLevels` | 0 | 8 |
| `Texture/POMIterations` | 0 | 4 |
| `ShadowMapping/EnablePCF`, `PCFSamples` | false, 2 | true, 4 |
| `PostProcessing/TemporalAA/Enabled` | false | true |
| `PostProcessing/IndirectDiffuse/Enabled`, `Reflections/Enabled` | false | true |
| `PostProcessing/DepthOfField/Enabled`, `MotionBlur/Enabled` | false | true |
| `PostProcessing/Clouds/Enabled`, `Clouds/ShadowsEnabled`, `Combustion/Enabled`, `Combustion/ShadowsEnabled`, `Combustion/ReflectionsEnabled` | false | true |
| `PostProcessing/LightingLane` | `ScreenSpace` (no RT structure built) | `Auto` |

The "On" column is the owner's hand-tuned Linux file of 2026-10-10, measured key by key against the defaults
(an empty settings file written back by the engine). **Trap (measured 2026-10-11):** the option is a PUBLIC compile
definition on the engine target, never a `#cmakedefine` in a generated header. `SettingKeys.hpp` does not include
`emeraude_config.hpp` (the May 2026 include policy), so with the header the `#ifdef` depended on each translation
unit's include order: the same binary wrote the textures / PCF / TAA keys from the high profile and the
post-processing keys from the low one. **Rule:** a macro read by `SettingKeys.hpp` (or any widely included header)
reaches it through `target_compile_definitions(... PUBLIC ...)`. A consumer that wants the high profile sets the normal
variable before adding the engine (`set(EMERAUDE_RENDERING_HIGH_QUALITY_DEFAULTS ON)`; CMP0077 makes it win over the
engine's `option()`, even in an already configured build directory).
This profile is the owner's answer (2026-10-11) to the former "default texture filtering is nearest" item: neither
moving the engine's defaults nor restoring the quality keys after a settings reset, but a per-application profile.
⚠️ A quality profile never raises `Core/Graphics/ShadowMapping/NormalOffsetScale`: the offset a wider filter needs is derived
from `PCFSamples` since 2026-12-27, the key only ADDS to it (`docs/shadow-mapping.md` § Normal-offset).

### The Vulkan SDK comes from the external dependencies, never from an installed SDK (Oct 2026)

Since 2026-10-11 `cmake/SetupVulkan.cmake` takes the Vulkan headers ONLY from `${EMERAUDE_EXT_LIBS_PATH}/vulkan-sdk/`
(extracted from the LunarG SDK by ext-deps-generator's `extract_vulkan_sdk.py`, which owns the version; configuration
stops if it is missing), and the engine **links no Vulkan library at all** (owner decision 2026-10-11, option A):
- `Vulkan::Loader` (owned by `PlatformManager`, opened before `glfwInit()`, closed after `glfwTerminate()`) opens the
  subtree's loader by EXPLICIT path — `<build>/vulkan/libvulkan.so.1`, `<build>\vulkan\vulkan-1.dll`, macOS
  `Contents/Frameworks/libvulkan.1.dylib` — and hands its `vkGetInstanceProcAddr` to volk (`volkInitializeCustom()`,
  pinned to the SDK's tag, `VK_NO_PROTOTYPES` PUBLIC), to GLFW (`glfwInitVulkanLoader()`) and to VMA
  (`VMA_DYNAMIC_VULKAN_FUNCTIONS`). ImGui uses `IMGUI_IMPL_VULKAN_USE_VOLK`.
- `Instance` calls `volkLoadInstance()` after `vkCreateInstance()`; device functions go through the instance dispatch
  (no `volkLoadDevice()`), which serves the graphics AND the compute device.
- CEF keeps its own `libvulkan.so.1` / `vulkan-1.dll` (1.4.361) next to the application for its GPU process: an explicit
  path (Linux `RTLD_LOCAL | RTLD_DEEPBIND`, Windows `LoadLibraryExW`) never shares it.
- Windows: a `vulkan-1.dll` locked by another process (`ERROR_SHARING_VIOLATION`, 32: an installer or an updater still
  writing it, an antivirus scanning it) is loaded again `Loader::SharingViolationRetryCount` (8) times,
  `SharingViolationRetryInterval` (250 ms) apart; if the lock lasts, the error names it ("another program keeps the file
  locked … wait for it to finish") and the startup fails as before (owner decision 2026-11-12; production 2026-11-03,
  one report: the platform manager's Fatal after "error 32"; its item closed on 2026-12-19 on the owner's word, before a
  release's reports confirmed it, the crash-report tool flagging a recurrence). Windows peer (engine 7e21d7e0, the file held with share
  mode 0): released 1 s after the warning → loaded 1.3 s later, a normal start, 0 VUID; held → the named error, exit 1.
- The validation layer is copied to `<build>/vulkan/explicit_layer.d/` (macOS `Contents/Resources/vulkan/
  explicit_layer.d/`). `PlatformManager::prepareVulkanLoaderEnvironment()` puts that directory first in
  `VK_ADD_LAYER_PATH` (and pins the macOS bundled driver, `VK_DRIVER_FILES`); **the consumer's `main()` calls it first,
  before CEF and any thread** (projet-alpha: the three `Boot/*/main.*`, right after `current_path()`), because POSIX
  `setenv()` races any concurrent `getenv()` and CEF's threads exist once `CefInitialize()` ran. `PlatformManager::
  onInitialize()` only reads the result and warns "The Vulkan loader environment was not prepared" when it was not
  called (owner decision 2026-10-11; item environment-written-after-cef-threads-start closed).
  The check reads through `PlatformSpecific::readEnvironmentVariable()`: on Windows `getenv()` / `_dupenv_s()` read the
  C runtime's copy of the environment, taken at startup, which never sees `SetEnvironmentVariableW()` (Windows-PA,
  2026-10-11: `_dupenv_s` null while `GetEnvironmentVariableW` returned the value), and MSVC refuses `getenv` (C4996
  under `/WX`) — Windows reads the process block, the one the loader reads.

**Why no installed SDK path at all:** the macOS SDK installs its headers in `/usr/local/include`, together with its
own glslang. As `-I`, that directory made `<glslang/...>` resolve to the SDK's glslang 16.4 instead of the ext-deps
16.5 the engine links: `glslang::SpvOptions` had gained a field, so `GlslangToSpv()` read the engine's options one field
off and one byte past the object (it was later added with `-idirafter`, searched after everything else). The
`vulkan-sdk/include` subtree carries only `vulkan/*.h` and `vk_video/*.h`: no other library's header can leak in.
Proof on Linux (2026-10-11): neither `libEmeraude.so` nor the binary has a `NEEDED libvulkan`; the log says `Vulkan
loader '<build>/vulkan/libvulkan.so.1' opened (instance version 1.4.363)` and `Insert instance layer
"VK_LAYER_KHRONOS_validation" (<build>/vulkan/explicit_layer.d/libVkLayer_khronos_validation.so)` with Debian's layer
still installed and no variable set by hand; sponza 0 VUID, MCP 1881/1881, exit 0; ImGui initialised through volk.

**Where the SDK minimum lives, and the re-publication trap (owner, 2026-10-11).** It lives in the ext-deps-generator
archives, and never as binaries in this repository, which a first plan had proposed (`dependencies/VulkanSDK/<OS>/`).
That gives one source of truth for every native dependency (glslang already came from there) and keeps binaries out of
the public history. Each redistributed component ships its own licence in the subtree's `LICENSES/` (ext-deps-generator
6bf023f: Vulkan-Headers, Vulkan-Loader, Vulkan-ValidationLayers, SPIRV-Headers, SPIRV-Tools, MoltenVK); LunarG's
notice says the SDK has no licence of its own.

The published v018 was **upgraded in place**: it was re-published with `vulkan-sdk/`, and the system SDKs were then
removed from the three machines (2026-10-11 validation campaign, rounds 7-8: projet-alpha builds and runs from the v018
downloads on Linux, macOS and Windows).

⚠️ `InstallDependencies.cmake` does not download when `dependencies/<dir>` is stamped with the current version (or when
`<dir>.<version>.zip` is cached). A tag RE-PUBLISHED in place keeps the same version, so a machine that extracted it
before keeps the old content: delete both to fetch it again. A version BUMP is handled since 2026-10-20 (the
`<dir>.version` stamp, base `docs/integration.md` § The version stamp) — before it, an older extraction was kept after a
bump too.

### A descriptor set larger than maxPerSetDescriptors must be confirmed by vkGetDescriptorSetLayoutSupport (Oct 2026)

The update-after-bind limits are not the only ceiling of a set: `VkPhysicalDeviceMaintenance3Properties::
maxPerSetDescriptors` is, and a layout above it is valid only when `vkGetDescriptorSetLayoutSupport` says so
(`VUID-vkCreateDescriptorSetLayout-support-09582`, checked by the validation layer since 1.4.363). MoltenVK on an
Apple M6 (1.4.2) reports 1212 while its update-after-bind budget is 500000: the desired bindless table (4928) was
refused, the renderer did not start under validation (and MoltenVK tolerated it without the layer — a spec violation
that "works"). `BindlessTextureManager::computeCapacities()` now picks the profile on the update-after-bind budget,
asks `isLayoutSupported()` (the exact bindings and flags), and picks again on `min(budget, maxPerSetDescriptors)` if
refused. Proved on the M6 (2026-10-11): reduced profile 1D 32 / 2D 956 / 3D 32 / Cube 128 / CubeArray 32, 0 VUID on
the 34 demos that have their data, sponza and citadel textures identical to the full table. NVIDIA keeps the desired
profile (`maxPerSetDescriptors` 4294967295). **Rule:** every descriptor set layout sized from device limits is checked
with `vkGetDescriptorSetLayoutSupport` before it is created.

### A service whose initialisation failed is never terminated by Core: it releases its partial state itself (Oct 2026)

`ServiceInterface::initialize()` marks a service usable only when `onInitialize()` succeeds, and Core terminates only
the usable ones. A failure in the middle of `onInitialize()` therefore left the Renderer's TransferManager (a command
buffer, two pools, a fence) alive until `~Renderer()`, after the device: SIGABRT in the loader (macOS, 2026-10-11),
then a SIGSEGV on a null `vkFreeCommandBuffers` once volk was finalized. `Renderer::onInitialize()` now runs
`initializeRenderingStack()` and calls `onTerminate()` on failure once the device exists; `BindlessTextureManager`
does the same for its steps. Proved by fault injection on Linux (the bindless layout creation forced to fail): exit 1,
0 VUID, no leaked object, no abort. **Rule:** an `onInitialize()` that fails after creating anything releases it
before returning `false` (Ave Robustus II, every initialisation step exits cleanly).

### No power-of-two requirement on textures (Oct 2026)

`Instance` used to enable a "standard texture check" on devices with a single queue family ("Basic GPU do not support
flexible textures"), and `TextureResource::Abstract::validateTexture()` then refused every non-power-of-two image.
Vulkan 1.0 core supports such images on every device: on the Intel UHD 770 (Mesa ANV, one family) `basic-scenery`'s
1536 × 1536 ground textures were refused and the demo crashed on a null ground. Removed on 2026-10-11 (owner
decision); the real limits (`maxImageDimension2D`, format features) stay checked when the image is created. Proof:
`basic-scenery` on the Intel iGPU (`--window-less`), scene loaded, 0 VUID, exit 0.

### macOS: AppKit's window state restoration is off (Oct 2026)

After a crash, AppKit asks "reopen the windows?" in a modal shown from `[NSApplication run]` inside `glfwInit()`: every
unattended launch (sweeps, peers, CI) waited for a human (macOS peer, 2026-10-11). `PlatformManager::onInitialize()`
calls `PlatformSpecific::disableWindowStateRestoration()` (`AppKitDefaults.mac.mm`) before `glfwInit()`: it registers
`ApplePersistenceIgnoreState = YES` in the REGISTRATION domain of the user defaults (volatile, nothing written; a user or
argument value still wins). Proof on the M6: two crashes in a row, then an unattended launch loads its scene in 2 s, AppKit
logs "ApplePersistenceIgnoreState: Existing state will not be touched", `defaults read` finds nothing persisted.

### macOS: a zoom moves the window without a position callback — the position is read with the size (2026-12-19)

A zoom (`-[NSWindow zoom:]`: Window > Zoom, the green button with Option, `glfwMaximizeWindow()`) moves the window as it
resizes it, and GLFW's Cocoa backend posts no `windowDidMove:` for it: only `windowDidResize:`, so only the size and
framebuffer callbacks (GLFW 3.5 `cocoa_window.m`). `Window` refreshed its position from the position callback alone:
`getState()` kept the place before the zoom through every maximise / restore, and so did every reader of the cached state
(`Core::onWindowChanged()` → `updateNoScenePacing()` picks the monitor holding the window's centre, the saved window
position at the exit). `Window::windowSizeCallback()` now reads `glfwGetWindowPos()` on macOS (`if constexpr ( IsMacOS )`)
and raises `OSNotifiesWindowMovedTo` when it changed, before `OSNotifiesWindowResized`. Linux and Windows call the
position back themselves and are untouched. Thread: GLFW calls it back on the main thread, from `glfwPollEvents()`, the
thread that reads the cached state (the console commands, `Core::onWindowChanged()`).
Reached through the typed commands `Core.WindowService.maximize()` / `restore()` (owner decision 2026-12-19: a locked
session refuses Window > Zoom to scripting, System Events then sees no window). Proof on the M6 (macOS 27.2.1, the
display's 1920×1080 points, `collision-debug`, a window, the validation layer loaded, 0 VUID), the engine's
`getState()` against the window server's frame (`CGWindowListCopyWindowInfo`, frame top-left, title bar 32 points):
before the fix, five maximise / restore cycles all reported 556,171 while the frame went to 0,30 (1920×960) and back;
after it, every maximise reported 0,62 (the content's top-left: 30 + 32) and every restore 556,171, the window server
agreeing each time. `getState()` also says `"maximized"` (`GLFW_MAXIMIZED`, on macOS `-[NSWindow isZoomed]`).

---

## Concurrency / ThreadSanitizer

### ⚠️ An observer runs on the NOTIFYING thread — what it touches must be locked (2026-10-12)

`ObservableTrait::notify()` calls every observer synchronously, on the thread that notified. The track mixer notifies
from its event thread (the next track) and from any caller; `Core::onNotification()` then calls `notifyUser()` →
`Notifier::push()`, which appended to its list WITHOUT the lock the rest of the class used, while the notifier's timer
thread erased from it unlocked too. Under the TrackMixer TSan stress the list was corrupted: a `std::vector` growth of
2^63 bytes, then a crash. `push()` and the timer now take `m_notificationAccess` (`Base::Mutex`, `EMEN_GUARDED_BY`); the
timer draws after releasing it (`renderNotifications()` takes it again, behind the surface's buffer lock: never the
other order). Rule: an observer reached by a service with its own threads (`Audio::TrackMixer`, the resource loaders,
the network) locks what it shares, or defers to its own thread.

### ⚠️ Overlay lock order: m_physicalRepresentationUpdateMutex THEN m_screensAccess (2026-10-12)

`Overlay::Manager::onWindowResized()` (the window's thread) and `updateVideoMemory()` take the representation lock,
then the screens lock (`snapshotScreens()`); `render()` (the render thread) took the screens lock first and the
representation lock further down — a resize during a frame could deadlock (TSan lock-order-inversion). `render()` now
takes both in one `std::scoped_lock`.

`onWindowResized()` (main thread only, `Core::onWindowChanged()`) emits `OverlayResized` / `OverlayScaleChanged` AFTER
releasing the representation lock (2026-10-12): an observer that called back into the manager (`updateVideoMemory()`)
locked the mutex its own thread held — reproduced by `EmeraudeOverlayResizeStress` (main thread parked in
`updateVideoMemory()` under `onWindowResized()`, the process deaf to SIGTERM). The payloads are copies taken under the
lock. `OverlayScaleChanged` now compares the OVERLAY scale before and after (with `OverlayForceScaleKey` the window
content scale differs from it, and the old comparison fired the signal on every resize); its payload is that scale.
Since 2026-10-13 `RedrawRequested` is never emitted under a lock of the overlay either (owner decision, option (a)): a
request made on the thread running a representation pass (`updateVideoMemory()`, `onWindowResized()`, marked by
`Manager::RepresentationPass`) is recorded and emitted ONCE after the lock (`flushDeferredRedraw()`); the screen
notifications (`UIScreenCreated` / `Destroying` / `Destroyed`) leave `m_screensAccess` first (`Destroying` still before
the erase); a screen's redraw requests leave its `m_surfacesMutex` first (`UIScreen::DeferredRedraw`, declared before
the lock guard). The overlay stress found the two last ones as self-deadlocks once its observer called back on
`RedrawRequested`. The surface hooks (`onActiveBufferReady()`, `onTransitionBufferReady()`) still run inside the pass,
by design: an override must not call into the manager or take the surface's buffer lock — the CEF web views only post to
CEF (audited).

### ⚠️ The overlay's redraw requester reaches the manager through a severable link (2026-10-16, Ave Robustus II P4)

Every screen and surface received `[this]` of the `Overlay::Manager` as its redraw requester, called from any thread
(the notifier's timer, the render thread), never withdrawn: a screen or surface kept elsewhere (the notifier, the
application) after the manager ended would have called a destroyed object — safe only by destruction order. Now the
requester holds a `weak_ptr` to `Manager::RedrawLink {atomic manager, atomic requestsInFlight}`: it counts itself in
flight, then reads the manager; `severRedrawLink()` (`onTerminate()`, the destructor) clears the manager, then waits for
the requests in flight (sequentially consistent). ⚠️ NO lock may be held during the request: it notifies
`RedrawRequested`, whose handlers take the overlay's locks — a first version under a link mutex inverted the lock
order with a representation pass (`EmeraudeOverlayResizeStress`, TSan lock-order-inversion, 2026-10-16). Verified:
the stress twice under TSan (285 resizes, ~4 100 redraw requests, 0 report), the ASan startup sweep, projet-alpha
`sponza` + the menu 0 VUID.

### ⚠️ Overlay::Surface visibility is atomic (2026-10-12)

`show()` / `hide()` are called from any thread (the notifier's timer, a web view), `isVisible()` by the render thread:
`m_isVisible` is a `std::atomic_bool` (it was a plain `bool`, a race reported by TSan). So are `m_videoMemorySizeValid`
and `m_videoMemoryUpToDate` (2026-10-12, the overlay resize stress: `invalidate()` on the main thread under the
representation lock, `isVideoMemorySizeValid()` read by the notifier's timer under the surface's buffer lock — two
different locks). A new cross-thread flag must be atomic or locked too. ⚠️ Atomics remove the data race, not the
lost update. Since 2026-10-13 (owner decision, option (b)):
- the geometry state — `m_rectangle`, `m_depth`, `m_modelMatrix`, `m_latchedProperties` — lives under the LEAF lock
  `m_geometryAccess` (never held while taking another lock or calling out). The setters update the rectangle AND the
  model matrix under it, from any thread; `geometry()`, `modelMatrix()` and `latchedProperties()` return COPIES (they
  returned references — a source-compatible change for `const auto &` and temporaries, not for a non-const reference);
- the size validity is a generation pair (`m_sizeGeneration` bumped by `invalidate()`, `m_validSizeGeneration` stored
  by the rebuild with the generation it read BEFORE reading the geometry): an invalidation that lands during a rebuild
  is never lost, the next pass rebuilds again;
- `processUpdates()` takes the buffer lock through `std::unique_lock{…, std::try_to_lock}` (no manual pair).
Also found by the stress the same day: `UIScreen::empty()` read the surface list unlocked from the render thread (now
locked).

**The surface and screen lists (2026-10-13, owner decisions; former item `uiscreen-surface-list-read-unlocked`):**
- The surface STACK and the SCREENS are created, destroyed and reordered on the overlay's MAIN thread only — the thread
  that constructs `Overlay::Manager` and applies the window resizes. Checked in every build: an off-thread
  `createScreen()` / `destroyScreen()` / `clearScreens()` / `createSurface()` / `destroySurface()` / `clearSurfaces()` /
  `bringToFront()` / `sendToBack()` / `bringForward()` / `sendBackward()` / `moveAbove()` / `moveBelow()` is refused with a
  traced error (`UIScreen::isOwnerThread()`). Why: a new surface reads the shared `FramebufferProperties`, which that
  thread rewrites on every resize (a data race found when the stress created a surface from the logic thread; every
  real consumer creates on the main thread). The geometry setters stay usable from any thread.
- Readers: the input dispatchers of `UIScreen` and `Overlay::Manager` walk a COPY taken under the list's lock
  (`inputTargets()`: the stack, the input-exclusive surface or screen, the pointer-move tap) — a handler may call back
  into the screen, the mutex is not recursive; `getSurface()` / `screen()` / `findScreen()` search under the lock; the
  enable / disable / toggle calls act with the lock released (a visibility change requests a redraw). The pointer
  capture and the press observers stay input-thread state.
- `UIScreen::destroySurface()` / `clearSurfaces()` no longer `waitIdle()` under the lock: the surface retires its own GPU
  buffers (see the next entry).
Proof (Linux, lavapipe): the stress with the main thread creating / reordering / destroying a second surface and
dispatching pointer moves (~340 churns, ~1 370 moves per run) while the logic thread moves the first one: 0 TSan report
over 6 runs, 0 `VUID-` with validation, the off-thread creation refused.
Proof (2026-10-13, Linux, lavapipe, `tools/stress/OverlayResizeStress.cpp` with a surface moved / resized by the logic
thread every cycle and an observer calling back on `RedrawRequested`): the ORIGINAL overlay code gives 19-24 TSan data
races per run (`Matrix::reset` in `updateModelMatrix()` against the draw, the `AARectangle` setters, the surface vector);
with the redraw deferral disabled the main thread self-deadlocks at the first resize (`onWindowResized()` →
`invalidate()` → `RedrawRequested` → the observer's `updateVideoMemory()`); the fixed code: 0 report, 3 complete runs
(~280 resizes, ~2 470 `RedrawRequested`, 1 800 geometry changes each); `UIScreen::m_isVisible` (written by
`setVisibility()` on the application's thread, read by the render thread) became atomic the same day.

### ⚠️ An overlay surface's GPU buffers are RETIRED, never destroyed in place (2026-10-13)

A surface's image, view and descriptor set go to `Renderer::deferredDestructor()` (`Framebuffer::retire()`) when the
surface is rebuilt (`updatePhysicalRepresentation()`, `recreateTransitionBufferToRequestedSize()`) and when it is
destroyed (`~Surface()`). Owner decision 2026-10-13 (option (a) of the former item
`overlay-surface-rebuilt-while-a-frame-is-recorded`). Why: a screen or a surface is destroyed, and a resize rebuilds it,
on the main thread while the render thread may hold a frame it RECORDED (under the representation lock) but has not
SUBMITTED yet — `waitIdle()` covers only submitted work, and `~Surface()` had not even that. Found by the overlay stress:
lavapipe died in its queue thread (a SEGV, 4 runs of 6, and 1 of 4 on the code before the lot) as the stress destroyed
its screen at stop; with the validation layer the same moment gave `VUID-vkDestroyImageView-imageView-01026` and
`VUID-vkFreeDescriptorSets-pDescriptorSets-00309`. After the change: 0 `VUID-` with validation (shutdown included),
**0 report and 0 SEGV over 6 TSan runs**. The `waitIdle()` per rebuild is gone with it.
⚠️ `Framebuffer::destroy()` stays immediate: only for resources no recorded or submitted frame can reference.

### ⚠️ A resource's data is published by isLoaded() — read it only then (2026-10-12)

`MusicResource::duration()` read the samples a loading thread was still filling (a MIDI rendering): `duration()`,
`title()` and `artist()` answer their defaults until `isLoaded()` (an atomic status, written after the data). Any
accessor of a resource's loaded data that another thread may call follows the same rule.

### ⚠️ The ThreadSanitizer build of the engine: what it needs (2026-10-12)

`EMERAUDE_ENABLE_TSAN` (base option, the whole cascade instrumented; the engine's own option of the same name adds its
target flags and copies `resources/tsan_suppressions.txt`) and the stress executables (`tools/stress/`, built with it).
Measured on Linux (GCC 14, NVIDIA 3070 Ti):
- **The NVIDIA driver crashes under TSan** (a SEGV at device creation): run on lavapipe,
  `VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.json` (Mesa's software Vulkan; the mixer needs no real GPU).
- **The bundled Vulkan loader was opened with `RTLD_DEEPBIND`**, which the ASan / TSan runtimes refuse: a sanitized build
  loads it without (`Vulkan/Loader.cpp`, `__SANITIZE_THREAD__` / `__SANITIZE_ADDRESS__`).
- **Uninstrumented code reads as races**: OpenAL Soft (a prebuilt static library inside libEmeraude: `Voice::mix`,
  `Voice::prepare`, and since 2026-11-15 its allocator, `^al::allocator<`), glib / gio, Mesa / LLVM (libgomp too until OpenMP left the base, 2026-10-29). They are in
  `resources/tsan_suppressions.txt`; never suppress a frame of the cascade. Not in the file, seen once (2026-12-23): the
  state of the reverb (`ReverbStateFactory::create()`), read by the recorder's thread.
- `ALSOFT_DRIVERS=null` keeps OpenAL silent; `--window-less` needs no display.
- **macOS (M6, Apple clang)**: MoltenVK runs under TSan without crashing, so no software device is needed. But the stress
  executable is not an app bundle: stage `libvulkan.1.dylib` and `libMoltenVK.dylib` in `<build>/Frameworks` and set
  `VK_DRIVER_FILES` to the app's `MoltenVK_icd.json`. Configure with `-DCMAKE_OSX_ARCHITECTURES=arm64`.
  Measured 2026-10-12: base suite 0 report, TrackMixer stress 20 310 calls with 0 report. The shutdown took ~7 min while
  the loader finished decoding the playlist under TSan.
- The legacy suppression file listed `deadly_signal:` entries, which GCC's TSan refuses ("failed to parse
  suppressions", exit 66 before `main()`): fixed.

### ⚠️⚠️ Every pool job is OWNED — Core no longer cancels nor drains (Ave Robustus II P2, 2026-10-15)

The global `AbstractServiceProvider::cancelBackgroundWork()` flag, the decimator's `setCancellationFlag()` and the two
pool drains of `Core::run()` are GONE. Each job's owner holds it (`Base::TaskHandle` / `Base::TaskGroup`, declared
LAST) and stops and waits for it when it goes: the meshes their LOD job, the containers their loads, the provider the
local-data reloads and the CDLOD ray-tracing proxy, the resource manager its release pass, `Net::Manager` /
`APIClient` their transfers, `FrameCapture` its writer (table: `docs/subsystems/resources/06-async-lambda-capture-safety.md`).
The ONE ordering left in `Core`: `Core::terminate()` first calls `Resources::Manager::stopBackgroundWork()` — the
manager is a primary service, terminated after the renderer and the device, so it stops its own jobs before the
services they touch go.
- ⚠️ A job stopped before it starts NEVER RUNS (base contract): what its waiters expect is released by a "never ran"
  guard in its destructor (`ServiceAccess::DiscardedTaskGuard` fails the resource; `ResourceTrait::LocalDataReloadJob`
  ends the reload), which touches only what it holds. The stop REMOVES the queued tasks from the pool's queue (base
  `ThreadPool::purgeQueued()`): a first version only discarded them when a worker dequeued them, and the macOS M6 shutdown
  then waited 5.8 s behind the whole automatic-LOD generation queued before them (2026-10-15, fixed the same day).
- ⚠️ A job that holds its owner's last reference destroys the owner on its own thread, which then waits for itself:
  aborted (base D2). A mesh's LOD job captures `this`, never the mesh.
- ⚠️ An application (a `Core` subclass) that still holds GPU resources when `Core::terminate()` runs keeps them
  "used": they survive the renderer and `~Core()` destroys them after the device (`vmaDestroyBuffer`, a SEGV — found
  by `EmeraudeResourceJobsStress`'s first run). Drop them in `onBeforeCoreStop()` (or a user service's terminate).
Proof (Linux, 2026-10-15): `sponza` with automatic LODs quits in 0.60-0.72 s whatever the moment (62.8 s with the drain
alone, 2.2-9.1 s with the flag), 0 VUID; `EmeraudeResourceJobsStress` under TSan 0 report over 4 runs (projet-alpha
`docs/unit-testing.md` § ThreadSanitizer, 4).

### ⚠️ A raw `std::cout` beside the Tracer is a data race (2026-10-15, found by macOS-PA's TSan run)

The Tracer writes to `std::cout` under its own mutex; code that writes `std::cout` / `std::cerr` DIRECTLY while engine
threads trace (a pool worker loading a resource traces through `TraceInfo`) races on the stream's formatting state
(`ios_base::width`). libc++ (macOS) reports it under TSan — 3 of 6 `EmeraudeResourceJobsStress` runs; libstdc++ did
not. **Rule:** while the engine runs, print through the Tracer (`TraceInfo{ClassId} << …`), never a raw stream; a raw
stream is fine only before `Core` starts its threads or after `run()` returned. The three stress executables were
fixed the same day.

## Resources — `container< T >()` is null for an unregistered type (2026-10-19)

`ResourceTrait::container< T >()` returns `nullptr` when `Resources::Manager` registers no container for `T` (the
`registerContainer< T >()` list in `Manager.cpp`; `m_containers.emplace(typeid(...))` until 2026-12-15). `Texture3D::load()` called it for `VolumetricImageResource`,
which was never registered: every 3D texture load was a null dereference (found by reading while writing the template
guard; registered now, `Texture3D` checks the pointer). A new resource type is registered in that list, and a
`container< T >()` call site either checks the pointer or targets a registered type. `ColorBackgroundResource`,
`OceanResource` and `CDLODTerrainResource` have a `Container` alias or friend but no registered container (nothing asks
for them; the first two cannot even be built by the container's generic members).


## Physics — a wheel's brake and friction (2026-10-31)

### ⚠️ A braked wheel never rolled again while the pedal was pressed

The solver locked a wheel when its brake exceeded the wheel's OWN spin (`T > |ω| · I / h`); once stopped that threshold
is 0, so any brake torque locked it again every sub-step whatever the road's torque — no anti-lock brakes possible, and a
supercar's front wheels stayed held from 0.1 s (0.73-0.8 g). The held case must weigh the road too: kept only while
|β − I·ω + Δλ·r| ≤ T·h, else the wheel turns and the brake is a bounded spin constraint. The held solve itself must stay
(a pure spin constraint let a parked car creep at 63 mm/s). `docs/subsystems/physics/19-wheeled-vehicle.md` § Traps.

### ⚠️ A friction ellipse on slip-dependent bounds starves the other direction

`μ_lat(slip angle)` is tiny at a small angle (0.33 at 0.7° on Jolt's curve): the lateral impulse saturated that bound and
the ellipse cut the rolling friction to ~0.7 of its own — a spinning tyre transmitted 0.82 × its load instead of 1.17. The
ellipse goes on the curves' PEAKS; each impulse keeps its slip-dependent bound, taken every sub-step (a light wheel crosses
its whole curve within one step).

## Vulkan — a public name must not be a Windows macro (2026-12-02)

### ⚠️ `Sync::MemoryBarrier` did not link from a consumer including windows.h first: it is `Sync::GlobalMemoryBarrier` now

`winnt.h` defines `#define MemoryBarrier __faststorefence` (x64; a function-like `MemoryBarrier()` on ARM64). In a
consumer's translation unit where `windows.h` comes before the engine's headers (a precompiled header pulling it, for
instance), the class, its forward declaration in `Vulkan/CommandBuffer.hpp` and the call sites all became
`Sync::__faststorefence`: it compiled, then `CommandBuffer::pipelineBarrier(const Sync::MemoryBarrier &, …)` failed to
link (`LNK2019` on `…pipelineBarrier(class EmEn::Vulkan::Sync::__faststorefence const &, …)`) although the engine
library exported the symbol under its real name. The engine never met it: its own translation units do not see
`windows.h` at that point. Promoting the class to `EMEN_LEAN_API` changed nothing (it is header-only).

Fixed by the name: the class is `Vulkan::Sync::GlobalMemoryBarrier` (`Vulkan/Sync/GlobalMemoryBarrier.hpp`), the
specification's own term for `VkMemoryBarrier`; no `#undef` in an engine header (it would take a system macro away
from whoever includes it, and fail again when `windows.h` comes after). **Before naming a public class or function,
check the name against the Windows headers** (`CreateWindow`, `GetObject`, `min` / `max`, `near` / `far`,
`MemoryBarrier`…): the failure only shows in a consumer, one repository away, and only on Windows.
`docs/windows-export-api.md` § 7.


## Platform — a Windows checkout under a deep root cannot write the longest docs paths (2026-12-02)

### ⚠️ "Filename too long": git refused three graphics docs on a Windows worktree

**Symptom** (Windows, Git for Windows with `core.longpaths` off, a detached worktree under a deep scratch
directory): pulling `develop` at `78b1bf5e` failed on three files of
`docs/subsystems/graphics/13-12-post-processing-effects/` (the `07-`, `20-` and `32-` ones, the files that commit
changed) with `Filename too long`. The build was not affected: only documentation.
**Cause.** Without `core.longpaths`, Git for Windows keeps every path under `MAX_PATH` (260 characters with the
drive and the terminating NUL). The longest paths of the repository are 121 to 123 characters relative to its root,
all in `docs/subsystems/` (`13-12-post-processing-effects/41-…` and `42-…`, 28 files of 110 or more on 2026-12-02).
A checkout whose root is deeper than about 135 characters cannot write them; nested in a consumer under
`dependencies/emeraude-engine/`, the consumer's root must stay under about 106 characters. A pull that changes only
some of those files fails only on them: a fresh clone under the same root fails on all of them.
**Fix**, on the Windows side: `git config core.longpaths true` in that clone (or `--global`), or a shorter root
(a `subst` drive over a deep scratch directory). Nothing was renamed (owner decision, 2026-12-02).
**Rule**: a new docs file keeps its path under about 110 characters from the repository root — its slug is
short; a longer title goes in the file's `#` heading, not in its name. The same limit bites the build itself: an
include path of 263 characters failed with MSVC `C1083` in a worktree with junctioned dependencies (2026-11-27).


## Scenes — a render list's sort key (2026-12-15)

### ⚠️ A negative float converted to an unsigned key: the translucents were back to front on x86-64 only

**Symptom**: none seen. Found by reading the code (2026-12-01, frame path plan), fixed on 2026-12-15 (consolidation
campaign, lot B). The four translucent lists filed their batches under `static_cast< uint64_t >(-distance × 1000)`.
**Mechanism.** A float converted to an integer type that cannot represent it is undefined behaviour ([conv.fpint]).
The compilers do different things with it: x86-64 converts through the signed instruction (`cvttss2si`) and wraps
the value to 2^64 − d, which happened to give the right order; arm64 (`fcvtzu`) saturates to 0, so every key was equal
and the order was the octree walk's. One source line, two behaviours, and no warning from any compiler: only
UBSan's `-fsanitize=float-cast-overflow` sees it at runtime. A NaN or an infinity converted to an integer is the same
undefined behaviour, even when the value is positive.
**Fix**: `RenderBatch::distanceKey()` / `backToFrontKey()` (`docs/subsystems/scenes/15-render-list-categories.md`
§ Sort keys). The key never comes from a negative value, and every input is bounded before the conversion. Do not
"fix" it by converting through `int64_t` first: the order then still relies on two's-complement wrap-around.
**Proof**: the `static_assert`s after `RenderBatch` (order, zero, negative, NaN, infinity, `MaxDistance`), built by
GCC and clang (`gate.py commit`, 2026-12-15); `light-and-shadow-debug` and `particles` on a window-less test instance
(Linux, RTX 3070 Ti, NVIDIA 620.70.10, validation layer loaded): 0 `VUID-`, 0 `[Error]`, images checked.

### ⚠️ clang refuses a NaN COMPUTED in a constant expression; GCC accepts it

The first version of `distanceKey()` multiplied before testing (`scaled = distance × 1000`, then `!(scaled < max)`).
GCC Release evaluated `static_assert(distanceKey(quiet_NaN()) == …)` without complaint; clang (and therefore
clang-tidy and include-what-you-use) refused it: "static assertion expression is not an integral constant
expression", because floating-point arithmetic that PRODUCES a NaN is not a constant expression for clang. A
COMPARISON with a NaN is fine. **Rule**: in a `constexpr` function meant for `static_assert`, test the non-finite
inputs with comparisons BEFORE any arithmetic (`if ( !(x < Max) )` catches NaN, +inf and the out-of-range values in
one test; never rewrite it as `x >= Max`, which lets a NaN through). A GCC-only build does not prove a `static_assert`:
the gate's clang build does.

### ⚠️ MSVC's constant evaluator answers TRUE to an ordered comparison with a NaN (MSVC 19.44)

Engine `35df4cba` (the fix above) broke the Windows build: `static_assert(distanceKey(quiet_NaN()) == …)` failed with
C2607. Isolated by the Windows peer (2026-12-15, MSVC 19.44.35230, `/O2` and `/Od`): in a CONSTANT evaluation,
`nan < x` and `nan <= x` are true; equality, `nan != nan` and a bit test are right, and the RUNTIME is right. So
`distanceKey(NaN)` skipped the first test at compile time and returned 0 from `distance <= 0`. GCC and clang never
show it. **Rule**: a `constexpr` NaN test meant to hold on MSVC tests the BITS
(`(std::bit_cast< uint32_t >(x) & 0x7FFFFFFFU) > 0x7F800000U`), not an ordered comparison; not `x != x` either
(clang-tidy misc-redundant-expression). Fixed in `RenderBatch::distanceKey()` with the peer's patch, as received.
**MSVC is the first compiler of every `static_assert` written on Linux**: a pushed `static_assert` on floating-point
values waits for the Windows build before it is called proven.

## Scenes — a per-frame GPU buffer written by `renderOpaque()` (2026-12-16)

### ⚠️ One frame calls the scene's draw passes several times: a buffer they write must be FRAME-LINEAR

`Scene::renderOpaque()` runs once per render-to-texture and once per view in the SAME frame, all recorded before the
frame is submitted. A host-written buffer that each call fills from offset 0 — even one per frame in flight — is
overwritten by the next call before the GPU reads the first: the former multi-draw indirect buffers did exactly that
(removed 2026-12-16, consolidation lot C3). The rule: append from a cursor that the frame's start rewinds
(`MDI::BatchBuilder::beginFrame()`, called by `Renderer` after the fence wait), and when the buffer must grow in the
middle of a frame, RETIRE the old one through the `DeferredDestructor` (the calls already recorded read it) and size
the new one for the whole frame so far — sized for the last call alone, it was recreated at every frame.
Graphics doc 26-17.

### ⚠️ A batch draws with the state of its FIRST object

An indirect batch binds once (pipeline, push constants, sets) then draws every object. Only what differs per object
in a way the command carries may vary inside it: the InstanceTransforms slot (`firstInstance`). Anything else
per-object — a push-constant value, a per-model set — must be part of the batch key (`MDI::BatchBuilder::BatchKey`:
the animation frame index is) or exclude the object (`RenderableInstance::Abstract::indirectDrawProgram()`: a
`PerModel` set is). A new per-object push value on the instance-transforms path must be added to one or the other.

## Scenes — an order that follows the heap (2026-12-20)

### ⚠️ An ordered container of components keyed by ADDRESS, or a walk of an `unordered_*` container, differs between runs

A `std::set< std::shared_ptr< T > >` walks in address order, a `std::unordered_set` in the standard library's and the
heap's: anything decided by that walk — which lights pass a budget at an equal rank, the order of equal keys in a
render list — changes between launches and OS. The stable identity of a component is (entity `creationNumber()`,
component `linkOrdinal()`), as `Component::LinkOrder`; an entity's alone is its `creationNumber()`. Fixed in `LightSet`
and `Scene::gatherRenderingCandidates()`; the sweep and what stays open: item `results-that-depend-on-a-tie-order`. The
orders the standard library itself leaves open (an unstable sort's ties, a walk of an unordered container) and the base's
rule (a total order, ties broken by an index): emeraude-base `docs/subsystems/source-tree/36-orders-the-standard-leaves-open.md`.

### ⚠️ A comparator that reads a component's parent entity requires the component to leave the container BEFORE its entity dies

`Component::LinkOrder` reads `parentEntity().creationNumber()` at every comparison of an insert, a `find()` or an
`erase()` — the address order never dereferenced anything. A container fed by the entity's notifications is safe
(`Node::destroyTree()` and the scene's static entity removal clear the components first, each unlink notifies); a
container filled any other way must remove its components before their entity is destroyed.
`component-builder-pattern.md` § The link ordinal.

### ⚠️ macOS only: a constraint on a comparator's DECLARATION is evaluated where the key type may be incomplete

**Symptom** (AppleClang, libc++, 2026-12-20; Linux and Windows never see it): `Scene.cpp` stopped compiling with
`incomplete type 'EmEn::Scenes::Component::PointLight' used in … is_base_of` (also `SpotLight`, `LineLight`), then
`the specified comparator type does not provide a viable const call operator` in `<set>`, from `LightSet () noexcept = default;`.
**Mechanism:** libc++'s `~set()` static-asserts that the comparator is callable on `const` keys (its non-const comparator
diagnostic). Asking that evaluates `Component::LinkOrder::operator()`'s constraints at the container's declaration, and
`LightSet.hpp` only forward-declares the light types: `std::is_base_of_v` on an incomplete type is a hard error.
libstdc++ has no such check. **Rule:** no constraint on a comparator's declaration that needs a complete key type; check
it in the BODY (`static_assert`), which is instantiated only where the comparison runs, on complete types. Proof: the
macOS Release build of the cascade (engine `7b591c8a` + this fix: 0 error, 0 warning).

### ⚠️ An `unordered_map` keyed by an ENUM walks in another order on Windows; one keyed by `const char *` follows the linker

`std::hash` of an enumeration is the identity in libstdc++ and libc++, but FNV-1a over the bytes in MSVC's STL: the same
`unordered_map< ComponentType, … >` walks in one order on Linux and macOS and in another on Windows.
`StandardResource::m_components` decided by that walk which map kept its UVW transform past the slots, which animated map
`frameCount()` answered, and the order of the generated GLSL declarations (hence the SPIR-V). And `std::hash< const char * >`
hashes the POINTER: Saphir's structure declarations, keyed by string literals, came out in the order of the literals'
addresses — another order per build and per OS, two equal names at two addresses being two keys. Both fixed on
2026-12-20 (a `std::map` by `ComponentType`; a vector in declaration order, names compared by their characters). Rule:
a walk that emits text, assigns slots or picks "the first" never walks an unordered container; a string key is never a
pointer. Scene modifiers likewise: `Scene::m_modifiers` is keyed by `ModifierKey` (creation number, link ordinal), since
`forEachModifiers()` sums forces in its order.

## Saphir — 3D primary texture coordinates are the vertex stage's rule, in every pass (2026-12-24)

**Symptom:** an animated cutout — a flipbook with an alpha test, or a binary opacity — on a geometry with 2D UVs casts NO
shadow. The log holds `The vertex shader '<generator>VertexShader' needs 3D primary texture coordinates attributes
version, but the geometry '<name>' do not provide these.` (`VertexBufferFormatManager`), then `Unable to generate the shadow-casting program: the instance casts no
shadow in this render target.` The colour pass is right. Every mesh was concerned, not the sprites: their geometry
carried 3D coordinates (the 120 quads of § *Every sub-geometry of a renderable is TRACED*).
**Mechanism:** a flipbook's texture is an array and its frame is the third coordinate.
`AbstractVertexStage::synthesizeVertexTextureCoordinates()` answered a request for `sv3DTexCoord0` by declaring the 3D
vertex ATTRIBUTE, whatever the geometry. The colour pass alone knew the other way, beside the stage
(`Material::addVolumetricTextureFallback()`: `vec3(uv, frameIndex)`); `StandardResource::generateShadowVertexCode()`
asked the stage directly. Two pushes were missing too: `Unique::pushMatricesForShadowCasting()` wrote the frame index
in its instance-transforms branch only, and `Multiple` pushed nothing at all into a cubemap, colour pass included.
**Fix (owner: the rule lives in the stage, not in each material):** the stage passes a geometry's 3D coordinates through
and builds `vec3(uv, frameIndex)` for every other surface of a renderable — a heightfield's synthesized UVs included.
The helper is gone: no pass has anything to remember (a material requests the variable each of its textures reads).
Every instance pushes the frame index in every pass, at the offset `Generator::Abstract::declareMatrixPushConstantBlock()` gives it: 64 after M or MVP
(`Unique`), 72 in the instanced block (`Multiple::pushFrameIndexAlone()` for a cubemap).
⚠️ A static material pushes 0: a real volume texture (`Texture3D`) on a 2D-UV surface reads its slice w = 0, as it did
in the colour pass.
⚠️ A generator without a renderable (an overlay, a gizmo) keeps the attribute: it has no geometry to ask; the
vertex buffer format refuses it when its flags lack the 3D coordinates.
⚠️ A material whose PRIMARY coordinates are 3D on a synthesized surface was refused ("has no primary texture
coordinates"); it is served now, by the same rule.
**Proof** (`light-and-shadow-debug`, a flipbook cutout on a 2D-UV quad mesh, Release, validation layer loaded, 0 `VUID-`):
before, 0 texel of the mesh in the sun's cascade, the point light's cubemap and the spot's map, with the two log lines
above; after, 1 629-1 680 / 14 212-14 691 / 630-641 texels, and over 14 pauses each map changes exactly when the picture
on screen does. The animated sprite keeps its shadows, texel for texel at the same frame.
[`rundb/2026-12-24-rtx-3070-ti-animated-sprite-one-quad-delivered.md`](rundb/2026-12-24-rtx-3070-ti-animated-sprite-one-quad-delivered.md).

## Scenes — the flipbooks of the scene's own visuals stood still (2026-12-25)

**Symptom:** the sea of `terrain` and the water of `liminal` do not move (owner: "comment se fait-il que l'eau est figée ?"). No message in the log. An
animated sprite in the same scene plays normally, and so does the FFT ocean, which has no flipbook.
**Mechanism:** since 2026-11-16 a draw reads the animation time its component PUBLISHED into the render state slot (scenes topic 12).
`Scene::publishStateForRendering()` published the static entities and the nodes; the background, the ground, the ground detail and the sea are components of the
scene itself (`Scene::m_sceneVisualComponents`), in no entity, and nothing published them. Their time stayed 0, their flipbook on its first frame.
**Fix:** the scene publishes `m_sceneVisualComponents` with the rest.
⚠️ A state moved to a render state slot needs EVERY owner of a component to publish it: the entities, and the scene for its own.
**Proof** (Release, `--window-less`, camera still, mean change between captures taken two seconds apart, of 255, lower half of the picture): `terrain` with
`forest=false,clouds=false` 0.003 before, 5.2 to 5.9 after; `liminal` 0.02 to 0.04 before, 0.89 to 1.03 after; 0 `VUID-`.
The same on Windows (0.07 before, 5.5 to 6.7 after) and on macOS (0.06 to 0.09, then 3.3 to 3.6). Not looked at: an animated background or ground (no demo has one).

## Saphir — a depth-only program on a classic 2D target has no model matrix (2026-12-24)

**Symptom:** an object casts its shadow from the sun and from a bulb, not from a spot; the log holds
`'modelMatrix' : no such field in structure 'pcMatrices'` for `ShadowCastingVertexShader`, then `Unable to generate the
shadow-casting program: the instance casts no shadow in this render target`. Met with the cutout of a material written in a
file that requires `WorldPosition` (graphics topic 46).
**Mechanism:** `Generator::Abstract::declareMatrixPushConstantBlock()` gives a classic 2D program the model-view-projection
matrix already multiplied; only a cubemap and a cascaded map push the model matrix. Anything the shadow's vertex stage
derives from the model matrix (`PositionWorldSpace`, `NormalWorldSpace`) does not compile there. Nor does a classic 2D depth
program bind the view set: a fragment stage that reads the view block (the time) needs it enabled.
**Fix:** the material says what its shadow needs (`Material::Interface::shadowPassReadsView()`,
`shadowPassReadsWorldSpace()`) and `Generator::ShadowCasting` gives that program the view set and the model-pushed form
(`AbstractVertexStage::enableViewProjectionFromViewBlock()`): [`shadow-mapping.md`](shadow-mapping.md) § *The shadow of a
cutout that reads the view or the world space*.
⚠️ **Do not read the model matrix in the instance-transforms table from a shadow pass**: `Scene::updateVideoMemory()` runs
just before `Renderer::renderShadowMaps()`, and every `Scene::prepareRender()` — which stages the instances' entries — runs
after it. The entry a shadow pass would read is the previous frame's (the vegetation wind is staged in
`updateVideoMemory()` for that reason).
**Proof:** topic 46 § Verified, part 3 (the three kinds of shadow map, each light alone, 0 `VUID-`).

### ⚠️ A reactive mask measured without the temporal anti-aliasing measures nothing

`Material::Interface::reactiveMaskExpression()` is read by the temporal anti-aliasing alone
(`Effects/Resolve/TAA.cpp`). With `Core/Graphics/PostProcessing/TemporalAA/Enabled` off, six runs at `reactive` 0, 0.49 and
1, on a scrolling and on a still pattern, gave the same picture (2026-12-24). Read the setting of the copy before the series.

## Bindless set — a slot shared by several users was freed by the first one gone (2026-12-25)

**Symptom:** none reported. Found by reading, when a fire had to drop its light's projected texture while a second fire kept its own.
**Mechanism:** `BindlessTextureSet` gives one slot to one texture, whoever registers it, but did not count who. Two lights projecting
the same cubemap, two clouds of the same shape shared a slot; the first one destroyed freed it, and the next texture registered took
it. The survivor then read a stranger's texture.
**Fix:** `BindlessTextureSet::Registration` counts the users; the last one gone frees the slot. Two faults beside it were fixed with
it: `AbstractLightEmitter::setColorProjectionTexture()` never gave the replaced texture's slot back, and the render thread read the
live pointer to choose its light pass (now `publishedColorProjection(readStateIndex)`).
⚠️ Register once, unregister once: a second registration by the same user keeps the slot for ever.
⚠️ Known limit, older than this fix: a freed slot is reused at once, while a frame in flight may still name it.
**Proof:** the class alone, before and after (a second texture took the survivor's slot; it does not any more); two fires on
`game-logic`, one switched seven times, then dead, the other keeps its pattern, 0 `VUID-`.

## Scenes — a render list points into a node that may be removed during the frame (2026-12-26)

**Symptom:** none reported. AddressSanitizer, on `game-logic` with the action `spawn-explosion`: heap-use-after-free in
`Scene::renderLightedSelection()`, the node of an exploded barrel destroyed by the logic thread.
**Mechanism:** a `RenderBatch` holds the ADDRESS of its entity's coordinates, in the slot the frame latched. The lists held the nodes
(`m_renderingCandidates`) while they were built, then let them go; the drawing comes later. A node removed in between was
destroyed under the frame.
**Fix:** a node that leaves the scene while a frame is in progress is kept until that frame is over, then destroyed by the logic thread.
Since the nodes are in the draw table (the same day), the lists point to its rows; the rule stays for what is still read in an entity, its
particles emitters, and holds for the static entities too (`Scene::keepRemovedEntity()`, scenes doc 30).
Since 2026-12-27 a `RenderBatch` does not own its instance either (scenes doc 15 § The list itself): what the draw table does not hold goes in `Scene::m_heldInstances`.
**Proof:** the same launch under AddressSanitizer: 3 faults out of 4 before, 0 out of 8 after.
⚠️ It depends on the instant of the removal: one clean launch had been read as a proof the day before. Launch such a check several times.
⚠️ A new consumer that keeps a pointer into a node past `endRenderFrame()` is not covered: copy, or hold the node.

## Performance — a thread made faster slows another one down, through the L3 cache they share (2026-12-27)

**Symptom:** `balls-of-steel balls=10000`: the lots that shortened the logic cycle took images per second away (12 % in all on an i9-14900K, 19 then 6 % on an i7-13850HX; 1 to 3 % for the
last lot on an Apple M6), while the rendering thread did the same work per image.
**Mechanism:** the logic thread runs more cycles per second, so it reads its objects again more often: five times more lines per second through the L3. They push out what the rendering
thread will read again at the next image. Proven on the version of before with programs that only read memory beside it (run `2026-12-27-rtx-3070-ti-images-lost-to-the-shared-cache`).
**Fix:** the thread that loses must read less. The render lists became contiguous and own nothing (scenes doc 15 § The list itself): +24 % images per second, more than what was lost. The
logic thread's own traffic (component lists copied, coordinates recomputed) stays as it was.
⚠️ **Measure the images per second of a change made to the logic thread**, not its cycle alone, and over the same TRUE cycles: the journal writes `logicsTask : N ms` only for a cycle over
16.67 ms, so its line 41 is the cycle 41 only as long as every cycle is late (it was about the cycle 115 on the M6). Rebuild the numbers from the time stamps.
⚠️ `mem_load_retired.l3_miss` leaves out the prefetched lines and the writes: thirty times less than the real traffic here (`longest_lat_cache.miss`).

## Vulkan — a count which came from data ended the application at the 17th binding of a layout (2026-12-28)

**Symptom:** a standard material with 16 distinct textures: `[Fatal][StaticVector] StaticVector::emplace_back: Capacity (16) exceeded!`,
exit code -6, on the thread which finishes the load, with no line naming the material. 15 textures were drawn.
**Mechanism:** `Vulkan::DescriptorSetLayout::declare()` pushed into two `StaticVector` of 16 without asking `full()`, and the count
of bindings of a material is its count of distinct textures: the data decided it.
**Fix:** the capacity is the real maximum (28, one constant, asserted by the materials at compile time), the binding beyond is
refused with a trace, and a material the device cannot bind is refused at its creation with the name of the limit.
**Proof and details:** vulkan doc `28-descriptor-set-layout-capacity-and-device-limits.md`, runs
`2026-12-28-rtx-3070-ti-descriptor-set-layout-17th-binding-reproduction` and `…-capacity-and-device-refusal`.
⚠️ Making an abort a `false` makes every caller which drops the result a silent one: the only count computed at run time
(`IndirectPostProcessEffect::getInputLayout()`) was found by the review, not by a tool (`declare()` is not `[[nodiscard]]`).

## Materials — a pixel which reads the world on a displaced surface reads beside its relief (2026-12-30)

**Symptom:** a triplanar layer of a layered material on a terrain's detail window: vertical streaks on the sides of
each bump of its own relief, the top of the bumps correct.
**Mechanism:** the mesh stage reads the height of a layer at the place of the vertex BEFORE it moves it down its
normal; the pixel read the picture at its interpolated position, AFTER the move. On the side of a bump that position
changes along the height only, where the top plane of the projection is constant. A texture read by the surface's
own coordinates does not have the defect: the coordinates do not move with the vertex.
**Fix:** the mesh stage hands the pixels the way back (`Material::SurfaceReliefOffsetVarying`, world, metres) when
the material asks for it (`Interface::pixelsReadSurfaceReliefOffset()`, the requirement
`SurfaceProgram::Requirement::ReliefOffset`, `i.reliefOffset`); zero where no stage moves the surface.
**Proof and details:** graphics doc `63-layered-materials.md` § The relief as geometry, saphir doc
`21-the-mesh-shading-surface.md`, run `2026-12-30-rtx-3070-ti-layered-relief-as-geometry`.
⚠️ Anything else a pixel derives from its world position on such a surface (a rule on the altitude, a noise in the
world) is still measured at the moved place: a few centimetres at the depths of the store's materials.

## Materials — a share which compares two fine height maps cuts walls a parallax cannot draw (2026-12-31)

**Symptom:** on a device which draws the whole relief of a layered ground by its parallax (no mesh shader: macOS,
an Intel integrated GPU), a grass which thins out over a sand is smeared down the slope into curtains at 4 steps,
into stacked slices at 16.
**Mechanism:** the cover of a layer compared the fine heights of the two layers (`emCover()`): where the mask is
partial the share goes from 0 to 1 within a few texels, and the marched relief jumps with it from the depth of one
layer to the depth of the other. A height field with a step narrower than it is deep is a wall, and every pixel of
a wall reads the same texels.
**Fix:** in the march only, the height of the layer which covers IN PART is read averaged over the depth of the
relief (`marchCoverGLSL()`, `ReliefShareReachText`); the colour and the mesh stage keep the fine heights.
⚠️ **The first fix was wrong, and one pose hid it**: mixing the reliefs by the mask alone removed the curtains at
the shore, where it was looked at; measured the day after against the picture the GEOMETRY of another device
draws at nine poses, a slope where a rock lies in part over a grass on a wide area had lost its crests (14.5 against 7.5 of 255). A change of the march is judged at a pose where a layer covers in part over
a WIDE area, against the geometry, with the binary of before run again the same day (two launches differ by 0.1 to
0.4; clouds and the sea move more than that: crop them out).
**Proof and details:** graphics doc `63-layered-materials.md` § The parallax of the layers, "The shares of the
march".

## Scenes — two costs for one picture, from one launch to the next (2026-12-31)

**Symptom:** a GPU pass costs one of two prices, chosen at each LAUNCH and kept for the whole run, with the same
picture, the same zones and the same shader names (the scene pass of `terrain` on a mesh-shading device: 1.1 or 1.9 ms
on a mud at eye height). Not seen from above, not seen on a device without the terrain's detail window.
**Mechanism:** two opaques of the same pipeline bits and the same distance band are drawn in the order of the low bits
of their geometry's ADDRESS (`RenderBatch::createStateSorted()`), which the heap gives at each launch. There is no depth
pre-pass: the one behind, drawn first, is shaded for nothing. Here the ground of a terrain and its detail window, both
inserted at a distance of 0.
**Fix:** the ground is sorted where it starts being drawn, the edge of its window
(`GroundLevelInterface::nearestDrawnDistance()`); scenes doc `15-render-list-categories.md` § *The ground and its
detail window*.
**How it was found, to do again:** a cost in two clusters with nothing between is an ORDER, not a noise. Force the
suspected order both ways (a throwaway distance in `Scene::populateRenderLists()`), trace what the key is made of, and
check that the unforced launches follow the trace: eight launches settle it.
⚠️ **Until the cause is found, a cost is compared inside ONE cluster**, launch by launch: an average over launches
mixes the two and hides a real difference of 0.05 ms under a false one of 0.7.
⚠️ **A machine which shares its graphics card gives a THIRD kind of figure** (2.5 ms here, neither cluster): name the
other instances running at the start and at the end of each launch, and drop those launches.
**Proof:** run `2026-12-31-rtx-3070-ti-ground-and-detail-window-draw-order`.

## Physics — bodies asleep on something that went away stayed up in the air (2026-12-31, FIXED)

**Symptom:** the lowest box of a pile is destroyed, or a shelf removed, and what lay on it stays where it is, asleep. The same when the support was made non-solid, moved by hand, dropped at once or turned,
and for a car parked on a bridge.
**Mechanism:** a sleeping body is not solved and takes part in no pair: a contact that ends is seen by nobody. The pairs wake a body touched by something that MOVES, and what left touches nothing any more.
**Fix:** whoever takes a solid away, moves it or changes its shape notes the place it had (`Scenes::LeftPlaces`), and the next step wakes what sleeps against it: physics doc 02 § The places solids leave.
**Found on the way:** a static entity moved by hand stayed filed at its first place in the physics octree, and a box put on it at its new place fell through it (scenes doc 24 § When the scene refiles an entity).
**Proof:** row 14 of the physics bench of `projet-alpha`, seen to fail first; run `2026-12-31-rtx-3070-ti-sleeping-bodies-lose-their-support`.
⚠️ **What the bench showed that the falls did not:** in a first version the list of the places was never emptied. Every body fell as expected, then woke up again every 30 steps for ever. A body that must sleep
is judged on the cycles where its sleep changes, not on where it ends.

## Scenes — a removed node stayed an invisible solid (2026-12-31, FIXED)

**Symptom:** what falls where something was removed lies on nothing. A heap of ragdolls came to rest the first time and never again: those of the next turns fell on the bodies of the turns
before, removed from the scene, absent from `listEntities()`, still in every physics step.
**Mechanism:** the scene takes a node out of the physics octree on `SubNodeDeleting`. `Node::destroyTree()` then clears its components, which announces its content once more
(`EntityContentModified`), and `checkEntityLocationInPhysicsOctree()` filed it AGAIN: a node which keeps a shape without its components (`setCollisionModel()` with parameters of its own) and
was made solid by its author (`setCollidable(true)`) still has all it takes. A node whose weight comes from its components was not concerned: without them it is no longer solid.
Nor was a static entity: `removeStaticEntity()` clears the components first and erases after.
**Fix:** a node is declared removed (`declareRemovedFromScene()`) BEFORE the scene is told, and `checkEntityLocationInPhysicsOctree()` files nothing that is, a test made under the lock the
removal takes: whichever thread comes first, the node ends outside.
**Proof:** `ragdoll-debug scene=heap` in `projet-alpha`, six turns: the bodies in the physics step grew at every turn, and only the first heap slept; now each turn has its own, and four launches
give the same heaps.
⚠️ **What hid it:** the proof of the day before was made of the FIRST turn of twenty launches. A scene which starts again is judged on its later turns too, and the number of bodies in the
physics step is compared with the number of nodes.

## Materials — a displaced read clamped to the edge of the picture draws upright streaks (2026-12-31, FIXED)
**Symptom:** vertical streaks at the bottom of the picture over a sea, the lower third for an eye 25 cm above it and
the last 30 rows of 720 for a standing eye; the same under a glass object cut by an edge of the picture.
**Mechanism:** the grab-pass transmission displaces its read by the projection of the refracted ray; near an edge the
displaced read leaves the picture and `clamp()` brought it back onto the last row, the same texel for a whole column.
**Fix:** the displacement is bounded by a share of the room up to the edge (`grabPassBoundedOffset()`,
`StandardResource::GrabPassEdgeShare`): saphir doc 14 § The displaced read stays in the picture.
⚠️ **For the next read displaced in screen space** (a distortion, a heat haze, a reflection offset): a clamp of the
coordinates is never the answer to a read which leaves the picture — it repeats a row or a column. Bound the
displacement, or fade it, before the read, and EACH AXIS ALONE: one factor for both shears the picture along the edges
the displacement barely heads for. Look at the four edges, not only at the one of the symptom (2027-01-01: the left and
right ones were missed here, found by another machine).

## Platform — MSVC lays a constexpr array of pointers to members out wrong, and says nothing (2027-01-01, FIXED)
**Symptom:** on Windows, Release and Debug, 0xc0000005 in `strlen` at every start, during the initialization of the scene
manager; the builds had 0 warning at `/W4 /WX`, Linux and macOS ran.
**Mechanism:** `constexpr std::array< Effect, 4 >`, an aggregate which held two pointers to member FUNCTIONS of classes with
several bases, one of them null in some elements. MSVC 19.44 writes those elements 4 bytes short: every field after them, and
every following element, is read beside its place. Seen in the object file (relocations 60 bytes apart for a structure of 64) and
in 30 lines outside the project, with and without optimization. `const` in place of `constexpr` is right there.
**Fix:** plain function pointers, filled with captureless lambdas (`Component/CameraConsoleAdapter.cpp`, `Effect`).
**The rule:** no pointer to member as a field of a `constexpr` aggregate. A table of actions takes plain function pointers.
⚠️ A green build on another system is not a validation: this one never reached its first picture. The request to a peer
asks for one START in each configuration.
Run `docs/rundb/2027-01-01-rtx-3500-ada-grab-pass-read-bounded-at-the-edge.md`.

## Vulkan — a descriptor set kept after the buffer it names was retired (2027-01-01, FIXED)

**Symptom.** A scene switch gives, in some runs, `VUID-vkDestroyBuffer-buffer-00922` ("currently in use by VkDescriptorSet … which is in use
by VkCommandBuffer …"), then `VUID-vkFreeMemory-memory-00677`, and the same objects leaked at `vkDestroyDevice`. The stack is the deferred
destructor's: the buffer WAS retired, and its delay respected.

**Mechanism.** The owner of the set was not the owner of the delay. `DeferredLightResolve` retired the tile masks when the scene target
changed, and kept the sets which name them. The binding is rewritten only for a frame which resolves a lamp; the sun's pass binds the same set
in every frame. Scene A with lamps, scene B with a sun alone: every frame of B binds a set naming the masks of A.

**Why it looked rare.** It was first met by replacing `citadel` one second after its load: most runs had not resolved a lamp yet. Left the time to
light its lamps, it came in most runs (run `2027-01-01-rtx-3070-ti-descriptor-set-outlives-its-tile-masks`).

**Fix.** The sets are retired and made again with the masks. The rule, and the two shapes which respect it: Vulkan doc 12 § A descriptor set goes
with what it names.

**Finding the owner of a buffer named by a validation message.** Breakpoints in the retirement slow the frames and hide the defect. What worked:
a temporary map, handle → backtrace and tick, filled by `DeferredDestructor::retireObject()` and by `CommandBuffer::begin()`, printed by
`DebugMessenger` for the handles read in the TEXT of the message (a first version read them from `pObjects` and printed nothing).
