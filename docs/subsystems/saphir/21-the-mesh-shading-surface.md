## The mesh-shading surface (Sep 2026)

A geometry flagged `EnableMeshShadingSurface` (`Graphics::Geometry::DisplacedGridResource`) draws through task + mesh
stages when `Generator::Abstract::isMeshShadingSurfaceEnabled()`: that is, the geometry is such a surface, a
material exists, and the device enabled `VK_EXT_mesh_shader`, which is latched at the start of
`generateShaderProgram()` and enters the cache key. Otherwise it draws its flat grid through the vertex stage, and
the log says so once.
- `SceneRendering::generateMeshShadingStages()` creates the mesh stage (81 vertices / 128 primitives, workgroup 32)
  and the task stage. It sets the modes `initVertexShader()` would set (advanced matrices, cubemap), then runs the
  SAME `configurePerVertexStage()` as the vertex path: instance transforms, push constants, view UBO, velocity,
  material and light code.
- `Generator::generateMeshShadingSurface()` (`MeshShadingSurfaceHelper.cpp`) then writes:
  - the task code: one workgroup per 1 m tile. It picks the subdivision from the camera distance (a power of two up to 128
    quads per side; on a flat grid ≈ 4 mm per metre, `MeshShadingSurface::DefaultQuadPerMetre`, on a terrain a size on the
    screen, below) and emits one flat quad where no relief is geometry;
  - the mesh vertex source: the grid's vertices, the edges WELDED to a coarser neighbour (below), the flat grid's own UV and frame,
    and the depth from `Material::Interface::generateSurfaceDisplacementCode()`;
  - the primitive source: the flat grid's winding.
  - ⚠️ `generateSurfaceDisplacementCode()` is asked FIRST: a material without a relief has neither the handover band nor the height
    scale in its block, which is then not read; every tile is one quad (2026-12-24, found with a material written in a file).
  - **What a material is given and gives back (2026-12-30, the relief of a layered material:
    [graphics doc 63](../graphics/63-layered-materials.md) § The relief as geometry).** The helper knows nothing of a
    material's block any more:
    - `Material::SurfaceDisplacementVariables` names, beside the coordinates, their step and the geometry share: the place
      of the vertex in the WORLD before the relief (`msWorldPosition`, `msWorldNormal`), the distance to the next vertex in
      metres (`msSpacing`) and the painted masks of the surface under it (`msMasks`: `hfMasksOver(xz, spacing)` on a
      heightfield base, `Geometry::HeightfieldSurface::VertexMasksFunctionName`, zeros on a flat grid). Each one is defined
      in the mesh source only when the material's text names it; the world ones need the model matrix
      (`meshSurfaceModelMatrix()`: the instance-transforms entry of the pushed slot, else the pushed model matrix).
    - `Interface::generateSurfaceReliefBoundsCode()` is then asked for the TASK stage and for the mesh stage: it declares
      what it reads in that stage and answers `SurfaceReliefBounds`, the deepest relief in metres (a tile's box, the
      subdivision) and, optionally, the handover distance a flat grid fades its geometry over (empty = the whole relief is
      geometry). `StandardResource` answers its `HeightScale × metresPerUV` and its `ParallaxHandover`; a material which
      answered a displacement and refuses its bounds stops the generation with an `[Error]`.
    - `Interface::reliefDepth(metresPerCoordinate)` answers METRES for the surface's metres per unit of coordinate (a
      terrain: `1 / textureUPerMetre()`); it took no argument and answered a scale before.
    - `Interface::pixelsReadSurfaceReliefOffset()`: the mesh stage of a LIT program (`pixelsRunSurface`, false for a
      shadow map) then hands the pixels `emSurfaceReliefOffset`, a smooth vec3 from the pixel back to its place before
      the relief, in the world (`mat3(model) × base normal × depth`), which `SurfaceProgram` gives the material as
      `i.reliefOffset`.
    - `Interface::surfaceReliefReadsWorld()`: a SHADOW program whose material answers true gets the view set and the
      scene-transforms set (`ShadowCasting::reliefReadsWorld()`, `prepareUniformSets()`), which a depth-only mesh stage
      does not otherwise declare.
- Push constants: the matrices block gains `meshSurfaceGrid` (origin, tile size, UV per metre) and `meshSurfaceView`
  (camera, then the InstanceTransforms slot as raw bits — a mesh stage has no `gl_InstanceIndex`) at
  `Program::meshSurfacePushConstantOffset()` (80, 112 B in all). The draw is
  `RenderableInstance::…::drawMeshShadingSurface()`: `drawMeshTasks(tileCountX, tileCountZ, 1)`.
- FRUSTUM CULLING in the task stage (2026-09-23): `declareMeshSurfaceCullingMatrix()` declares in the task stage what
  its local-to-clip matrix needs and returns that matrix's expression. It follows the branches of
  `declareMatrixPushConstantBlock()`: P from the view UBO × the pushed V × the InstanceTransforms model in the lit
  passes, the pushed MVP in a classic shadow map. A tile's box, from the plane down to the deepest relief, is
  rejected when all 8 corners are out on the same SIDE plane or behind w = 0; near/far are never tested (depth
  convention, shadow depth clamp). Cubemap and CSM targets are NOT culled: their matrices come from a UBO
  array (per `gl_ViewIndex` for a cubemap, per the pushed `cascadeIndex` for a CSM — one pass per cascade since
  2026-09-24, so a CSM task stage could now cull against its cascade; not done). `Abstract::declareInstanceTransformsBlock()` is now the single declaration of that SSBO layout
  (scene pass, shadow pass, task stage).
- The SHADOW program takes the same stages (`ShadowCasting::generateMeshShadingStages()`, 2026-09-23): the shadow map
  sees the displaced geometry, subdivided for the MAIN camera (the receiver's), like a heightfield's levels. The
  shadow draw passes that position, not the light's: from the light, every tile would be past the handover and flat.
- ⚠️ The first run failed on `pcMatrices.viewMatrix`: a mesh stage created without `enableAdvancedMatrices()` gets
  the classic VP-only block while the lit passes synthesize view-space vectors. Any new per-vertex mode the vertex
  shader takes from `initVertexShader()` must be mirrored in `generateMeshShadingStages()`.

### Over a terrain: the heightfield BASE mode and the detail window (2026-09-28)

A geometry carrying BOTH `EnableMeshShadingSurface` and `EnableHeightfieldSurface` — `Geometry::HeightfieldDetailSurfaceResource`,
a terrain's detail window (engine item `mesh-shading-surface-on-heightfield`) — stands on a heightfield it does not
build:
- `configurePerVertexStage()` gives the MESH stage `AbstractVertexStage::enableHeightfieldBase()` instead of
  `enableHeightfieldSurface()`: the terrain's set is declared (`declareHeightfieldSurface()`, on the task stage too), the
  mesh source defines `hfPosition` for the per-pixel frame outputs (`providesHeightfieldPixelFrame()`), and the CDLOD
  vertex program (node push constant, geomorph) is NOT emitted — the program takes the mesh-surface push block only.
- `MeshShadingSurfaceHelper` (`heightfieldBase`): the base height is `msBaseHeight()` — the lattice heights of clip
  level 0 interpolated on the CDLOD's TWO TRIANGLES per cell (split along (x, z)–(x + 1, z + 1)), never bilinearly, so the
  window IS the surface the ray-tracing proxy traces; the relief is pushed along the clipmap normal; UV = the terrain's
  `hfSurface.textureCoordinates` (no jump at the window's border); quads split along the CDLOD diagonal; the task stage's
  box and distance use the cell's four lattice heights.
- The heightfield set layout carries `Device::meshShadingStages()`, its masks binding included since 2026-12-30 (a
  vertex reads the painted masks for the relief of a layered material).
- The tiling FOLLOWS the view of each pass (`Geometry::LODView`: position, pixels of a metre at one metre, slope of the view,
  [perceptual quality factor](../graphics/47-perceptual-quality-factor.md); the MAIN camera's in a shadow pass):
  `Geometry::Interface::meshShadingSurfaceFor(view)`, the static `meshShadingSurface()` for a flat grid. The window is
  `CDLODTerrainResource::detailWindowFor(view)` — the 2 × 2 or, where the relief reaches farther, 4 × 4 level-0 quarters
  nearest to the camera — and the CDLOD skips exactly those quarters in `selectNode()`: a pure function of the pass's view, no
  shared state. `enableDetailWindow()` refuses a window whose border the level-0 geomorph could reach; the relief is
  shortened to the window, never refused; `TerrainResource` cancels the window of a material without a relief.
- The companion renderable (`TerrainResource::detailRenderable()`, a `MeshResource`) is created only with
  `VK_EXT_mesh_shader` — its placeholder grid would draw flat — and registered by the scene as a fourth scene visual, out
  of the ray-tracing lists (the scene-visual RT branch now honours `isRayTracingDisabled()`).

**Its draw order** (2026-12-31): the scene sorts the ground at the edge of this window and the window at 0, so the
window is always drawn first and hides what it must of the ground behind — scenes doc
[15](../scenes/15-render-list-categories.md) § *The ground and its detail window*.

**The three techniques follow each other by the size of the relief ON THE SCREEN** (2026-12-25, `Graphics::ReliefThresholds`,
terrain only): never by metres, so that a small target, a zoom or a deep relief moves the limits by itself. `reliefBand()` turns
them into metres for each view.

| The depth of the relief covers | What draws it |
|---|---|
| 4 pixels and more | geometry alone |
| 2 to 4 pixels | geometry and parallax share it (`relief.x`, `.y` of the push constants; `pomHandover` takes the rest) |
| 1 to 2 pixels | parallax alone, fading (`hfSurface.height.zw`) |
| less than 1 pixel | the normal map |

- A triangle's side is 8 pixels seen from the front, longer when the view would ask for more than 125 000 of them. Every value
  was chosen by the owner on pictures and on the screen (the beach of `water-world`, ripples of 14 mm); 60 000 triangles were
  accepted in a blind trial, about 7 % of the pixels then differing by more than a third, and the default keeps a margin.
- While the picture turns fast, the triangles grow past the foreground (10 m), `msTargetQuad()`.
- The metres of a material's `ParallaxHandover` are read by a FLAT grid only.
- **Two materials have a parallax which takes the rest** (2026-12-30): a standard material (`pomHandover`) and a layered
  one (`i.relief.x`, [graphics doc 63](../graphics/63-layered-materials.md) § The parallax of the layers). Both read the
  band from the flat varying `ReliefBand` (`Material::SurfaceReliefBandVarying`), which the mesh stage writes from the
  push constants: `StandardResource` declares it itself, `SurfaceProgram` declares it for a material which asks
  `Requirement::ReliefView`. Their marches share `Graphics::ReliefMarchMaxLayers` and `ReliefMarchRefinements`.
- A terrain on a device without `VK_EXT_mesh_shader` says so once (`TerrainResource::prepareDetailWindow()`,
  2026-12-30: "no detail window, the device has no mesh shader. The CDLOD draws the whole ground, its relief is the
  parallax of the material."); before, only the device's own line told it (found by the macOS and Windows peers).
- What the rays see: the traced proxy of a terrain is lowered by the depth of the relief, along the normal
  (`RayTracingProxyPlace::reliefDepth`, owner decision 2026-12-25), so that no ray starts under the ground.

**The edges are WELDED, there is no skirt** (owner decision 2026-12-25, both modes; the skirts, and the rules that kept them out of
the light passes, are gone): a tile evaluates its four neighbours' subdivision with the same functions
(`msNeighbourSubdivision()`), and the vertices it has too many of on an edge shared with a COARSER tile fall on that tile's own
(`edgeStrides`, one byte per edge). Everything a vertex reads — base, normal, relief, level of the height map
(`msVertexSpacing()`, from its distance, never from its tile) — is a function of its position alone: two tiles compute the same
bits on the edge they share, no crack and no overlap.

⚠️ **No depth margin for the light passes** (owner decision 2026-12-25, this surface first, then every geometry:
[caution-points](../../caution-points.md) § *the light passes had a depth margin*): the former slope bias of −1 lit twice a pixel where
two folds of the relief were closer than the margin — bright dotted lines. The passes of a mesh-shading surface share one mesh
stage: their positions are the same bits without the `invariant` qualifier the vertex shaders need.

⚠️ Wrong leads, not to retry: the CDLOD's border against the window, a base height misread at a lattice point, `invariant` clip
positions; skirts, at first on every edge, then toward a coarser neighbour only, then in the ambient pass only.
