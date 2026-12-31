# Heightfield masks: four painted masks owned by a terrain, a clipmap beside the heights

> Written 2026-12-29 (the mask lot of the item `multi-layer-splat-material`; owner, 2026-12-28: masks "Au terrain";
> 2026-12-29: "Clipmap aligné, 4 m", "Clé de couche "Mask": 0 à 3", "Image du store, pinceau plus tard"). Run:
> `docs/rundb/2026-12-29-rtx-3070-ti-heightfield-masks.md`; on macOS:
> `docs/rundb/2026-12-29-apple-m6-heightfield-masks-validation.md`; on Windows:
> `docs/rundb/2026-12-29-multi-heightfield-masks-validation-on-windows.md`. What a layered material does with them:
> graphics doc 63 § The painted masks.
> **The brush, 2026-12-31** (owner: "Le pinceau d'abord", "Tuiles, copie à l'écriture", "Export par le moteur,
> fichier par l'application", "Une commande, vers une valeur", "Étendre getGroundLevel"): § The brush. Run:
> `docs/rundb/2026-12-31-rtx-3070-ti-ground-mask-brush.md`.
> **The finer masks, 2026-12-31** (owner: "Niveaux propres près caméra", "Tuiles fines où l'on peint"): § The finer
> masks. It replaces what this file said of the fineness (one number for the whole terrain, a clipmap tied to the
> centres of the heights' levels, `refreshPyramid()`): those passages are rewritten below.

## What it is

A terrain can carry FOUR masks, 8 bits each, painted over its whole surface: what a rule cannot know (a path, a
field, the floor of a wood, a wet hollow). They belong to the terrain, not to the material: the same material on
another terrain reads other masks, and on a mesh it reads zeros. A material asks for them with one requirement and
reads `i.masks` (a `vec4`, each from 0 to 1) in its surface function.

| Piece | Where | Role |
|---|---|---|
| `Geometry::HeightfieldMasks` | `src/Graphics/Geometry/HeightfieldMasks.{hpp,cpp}` | the CPU object: the four masks at every point of a lattice, and their pyramid, held in tiles. No GPU object |
| `Geometry::MaskStroke`, `MaskPointRect`, `MaskPaint` | `src/Graphics/Geometry/MaskStroke.hpp` | a dab or a stroke of a round brush, the rectangle of points it changed, what it answers in metres |
| `CDLODTerrainParameters::maskCells`, `maskFineLevels` | `CDLODTerrainResource.hpp` | cells of the terrain per mask texel at the BASE level (what is computed over the whole terrain is written there); 0 = a terrain without masks. Then how many levels finer than it the masks have around the camera, each halving the texel (§ The finer masks) |
| `CDLODTerrainResource::setMasks()`, `masks()`, `masksAt()` | same | gives the masks to a loaded terrain (any thread); reads them back in C++ |
| `CDLODTerrainResource::paintMasks()`, `maskCellCount()`, `maskFineLevels()`, `maskUploadedBytes()` | same | paints a stroke in place (any thread); the cells a side and the fine levels the terrain asks of its masks; the bytes sent to the clipmap since the load |
| `Renderable::TerrainResource`: the same eight | `TerrainResource.hpp` | the same, from the renderable a scene holds |
| `Scenes::GroundLevelInterface::maskCellCount()`, `maskFineLevels()`, `takesMasks()`, `masks()`, `setMasks()`, `paintMasks()`, `masksAt()`, `maskUploadedBytes()` | `src/Scenes/GroundLevelInterface.hpp` | what the ground of a scene answers about its masks: virtual, "no masks" by default, overridden by the terrain. The console and an application reach a terrain through it, without a cast |
| `Material::Interface::asLayered()` | `Material/Interface.hpp` | a material as a layered one (null by default): how `getGroundLevel` finds the rules of the ground's material |
| `Core.SceneManagerService.paintGroundMask()`, `getGroundLevel()` | `src/Scenes/Manager.console.cpp` | the brush, and what the ground is at a place (height, normal, masks, what holds them, layers) |
| binding 3 of the heightfield surface set, `hfSurface.masks`, `hfSurface.maskLevels`, `hfMasksAt(xz)` | `HeightfieldSurface.hpp`, `Saphir/Generator/HeightfieldSurfaceHelper.cpp` | the mask clipmap and its reading in a fragment stage (saphir doc 19) |
| `SurfaceProgram::Requirement::SurfaceMasks` | `Material/SurfaceProgram.{hpp,cpp}` | a surface function asks for `i.masks`; `"SurfaceMasks"` in a material written in GLSL (graphics doc 46) |

## The CPU object, `HeightfieldMasks`

- `initialize(cellCount, fineLevels = 0)`: a square lattice of `cellCount + 1` points a side (a power of two from 2
  to 16 384 cells), four bytes per point, zeros. Point (0, 0) is the corner of the surface at its minimum X and Z.
  That lattice is the BASE level: `set()`, `value()`, `setChannel()`, `channelImage()` and `cellCount()` name it,
  whatever `fineLevels` is (§ The finer masks).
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
- **Held in tiles since 2026-12-31**: every level is a table of tiles of 64 × 64 points (`TilePoints`, 16 KiB a
  tile, the four masks interleaved). A tile nothing was written in does not exist: it reads as zeros and takes no
  memory, and a point written back to zero in a tile which does not exist creates none. Nothing of the API of
  before changed (`set()`, `value()`, `setChannel()`, `buildPyramid()`, `sample()`, `texel()` answer the same
  numbers: the pictures of the testbed's terrain are the ones of before).
- Never written again once given to a terrain (`std::shared_ptr< const HeightfieldMasks >`): changing a mask is
  giving other masks. `editableCopy()` gives masks which SHARE every tile of the ones they are taken from; what
  is written in the copy replaces only the tiles it touches (a tile is cloned at its first write), and whoever
  holds the old masks keeps reading them as they were, without a lock. The object cannot be copied otherwise
  (the copy constructor is deleted; a moved-from object is empty).
- `paint(MaskStroke)` (places in POINTS of the finest level) writes a dab or a stroke of a round brush in one
  mask: full inside `hardness × radius`, then a smooth step down to nothing at the radius;
  `new = round(old + (value − old) × opacity × weight)`. It answers the rectangle of the points it changed and
  their count, drops a tile of the base level it erased whole, and carries the change to every coarser level
  ITSELF, with the numbers `buildPyramid()` gives (`levelRect()` is the changed rectangle at a level). Until
  2026-12-31 that last part was a second call, `refreshPyramid(rectangle)`: it is gone, a stroke can no longer be
  left half done.
- `channelImage(channel)` gives a mask as a grey image of `cellCount + 1` pixels a side, which `setChannel()` reads
  back point for point: how an application saves and loads masks (the engine chooses no file).
- `tileCount()`, `memoryOccupied()`: what the masks hold. Memory: 16 KiB per tile which exists, plus 17 bytes per
  tile slot. For 4096 cells (a 16 km terrain at 4 m): 95 KiB when nothing is painted, 89.5 MiB when every tile of
  every level exists (85.4 MiB before the tiles: a level of 4097 points takes 65 tiles a side). The testbed's
  terrain, whose drainage mask reaches most of the map: 4 207 tiles of 5 728, **65.8 MiB**.

## The clipmap of masks

The masks are a clipmap of their OWN since 2026-12-31, built as the heights' (toroidal, one array layer per level, a
`REPEAT` sampler; the lattice point `i` of a level lies in the texel `i mod N`) but with its own levels:

- one `R8G8B8A8_UNORM` array image, `clipTexels / maskCells` texels a side at EVERY level
  (`MemoryFamily::Geometry`), one layer per level of the masks: `maskFineLevels` fine ones, then one per clip level
  of the heights (`maskLevelCount()`). Level `m` has a texel of `(maskCells >> maskFineLevels) × 2^m` cells. With
  the default 2048-texel levels at 4 cells per mask texel: 512² texels a level, **1 MiB a level, whatever the size
  of the terrain**: 5 MiB without fine levels (as before), **7 MiB with two** (1 m over a window of 512 m, 2 m over
  1 km, then 4 m and coarser as before);
- every mask level has its own CENTRE (`m_maskCenters`, in its own lattice; `maskLevelCenterFor()`): the camera,
  snapped to `clipUpdateTexels / maskCells` of its texels, held inside the terrain; a level which holds the whole
  terrain never moves (the rule of the heights, one function for both: `windowCenterFor()`). A level which covers
  the ground of a level of the heights gets the window it had when it was derived from that level's centre (same
  snap, same clamp: proven by the pictures, § The finer masks); a fine level moves on its own, more often and by
  less ground. Only what entered a window is copied (`enteredRects()`, `stageMaskRects()`);
- ⚠️ **`maskCells` is at most HALF of `clipUpdateTexels`** (refused by `load()` otherwise): a level is read only
  inside its valid half extent, `(clipTexels / 2 − clipUpdateTexels − 2) / maskCells` of its texels (the ground a
  level of the heights with that window is valid over), and the two mask points around any such place must be
  inside the mask window. With one mask texel per strip the window could miss the last point by one;
- `updateMaskClipmap()` runs on the render thread at the top of `updateSurfaceVideoMemory()`: it moves the centres
  of the mask levels, BEFORE `writeUniforms()` reads them. It has its own command buffer and staging buffer per
  frame in flight, submitted on the graphics queue ahead of every pass (barrier to transfer,
  `vkCmdCopyBufferToImage`, barrier back to shader read);
- `setMasks()` may be called from any thread once the terrain is loaded: the pointer and a generation counter are
  swapped under `m_masksAccess`; the render thread sees the new generation at its next frame and writes every level
  again (one trace: "mask clipmap uploaded (… KiB, … copies)"). A null pointer takes the masks away;
- `paintMasks()` (any thread, since 2026-12-31) swaps the pointer WITHOUT moving the generation and leaves the
  rectangle it changed in a short list (`m_paintedRects`, 16 at most, merged into one rectangle around all when the
  render thread did not come for them). At its next frame the render thread stages, for each clip level, that
  rectangle at the level (`repaintedRects()`) cut by what the window held before and still holds, beside what
  entered: a stroke uploads the texels it changed and nothing else. A point of the border of the lattice is what
  every texel beyond it reads, so a stroke which changed one extends to the edge of the window. An update which
  fails after it took the list writes every level again at the next frame (`m_maskClipmapStale`);
- **a terrain without masks** (`maskCells = 0`, the default) binds ONE neutral texel at binding 3 and sets
  `hfSurface.masks.z = 0`: the layout of the set is the same for every heightfield, and `hfMasksAt()` returns zeros
  without reading. A terrain loaded with `maskCells` and given no masks holds zeros.

## The fragment side

`hfSurface.masks` = (texel of the finest mask level in metres, mask texels per level side, 1 when the surface has
masks, count of mask levels), and `hfSurface.maskLevels[12]` holds per mask level its centre, its valid half extent
and its texel (`HeightfieldSurface::MaxMaskLevels`: the 8 clip levels and 4 fine ones at most). Until 2026-12-31
`masks.x` was a ratio to the heights' texel and the levels read were the heights' (`hfSurface.levels`).
`hfMasksAt(vec2 xz)` (fragment stage only) picks the level as `hfPixelNormalAt()` does, among the MASK levels: the
finest one which covers the pixel (sliding to the next one in the outer tenth of a level) and is not finer than the
pixel's footprint, two levels mixed. Its derivatives are taken before any branch. The rays read the same record
(`Scenes::RayTableLayout::SurfaceMasksWords`: 2 words then 12 levels; `rtSurfaceMasks()`).

`SurfaceProgram::writeSurfaceCall()` writes `emInput.masks = hfMasksAt(hfPixelXZ)` when the fragment stage has the
heightfield's pixel frame, and `vec4(0.0)` otherwise: **a mesh, an ocean and a shadow-casting program read zeros**.

## The brush (2026-12-31)

`CDLODTerrainResource::paintMasks(const MaskStroke &)` takes a stroke in METRES around the centre of the terrain
and answers what changed (`MaskPaint`: the count of points and their rectangle, in metres; a count of 0 when the
stroke reaches nothing, or leaves every point as it was). Under `m_masksEditAccess`, held for the whole change (two
strokes follow each other; `setMasks()` takes it too, so a stroke never gives back the masks it started from), it
takes an `editableCopy()` of the masks the terrain holds (or new empty ones), paints, refreshes the pyramid, then
swaps the pointer under `m_masksAccess`, the one lock the render thread takes. The readers are never stopped.

- **Console**: `Core.SceneManagerService.paintGroundMask(mask, value, radius, x, z[, toX, toZ[, hardness[, opacity]]])`:
  `mask` 0 to 3, `value` the number the brush pulls the mask toward (1 lays the layer, 0 takes it away), a dab at
  (x, z) or a straight stroke to (toX, toZ), `hardness` 0.5 and `opacity` 1 by default. It answers
  `{"points": n, "zone": {"lowX", "lowZ", "highX", "highZ"}}` (`zone` null when nothing changed). Refused: a mask
  outside 0 to 3, a value, a hardness or an opacity outside 0 to 1, a radius which is not above 0, `toX` without
  `toZ`, a number which is not finite, a scene without ground, a ground without masks.
- **Console**: `Core.SceneManagerService.getGroundLevel(x, z)` answers, beside `position`, `surface` and `normal`:
  `masks` (the four values there, null for a ground without masks), `maskStore` (`tiles`, `bytes`,
  `uploadedBytes`: a stroke is counted one frame later) and `layers` (per layer of the ground's material: its
  `material`, its `mask`, what the mask which paints it gives as `painted`, and its `share`; null when the material
  is not a layered one). It is the first caller of `masksAt()` in the engine, and it runs the masks' side of
  `LayerRules::weights()` (the sea of the scene at rest, the heights of the textures taken as neutral).
- **Saving** is the application's: `HeightfieldMasks::channelImage()` and `setChannel()` are what the engine
  gives; the testbed writes one grey PNG per mask which is not empty under the user's data folder
  (projet-alpha `Stage.saveGroundMasks(name)` / `Stage.loadGroundMasks(name)`).

**Proof** (Linux, RTX 3070 Ti, Release, the validation layer loaded, window-less; the testbed's `terrain`, masks of
4 m, a view from 22 m above a grass slope; run `2026-12-31-rtx-3070-ti-ground-mask-brush`): 0 `VUID-`, 0
`[Error]`, exit 0, the journal closed properly, in every launch.

- **A dab** (mask 3, value 1, radius 10 m): 16 points changed, in (764, 1732)-(776, 1744); `getGroundLevel` at its
  centre answers `masks` [0, 0, 0, 1] and the gravel layer at a share of 1 (the mud before); the picture shows a
  round patch of gravel there. On a crop of ground of 433 200 pixels: 40 561 pixels above 8 levels of 255 against
  the picture of before, 0 between two pictures of before (mean absolute difference 0.17).
- **A stroke** (mask 0, radius 5 m, 37 m long): 28 points changed; 51 228 more pixels above 8; the value read
  between four points (0.9838 at one place) is the one of the law of the brush (two points at 255, two at 244).
  Where both are painted, the upper layer of the stack shows (the gravel, share 1; the forest floor `painted` 1,
  share 0).
- **What a stroke uploads**: 172 bytes for the dab, 576 for the stroke, 748 for the two strokes which erase them,
  where giving masks whole uploads **5 242 880 bytes** (measured by loading the saved set). Tiles: 4 207 → 4 210
  with the two strokes (three tiles, 48 KiB), back to 4 207 once erased (a tile erased whole is dropped, in every
  level).
- **Erased**: the same strokes at value 0 with a wider radius leave `masks` at [0, 0, 0, 0] and the picture of
  before (0 pixel above 8, mean 0.15); erasing again answers 0 point and no zone.
- **Saved and loaded**: the set saved after the stroke, the strokes erased, the set loaded: the picture of after the
  stroke (0 pixel above 8, mean 0.18). A set loaded then saved under another name gives the same two pictures,
  point for point (0 point of 2 × 4 097² differs).
- **The border**: a dab of 30 m at the edge of the terrain (x = 8 192 m) changes 96 points, its zone cut at the
  edge; one 100 km beyond a corner and one 10 000 km away change nothing.
- **The refusals** above, each read; MCP conformance (`tools/mcp-conformance.py`): 2535 checks passed, 0 failed.
- Not measured: the time a stroke takes on the processor; a long diagonal stroke; many strokes in one frame (the
  merged rectangle); the painted layers seen by the rays. Not run: AMD, the Intel device.
- **The same series on macOS and on Windows (2026-12-31)**: every number above equal to the digit (points, zones,
  tiles, bytes held and uploaded, the two interpolated values), 0 `VUID-`, the saved PNG files equal byte for byte
  between the two systems (sha256), the pictures within 0.5 % of Linux's counts, MCP conformance 2535 / 0. Windows
  also refuses a drive letter, a UNC path, `C:name` and `..\` as a name of saved masks. Runs
  `2026-12-31-apple-m6-ground-mask-brush-validation` and `2026-12-31-rtx-3500-ada-ground-mask-brush-validation`.
  ⚠️ The pose of these runs is the player's BODY 22 m above the ground (the eye 1.645 m higher): with the eye at
  22 m the painted pairs count 7 % more pixels.

## The finer masks (2026-12-31)

Owner, 2026-12-31: "Niveaux propres près caméra" (the mask clipmap gets levels of its own, finer than the
heights', around the camera: +1 MiB a level) and "Tuiles fines où l'on peint" (a fine tile exists only where
something was painted fine; elsewhere the fine level reads the coarser one). Unreal Engine 5 paints its weight maps
at the resolution of the heights and streams them by component; Unity holds one alpha map of 4096² at most for the
whole terrain. Run: `docs/rundb/2026-12-31-rtx-3070-ti-finer-heightfield-masks.md`.

**On the CPU** (`HeightfieldMasks::initialize(cellCount, fineLevels)`, `MaxFineLevels` 4, the finest lattice at
most 16 384 cells):

- the BASE level is the lattice of `cellCount` cells, with its coarser pyramid as before: a tile which does not
  exist there reads as zeros. Everything computed over the whole terrain is written there (`set()`,
  `setChannel()`, `channelImage()`: unchanged);
- `fineLevels` FINER levels, each halving the spacing. In them **a tile which does not exist means "see the level
  above"**: the value of a point is the one of the coarser point it lies on, or the mean of the two or four around
  it, rounded (`resolved()`, `betweenCoarser()`). Level 0 of `texel()`, `levelRect()` and `tileCount()` is the
  FINEST level; `sample()` reads it;
- `paint()` paints the finest level: it creates the fine tiles the stroke touches (with what they read until
  then), writes them, carries the painted mask up to the base level by the 1-2-1 tent, then rebuilds the coarser
  levels. A fine tile is never dropped;
- saving: `fineTilesImage(addresses)` gives every fine tile in ONE grey picture (a tile is a block of 256 × 64
  pixels: its 64 × 64 points, the four masks side by side; `FineTilesPerRow` 16 blocks a row) and their addresses
  (`TileAddress`: level, tile X, tile Z); `setFineTiles(image, addresses)` reads it back, everything checked
  before the first write. `fineTiles()`, `fineTile()`, `setFineTile()` do the same a tile at a time. The base
  level is saved as before (`channelImage()`), and loaded first.

**On the GPU**: `CDLODTerrainParameters::maskFineLevels` (0 by default; refused at the load above
`HeightfieldSurface::MaxMaskFineLevels` 4, when finer than a cell of the terrain, or beyond 16 384 cells for the
finest lattice). § The clipmap of masks and § The fragment side describe the levels, their centres and the block.
`setMasks()` refuses masks whose base cells or fine levels are not the terrain's.

**What an application asks**: `Scenes::GroundLevelInterface::maskFineLevels()` (0 by default, the terrain's
answer otherwise); `getGroundLevel()` answers `maskStore.fineLevels` and `maskStore.fineTiles` beside `tiles`,
`bytes` and `uploadedBytes`; `paintGroundMask()` is unchanged (metres), and paints at the finest level.

**Proof** (Linux, RTX 3070 Ti, Release, the validation layer loaded, window-less 1280 × 720, exposure pinned; the
testbed's `terrain` without its forest, the day stopped; base masks of 4 m, two fine levels: 1 m; the pose of the
brush's proof, the pictures compared on the same crop of 433 200 pixels of ground): 0 `VUID-`, 0 `UNASSIGNED-`,
0 `[Error]`, exit 0, the journal closed properly, in the four launches.

- **Nothing changed without fine levels** (`maskFineLevels` 0 against the binary of before, the same two strokes
  as the brush's proof): the same answers to the digit (4 207 tiles, 69 024 864 bytes, 7 507 968 bytes uploaded
  once at the pose; the dab 16 points and 172 bytes, the stroke 28 points and 576 bytes, 0.983823538 read between
  four points), and the three pictures within the floor (0 pixel above 8 of 255, largest difference 3; two
  pictures of one launch: 0 pixel, largest 5 or 6).
- **Fine levels over a ground painted at 4 m draw the same picture**: two fine levels against the binary of
  before, nothing painted: 0 pixel above 8, largest difference 4. What the fine levels read between the points of
  the base is what the bilinear read of the base gave.
- **A path of 2 m** (mask 3, radius 1 m, hardness 1, 37 m long): 77 points changed; across it, every half metre:
  0 · 0.020 · 0.506 · 0.876 · **1** · 0.876 · 0.506 · 0.020 · 0, where the brush at 4 m painted nothing narrower
  than 8 m. The picture: a strip of gravel across the slope, 21 540 pixels above 8 against the picture of before.
- **Tiles**: 4 207 → 4 215 with the path (5 fine tiles, 3 of the base and coarser levels), 80 KiB more; erased:
  4 212 (the fine tiles stay, holding zeros; the others are dropped), the picture of before (0 pixel above 8). The
  empty tables of two fine levels over 4 096 cells: 1.34 MiB more than the base alone (70 430 594 bytes against
  69 024 864).
- **What goes to the graphics card**: 7 340 032 bytes when the masks are given whole (7 levels of 512²: "mask
  clipmap uploaded (7 levels, 2 of them fine, 7168 KiB, 28 copies)"); **4 156 bytes for the path**, as much to
  erase it; 4 308 992 bytes for a jump of 3 km (the windows of the levels which moved, whole) and as much to come
  back; 77 388 bytes for a dab 120 m wide (11 033 points, answered in 12 ms through the console).
- **Saved and loaded** (the testbed's commands): the path saved, erased, loaded: the same values across it, 5
  fine tiles again, the picture of the path (0 pixel above 8, largest difference 3). After the jump of 3 km and
  back: the same picture (0 pixel, largest 2). The set loaded into a terrain WITHOUT fine level: the masks of 4 m
  alone, the reason answered (`fineTilesLeftAside`), and the path read as its tent (0.3 at its centre).
- MCP conformance (`tools/mcp-conformance.py`): 2554 checks passed, 0 failed.
- **The CPU object alone** (a scratch program compiled with the flags of the engine's unit, no sanitizer: 2 652
  checks, 0 failed): the refusals of `initialize()`; a fine level without tile equal to the rule above at every
  point; for random strokes, the masks not painted unchanged, every changed point inside `levelRect()`, the count
  answered, the tent up to the base, the whole pyramid above equal to `buildPyramid()`'s, no fine tile lost; copy
  on write; a hard stroke painted twice changes nothing the second time; the fine tiles saved and read back, a
  tile at a time and by the picture; a wrong picture and a wrong level refused.
- **Time on the processor** (the same scratch program, i9-14900K, one thread, the machine at rest, three runs):
  reading a whole window of 512² texels for the clipmap takes **12.9 ms at the finest level** and 8.0 ms at the
  next (49 and 31 ns a texel: each is read through the coarser levels), against 0.5 ms at a base level; a
  strip of 8 × 512 texels (what enters when the window moves by one step, 8 m at 1 m) 0.2 ms and 0.13 ms.
  `editableCopy()` 0.6 ms; a path of 44 points 1.2 ms, a dab 120 points wide 3.0 ms (0.6 ms once its tiles
  exist). So a jump or `setMasks()` holds the render thread about 21 ms more than without fine levels, once; a
  walk pays 0.2 ms every 8 m.
- **Not proven**: the rays (their record now carries the masks' own levels, 14 words: the lane was the ray-traced
  one in every launch and no validation message came, but no picture isolates a reflection of a fine path); a
  fine level beyond two (three and four are refused or accepted by the checks of the CPU object only); the
  mesh-shading detail window over a fine path was in the frame, not told apart; AMD, the Intel
  device; a cost of the frame (one more layer read at most: not measured).
- **Verified on macOS (Apple M6, MoltenVK, the screen-space lane) and on Windows (MSVC, RTX 3500 Ada) the same day**
  at the engine's `e0e21e2c`: Release and Debug without a warning, every number of the Linux run equal (tiles, fine
  tiles, bytes, uploads, the 17 values across a path of 2 m), the saved set equal to the byte (sha256), the pictures
  within 0.3 % of Linux's count (21 585 and 21 553 pixels changed by the path, 21 540 on Linux), MCP conformance
  2574 / 0, 0 `VUID-`. Runs `2026-12-31-apple-m6-terrain-finer-masks-and-notifications-validation` and `2026-12-31-rtx-3500-ada-terrain-finer-masks-and-notifications-validation`.

## What the observers are told (2026-12-31)

Owner, 2026-12-31: "Le terrain notifie, l'appli replante", then "La ressource terrain": the terrain resource tells
its observers what was painted, and the application which created the terrain redoes there what it placed by the
masks. Unity: `TerrainCallbacks.textureChanged`, equal. Unreal Engine 5: the landscape components a stroke touches
are marked dirty and their grass is built again, equal. Not kept: the scene relaying it for every kind of ground,
and a scattering system owned by the engine (an item of its own).

- **Two codes** of `Renderable::TerrainResource` (`TerrainNotificationCode`, after the codes of every resource):
  - `MasksPainted`, data `Geometry::MaskPaintNotice`: the stroke as it was asked, in metres, and what it changed
    (`MaskPaint`: the count of points, their rectangle, the revision). One per stroke which changed something, each
    stroke of a batch included; a stroke which changes nothing tells nothing.
  - `MasksReplaced`, data `Geometry::MasksReplacementNotice`: the masks `setMasks()` was given, and their revision.
- **Where**: on the thread which paints or gives the masks, once the geometry holds them and has released its
  locks (the resource's `paintMasks()` / `setMasks()`, after the geometry's call returned). An observer which changes
  a scene defers it to the logic thread (scenes doc 12: the entities belong to the logic thread once the scene runs).
  The engine's console paints under the exclusive access of the active scene
  (`Scenes::Manager::withExclusiveActiveScene()`): a console stroke waits for the logic cycle, and never runs beside
  what an observer does in a logic action.
- **A batch**: `paintMasks(std::span< const MaskStroke >, std::span< MaskPaint >)` paints several strokes as one
  change: one editable copy, one swap of the pointer, one rectangle for the render thread, one revision. For whoever
  paints many dabs at once (a disc under each tree which appears). False, traced, nothing painted, for a terrain
  without masks or a `painted` shorter than the strokes. The one-stroke form calls it. Not in
  `Scenes::GroundLevelInterface`, which keeps the one-stroke form.
- **Revisions**: `CDLODTerrainResource` counts every change of its masks under `m_masksAccess` (`m_masksRevision`):
  `setMasks()` answers the revision of the masks once replaced (`std::optional< uint64_t >`, nothing when refused),
  a `MaskPaint` carries the revision of the masks with its stroke (0 when it changed nothing, and from
  `HeightfieldMasks::paint()` itself, which counts none). Why: an observer which itself gives the terrain masks
  whole, composed from a copy it keeps (the testbed's forest: the masks as painted plus the floor under its trees),
  takes from the ground a stroke another thread painted between its composition and its `setMasks()`. Two threads
  tell their observers in no given order; the revisions give the order the masks took the changes in. A stroke whose
  revision lies between the one the copy had when composed and the one of the observer's own replacement was
  painted on masks which are gone: the observer composes again with it.
  Owner, 2026-12-31: kept as they are ("Oui"), asked with the other way named — an observer which never gives masks
  whole and paints its additions after a load, stroke by stroke (no revision in the interface; 678 000 dabs after
  a load of the testbed's terrain, their time not measured).
- **Proof** (the testbed's `terrain`, its forest observing; run
  `docs/rundb/2026-12-31-rtx-3070-ti-terrain-masks-notifications.md`): a path painted through a wood, erased,
  painted twice; a floor painted by hand, erased; a set loaded three times, 25 strokes painted under the third:
  every stroke told once, every replacement once, 0 `VUID-`, 0 error. The revisions were proven with a temporary
  probe, never committed, which paints a dab from inside the observer between its composition and its
  `setMasks()`: one dab is found and the masks composed twice; three dabs in a row use the three compositions the
  forest allows itself, and the next logic cycle finds the last by its revision and writes the ground again. Every
  dab is on the ground at the end (the mask reads 1 where it read 0.8, 0.902 and 0). Linux only (a temporary probe, never committed).
- **The notifications are verified on macOS and on Windows** (2026-12-31, the same two runs as the finer masks,
  through the testbed's forest, which observes its terrain: its runs
  `2026-12-31-apple-m6-terrain-forest-follows-the-brush-validation` and
  `2026-12-31-rtx-3500-ada-terrain-forest-follows-the-brush-validation`): every stroke told once, a stroke which
  changes nothing not told, a replacement told, the same counts as Linux to the unit.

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
- **Memory**: "mask clipmap uploaded (5120 KiB, 20 copies)" in the journal: 5.0 MiB of video memory (7.0 MiB with the
  two fine levels of 2026-12-31, § The finer masks). A terrain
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

| | Unreal Engine 5 | Unity | Ours (2026-12-31) |
|---|---|---|---|
| Painted weights | one weight map per landscape layer, at the resolution of the heights (1 m on a default landscape), streamed by component | alpha maps (4 layers per map), `alphamapResolution` up to 4096 a side for the whole terrain | four masks; since 2026-12-31 as fine as the heights around the camera (1 m within 256 m, 2 m within 512 m in the testbed's terrain, then 4 m): equal to UE5 near the camera, above Unity (4 m at best on 16 km). Before: 4 m everywhere, **coarser than UE5 at its default: below it for fine painting**, equal to a Unity terrain of 16 km (4096 a side) |
| Video memory | grows with the landscape (streamed) | the whole alpha map resident | **7 MiB whatever the size** with two fine levels (5 MiB without): a clipmap; better than both on a large terrain |
| Painting | an editor brush, live: add or remove by a strength at each pass, many brush shapes, undo | an editor brush, live: size, opacity and target strength, brush images, undo; at run time `TerrainData.SetAlphamaps()` over a region the caller computes | a round brush at RUN TIME, live, toward a value (`paintMasks()`, the console): **above both at run time** (neither has a brush call there), **below both as a tool** (one shape, no undo, no brush image, no editor) |
| What a stroke costs | the weight maps of the components it touches, uploaded again | the region given to `SetAlphamaps()`, then the whole map synchronized | the tiles it touches cloned (16 KiB each), the texels it changed uploaded (172 bytes for a dab of 10 m at 4 m): equal or better |
| Kept in memory | the weight maps of the loaded components | the whole alpha map | the tiles which hold something (95 KiB for a terrain never painted, 16 km at 4 m): better on a terrain painted in places |
| Asked by the CPU | the weights, by a readback or the editor data | `TerrainData.GetAlphamaps()` | `masksAt()`, the CPU copy itself (no readback) |
| How many | bounded by the samplers of a component | any number of layers, 4 per map and per pass | **four masks per terrain: below both** (sixteen layers, of which four can be painted) |

Reaching 1 m on 16 km is 256 MiB per mask on the CPU if stored whole, and a clipmap of 80 MiB if `maskCells` itself
were 1. The finer masks of 2026-12-31 (§ The finer masks) reach it otherwise: on the CPU a fine tile exists only
where a stroke passed, and on the GPU each fine level is one more layer of 1 MiB around the camera.

## Known gaps

- **The brush is one tool** (2026-12-31): round, one mask at a time, toward a value. No brush image, no noise at
  its edge, no undo (the application can keep the masks of before: they are a pointer), no stroke through a list of
  points, no flatten or smooth. It paints at the fineness of the masks: at 4 m a dab of 10 m is 16 points, its
  outline is the bilinear read of those and the heights of the textures.
- **A stroke walks every point of its bounding box** (a long diagonal one tests far more points than it changes) and
  copies the tables of tiles (95 KiB for 4096 cells) before it paints. Its time on the processor is not measured.
- **A stroke is drawn at the next frame of the render thread**; a terrain which is not drawn keeps at most 16
  rectangles, then one around all of them.
- **Four masks**: one `RGBA8` image. More is a second image and a second read.
- **The fineness is fixed at load** (`maskCells`, `maskFineLevels`). The fine levels are drawn around the camera
  only: beyond their windows a path painted at 1 m is drawn by its 1-2-1 tent at 4 m and coarser.
- **A fine tile is never dropped**: erasing a path leaves its fine tiles, holding zeros (16 KiB each). The base
  level and the coarser ones still drop a tile erased whole.
- **What is computed over the whole terrain stays at the base level** (`set()`, `setChannel()`): writing it finer
  would create every fine tile (the store of 256 MiB per mask the tiles avoid).
- **A fine level is read point by point for the clipmap** (`texel()`, through the coarser levels where no tile
  exists): § The finer masks gives the time. A window or a strip read as rows would be faster; not done.
- **`masksAt()` reads the finest level**: far from the camera the fragment program reads a coarser, smoother one.
- `masksAt()` is called by `getGroundLevel` since 2026-12-31 (§ The brush); the testbed's forest still reads
  `HeightfieldMasks::sample()` itself, on its own copy of the masks. **What is planted or placed by the masks is
  told of a stroke since 2026-12-31** (§ What the observers are told): the engine tells, the application redoes; the
  engine itself places nothing by the masks.
- **The notifications give the stroke, not the old values**: an observer which needs what was there before keeps
  its own copy of the masks (a pointer: the tiles are shared). The revisions order the changes of ONE terrain; they
  are not saved, and start again at each load.
- **Not seen from 12 km**: the testbed's terrain is not drawn from there (one colour in the picture), so the two
  coarsest mask levels were not compared with the image.
- **In main memory as long as the terrain**: the tiles which hold something (65.8 MiB for the testbed's terrain,
  read from `memoryOccupied()`, not from the process), what `masksAt()` reads. A mask computed over the whole map
  (the drainage) fills most tiles: sparse helps what is painted in places.
- **The brush was run on Linux, macOS and Windows** (RTX 3070 Ti, Apple M6, RTX 3500 Ada; § The brush): not on AMD
  nor on an Intel device, and its time was measured nowhere.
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

- **A tile is known as owned by a flag, not by its reference count** (`Level::own`, one byte per tile slot):
  `std::shared_ptr::use_count()` is read without an order another thread's copy must respect, so "I am the only
  holder" cannot be decided from it while readers copy the pointers. `editableCopy()` clears every flag of the
  copy; a write clones a tile whose flag is clear.
- **`paint()` needs masks whose pyramid is built** (`buildPyramid()`): a stroke on masks without levels leaves the
  coarse levels as they were (the terrain refuses such masks anyway).
- **A fine level without a tile reads the coarser one ROUNDED at every level** (`resolved()`, `betweenCoarser()`):
  the mean of the two or four coarser points around, to the nearest, then the same from that result one level
  finer. An exact bilinear read of the base level through two levels at once gives other numbers by one unit, and
  then creating a tile of the middle level (which stores rounded values) changed what the finest level read over
  it: found by the checks of 2026-12-31 before any picture. The rule: what is read where no tile exists is exactly
  what `ensureTile()` would write there.
- **A stroke creates the fine tiles it touches two points beyond what it paints** (`ensureAround()`): the 1-2-1
  tent which carries a painted point to the coarser level reads its neighbours, and they must be held values, not
  values read through the level being rewritten.
- A stroke does NOT move the generation of the masks: moving it uploads every level again (5 MiB), which is what
  `setMasks()` is for.
- The mask lattice has its point 0 at the CENTRE of the surface in `texel()` (as the heights' clipmap) and at the
  minimum corner in `set()` / `value()` / `setChannel()` (as an image): `texel()` does the shift.
- `updateMaskClipmap()` must stay before `writeUniforms()`: it moves the centres of the mask levels, which the
  uniforms of the frame describe. (Until 2026-12-31 it had to stay before the heights' loop, whose centres it read.)
- The binding exists in the layout of EVERY heightfield set (`getHeightfieldSurfaceDescriptorSetLayout()`): a
  geometry which creates such a set must write binding 3. `CDLODTerrainResource::createSurfaceResources()` is the only
  one today (the detail surface shares the terrain's set; the ocean has a layout of its own).
- A new member of `HeightfieldSurface::Uniforms` moves the `static_assert` on its size and the GLSL block written by
  `declareHeightfieldSurface()`: both, in the same order.
- The count of mask levels is written in THREE places which must agree: `HeightfieldSurface::MaxMaskLevels`,
  `Scenes::RayTableLayout::MaxMaskLevels` (a `static_assert` in `exportRTSurfaceMasks()` ties the two) and the
  `clamp(int(head.z), 1, 12)` of `rtSurfaceMasks()` in `RTLayeredGLSL.hpp` (a `static_assert` there names 14 words).
