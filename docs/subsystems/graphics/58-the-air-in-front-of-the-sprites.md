# The air in front of the sprites: a smoke of particles in the fog (2026-12-27)

> The blended sprites and the lighting: doc [57](57-blended-sprites-and-the-lighting.md). The volumetric media in the fog: doc [54](54-the-media-in-the-fog.md). The haze of the physical sky: doc 42.
> The human's plan: `docs/schemas/frame-path.html`, stage "Air before the sprites".

A blended sprite writes no depth. The passes which lay the air of the scene at the end of the frame read the depth: they laid on a smoke the fog of what stands BEHIND it. The outline of every wall
and every trunk was cut in the smoke, and a smoke before the sky took the fog of the horizon.

Owner decision, 2026-12-27: **each particle takes the fog at its own distance**, the haze of the sky included.

## How

Two things are needed: the sprite must know the air in front of it, and the passes of the end must leave it alone.

| Step | Where |
|---|---|
| The scene decides whether the frame needs a grid, how far it goes, and gives its bindless 3D slot to the main view (`airGrid`, byte 176 of the 2D view block) | `Scene::prepareAirGrid()`, `PostProcessStack::airReach()` |
| Before the scene pass, a compute pass writes the grid: 160 × 90 columns over the screen, 64 depths, `RGBA16F`. A texel holds the light the air sends from the eye to its depth, and the share it lets through | `Renderer::recordAirGrid()`, `Graphics::AirGrid` |
| What the air is, each effect says it itself: density, colour, shadow map for the fog; the volumes of the sky for the haze | `IndirectPostProcessEffect::describeAir()`, `AirDescription` |
| Each sprite reads the grid at its own distance when it is drawn: `colour × T + L`. One which adds its light (a flame, a spark, the light pass of a lit smoke) only loses some: `colour × T` | `SceneRendering::generateSpriteAir()`, `emAirBefore()` (`Effects/Shared/AirGridGLSL.hpp`) |
| The light of the sprites is also written apart, blended exactly as in the picture: attachment 6 of the scene target | `SceneRendering::SpriteLightRole`, `SceneRenderTarget::spriteLightImage()` |
| At the end, the haze and the fog lay the air of the surface on the surface alone | `emLayAir()`, in `VolumetricScattering`, `AtmosphericFog`, `AerialPerspective` |

A pixel holds `C = P + S`: `P` the light of the sprites, `S` the surface as they let it through; `a` is what they cover (the green of the reactive mask, doc 57). The picture wanted is `P + S · T + (1 − a) · L`, which the pass writes with
what it has:

`C · T + P · (1 − T) + (1 − a) · L`

No division, no subtraction: exact whatever the number of particles. Two passes in a row (the haze, then the fog) give what one pass which lays both would.

- **The slices** stand at `reach × ((k + 0.5) / 64)²`: close to one another near the eye. The reach is the far plane, or six times the length over which the fog stops two thirds of the light.
- **The two fogs fill the same grid**, each with its own formula: the march with the shadow map (`VolumetricScattering`), the closed form (`AtmosphericFog`). A sprite knows one way to read. The surfaces keep the march per pixel, sharper.
- **What stands before a smoke hides it there too**: a blended surface (a pane) drawn over the sprites clears `P` and `a` by its opacity; one which shows the picture through itself (a glass, `requiresGrabPass()`) clears them whole.
- **The material's answer to the fog** (`fogResponse`) weighs the air of a lit sprite, as it does for a surface.
- **A scene with neither fog nor haze in its stack** has neither the grid nor the attachment. With them but no sprite in view, the grid is not written. With them switched off, the attachment is still written, without any air: the screen-space reflections
  read it (doc [13-12 § 11](13-12-post-processing-effects/11-ssr.md)), the passes which lay the air do not.

## ⚠️ Traps

- **`requiresSpriteLight()` is a promise**, asked before the target is created: an effect which lays air over the picture says it, tells its air in `describeAir()` and calls `emLayAir()`. One without the three brings the cut back.
- **Whoever is told a slot reads the grid**: on such a frame it must be written, even with a clear air (`AirGrid::record()` has a pipeline for that).
- **The attachment is `RGBA16F`, not `B10G11R11`** (half the memory). Computed on 2026-12-27, no picture taken: under 150 particles of 1 % each, the five bits of blue stop rising at 73 % of the light, the six of the green at 95 %: a
  smoke turns yellow in the fog. Up to 60 particles, both are right on average, with 1.4 % and 2.7 % of noise.
- The shadow maps are read by a compute shader: their render pass and the wait of the frame's submission name that stage too.
- Its six pipelines are built on the thread pool. Until they are there, a smoke takes the fog of what stands behind it, as before. With an empty cache of shaders, that ended between 5.5 and 7.7 seconds after the load on the RTX 3070 Ti, between 18.9 and 19.6 on the Apple M6.

## Proof

Run `2026-12-27-rtx-3070-ti-smoke-of-sprites-in-the-fog`: twelve demos with the validation layer loaded, both lanes, 0 `VUID-`.

**The fog.** `light-and-shadow-debug particles=smoke`, the pose of the start, the mean of 12 pictures: the step of brightness inside the smoke, the largest of the three channels, in levels of 255.

| | Without fog | Marched fog, before | after | Closed form, before | after |
|---|---|---|---|---|---|
| At the horizon | 1.8 | 117.2 | 4.1 | 36.1 | 0.3 |
| At the side of the box, the sky behind | 2.7 | 117.3 | 1.2 | 4.8 | 1.8 |
| At the side of the box, the ground behind | 6.1 | 14.7 | 5.1 | 3.7 | 5.2 |

macOS (Apple M6), run `2026-12-27-apple-m6-smoke-of-sprites-in-the-fog`: five demos with the layer, 0 `VUID-`; the step at the side of the box goes from 133.2 to 5.3, its value without fog. Windows (RTX 3500 Ada), run
`2026-12-27-rtx-3500-ada-smoke-of-sprites-in-the-fog`: six launches with the layer, 0 `VUID-`; from 126.8 to 8.8, 5.1 without fog.

**The haze.** `sky-lab targets=true`, a smoke stood for the test beside the white and the black cube at 3, 6 and 9 km. By day the smoke loses and takes the light its cubes do within 1.3 %, for the mean transmittance of the three channels. Channel by channel
(see the gaps), its red is 4, 7 and 10 % under and its blue 4, 7 and 12 % over. Against the light, within 5 %, the measure less sure (the bright sky spreads over the small cubes).

**The panes.** A tinted pane and a glass stood before the smoke for the test: no cut in them either.

## Cost

RTX 3070 Ti, 1280 × 720, at rest, run `2026-12-27-rtx-3070-ti-cost-of-the-air-grid`: + 0.08 ms on the frame with the smoke of the test, 0.057 of it the grid; with fog and no sprite, nothing outside the noise. In memory, with fog or haze alone:
8 bytes a pixel for the light of the sprites (15.8 MiB at 1920 × 1080), 7.0 MiB for the grid.
Apple M6, same size, at rest: + 0.2 ms on a frame of 22 ms with the smoke, inside the spread of one launch; nothing outside the noise without one. ⚠️ There the `AirGrid` zone reads 1.7 ms while `ScenePass` loses as
much: read the frame, not the zone. RTX 3500 Ada: + 0.04 ms with the smoke.

To see it: `light-and-shadow-debug particles=smoke`, then `PostProcess.disable(Fog)` or `PostProcess.select(Fog, AtmosphericFogEffect)`.

## Parity

- **Unreal Engine 5**: a translucent object reads the [volumetric fog](https://dev.epicgames.com/documentation/en-us/unreal-engine/volumetric-fog-in-unreal-engine) in a 3D grid at its own depth, and the haze of the sky in another 3D table
  ([Hillaire 2020](https://diglib.eg.org/handle/10.1111/cgf14050)). Its cells: 16 pixels wide and 64 deep by default, 8 pixels and 128 in one of its quality levels
  (`r.VolumetricFog.GridPixelSize`, `GridSizeZ`, read in third-party lists of its settings), so 120 × 68 × 64 to 240 × 135 × 128 at 1920 × 1080.
- **Unity HDRP** has a volumetric buffer of the same kind.
- **Here**: the same technique, one grid for the fog and the haze, 160 × 90 × 64 cells at any size: between those two at 1920 × 1080, the first at 2560 × 1440, coarser on a larger screen. The surfaces do better, marched per pixel.

## Known gaps

- **The volumetric media do not read the grid**: they keep one distance per pixel (doc 54).
- **A smoke seen through a glass takes the fog at the glass**: it is in the picture the glass took.
- **One transmittance for the three channels**: a smoke several kilometres away does not turn as yellow as a wall beside it (up to 12 % of its blue at 9 km). A second grid would give it.
- The size of the grid is fixed: no setting makes it finer for a large screen.
- No temporal accumulation of the grid: one sample of the shadow map per cell. A thin shadow in the fog is coarser on a smoke than on the wall behind it.
- Not run on AMD.
