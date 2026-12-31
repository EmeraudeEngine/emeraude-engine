## Render List Categories

The Scene dispatches renderable layers into 11 render lists (defined in `Scene.hpp`):

| Index | Constant | Sort Order | Description |
|-------|----------|------------|-------------|
| 0 | `Opaque` | By distance band, then by state (pipeline\|band\|material\|geometry\|place in the band) | Opaque objects, no lighting. Special objects (sprites, InfinityView, depth-disabled) use distance-only fallback |
| 1 | `Translucent` | Back-to-front | Translucent objects (no grab pass), no lighting: those seen through the water, all of them without a water |
| 2 | `OpaqueLighted` | By distance band, then by state | Opaque objects, with lighting. Same special-object fallback |
| 3 | `TranslucentLighted` | Back-to-front | The same, with lighting |
| 4 | `TranslucentGB` | Back-to-front | Translucent objects requiring grab pass (the glasses), no lighting |
| 5 | `TranslucentGBLighted` | Back-to-front | The same, with lighting |
| 6 | `Water` | — | The scene's water (`SeaLevelVisualIndex`), whatever its material unless it is opaque, no lighting |
| 7 | `WaterLighted` | — | The scene's water, with lighting |
| 8 | `TranslucentInFront` | Back-to-front | Translucent objects (no grab pass) on the eye's side of the water, no lighting |
| 9 | `TranslucentInFrontLighted` | Back-to-front | The same, with lighting |
| 10 | `Shadows` | Distance | Shadow-casting objects |

The lists of a view are the first `ViewRenderListCount` of them, all but `Shadows`: what a view clears, sorts and counts.

**Rendering order**: Opaque → Translucent → *(copy)* → Water → TranslucentInFront → *(second copy, if there is a water)* →
TranslucentGB. Which side an object is on, and why: graphics doc
[59](../graphics/59-the-water-and-what-stands-before-it.md).

**The background is drawn FIRST, and without depth.** `Scene::registerSceneVisualComponents()` gives
the background visual (`m_sceneVisualComponents[BackgroundVisualIndex]`, index 0)
`setUseInfinityView(true)` + `disableDepthTest(true)` + `disableDepthWrite(true)` (plus shadow
casting and receiving OFF). `populateRenderLists()` walks the scene visual components before the
nodes and the static entities and inserts them at distance `0.0F`; the background takes the
`isSpecial` branch of `insertIntoRenderLists()` (distance-only key, NOT the state-sorted composite),
so its key is `0` in the `Opaque` list — head of the list, drawn first. The geometry is a
512 m cuboid (`Renderable::AbstractBackground::SkySize`) with flipped winding drawn on the
translation-free infinity view: it fills every pixel, and the level geometry drawn afterwards with
depth test + write ON simply overwrites it.

> [!CAUTION]
> **The sky's clip DEPTH is pinned to the far plane, and its geometric size is therefore
> irrelevant. Never "fix" a missing sky by growing the cuboid or by pushing the camera's far
> distance out.** `AbstractVertexStage::synthesizeVertexPositionInScreenSpace()` emits
> `gl_Position.z = gl_Position.w` for every infinity-view program (the standard skybox trick,
> `clipPosition.xyww` in the Khronos glTF Sample Viewer's `skybox.vert`); the projection maps near
> to 0 and far to 1, so `z = w` lands exactly on the far plane and can never be clipped.
>
> **Why this exists (measured Aug 2026).** Disabling the depth TEST does not disable Z CLIPPING.
> Before the pin, the 512 m cuboid put its faces 256 m from the camera and its corners at 443 m, so
> **any scene whose camera far distance fell under that lost its sky ENTIRELY** — silently: no
> error, no warning, no broken-renderable trace, and the environment cubemap still adopted and the
> IBL still baked, so the log looked perfectly healthy. Hit on `Viewers::ModelViewer`, whose far
> distance is derived from the model size (`max(100, radius * 20)`): every asset under ~22 m of
> radius rendered against a **bit-exact (0,0,0)** void, which also made every reflective,
> transmissive and clearcoat material unjudgeable in the viewer.
>
> ⚠️ **Attribution trap, lived twice on the way to this diagnosis.** A black surround is NOT proof
> that the background failed to load: measure the pixels. Bit-exact `(0,0,0)` means "never drawn";
> small non-zero values mean "drawn and crushed by the exposure" — two completely different bugs.
> And the first hypothesis here (far plane vs the 256 m faces) was **falsified** by a model whose
> far distance was 290 m and which still came out black; only a model at far 1547 m brought the sky
> back, because the corners sit at 443 m. A hypothesis that predicts the right answer for the wrong
> reason is worth nothing — vary the ONE parameter and check both outcomes.

That is what lets a loader emit **no geometry at all** where the sky must show through — the `F_SKY1`
sectors of a Doom map are holes on purpose, no stencil and no portal involved. With no background
installed those pixels are opaque black, never garbage. See [`@Scenes/Loaders/AGENTS.md`](../../../src/Scenes/Loaders/AGENTS.md)
→ WADLoader.

**Dispatch logic** in `Scene::insertIntoRenderLists()`:
1. `renderable->isOpaque(layerIndex)` → Opaque/OpaqueLighted
2. the scene's water (`WaterSide::Surface`) → Water/WaterLighted
3. `renderable->requiresGrabPass(layerIndex)` → TranslucentGB/TranslucentGBLighted
4. on the eye's side of the water (`WaterSide::InFront`) → TranslucentInFront/TranslucentInFrontLighted
5. Otherwise → Translucent/TranslucentLighted

**Sort keys** (`Scenes/RenderBatch.hpp`). A render list (`RenderBatch::List`, § The list itself) is drawn in
ascending key order; equal keys keep their insertion order. Three functions build the key:

| Function | Lists | Key |
|---|---|---|
| `RenderBatch::createStateSorted()` | standard opaques | pipeline \| distance band \| material \| geometry \| place in the band (graphics doc 26-17) |
| `RenderBatch::create()` | special opaques, `Shadows`, the ray-tracing opaque lists | `distanceKey(d)`: front to back |
| `RenderBatch::createBackToFront()` | the eight translucent lists | `backToFrontKey(d)` = `UINT64_MAX − distanceKey(d)`: back to front |

`distanceKey()` is `constexpr` and never converts a value out of range: one unit per millimetre
(`DistanceMultiplier`), a distance of zero or below gives 0, and a NaN, an infinity or a distance from `MaxDistance`
(10^15 m) gives `FarthestDistanceKey` (2^63). A translucent with a non-finite distance is therefore drawn first, an
opaque one last. The distance is a `@pre` of the three create functions (finite, not negative), checked in Debug only
(`checkDistance()`, a `TraceError`): it is a per-object, per-frame path. `static_assert`s after the class prove the
order on every compiler that builds the header — verified 2026-12-15 under GCC 14, Apple clang (macOS, Apple M6:
the cascade builds, `particles` draws as on Linux) and MSVC 19.44 `/W4 /WX` (Release and Debug; the NaN is tested by
its bits: MSVC's constant evaluator answers TRUE to an ordered comparison with a NaN — caution points § *MSVC's
constant evaluator answers TRUE to an ordered comparison with a NaN*).

⚠️ **Until 2026-12-15 the translucent lists negated the distance** (`create(list, distance * -1.0F, …)`) and the key
was `static_cast< uint64_t >(distance * 1000)`: converting a negative float to an unsigned integer is undefined
behaviour ([conv.fpint]). x86-64 (GCC, clang) converts through the SIGNED instruction (`cvttss2si`) and got the back
to front order by accident; arm64 (`fcvtzu`, Apple silicon included) saturates to 0, so every translucent key was 0
and the lists came out in octree-walk order. Proof of the mechanism: clang 19 `-O2` code generation for
`arm64-apple-macos14`, `aarch64-linux-gnu` and `x86_64-pc-windows-msvc`, and UBSan `-fsanitize=float-cast-overflow`
on a standalone copy of the key (`-2000 is outside the range of representable values of type 'unsigned long'`). The
wrong order was never captured on screen on macOS; the owner judged the mechanism proven (2026-12-15). Trap:
`docs/caution-points.md` § *Scenes — a render list's sort key*.

### Tie order — equal keys draw in creation order (2026-12-20)

A list keeps insertion order between equal keys (`RenderBatch::List::sort()`; `std::multimap::emplace` until 2026-12-27), and
`distanceKey()` quantizes to the millimetre: two batches within 1 mm of the same distance, two layers of one instance,
every instance of a key collapsed by `min(…, 65535)`, are a TIE drawn in the order they were inserted. That order is the
order of the candidates: `Scene::gatherRenderingCandidates()` (until 2026-12-26) walked the octree's sectors and its overflow, which are
`std::unordered_set< std::shared_ptr< AbstractEntity > >` — the standard library's and the heap's order, different between
runs and OS. For two equidistant translucent batches that is a different picture.

**Fix**: the candidates are handed out by `AbstractEntity::creationNumber()`, the scene's own order, for every list — the view, each
shadow cascade, the TLAS. Since 2026-12-26 they come from the draw table (scenes doc 30): `drawSelection()`
(`Scene.rendering.cpp`) walks its published and its settled rows together in that order. Owner decision 2026-12-20: "a creationNumber tie-break. Its
per-frame cost is measured and reported before adoption."

Two variants were measured (Windows, i7-13850HX 28 threads, RTX 3500 Ada Laptop, NVIDIA 32.0.15.9658, MSVC 19.44
Release, window-less, no validation layer, machine otherwise idle; five alternated launches per variant, per launch the
median of the CPU time of the render-list population over 600-frame windows, a throwaway probe around
`populateRenderLists()` and `populateShadowCastingRenderList()`):

| Demo | No tie-break | (i) sort the candidates | (ii) key `{order, creationNumber}` | Spread between launches |
|---|---|---|---|---|
| `forest` | 420.1 µs | 390.2 µs | 392.9 µs | 256 – 435 µs (one side) |
| `city` | 607.8 µs | 616.7 µs (+1.5 %) | 629.1 µs (+3.5 %) | 584 – 652 µs |

Both are inside the noise, and the frame time does not move (`forest` 21.2 – 21.8 ms, `city` 12.0 – 12.1 ms per frame,
GPU-bound). (i) was taken: the cheaper on `city`, one place, no change to `RenderBatch`, and it also orders the shadow
and ray-tracing gathers. Proof of the order: item `results-that-depend-on-a-tie-order`.

### The list itself — contiguous, sorted once, it owns nothing (2026-12-27)

`RenderBatch::List` was a `std::multimap`: one allocation, one tree insertion and one `shared_ptr` copy per batch, at every frame and for every list.
It is now three arrays which keep their memory from one frame to the next:
- `add(key, batch)` appends; `sort()` orders the keys (`Base::Algorithms::KeyOrder`, emeraude-base source-tree doc 41) and gathers the batches in that
  order; `batches()` gives them, contiguous. `populateRenderLists()` and `populateShadowCastingRenderList()` sort what they filled before they return.
- **Same order as before**: ascending key, then insertion order.
- A `RenderBatch` is 24 bytes: the address of the instance, the address of its coordinates, the layer, the level of detail.
- ⚠️ **It owns nothing.** The instance is alive for the frame because of what it came from:
  - an entity of the draw table: the slot the frame latched, or the settled rows, which only `beginRenderFrame()` changes (doc 30);
  - a scene visual or a particles emitter: `Scene::m_heldInstances`, filled where it is inserted, emptied by the next `beginRenderFrame()`.
  A new source of batches must be held by one of the two. Keep an instance past the frame with `shared_from_this()`.
- `beginRenderFrame()` empties every list: a pass that would read a list nobody filled in this frame finds it empty.
- ⚠️ `batches()` before `sort()` is a fault (an assertion in Debug); so is a pointer to a batch kept after the list changed
  (`MDI::BatchBuilder::m_entries` is rebuilt at every call).

On `balls-of-steel balls=10000,lighting=false`: 400 to 496 images per second, 14.1 to 8.7 million processor cycles of the rendering thread per image (run
`2026-12-27-rtx-3070-ti-compact-render-lists`). On an Apple M6 that thread takes 14 % less per image and the images per second do not move: it is not the limit
there (run `2026-12-27-apple-m6-compact-render-lists`). On Windows (MSVC, i7-13850HX), 214 to 560 images per second with
10 000 moving objects, and no change in `city`, where the graphics card is the limit (run `2026-12-27-rtx-3500-ada-compact-render-lists`). Unreal Engine 5 keeps its mesh draw
commands in arrays as well, but cached from one frame to the next for the static meshes, and culls on the GPU (GPU Scene); Unity 6 does the same with the GPU Resident Drawer. This engine builds and sorts its lists again at every frame: a stated gap (item
`render-lists-rebuilt-every-frame-cpu-cost`).

### The ground and its detail window — sorted apart (2026-12-31)

A scene visual is inserted at a distance of 0 (`Scene::populateRenderLists()`): it is everywhere. A terrain on a
mesh-shading device is TWO of them, its CDLOD ground and its detail window (`GroundDetailVisualIndex`, saphir doc 21):
the same material, the same pipeline bits, the same band. `createStateSorted()` then ordered them by the low 16 bits of
the address of their geometry: the heap chose, at each launch, which was drawn first.

- **What it cost.** There is no depth pre-pass. The ground drawn first is shaded where the relief of the window, nearer,
  then hides it. Scene pass of `terrain` on an RTX 3070 Ti at eye height: 1.08 to 1.13 ms on a mud with the window first,
  1.86 to 1.91 ms with the ground first; 1.28 to 1.32 ms against 1.77 to 1.80 ms on a grass; nothing from 200 m up. One
  launch in two fell on the slow side, with the same picture: the "two regimes" of graphics doc 63 § Cost.
- **Proof.** A probe forced the order both ways and traced the addresses: eight launches of eight follow the order,
  four of four unforced follow the smaller address ([run](../../rundb/2026-12-31-rtx-3070-ti-ground-and-detail-window-draw-order.md)).
- **Fix** (owner, 2026-12-31, "A : sol à sa vraie distance"): the ground is sorted where it starts being drawn.
  `GroundLevelInterface::nearestDrawnDistance(view)` is 0 by default; `Renderable::TerrainResource` answers the
  horizontal distance from the camera to the nearest edge of its detail window
  (`CDLODTerrainResource::detailWindowEdgeDistance()`, the window of the pass's own view). The window stays at 0: a
  band before, always. After it: 1.09 to 1.19 ms on the mud and 1.29 to 1.34 ms on the grass at every launch alone on
  the card; the pictures do not move (0.09 to 0.20 of 255 at nine poses, the noise between two launches).
  **Verified at rest under Windows** (RTX 3500 Ada, MSVC, run `2026-12-31-multi-ground-draw-order-on-windows-and-macos`):
  10 launches of 10 in the low regime at three poses (medians 1.62 / 2.13 / 1.62 ms; the high regime read 1.96 to
  2.02 / 2.40 to 2.46 / 1.97 to 2.05 ms in 6 launches of 15 that morning), 0 `VUID-`, the ground of the pictures
  within the noise. **On macOS** (Apple M6, no detail window): the picture and the cost of before, as expected.
- The level of detail of the ground is still chosen for a distance of 0 (the second distance of
  `insertIntoRenderLists()`); a terrain has one geometry whatever the level.
- ⚠️ A camera on or outside its window (against the border of the grid the window stops following it) gives 0: the two
  are at 0 again and the address decides. Not measured there.
- Unreal Engine 5 draws a depth pre-pass by default and Unity HDRP sorts its opaques front to back by their bounds
  before a depth pre-pass: neither has that draw. Equal on this case; below in general, see the gaps.

### Known gaps

- **Two opaques of one band which hide one another cost by their address order.** The case of the ground and its
  window is fixed above; any two objects of the same pipeline bits within one band (a factor 1.41 in distance) are
  still drawn in the order of their material and geometry addresses, and the one behind is shaded for nothing one
  launch in two. Not measured outside the terrain. What would close it: a depth pre-pass (the reference engines'), or a
  key without addresses (reproducible, still arbitrary). Owner, 2026-12-31: the terrain's case alone for now.
- **The standard opaques' order is address-defined by design.** `createStateSorted()` puts the low 16 bits of the
  MATERIAL and GEOMETRY addresses in the key (bits 47–16), to group the draws by state: their order changes between runs
  and OS with the heap, whatever the tie-break, and the creation order only decides inside one equal key. In the PICTURE it
  shows only at exact coplanarity (two opaque surfaces at the same depth: the test accepts an equal one, the last drawn
  stays); in the COST it shows wherever one hides the other (the gap above). Owner
  decision 2026-12-20: "document" — the address bits stay, as a performance order. With the conventional depth, "the same depth"
  reached metres apart beyond 2 km: one binary gave two pictures of the bench `depth-precision`, by launch
  ([run](../../rundb/2026-12-27-multi-windows-flat-meshes.md)). Since the depth of a view is reversed (graphics doc
  [60](../graphics/60-the-reversed-depth-of-the-views.md), 2026-12-27) it is again the same surface to the millimetre.

**Code references:**
- `RenderBatch.hpp` — `RenderBatch::List`, `distanceKey()`, `backToFrontKey()`, `create()`, `createBackToFront()`, `createStateSorted()`
- `Scene.hpp` — Constants and `m_renderLists` array (7 elements)
- `Scene.rendering.cpp:insertIntoRenderLists()` — 3-way dispatch
- `Scene.rendering.cpp:populateRenderLists()` — Clear and populate all 6 non-shadow lists

**Populate gate exclusions** (`checkRenderableInstanceForRendering()`, Aug 2026): before the
readiness checks, an instance is skipped for a given target when (1) the caller registered it in
the target's manual exclusion list (`RenderTarget::Abstract::excludeFromRendering()`), or (2) —
**automatic, no registration** — its material `samplesTexture()` the Texture/Cubemap target being
populated. Rule 2 is what keeps a probe self-sampling feedback loop structurally impossible: on
Apple Silicon that loop is a GPU fault → `DEVICE_LOST`, not a mere artifact. See engine
`docs/caution-points.md` § "Probe self-sampling" and `docs/reflection-pipeline.md` § 2.3 fix 4.
