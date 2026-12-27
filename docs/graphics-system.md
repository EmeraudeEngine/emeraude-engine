# Graphics System Architecture

**High-level rendering abstraction layer built on Vulkan.**

## 1. Core Concept: Declarative Rendering

Instead of managing Vulkan state manually, users declare **WHAT** to render:

```
Geometry (Shape) + Material (Look) = Renderable (Object)
```

The system automatically manages:
-   Vulkan Pipelines & Shaders (via [Saphir](saphir-shader-system.md))
-   Memory & Synchronization
-   Instancing & Batching

## 2. Instancing Hierarchy

| Component | Role | Data |
|---|---|---|
| **Geometry** | The Mesh | Vertices, Indices, Format. |
| **Material** | The Look | Textures, Parameters (Roughness, Color). |
| **Renderable** | The Definition | Unique `Geo + Mat` combo. Owns the Pipeline. |
| **Instance** | The Usage | Transform, Flags. |
| **Visual** | The Scene Node | Connects `Instance` to Scene Graph. |

> **Details:** [`docs/renderable-instance-system.md`](renderable-instance-system.md)

## 3. Architecture Map

### The Coordinator
The **Renderer** manages the frame lifecycle, queues, and subsystems.
> **Deep Dive:** [`docs/graphics-subsystems.md`](graphics-subsystems.md)
> *Covers: TransferManager, LayoutManager, SharedUBO, VertexFormats.*

### Render Targets
Support for off-screen rendering, shadow maps, and cubemaps.
> **Deep Dive:** [`docs/render-targets.md`](render-targets.md)
> *Covers: RenderTextures, Image Layouts, Multiview.*

### Scene Integration
**Visual Component (`Visual`)**:
-   Connects Scene Nodes to Graphics.
-   **Observer Pattern**: Automatic registration with Renderer when added to scene.
-   **Lifecycle**: Update Transform (Scene) -> Update Instance (Graphics).

### Texture System
-   **Types**: 2D, 3D (Volumetric), Cubemap.
-   **Resources**: Loaded asynchronously via Resource system.
-   **Fail-Safe**: Returns neutral magenta texture if missing.

## 4. Key Workflows

### Creating Objects
```cpp
// 1. Get Resources
auto geo = resources.get<GeometryResource>("cube");
auto mat = resources.get<MaterialResource>("wood");

// 2. Define Object (Pipeline created here)
auto renderable = Renderable::create(geo, mat);

// 3. Place in Scene (Instance created here)
node->newVisual(renderable);
```

### Instancing
Reuse the `renderable` for multiple nodes. The engine automatically batches them into hardware instancing calls if compatible.

## 5. Critical Constraints

1.  **Coordinate System**: **Y-UP**. Never flip Y in shaders or transforms — the ONE Y flip that reconciles the Y-up world with Vulkan's Y-down NDC lives in `Matrix::perspectiveProjection()` / `orthographicProjection()` and nowhere else.
2.  **Resource Loading**: Never in the render loop. Load once, reuse.
3.  **Vulkan Access**: Never call `vk*` functions directly. Use the abstraction.
4.  **Tangent Space**: Normal maps require Geometry with Tangents.

## 6. Performance
-   **Sorting**: Four-category render list dispatch:
    1. **Opaque** (by pipeline, then front to back in bands of distance, two per doubling) — early-Z optimization
    2. **Translucent** (Back-to-Front) — standard blending, no grab pass
    3. **Water**, then the translucents which stand before it — a smoke writes no depth (graphics doc 59)
    4. **TranslucentGB** (Back-to-Front) — requires grab pass (screen-space refraction, etc.)
-   **Culling**: Frustum culling on CPU.
-   **Resize**: Dynamic Viewport/Scissor prevents pipeline recreation.
-   **Opacity logic**: `Material::Interface::isOpaque()` returns `false` when `requiresGrabPass()` is `true`, ensuring automatic correct sorting.
-   **Alpha test is NOT translucency**: a material carrying `MaterialFlagBits::AlphaTestEnabled` (via `BasicResource::enableAlphaTest()`) is a binary **cutout** — the fragment shader discards below a fixed 0.5 cutoff and the material **stays in the Opaque list**, depth write kept, no distance sort, state-sorted batching preserved. `isOpaque()` deliberately ignores that flag: making it return `false` would move the cutout into the translucent list **and** enable colour blending (`Vulkan::GraphicsPipeline::configureColorBlendState()` keys on that predicate). Use alpha test for a coverage mask, `enableBlending()` for a genuine gradient, and a grab pass for refraction. Full contract: [`src/Graphics/AGENTS.md`](../src/Graphics/AGENTS.md) § 5, "Alpha Test — the Binary Cutout Contract".


## Sprites and lighting — `"Lit": true` (Aug 2026)

A sprite is UNLIT by default, and until Aug 2026 the code said that was the contract: *"a sprite
shows a PICTURE: it must never be lit"*. **That reading was wrong about the intent.** The project
owner authored it as a WORKAROUND: in an older engine a sprite could not be lit like an ordinary
mesh, so it was made self-illuminating simply to be visible, and a later comment rationalised the
symptom as a design decision.

The default stays unlit, because it is genuinely right for a sprite whose texel already IS the final
colour — fire, explosions, anything self-luminous. But a sprite standing in a scene as an ACTOR wants
the light of the geometry around it, and now asks for it with `"Lit": true` in its manifest.

Nothing else changes: frame animation, billboard orientation, alpha cutout and geometry are
untouched. The only difference is that `enableUnlit()` and the forced AutoIllumination component are
skipped, so the ordinary light passes apply.

⚠️ When a sprite IS unlit, the AutoIllumination COMPONENT must be created BEFORE `enableUnlit()`: the
unlit path writes `fragmentColor().rgb * emissionMultiplier()` and that multiplier only exists when
the component does. Without it the sprite writes its raw [0,1] colour and reads black under the
photometric exposure.

⚠️ A sprite billboards because of the `Renderable::IsSprite` FLAG, not because of the SpriteResource
class — a `MultiLayerMeshResource` created with that flag faces the camera too. Facing the camera and
being lit were always separable; only the material choice tied them together.

## Animated sprite — ONE quad, the frame in the push constants (2026-12-24)

A sprite's geometry is one quad on 2D texture coordinates (`SpriteResource::prepareGeometry()`: `QuadSprite<anchor at
the bottom><flipped>`, shared by every sprite of that anchor and flip, animated or not). An animated sprite is animated
by its MATERIAL, like any animated mesh: the texture is an array, the frame is the frame index of the matrix push
constants, and the vertex stage builds `vec3(uv, frameIndex)` (saphir topic 05 § *3D primary texture coordinates have
ONE rule*). The flipbook has as many frames as its texture.

⚠️ From `Version 0.7.1` (2025-01-16) to 2026-12-24 an animated sprite baked 120 coincident quad groups, one per frame
slot, the frame in a third texture coordinate, and its draw selected the group. Free for the rasterizer; the ray-traced
lane traced the 120 (`caution-points.md` § *Every sub-geometry of a renderable is TRACED*). Never bake a per-frame copy
of a geometry.

## Sprite billboard — `"Billboard": "Upright"` (2026-09-28)

A sprite faces the camera in one of two ways, declared in its manifest:

- `"Spherical"` (default): the quad turns to face the camera on BOTH axes
  (`CartesianFrame::getSpriteModelMatrix()`, GLSL `getBillBoardModelMatrix()`). Right for a puff, a spark,
  a flare — anything without an "up".
- `"Upright"`: the quad turns around the world vertical ONLY (`getUprightSpriteModelMatrix()`, GLSL
  `getUprightBillBoardModelMatrix()`): its up stays +Y. Right for anything that stands — a flame, a
  pin-up, a tree impostor. An unknown value warns and falls back to spherical.

Why it exists: a spherical `CenterAtBottom` flame TILTS towards a camera looking at it from above or
below, pivoting on its base — close to a torch the flame visibly "walks away" from its cup. Measured on
`citadel`'s torches (owner report, 2026-09-28).

The path: `SpriteResource` reads the key → `Renderable::Abstract::isUprightSprite()` (a member its load sets before the publication) → the generators
(`Saphir::Generator::Abstract`, `ShadowCasting`) raise `IsRenderableUpright` (part of the program cache
key) → `AbstractVertexStage::enableUprightBillBoarding()` for the GPU instanced path; the CPU path
(`RenderableInstance::Abstract::worldModelMatrix()`, used by the instance staging and `Unique`) picks the
matching `CartesianFrame` method. The ray-tracing TLAS was ALREADY cylindrical for every sprite
(`SceneMetaData`), so it is untouched.

## Sprite culling volumes — built when the geometry is LOADED (2026-10-07)

⚠️⚠️ Sprites vanished by whole groups (owner report, `sprite-disappears-at-some-angles`, open since 2026-09-28):
the sprite demo's 100 000 fires all disappeared once the camera turned past a heading, `citadel`'s keep torch had no
flame from any angle. NOT the billboard: measured, with the frustum test removed every fire showed at every heading;
with only the per-entity test (`StaticEntity::isVisibleTo()`) back, they vanished again. The entity's world render box
was INVALID (min +FLT_MAX, max -FLT_MAX), so `isVisibleTo()` fell back to its position POINT: the fires showed only
while the entity's origin was on screen. Two faults stacked:

- `SpriteResource` built its swept volumes in `load()`, right after REQUESTING its geometry — which loads
  asynchronously, so its box was still empty. They are built in `onDependenciesLoaded()` now
  (`computeBillboardVolumes()`).
- A sprite's quad is FLAT (Z = 0): `AACuboid::isValid()` wants a volume on every axis and calls its box invalid. The
  volumes check finite, ordered bounds instead. **Rule:** never gate a flat shape's box on `isValid()`.

The swept sphere is centred on the billboard's PIVOT (the model origin) through the farthest corner: a spherical
sprite anchored at its foot turns around its base, not its middle. And the GLSL `computeYAxis()` (spherical
billboard) now matches `CartesianFrame::computeYAxis()`: its pole guards were two exact equalities and an always-false
`abs(x) < 0.0`, so a camera nearly above or below a spherical sprite produced a NaN frame.

Proof: `sprite` demo from (0, 6, -25), 12 headings: fire pixels 0 at 90°–270° before, 7 000–39 000 at every heading
after; `citadel` keep torch flame present at the item's pose; owner checked live (visible from every angle); 0 VUID.

Not fixed (owner, 2026-10-07, dropped): animated flames still smear while the camera moves. A reactive mask on the
sprite material (TAA ignores its history where the sprite shows) did NOT remove it, nor did switching motion blur off:
it comes from another temporal filter (the ray-tracing lane's denoisers were not tested).
