## Render List Categories

The Scene dispatches renderable layers into 7 render lists (defined in `Scene.hpp`):

| Index | Constant | Sort Order | Description |
|-------|----------|------------|-------------|
| 0 | `Opaque` | By distance band, then by state (pipeline\|band\|material\|geometry\|place in the band) | Opaque objects, no lighting. Special objects (sprites, InfinityView, depth-disabled) use distance-only fallback |
| 1 | `Translucent` | Back-to-front | Translucent objects (no grab pass), no lighting |
| 2 | `OpaqueLighted` | By distance band, then by state | Opaque objects, with lighting. Same special-object fallback |
| 3 | `TranslucentLighted` | Back-to-front | Translucent objects (no grab pass), with lighting |
| 4 | `Shadows` | Distance | Shadow-casting objects |
| 5 | `TranslucentGB` | Back-to-front | Translucent objects requiring grab pass, no lighting |
| 6 | `TranslucentGBLighted` | Back-to-front | Translucent objects requiring grab pass, with lighting |

**Rendering order**: Opaque → Translucent → TranslucentGB (grab pass capture happens between Translucent and TranslucentGB).

**The background is drawn FIRST, and without depth.** `Scene::registerSceneVisualComponents()` gives
the background visual (`m_sceneVisualComponents[BackgroundVisualIndex]`, index 0)
`setUseInfinityView(true)` + `disableDepthTest(true)` + `disableDepthWrite(true)` (plus shadow
casting and receiving OFF). `populateRenderLists()` walks the scene visual components before the
nodes and the static entities and inserts them at distance `0.0F`; the background takes the
`isSpecial` branch of `insertIntoRenderLists()` (distance-only key, NOT the state-sorted composite),
so its key is `0` in the `Opaque` multimap — head of the list, drained first. The geometry is a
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
2. `renderable->requiresGrabPass(layerIndex)` → TranslucentGB/TranslucentGBLighted
3. Otherwise → Translucent/TranslucentLighted

**Sort keys** (`Scenes/RenderBatch.hpp`). A render list is a `std::multimap< uint64_t, RenderBatch >`, drawn in
ascending key order; equal keys keep their insertion order. Three functions build the key:

| Function | Lists | Key |
|---|---|---|
| `RenderBatch::createStateSorted()` | standard opaques | pipeline \| material \| geometry \| `min(distanceKey(d), 65535)` |
| `RenderBatch::create()` | special opaques, `Shadows`, the ray-tracing opaque lists | `distanceKey(d)`: front to back |
| `RenderBatch::createBackToFront()` | the four translucent lists | `backToFrontKey(d)` = `UINT64_MAX − distanceKey(d)`: back to front |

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

A list keeps insertion order between equal keys (`std::multimap::emplace` inserts at the end of the equal range), and
`distanceKey()` quantizes to the millimetre: two batches within 1 mm of the same distance, two layers of one instance,
every instance of a key collapsed by `min(…, 65535)`, are a TIE drawn in the order they were inserted. That order is the
order of the candidates: `Scene::gatherRenderingCandidates()` walks the octree's sectors and its overflow, which are
`std::unordered_set< std::shared_ptr< AbstractEntity > >` — the standard library's and the heap's order, different between
runs and OS. For two equidistant translucent batches that is a different picture.

**Fix**: `gatherRenderingCandidates()` sorts what it gathered by `AbstractEntity::creationNumber()` (outside the octree
lock), so every gather — the view, each shadow cascade, the TLAS — hands out the scene's own creation order. Since
2026-12-26 the octree gives the nodes only: the static entities come from the draw table (scenes doc 30), and
`drawCandidates()` (`Scene.rendering.cpp`) puts both in that same order, with or without an octree. Owner decision 2026-12-20: "a creationNumber tie-break. Its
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

### Known gaps

- **The standard opaques' order is address-defined by design.** `createStateSorted()` puts the low 16 bits of the
  MATERIAL and GEOMETRY addresses in the key (bits 47–16), to group the draws by state: their order changes between runs
  and OS with the heap, whatever the tie-break, and the creation order only decides inside one equal key. It shows only
  at exact coplanarity (two opaque surfaces at the same depth, where the depth test keeps the first drawn). Owner
  decision 2026-12-20: "document" — the address bits stay, as a performance order.

**Code references:**
- `RenderBatch.hpp` — `distanceKey()`, `backToFrontKey()`, `create()`, `createBackToFront()`, `createStateSorted()`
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
