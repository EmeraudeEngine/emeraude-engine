# Heightfield masks: four painted masks owned by a terrain, a clipmap beside the heights

> Written 2026-12-29 (the mask lot of the item `multi-layer-splat-material`; owner, 2026-12-28: masks "Au terrain";
> 2026-12-29: "Clipmap aligné, 4 m", "Clé de couche "Mask": 0 à 3", "Image du store, pinceau plus tard"). Run:
> `docs/rundb/2026-12-29-rtx-3070-ti-heightfield-masks.md`; on macOS:
> `docs/rundb/2026-12-29-apple-m6-heightfield-masks-validation.md`; on Windows:
> `docs/rundb/2026-12-29-multi-heightfield-masks-validation-on-windows.md`. What a layered material does with them:
> graphics doc 63 § The painted masks.

## What it is

A terrain can carry FOUR masks, 8 bits each, painted over its whole surface: what a rule cannot know (a path, a
field, the floor of a wood, a wet hollow). They belong to the terrain, not to the material: the same material on
another terrain reads other masks, and on a mesh it reads zeros. A material asks for them with one requirement and
reads `i.masks` (a `vec4`, each from 0 to 1) in its surface function.

| Piece | Where | Role |
|---|---|---|
| `Geometry::HeightfieldMasks` | `src/Graphics/Geometry/HeightfieldMasks.{hpp,cpp}` | the CPU object: the four masks at every point of a lattice, and their pyramid. No GPU object |
| `CDLODTerrainParameters::maskCells` | `CDLODTerrainResource.hpp` | cells of the terrain per mask texel (the fineness); 0 = a terrain without masks |
| `CDLODTerrainResource::setMasks()`, `masks()`, `masksAt()` | same | gives the masks to a loaded terrain (any thread); reads them back in C++ |
| `Renderable::TerrainResource::setMasks()`, `masksAt()` | `TerrainResource.hpp` | the same, from the renderable a scene holds |
| binding 3 of the heightfield surface set, `hfSurface.masks`, `hfMasksAt(xz)` | `HeightfieldSurface.hpp`, `Saphir/Generator/HeightfieldSurfaceHelper.cpp` | the mask clipmap and its reading in a fragment stage (saphir doc 19) |
| `SurfaceProgram::Requirement::SurfaceMasks` | `Material/SurfaceProgram.{hpp,cpp}` | a surface function asks for `i.masks`; `"SurfaceMasks"` in a material written in GLSL (graphics doc 46) |

## The CPU object, `HeightfieldMasks`

- `initialize(cellCount)`: a square lattice of `cellCount + 1` points a side (a power of two from 2 to 16 384
  cells), four bytes per point, zeros. Point (0, 0) is the corner of the surface at its minimum X and Z.
- Written point by point (`set()`, read back with `value()`) or a channel at a time from an image stretched over
  the whole surface and read between its pixels (`setChannel()`: its left column on the minimum X, its top row on
  the minimum Z; an image of `cellCount + 1` pixels a side is copied point for point).
- `buildPyramid()`, once everything is written: every coarser level down to one cell, each point the 1-2-1 tent of
  the level above in both directions (a painted line does not vanish between two points of a coarse level, it
  fades). The terrain refuses masks without the levels it needs.
- `sample(shareX, shareZ)` reads the finest level between its points; `texel(level, {.x, .z})` (a `LatticePoint`) is what
  the clipmap copies (lattice index 0 at the centre of the surface, as the heights; the border repeated outside).
- **A mask may be computed as well as painted**: `setChannel()` takes any grey image the application builds. The
  first computed one is the DRAINAGE of the relief (2026-12-29): the foundation follows the rain down a grid of
  heights (emeraude-base source-tree doc `42-algorithms-relief-drainage.md`: `DepressionFill`, then
  `FlowAccumulation`), and the application turns the drained area of each point into a mask which paints a layer
  of dry stream beds. The engine has no part in it but `setChannel()`: one more mask, no new binding, no cost of
  its own (run on the testbed's terrain, 2049 points a side stretched over the 4097 of the masks: 0 validation
  message on Linux and on macOS).
- Never written again once given to a terrain (`std::shared_ptr< const HeightfieldMasks >`): changing a mask is
  giving other masks. A brush which edits in place is a later lot (§ Known gaps).
- Memory: `(cells + 1)² × 4` bytes and a third more for the pyramid — 85.4 MiB for 4096 cells (a 16 km terrain at
  4 m), 5.3 MiB for 1024 cells.

## The clipmap of masks

The masks follow the heights' own clipmap (toroidal, one array layer per clip level, a `REPEAT` sampler; the lattice
point `i` of a level lies in the texel `i mod N`):

- one `R8G8B8A8_UNORM` array image, `clipTexels / maskCells` texels a side, one layer per clip level
  (`MemoryFamily::Geometry`): 5 levels of 512² = **5.0 MiB** for the default 2048-texel levels at 4 cells per mask
  texel, whatever the size of the terrain. A mask texel of level `l` covers `maskCells × 2^l` cells;
- the window of a mask level is derived from the CENTRE of the height level (`maskWindowFor()`: the first mask
  point at or after the low corner of the heights' window). It moves when the heights' level moves, by
  `clipUpdateTexels / maskCells` texels, and only what entered is copied (`enteredRects()`, `stageMaskRects()`);
- ⚠️ **`maskCells` is at most HALF of `clipUpdateTexels`** (refused by `load()` otherwise): the fragment program
  reads a level only inside the heights' valid half extent (`clipTexels / 2 − clipUpdateTexels − 2`), and the two
  mask points around any such place must be inside the mask window. With one mask texel per strip the window could
  miss the last point by one;
- `updateMaskClipmap()` runs on the render thread at the top of `updateSurfaceVideoMemory()`, BEFORE the heights'
  loop moves the level centres (it reads the centres of the frame before and computes the new ones itself). It has
  its own command buffer and staging buffer per frame in flight, submitted on the graphics queue ahead of every pass
  (barrier to transfer, `vkCmdCopyBufferToImage`, barrier back to shader read);
- `setMasks()` may be called from any thread once the terrain is loaded: the pointer and a generation counter are
  swapped under `m_masksAccess`; the render thread sees the new generation at its next frame and writes every level
  again (one trace: "mask clipmap uploaded (… KiB, … copies)"). A null pointer takes the masks away;
- **a terrain without masks** (`maskCells = 0`, the default) binds ONE neutral texel at binding 3 and sets
  `hfSurface.masks.z = 0`: the layout of the set is the same for every heightfield, and `hfMasksAt()` returns zeros
  without reading. A terrain loaded with `maskCells` and given no masks holds zeros.

## The fragment side

`hfSurface.masks` = (height texels per mask texel, mask texels per level side, 1 when the surface has masks, unused).
`hfMasksAt(vec2 xz)` (fragment stage only) picks the level as `hfPixelNormalAt()` does, with the mask's texel instead
of the height's: the finest level which covers the pixel (sliding to the next one in the outer tenth of a level) and
is not finer than the pixel's footprint, two levels mixed. Its derivatives are taken before any branch.

`SurfaceProgram::writeSurfaceCall()` writes `emInput.masks = hfMasksAt(hfPixelXZ)` when the fragment stage has the
heightfield's pixel frame, and `vec4(0.0)` otherwise: **a mesh, an ocean and a shadow-casting program read zeros**.

## Proof (Linux, RTX 3070 Ti, Release, validation layer loaded; the run file holds the numbers)

Every launch window-less (1280 × 720), 0 `VUID-`, exit 0, the journal closed properly. The scene is the testbed's
`terrain` (16 384 m, masks of 4 m: 4 097² points) unless said otherwise. A proof stack of flat colours is used
where a colour must name a layer (a blue ground, a green layer painted by the mask 1, a red one by the mask 0, a
green one by the mask 2), with an image of 4 097² pixels whose rectangles are known to the metre.

- **A painted edge is where it was painted.** The camera straight above an edge, the place where the colour flips
  found by bisection (steps of 0.25 m). From 1 500 m (the finest mask level): nine edges of the three masks, along
  X and Z, rising and falling, each found within **0.125 m** of its place, half a step. From 6 000 m (the levels of
  8 and 16 m): eight edges within −1.6 to +1.9 m, under a quarter of a texel of the level read.
- **The clipmap follows the camera.** The camera walked across the painted zones, a picture at each stop, the colour
  under it compared with the image painted: 73 stops of 73 agree at 1 500 m (every 50 m), 34 of 34 at 6 000 m (every
  100 m); 6 stops within 16 m of an edge left out each time.
- **The stack order.** Where two masks are painted, the upper layer shows (2 over 1, 3 over 2); where one is, its
  layer; where none is, the ground: 8 points of 8 as expected.
- **The C++ side and the picture.** A planting which reads `HeightfieldMasks::sample()` and gives it to
  `LayerRules::weights()` (the testbed's forest, a flat green layer painted over two rectangles of 400 × 600 m and
  400 × 300 m, the grass everywhere else): 7 892 nodes refused by the ground; seen from above, each rectangle is
  whole flat green, the only other pixels being those of its border (17 of 26 268 and 55 of 15 330, all on the
  outline), and the forest stands against its four sides.
- **The floor of a forest written by code**: 678 199 discs stamped into one mask, 2 246 115 points raised (13.4 % of
  the map); the layer painted by that mask shows under the trees, its border shaped by the heights of the textures.
- **A mesh reads zeros**: a crate drawn with a stack whose red layer is only painted and whose green layer has a
  rule: 11 530 pure pixels, all green, none red.
- **Nothing changed for a stack without a mask.** On meshes (`light-and-shadow-debug` with the proof materials of
  the earlier lots): 347 of the 348 shader binaries keep the name they had with the binary of `b2469f5d`, a name
  which hashes the source; the one which differs is the unit which checks a material written in GLSL, not a
  program drawn. The picture: 20 pixels above 8 / 255. On the terrain the surface block has a new member, so
  every program of a terrain has a new text; the pictures of the unpainted stack and of the single-material ground (`ground=mud`),
  against the binaries of before: 0 pixel of the ground above 8 / 255 at four poses (largest difference 5). The
  fifth pose differs in the animated sea and the clouds, as much as two launches of one ground do.
- **Memory**: "mask clipmap uploaded (5120 KiB, 20 copies)" in the journal: 5.0 MiB of video memory. A terrain
  without masks, or whose material paints no layer in the testbed, uploads nothing (the neutral texel).
- **Cost** (validation layer off, three launches of each side, alternated; the scene pass of the GPU profiler,
  medians): the testbed's six-layer ground with its painted layer and its masks against its five-layer ground of
  before, without forest. Near the ground 1.027 → 1.100 ms, from mid height 1.837 → 1.947 ms, straight down
  0.634 → 0.637 ms; the launches of a side do not overlap those of the other in the first two. **+6 to 7 % of the
  scene pass for one more layer and the mask read together** (not told apart); the frame rate stays inside its
  own spread (160 / 161, 142 / 141, 164 / 167 frames per second).
- The refusals of the key `Mask` and the answers of the console: doc 63 § The painted masks.
- MCP conformance (`tools/mcp-conformance.py`): 2405 checks passed, 0 failed, as before the lot.

## Unreal Engine 5 and Unity

| | Unreal Engine 5 | Unity | Ours (2026-12-29) |
|---|---|---|---|
| Painted weights | one weight map per landscape layer, at the resolution of the heights (1 m on a default landscape), streamed by component | alpha maps (4 layers per map), `alphamapResolution` up to 4096 a side for the whole terrain | four masks at `maskCells` cells (4 m in the testbed's terrain); **coarser than UE5 at its default: below it for fine painting**, equal to a Unity terrain of 16 km (4096 a side) |
| Video memory | grows with the landscape (streamed) | the whole alpha map resident | **5 MiB whatever the size**: a clipmap; better than both on a large terrain |
| Painting | an editor brush, live | an editor brush, live | an image, or code which writes the points; **no brush, no live edit: below both** |
| Asked by the CPU | the weights, by a readback or the editor data | `TerrainData.GetAlphamaps()` | `masksAt()`, the CPU copy itself (no readback) |
| How many | bounded by the samplers of a component | any number of layers, 4 per map and per pass | **four masks per terrain: below both** (sixteen layers, of which four can be painted) |

Reaching 1 m on 16 km is 256 MiB per mask on the CPU if stored whole: it needs a sparse store (only the painted
tiles), a later lot of the item.

## Known gaps

- **No brush and no edit in place**: masks are given whole (`setMasks()`), which uploads every level again
  (5 MiB). A console brush is the next lot proposed to the owner.
- **Four masks**: one `RGBA8` image. More is a second image and a second read.
- **The fineness is fixed at load** (`maskCells`), the same over the whole terrain.
- **`masksAt()` reads the finest level**: far from the camera the fragment program reads a coarser, smoother one.
- **`masksAt()` has no caller in the engine and no console command yet**: it is compiled and read, not run (the
  testbed's forest reads `HeightfieldMasks::sample()` itself, before the terrain has the masks). A console command
  which answers the ground at a point is proposed with the brush.
- **Not seen from 12 km**: the testbed's terrain is not drawn from there (one colour in the picture), so the two
  coarsest mask levels were not compared with the image.
- **Given whole, in memory**: 4 097² points with their levels are 85 MiB of main memory (computed, not read from
  the process), kept as long as the terrain (what `masksAt()` reads).
- **Masks are zero in a shadow-casting program and on every geometry but a heightfield**: nothing painted can move
  a cutout's shadow. No material does that today.
- **The rays read the masks since 2026-12-30** (doc 63 § What the rays see): the terrain gives the scene a record of
  its mask clipmap (`CDLODTerrainResource::exportRTSurfaceMasks()`: the bindless slot of the array, the cell size,
  the levels and their centres), and a hit reads it with the raster's rule for the level (`rtSurfaceMasks()`, the
  footprint of the ray in place of the screen derivatives). Seen in a mirror, not counted; Linux only.
- The mesh-shading surface (saphir doc 21) was not run with masks.
- **Verified on macOS (Apple M6, MoltenVK)** at `efdda897`
  (`docs/rundb/2026-12-29-apple-m6-heightfield-masks-validation.md`): builds and gate as on Linux, the array
  sampler at binding 3 accepted (0 validation error in four launches), and the C++ side equal to the tree on the
  two architectures (the forest of the testbed's terrain with its painted floor, and with its heightmap given as a
  painted image: `setChannel()`, `sample()`, `LayerRules::weights()` with masks). Not run there: the place of a
  painted edge, the camera moving over a long distance, an image of several channels, any cost.
- **Verified on Windows (RTX 3500 Ada and Intel Raptor Lake-S)** at `efdda897`
  (`docs/rundb/2026-12-29-multi-heightfield-masks-validation-on-windows.md`): builds under MSVC, the array sampler
  accepted by both drivers (0 validation message in five launches), the same numbers as Linux to the tree. Not
  run there: three of the launches on the Intel device, an image of several channels, a long camera travel, any
  cost.
- Not run: AMD.

## Traps

- The mask lattice has its point 0 at the CENTRE of the surface in `texel()` (as the heights' clipmap) and at the
  minimum corner in `set()` / `value()` / `setChannel()` (as an image): `texel()` does the shift.
- `updateMaskClipmap()` must stay before the heights' loop: after it the centres of the frame before are gone, and
  the entered strips cannot be computed.
- The binding exists in the layout of EVERY heightfield set (`getHeightfieldSurfaceDescriptorSetLayout()`): a
  geometry which creates such a set must write binding 3. `CDLODTerrainResource::createSurfaceResources()` is the only
  one today (the detail surface shares the terrain's set; the ocean has a layout of its own).
- A new member of `HeightfieldSurface::Uniforms` moves the `static_assert` on its size and the GLSL block written by
  `declareHeightfieldSurface()`: both, in the same order.
