## 15e. Octahedral imposters — the last rung of a tree (Sept 2026)

Owner decisions 2026-09-22: the atlas is baked ONCE AT LOAD TIME (a visible hitch accepted, never stored in the data
store), and the tree is isolated by a PER-TARGET bake filter (§ 15d), not a throwaway scene nor a layer mask.
Owner decisions 2026-09-23: ALBEDO + NORMAL atlases lit at
RUNTIME (the `terrain` sun is animated), HEMI-octahedral views, 8 × 8 views of 128 px, the 64 views of a variant in
ONE render, the 12 variants over consecutive frames, a SIBLING visual gated by distance rather than a fifth LOD slot
(every LOD shares its layer's material), a switch at a distance in metres with a HASHED cross-fade band (a hard cut
today: item `imposter-hashed-cross-fade-band`), and the imposter out of ray tracing (beyond the switch the
mesh leaves the TLAS; the imposter never enters it). It was out of the shadows too until 2026-12-25: § *The shadow of an imposter*. Open refinements: items `imposter-hashed-cross-fade-band`,
`imposter-lighting-validation-against-mesh`, `imposter-per-view-parallax`, `imposter-atlas-block-compression`,
`imposter-bake-wind-frozen`.

The pieces, and the one-line reason for each:

- **`Graphics::ImposterAtlas`** — two GPU-only textures, cleared at creation (coverage 0: an imposter drawn before
  its bake discards everything). ALBEDO `RGBA8_SRGB`, rgb PREMULTIPLIED by coverage (the bake clears to 0, the mips
  average both — the shader divides); NORMAL `ImposterAtlas::normalFormat()`, the normal in the view space of the cell's own camera and, in
  `w`, the DEPTH of the bake (premultiplied like the rest): 8 bits signed per channel (`RGBA8_SNORM`) where the device draws into it,
  filters it and blits it, else `RGBA16F`, twice the memory (Vulkan guarantees neither use of the first).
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
  the 0.5 of the leaves plus the ceiling of the geometric specular antialiasing, widened by the spread of the normals
  (`pbrSpreadRoughness`, `LightGenerator.PBR.cpp`): the leaves of a crown do not shine in one direction. On a leafy slope the imposters
  had 1.18 times the light of the meshes without it, 1.08 with it.
- **Measured** ([the run](../../rundb/2026-12-25-rtx-3070-ti-imposter-light-from-the-spread-of-its-normals.md)): on `terrain`, across the switch at
  250 m, the imposters had 1.24 times the light of the meshes they replace. ⚠️ The "0.97 to 0.98" that run gives after the change is too good: its
  mask kept the green pixels only. Without that mask, a leafy slope reads 1.18, then 1.08 with the specular lobe above; with the shadows below, 0.98 to 1.04
  ([the run of the shadows](../../rundb/2026-12-25-rtx-3070-ti-imposter-shadows-and-switch-distance.md)).
- **Not covered**: the punctual lights resolved from the G-buffer, which holds one normal, and the ambient.
- ⚠️ A mesh seen from the same place must count the sun once, or the comparison is wrong: `docs/caution-points.md` § *the light passes had a depth
  margin*.

### The shadow of an imposter (2026-12-25)

Beyond the switch nothing cast a shadow, neither on the ground nor from a tree onto the next: right behind it, the woods had 1.49 to 1.61 times
the light of the same woods in meshes. `setShadowCastingDistance()` on the imposter visual makes it cast its own, as Unreal's octahedral impostors do
(depth in the atlas, pixel depth offset; R. Brucks).

- **The card faces the light** in a shadow pass (`AbstractVertexStage::enableImposterBillboarding(…, shadowPass)`), and the eye in the others.
  Two flat cards that cross each other shadow themselves along a STRAIGHT LINE: every far tree was cut in two. So the atlas holds the depth of the bake,
  and both sides use it:
  - the shadow pass writes `gl_FragDepth` where the leaves are (`ShadowCasting.cpp`, `Material::Interface::shadowReliefExpression()`), a
    point light's cubemap its linear distance;
  - the light pass looks up the shadow from there (`LightGenerator::declareSurfaceRelief()`), not from the card.
- **The unit is the radius of the bounding sphere.** `ImposterAtlas::setDepthRange()` says what the depths 0 and 1 of the bake stand for; the material
  carries it in `imposterGrid.zw`. The near plane of the bake touches the spheres (`bakeTreeImposter()`), or 8 bits are not enough.
- **A shadow texel reads ONE of the three views**, drawn by its blend weight (stochastic texture filtering: Pharr, Wronski, Salvi & Fajardo, 2024),
  and corrects its depth by the tilt between the card and the plane of that view (`svImposterViewTilts`). The PCF averages the draw away.
- **The margin of 0.05 radius** (`StandardResource::ImposterShadowMargin`): the surface lit is the BLEND of three views, the one that casts is one of
  them, and the nearest of a few draws is in front of their mean. Without it the far woods were 9 % too dark.
- **Its cost is the reads of the atlas, not the depth written.** Sun shadow maps of `terrain` at 460 m, ms: 3.03 without, 4.01 flat, 6.50 with the three
  views, 4.97 with one, 4.63 with one and the 8-bit normals. Writing `gl_FragDepth` is 0.07 of it. Tried and taken back, no gain:
  a conservative depth (`depth_greater`, 6.50 to 6.55), a card fitted to the box of the tree (−2 %).
- **Result** right behind the switch, against the meshes: 0.98 to 1.04 (1.49 to 1.61 without). `terrain`: 7 to 10 % fewer images per second.
- ⚠️ **The meshes are a reference only near the switch.** Farther, they are drawn with their coarsest level, a few leaves six times too
  large and too bright: 0.81 on the conifers says nothing about the imposters.
- **Not covered**: a far imposter seen by a ray (none is in the TLAS), and the lamps' shadows on an imposter, never looked at.
  `city` and `citadel` still disable the shadow of theirs. Verified on NVIDIA only, both lighting lanes.

### Where to switch (2026-12-25)

A ladder that halves the leaves at each level leaves 3 to 6 % of them on the last meshes, four to six times as large, beside pictures baked with 12 %
of them: a RING of large leaves around the camera. Nearer is better on both counts: `terrain` went from 250 to 150 m (the distance
`city` and `citadel` use), the ring is gone from above and the meshes it replaces cost more than the pictures (47 to 59 images
per second at 460 m, 43 to 49 at 330 m, nothing at 760 m). For a tree 20 m tall, an atlas texel is then about 1.5 pixels wide on a 1620-line screen.
Tried and taken back:

- **Baking from a coarser level**, the one the meshes show at the switch: the hue comes closer (a coarse tree has lost its red-brown twigs, its picture
  has them), and the woods get 8 % darker with one level, 14 % with two.
- **More leaves on the last meshes** (two levels fewer for the view): 40 images per second instead of 49, and the ring still shows.
- **Keeping the bark of the coarse levels**: emeraude-base `docs/subsystems/vertexfactory/02-architecture.md`.

What the closer switch gives up: **the wind**. An imposter never sways, and between 150 and 250 m the trunks and the branches still move by 2 to 5 pixels
on a 1620-line screen (item `vegetation-wind-subpixel-cutoff`): that motion now stops at 150 m. Not looked at in motion. The traced lane loses the trees
between the two distances too, one instance per cell and variant today (item `tlas-one-instance-per-multiple-visuals`).

What still shows at the switch from a low viewpoint: the picture is smoother and more olive than the meshes, on the `Colonized` trees most.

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
