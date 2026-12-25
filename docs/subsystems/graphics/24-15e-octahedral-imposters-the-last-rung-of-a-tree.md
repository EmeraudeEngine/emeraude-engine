## 15e. Octahedral imposters — the last rung of a tree (Sept 2026)

Owner decisions 2026-09-22: the atlas is baked ONCE AT LOAD TIME (a visible hitch accepted, never stored in the data
store), and the tree is isolated by a PER-TARGET bake filter (§ 15d), not a throwaway scene nor a layer mask.
Owner decisions 2026-09-23: ALBEDO + NORMAL atlases lit at
RUNTIME (the `terrain` sun is animated), HEMI-octahedral views, 8 × 8 views of 128 px, the 64 views of a variant in
ONE render, the 12 variants over consecutive frames, a SIBLING visual gated by distance rather than a fifth LOD slot
(every LOD shares its layer's material), a switch at a distance in metres with a HASHED cross-fade band (a hard cut
today: item `imposter-hashed-cross-fade-band`), and the imposter out of shadows and ray tracing (beyond the switch the
mesh leaves the TLAS; the imposter never enters it). Open refinements: items `imposter-hashed-cross-fade-band`,
`imposter-lighting-validation-against-mesh`, `imposter-per-view-parallax`, `imposter-atlas-block-compression`,
`imposter-bake-wind-frozen`.

The pieces, and the one-line reason for each:

- **`Graphics::ImposterAtlas`** — two GPU-only textures, cleared at creation (coverage 0: an imposter drawn before
  its bake discards everything). ALBEDO `RGBA8_SRGB`, rgb PREMULTIPLIED by coverage (the bake clears to 0, the mips
  average both — the shader divides); NORMAL `RGBA16F`, the normal in the view space of the cell's own camera.
  `recordBake()` copies a bake into mip 0 and builds 5 mips by blits in the SAME submission (no read-back); the chain
  stops at 8 px per view, below which neighbouring views bleed together.
- **`RenderTarget::ImposterBake`** — the scene pass's MRT order (colour, normals, material properties, albedo) plus
  depth under an orthographic camera: the Saphir generator emits its G-buffer outputs by COUNTING the colour
  attachments, so the subject is baked by the very programs the mesh uses (alpha test, normal map, wind). One per
  scene (`Scene::imposterBakeTarget()`), registered in the render-to-texture list WITHOUT the AV console (a console
  registration would prepare every instance of the scene for its render pass). A job queue, one bake per frame, two
  warm-up renders per job (the entity's published state catches up). ⚠️ `setClearColorOverride()` to TRANSPARENT is
  mandatory — without it every empty texel was a covered black one (measured: coverage 100 %). ⚠️ It says
  `isRefreshedWhenContentArrives() = false`: a streaming forest re-flagged every on-demand target every frame.
- **`Scenes::Toolkit::bakeTreeImposter(label, tree, bounds)`** — its atlas, material, mesh and quad are named
  `"Imposter/<scene>/<label>"` (per scene since 2026-09-30: a shared name handed the second scene the first one's
  atlas; engine caution-points § "An imposter atlas is owned by its MATERIAL only"); the material is the atlas's only
  long-term owner, and the bake target retires the atlas when its job ends. It builds a BAKE-ONLY entity (`RenderableInstance::
  setBakeOnly()`, shown only to the target whose bake subject it is — never the view, the probes, the shadows or the
  TLAS) holding 64 copies of the tree, each rotated so its view direction faces the camera (`imposterCellFrame()` of
  `hemiOctahedralCellDirection()`, emeraude-base `Math/OctahedralMapping.hpp`) and scaled to `ImposterRigRadius`
  (20 m). ⚠️⚠️ The camera stands FAR (280 m): the LOD is chosen by DISTANCE, not by image size — an orthographic
  camera does not change the latter — so the bake draws the last level of the setting's ladder
  (`Renderable::MaxLODLevels`), held there since 2026-12-25: the levels past it, which the view now reaches with the distance,
  made the forest of `terrain` 2 to 4 % darker from above. Baked at
  LOD 0, the small cards of an aspen or a pine fell under a pixel of a 128 px view and vanished (atlas coverage 3.9 %
  and 2.1 %, against 18.3 % for the broadleaf). Returns the atlas and a `MeshResource` quad with the imposter material.
- **`StandardResource::setImposterAtlas(atlas, bounds)`** (flag `ImposterAtlasEnabled`, UBO `imposterBounds` /
  `imposterGrid`) — the vertex stage builds the billboard (`AbstractVertexStage::enableImposterBillboarding()`,
  Saphir `AGENTS.md`); the albedo lambda blends the three views premultiplied then divides by the blended coverage;
  the normal lambda brings each view's normal back to object space through that view's frame, blends, and expresses
  it in the billboard's tangent space, which the standard TBN turns into the world normal. Hashed cutout anchored on
  the quad corner.
- **`RenderableInstance::setDrawDistanceRange(near, far)`** + **`disableRayTracing()`** — the switch: the mesh visual
  [0, d], its imposter sibling [d, 0]; the ray-tracing lists honour the far limit too (what is no longer drawn as a
  mesh leaves the TLAS). Console `Core.SceneManagerService.writeImposterAtlases()` writes every baked albedo atlas.

Measured on `terrain` (210 000 trees, switch at 250 m, validation ON, 3070 Ti, 2880 × 1620): from 800 m above the
forest 117 186 instances for **234 372 triangles** (1.09 billion at LOD 3 without imposters), frame **31 ms**
(46 ms before). Atlas coverage (8 × 8 × 128 px): aspen 14.9 %, broadleaf 19.8 %, conifer 11.6 %, colonized 12.2 %.

⚠️⚠️ **The mip chain of every BC7 texture was a bilinear resample, not a mip filter** — found through the bare pines
of the conifer atlas, fixed in emeraude-base (`Processor::downsample()`, `TextureCompressor` `generateMip()`,
`TextureCache::Version` 3). See `docs/caution-points.md` § *The BC7 mip chain lost the mean*.

### The light of an imposter (2026-12-25)

A texel of the atlas averages the leaves of a crown, which turn every way. Lit by the DIRECTION of that average, the card is one
smooth sheet: with the sun behind the viewer it receives up to twice the light of the leaves, half of which look away from the sun, and with the
sun on the side it receives nothing where half of them are lit.

- **The length of the average says how much the leaves agree**: 1 for one direction, 0.5 for leaves turned every way and all facing
  the viewer (the bake turns a two-sided leaf toward its camera). The atlas already holds it: its normals are premultiplied by the
  coverage, so `length(normal) / coverage` is that agreement (`StandardResource`, `SurfaceImposterNormalAgreement`).
- **The diffuse term of the direct light** takes the mean of `max(n·l, 0)` over the leaves (`LightGenerator::
  declareSurfaceNormalAgreement()`): half the sum of the mean of `n·l` (exact: agreement × cosine) and of the mean of `|n·l|`, taken from
  the second moment of a cosine-power lobe folded toward the viewer. Within 0.02 of a Monte Carlo of 400 000 leaves, for every agreement
  from 0.5 to 1 and every angle; an agreement of 1 gives the plain clamped cosine back.
- **The specular lobe** keeps the average normal, with the roughness the mesh reaches at that distance: 0.7 (`bakeTreeImposter()`),
  the 0.5 of the leaves plus the ceiling of the geometric specular antialiasing.
- **Measured** ([the run](../../rundb/2026-12-25-rtx-3070-ti-imposter-light-from-the-spread-of-its-normals.md)): on `terrain`, across the switch at
  250 m, the imposters had 1.24 times the light of the meshes they replace, and have 0.97 to 0.98.
- **Not covered**: the punctual lights resolved from the G-buffer, which holds one normal, and the ambient.
- ⚠️ A mesh seen from the same place must count the sun once, or the comparison is wrong: `docs/caution-points.md` § *the light passes had a depth
  margin*.

### Traps of the imposter bake

- ⚠️⚠️ **The octahedral map is 2-to-1 on the BORDER.** Two border cells legitimately hold the same view — on an 8x8
  grid, `(3, 7)` and `(4, 7)` both decode to `(0, -0.143, 0.857)`. The baker may skip a duplicate; it must never try to
  make the border cells distinct, and never "fix" the blend to force a cell onto itself. Assert on the DIRECTION an
  imposter shows, never on the cell INDEX. emeraude-base `docs/caution-points.md` § *The octahedral map is 2-to-1 on the
  BORDER*.
- ⚠️ The offscreen pass clears with `m_swapChainClearColors`, an OPAQUE colour. An imposter needs alpha 0 behind the
  tree, or every card shows a rectangle of sky.
- ⚠️ Bake at a **pinned exposure** (`Core.SceneManagerService.Camera.setExposure()`): baking through the auto-exposure
  burns whatever the camera was metering into the atlas, and the imposter never matches its mesh.
- ⚠️ The atlas normals are in the view space of the baking direction: state the frame, or the far LOD's lighting
  silently disagrees with the near one.
- ⚠️ **Freeze the wind before comparing two bakes** (`Scene::setVegetationWind(dir, 0, 0)`): two runs at different wind
  phases are two different trees (an impossible "13 % brighter under a floor" reading on the `tree-generator` bench).

References: Cigolle, Donow, Evangelakos, Mara, McGuire & Meyer, *A Survey of Efficient Representations for Independent
Unit Vectors*, JCGT 3(2), 2014, § 3.3 (the parametrisation); R. Brucks, *Octahedral Impostors* (Unreal), the runtime-lit
albedo + normal approach.
