# The smoke, the fire and the clouds in the fog (2026-12-27)

> The explosion is doc [50](50-the-volumetric-explosion.md), the flame doc [49](49-the-volumetric-flame.md), the clouds doc 13-12 § 13, the closed-form fog doc 13-12 § 12.
> The order of the slots: doc 13-12 § 33.

A medium writes no depth. Until 2026-12-27 the media were laid on the scene, then the fog read the depth buffer: the smoke took the fog of what stood BEHIND it. A trunk, a sphere, the
horizon were cut in the smoke with sharp edges. It had been accepted for the clouds, far away; it is false for a fire a few metres away.

Owner decision, 2026-12-27: **the fog puts the smoke where it stands** ("La brume place la fumée").

## How

| Step | Where |
|---|---|
| Every frame, the layer of the frame before is taken back, and the effect which draws the media receives the effect which holds the `Fog` slot | `PostProcessStack::syncSlotPairings()`, `setMediaLayer({})`, `setMediaLayerConsumer()` |
| It asks that fog whether it lays media THIS frame | `IndirectPostProcessEffect::laysMedia()`, asked by `VolumetricMedia::prepareFrame()` |
| Yes: the media are written APART, in the images the pass already has. The light and, in the alpha, how far they stand; what goes through them, in the transmittance target. The chain colour goes on without them | `mediaOutput()` in `VolumetricMedia.cpp`, `MediaLayer` |
| The light shafts, added after the temporal resolve, are attenuated by what the fog and the media it laid let through (doc 13-12 § 35); their mask reads the transmittance of the media as before | `VolumetricLight` |
| The fog lays them: the air in front, the media, the air behind | `emLayMedia()` (`Effects/Shared/MediaLayerGLSL.hpp`), in `VolumetricScattering` and `AtmosphericFog` |
| No (no fog, a slot switched off, a scene without sun): the media are laid on the scene at once, as before | `VolumetricMedia::execute()` |

`out = Tm · behind + (1 − Tm) · airLight(0..z) + airTransmittance(z) · L`, where `behind` is the scene through the air of its whole ray, `Tm` what goes through the media, `L` their light and
`z` where they stand.

- **`z` is one distance per pixel**: the mean of the steps of the march, each one weighted by what it takes from the ray. A flame which hides nothing keeps the distance of its sheet. A pixel with
  sparks alone takes the distance of the nearest burst.
- **`VolumetricScattering`** marches the air in two parts, 0 to `z` then `z` to the surface. The first part takes a quarter of the steps, the second all of them: a pixel without media does
  exactly the march it did. ⚠️ Reading the air at `z` INSIDE one march does not work: with the sky behind, its first step is longer than the way to a near smoke.
- **`AtmosphericFog`** computes its closed form twice. The sky it does not fog (`skyFogEnabled` false) stays without fog, the smoke in front of it does not.
- **Immunity to the fog** (the medium response of a material) concerns the surface: the smoke in front of it is fogged.
- **No image more**: the two targets existed. Their meaning changes with `emFrame.layer.x`.
- ⚠️ **`laysMedia()` is a promise.** Once it is given, nobody else lays the media. It repeats the conditions under which the `execute()` of the fog draws: change them together.
  A new occupant of the `Fog` slot answers `laysMedia()` too, or the media take its fog at the wrong distance again.

## Trying it

`light-and-shadow-debug` is the only demo with the `Fog` slot. `BlastVolume.detonate(A, 0, 1.6, 1.5, barrel, 1.2, 0, 7)`, `BlastVolume.hold(A, A, 200)`; its option `cloud=true` puts a cloud behind
the trunk. `PostProcess.select(Fog, AtmosphericFogEffect)` for the closed form, `PostProcess.disable(Fog)` for the reference.

## Proof

Run `2026-12-27-rtx-3070-ti-smoke-in-the-fog`. The step of brightness at the outline of the trunk, inside the smoke, in levels of 255:

| | Without fog | Marched fog, before | after | Closed form, before | after |
|---|---|---|---|---|---|
| 200 ms, the ground behind | 1.4 | 24.0 | 1.1 | 51.7 | 1.8 |
| 900 ms, the ground behind | 1.3 | 16.6 | 1.1 | 67.9 | 6.0 |
| 200 ms, the sky behind | 20.2 | 45.6 | 20.0 | 5.2 | 15.9 |

The same on Windows (RTX 3500 Ada, both lanes: 1.1 marched, 1.8 closed form) and on macOS (Apple M6: 1.2 and 1.9), runs `2026-12-27-rtx-3500-ada-smoke-in-the-fog` and `2026-12-27-apple-m6-smoke-in-the-fog`.

Where the sky is behind, the smoke is thin and the trunk is really seen through it: the picture without fog has the same step.

## Cost

RTX 3070 Ti, 1280 × 720, uncapped, a barrel of 1.2 m held at 200 ms, before and after:

| Pass | Empty scene | 8 m away | 1.7 m away, the smoke over most of the picture |
|---|---|---|---|
| `VolumetricScatteringEffect` | 0.31 → 0.31 ms | 0.31 → 0.33 ms | 0.31 → 0.35 ms |
| `AtmosphericFogEffect` | not read | not read | 0.03 → 0.04 ms |

The pass of the media costs the same. No image more: 0 MB. RTX 3500 Ada: 0.32 → 0.35 ms at 1.7 m. Apple M6: 1.04 ms there against 0.84 on the empty scene, no figure of before.

## Parity

- **Unreal Engine 5**: its [volumetric fog](https://dev.epicgames.com/documentation/en-us/unreal-engine/volumetric-fog-in-unreal-engine) is a 3D grid in the frustum of the camera; what is transparent reads it at its own depth.
- **Unity HDRP**: its [clouds](https://docs.unity3d.com/Packages/com.unity.render-pipelines.high-definition@17.0/manual/understand-clouds.html) receive the fog; the page does not say how.
- **Here**: right for one medium per pixel, as a grid would be. Below a grid where two media at very different distances share a pixel (Known gaps).

## Known gaps

- One distance per pixel: where a near fire and a far cloud overlap, both take the fog of a distance between them. The sprites have a 3D grid since 2026-12-27, each at its own distance (doc [58](58-the-air-in-front-of-the-sprites.md)); the march of the media does not read it yet.
- A spark in front of thin smoke takes the distance of that smoke, and the light of the air in front of a spark is not hidden by it: a spark is far brighter.
- The haze of the PHYSICAL sky (`AerialPerspective`) runs before the media and does not reach them: item `dynamic-sky-aerial-perspective`, lot 4b.
- The marched fog does not see the shadow a smoke or a cloud casts in the air.
- Not tried on AMD.
