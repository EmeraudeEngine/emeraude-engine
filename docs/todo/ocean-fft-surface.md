---
id: ocean-fft-surface
title: An animated sea — FFT spectral waves on a camera-following LOD grid, MoltenVK included
status: in-progress
priority: medium
scope: Graphics/Geometry, Graphics/Renderable, Saphir/Generator, Graphics/Renderer (per-frame compute)
opened: 2026-09-28
tags: [water, ocean, fft, compute, lod, state-of-the-art]
---

# An animated sea — FFT spectral waves on a camera-following LOD grid, MoltenVK included

## Why

Owner (2026-09-28, after projet-alpha `water-world`): "le plan d'eau était inerte. Il n'y a qu'une texture normal animée
pour gérer les vagues, plutôt intéressant pour simuler les lacs. Est-ce qu'il est possible d'utiliser le mesh shader ou
une autre technique pour animer la surface de l'eau comme une mer ? Il faut penser à un fallback pour moltenvk."

Today's sea (`Renderable::BasicSeaResource`): a finite flat grid (256 m on `water-world`, a hard edge against the sky)
and the ocean material (`AbstractDemo::getOrCreateOceanMaterial()`: a 120-frame animated normal map, grab-pass
transmission, IOR 1.33, depth-based opacity). No physics reads the sea level yet (no buoyancy).

## Owner decisions (2026-09-28, AskUserQuestion)

1. **FFT spectral waves** (chosen over Gerstner sums and a Gerstner + FFT hybrid): J. Tessendorf, "Simulating Ocean
   Water", SIGGRAPH course 2001, with a directional JONSWAP spectrum (C. J. Horvath, "Empirical directional wave spectra
   for computer graphics", DigiPro 2015). One compute pass per frame, 2-3 cascades of 256² (different tile sizes, so no
   repetition shows), producing displacement (choppy: horizontal too), normals and foam (the Jacobian of the horizontal
   displacement). Compute runs on MoltenVK (Metal compute).
2. **A camera-following LOD grid displaced in the VERTEX stage** (chosen over mesh shaders + a vertex fallback, and over
   a projected grid): ONE path for every device, MoltenVK included. Waves are smooth at the vertex scale — the ripples
   come from the per-pixel normals — so mesh shaders bring no visible gain here. The sea reaches the horizon: the
   finite plane's hard edge goes away.
3. **A new `Renderable::OceanResource`** implementing `Scenes::SeaLevelInterface` (owner decision 2026-09-28, chosen
   over a mode of `BasicSeaResource`): `BasicSeaResource` stays the lake, with the animated normal map the owner likes
   there; each demo picks one in `onSetupSeaLevel()`.
4. **Start with step 1** (owner, 2026-09-28): the spectrum and the FFT alone, validated by dumping the displacement and
   comparing it with a CPU reference FFT, before any geometry.

## The plan (proposed, to confirm)

The design mirrors the heightfield terrain, already proven: a geometry whose surface is SYNTHESIZED from textures by the
vertex stage, its frame rebuilt per pixel by the fragment stage, its textures updated every frame by the renderer.

1. **The spectrum and the FFT** (compute): initial spectrum h₀(k) from JONSWAP + directional spreading (wind speed,
   direction, fetch, per cascade), then per frame h(k, t) and an inverse FFT (Stockham or radix-2 butterfly passes) into
   displacement, normal and foam textures per cascade. Registered with `Renderer::registerSurfaceGeometry()`; recorded
   in `updateSurfaceVideoMemory()` (render thread, before the shadow maps).
2. **The geometry**: concentric rings of quads around the camera (geometry clipmaps, F. Losasso & H. Hoppe, SIGGRAPH
   2004 — the scheme the terrain's clipmap already uses), snapped to the coarsest cascade texel to avoid swimming; the
   vertex stage displaces by the cascades; a flag + a Saphir helper beside `HeightfieldSurfaceHelper`.
3. **The shading**: the per-pixel normal from the cascades replaces the animated normal map; foam from the Jacobian; the
   existing transmission, IOR and depth-based opacity unchanged.
4. **The renderable**: `Renderable::OceanResource` (decision 3).
5. **projet-alpha**: `water-world` and `terrain` take the ocean; measure the GPU cost (the FFT is ~2-3 × 256² × log₂ 256
   butterflies per frame), judge the image.
6. **Later, not now**: `getLevelAt()` answering the waves for buoyancy (a CPU copy of the displacement one frame late).

## Progress (2026-09-28)

**Step 1 done**: `Graphics::OceanWaves` (`src/Graphics/OceanWaves.{hpp,cpp}`) — JONSWAP + Donelan-Banner spectrum built on
the CPU (deterministic PCG + Box-Muller draws, 3 cascades of 256² over 512 / 64 / 8 m, disjoint wave-number bands), then
per frame an evolution pass (eight real fields packed two by two), a Stockham radix-2 FFT of 256 points per row then per
column entirely in shared memory (16 KB), and a resolve pass into RGBA16F displacement and slopes. Self-test
`Core.RendererService.testOceanWaves()` against a double-precision Cooley-Tukey reference computed field by field:
**PASS**, every field within 5·10⁻⁴ of its peak (the half-float precision), 0 VUID. Default sea: Hs ≈ 2.2 m (4σ).

**Step 2 done (first light, 2026-09-28)**: the geometry is NOT the nested rings first proposed — snapping every ring to
the coarsest spacing (256 m with 9 levels) could leave the camera outside the finest square, and per-ring snapping needs
the geometry clipmaps' L-shaped fill strips. It is the terrain's CDLOD on an INFINITE plane instead (same decision: a
camera-following LOD grid displaced in the vertex stage, one path for every device), reusing the proven selection,
geomorph and per-node draw path:
- `Geometry::OceanSurfaceResource` (flags `EnableHeightfieldSurface | EnableOceanSurface`): a square of WORLD-ALIGNED
  root nodes around the camera (nodes never move in the world: nothing swims), the terrain's patch and index layout,
  its morph table; the FFT (`Graphics::OceanWaves`) recorded and submitted every frame from `updateSurfaceVideoMemory()`
  on the graphics queue, like the terrain's clipmap; the heightfield descriptor layout reused (binding 0 displacement,
  1 slopes, 2 `OceanSurface::Uniforms`).
- Saphir: `AbstractVertexStage::enableOceanSurface()` (the CDLOD placement + geomorph, then the cascades read at the
  UNDISPLACED lattice point, each cascade faded where the vertex spacing cannot hold it), `declareOceanSurface()` with
  `hfPixelNormalAt()` — the choppy surface's normal per pixel through the heightfield per-pixel frame.
- `Renderable::OceanResource` (a `SeaLevelInterface`, still answering the FLAT level); `water-world` uses it.
- Engine defect found on the way, fixed: an animated texture on any synthesized surface (terrain or ocean) had no
  `sv3DTexCoord0` (shader compile error), the vertex BUFFER being asked for its UVs. The vertex stage builds it since
  2026-12-24 (`Saphir::AbstractVertexStage::synthesizeVertexTextureCoordinates()`).
- Measured on `water-world` (RTX 3070 Ti, validation on): 0 VUID, no shader error; the sea reaches the horizon (the
  256 m plane's hard edge is gone); 30 % of the sea pixels move by more than 10/255 in one second.

**Clear water (owner, 2026-09-28: "une belle plage claire", then "1 puis 2"), step 1 done — material only, then two
causes found**: projet-alpha `OceanWaterBody` (base colour, attenuation colour and distance; `DeepOceanWater` the
former look, `LagoonWater` white base, {0.30, 0.75, 0.80} kept after 12 m) for `water-world`. The absorption alone
changed nothing visible: the dark base colour filtered the transmission at every depth, and the sea cast its shadow on
the seabed (the scene's sea visual no longer casts shadows) — docs/caution-points.md § Clear water. Awaiting the owner's
verdict on the image (approved, "C'est bien, passe à l'écume"). **Step 2 done**: `StandardResource::enableShoreFoam()`
(colour, band width in metres of water, coverage, pattern cells per metre, roughness) — a material feature on the
depth-based opacity, so the lake (`BasicSeaResource`) gets it too; `LagoonWater` enables it. Design and traps:
docs/subsystems/graphics/05-5-material-ubo-system.md § Depth-based opacity and shore foam. Not done: no time
animation of its own (it moves only with the waves' depth — a flat lake's foam is still), no foam texture (none in the
store; the pattern is procedural), whitecaps from the Jacobian (below).

**Whitecaps (owner decisions 2026-09-28, AskUserQuestion, "on attaque l'écume au large avec le Jacobien")**:
- **Accumulated foam** (chosen over an instantaneous per-pixel Jacobian): the resolve pass keeps a foam texture per
  cascade that grows where the Jacobian of the horizontal displacement falls under a threshold (the crest folds) and
  decays exponentially with time — the foam trails behind the breaking crests (Crest, GodotOceanWaves, HDRP water).
  One more R16F image; the ocean gets its own descriptor layout (binding 3) instead of the heightfield's.
- **Settings split**: threshold, growth and decay in `OceanWaveParameters` (the sea state — the wind makes the
  whitecaps, Monahan & O'Muircheartaigh 1980); the look (colour, roughness) is the material's foam, one foam fold in
  `StandardResource`, max(shore, whitecaps), active when the geometry is an ocean.

**Whitecaps done (2026-09-28)**: `OceanWaveParameters::whitecapThreshold / whitecapSharpness / whitecapLifetime /
whitecapMinimumWavelength` (defaults 0.78 / 10 / 2.5 s / 2 m, measured — docs/caution-points.md § Whitecaps); a foam image
per cascade (R16F, RGBA16F fallback) updated by the resolve pass with the frame's step; the ocean's own descriptor layout
(`getOceanSurfaceDescriptorSetLayout()`, binding 3); `ocWhitecapAt()` (cubic B-spline, cascades united) folded with the
shore foam in `StandardResource`. An ocean shows whitecaps only if its material enables the foam (`enableShoreFoam()`).
**Velocity done (2026-09-28)**: the previous frame's displacement is kept (`OceanWaves::previousDisplacementView()`,
binding 4 of the ocean layout) and the vertex stage builds the previous position from it
(`OceanSurface::PreviousPositionVariable`); the whitecaps no longer smear under TAA — docs/caution-points.md § Whitecaps,
item 4. The camera-driven geomorph slide stays out of the velocity, as the terrain's.

**State since (2026-10-13)**:
- MoltenVK: `water-world` passed on the macOS M2 peer during the triad (engine `0709e6e3`; projet-alpha
  `docs/plans/triad-engine-pass-report.md` § 6d); the image and the cost were not judged on macOS.
- The teardown VUIDs after a scene delete/create (the inactive scene's FFT ocean still updated) are fixed by engine
  `f3c5284f` (only drawn surfaces update; retirement through `Renderer::deferredDestructor()`), validated on 3 OS
  (same report, § 6c).
- Users: `water-world`, and `citadel` as a lake (projet-alpha `src/Builtin/Citadel.cpp` `Citadel::onSetupSeaLevel()`). `terrain` still uses
  `BasicSeaResource` (`src/Builtin/Terrain.cpp` `Terrain::onSetupSeaLevel()`): plan step 5 is not done there.

Still to do: the GPU cost (the profiler was off), mipmaps of the cascades (every copy region of
`src/Graphics/OceanWaves.cpp` is `mipLevel = 0`; the far pixels fade the small cascades instead), the shore
(depth-based opacity with waves), the image and cost on macOS, `terrain` taking the ocean (step 5), the CPU level for
buoyancy (step 6: `OceanResource` does not override `getLevelAt()` and still answers the flat level of
`AbstractSea::getLevelAt()`, as the class's `@note` in `src/Graphics/Renderable/OceanResource.hpp` says), the docs.

## ⚠️ Traps

- ⚠️⚠️ The FFT's Nyquist row and column (index N/2) are their own mirror: an ODD operator (i kx, kx / |k|) breaks the
  Hermitian symmetry there and the packed partner of that field gets its imaginary part (measured 1-3 % errors on Dz,
  ∂Dx/∂x, ∂Dz/∂z). The spectrum is zero on them.
- E|h(k, t)|² must be S(k) Δk²: h(k, t) sums two independent draws and a complex unit Gaussian carries E|ξ|² = 2, so the
  amplitude is sqrt(S Δk² / 4) — a half doubled the variance (Hs 3.1 m instead of 2.2 m).

- The grab-pass transmission and the depth-based opacity read the scene BEHIND the water: a displaced surface moves that
  depth; check the shore (the water column thickness) with waves.
- Snap the grid to the texel of the coarsest cascade, or the displacement slides under the vertices (swimming).
- The ray-tracing proxy of the sea (if any) must follow the displaced surface or be excluded: a flat traced plane under
  moving waves repeats the traced-versus-drawn mismatch fixed on the terrain (docs/caution-points.md § CDLOD terrain).
- MoltenVK: check the compute image formats (storage images of RG16F / RGBA16F) against the Metal feature set.

## References

- J. Tessendorf, "Simulating Ocean Water", SIGGRAPH 2001 course notes.
- C. J. Horvath, "Empirical directional wave spectra for computer graphics", DigiPro 2015.
- F. Losasso, H. Hoppe, "Geometry Clipmaps: Terrain Rendering Using Nested Regular Grids", SIGGRAPH 2004.
- Open implementations to study (licences to check before any reuse; LGPLv3 compatibility): Crest (Unity, MIT),
  GodotOceanWaves (MIT).
