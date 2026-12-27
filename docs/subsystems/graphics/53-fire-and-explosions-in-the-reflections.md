# The flames and the explosions in the reflections (2026-12-27)

> Lot 5 of the item `fire-and-explosion-volumes`. The flame is doc [49](49-the-volumetric-flame.md), the explosion doc [50](50-the-volumetric-explosion.md),
> its smoke doc [52](52-the-lit-smoke-of-an-explosion.md). The two reflection effects: doc 13-12 § 11 (SSR) and § 15 (RTR).

A window, a wet street, a car body show the fire next to them, in both lighting lanes, even when that fire is behind the camera. Nothing is projected and nothing
is remembered: the volumes are marched along the reflected ray by the code which marches them along the ray of the eye.

## Who does what

| Step | Where |
|---|---|
| The reflection effect traces its rays and keeps how far each one goes: `RTR` in its cone target (channel 1), `SSR` in the `w` of its trace (65000 m for a ray which met nothing) | `IndirectPostProcessEffect::ReflectedRays` |
| It asks the effect which draws the media for what burns along them. `PostProcessStack::syncSlotPairings()` hands that effect over every frame, and only when something burns | `consumesReflectedMedia()`, `setReflectedMediaSource()`, `recordReflectedMedia()` |
| March, at half the resolution: the light, what passes through, the width of the glossy cone where the ray meets a volume | `VolumetricMedia`, `March::Reflected` |
| Blur of the surface in two passes, then its weight (`environmentBRDF()`, `Effects/Shared/EnvironmentBRDFGLSL.hpp`) | `VolumetricMedia`, `m_reflectionFinish` |
| Laid over the reflection, in the combine | `Shared::applyReflectionGLSL()` (`Effects/Shared/ReflectedMediaGLSL.hpp`) |

- **The ray starts behind the mirror**: the eye is mirrored, so that the distance along the ray is the distance the fire is seen from. The step rule and the level of detail
  of the direct march hold as they are. Its steps are twice as long.
- **Out of the view**: the frame block holds the volumes in view, then the 8 nearest ones out of it (`MaxReflectedOnly`). Only the reflected rays read the latter.
- **Roughness**: the image fades from 0.3 to 0.5 (`ReflectedRays::fadeStart`, `fadeEnd`). Above, the specular light of the lamp of the fire already draws the wide glow the image would be.
- **Smoke hides**: it replaces the reflection behind it, then the surface's own reflection of the sky.
- **Setting**: `Core/Graphics/PostProcessing/Combustion/ReflectionsEnabled`, read when the pass joins the chain. True with the high-quality defaults.
- **Nothing burns, nothing is paid**: no pass is recorded. The combine always declares its sampler and reads a flag, so that the first fire compiles nothing.

## ⚠️ Never through the blur of the reflections

The first construction added the light of the fire to the image of the reflections, before their history and their blurs. On the mirror floor it was perfect. On a car it drew a red halo
around the body and a string of blots along its edges (`city`, barrel of 1.2 m, ray-traced lane; the binary of before and the setting off showed neither).

- The gather of the reflections looks at no depth. An ordinary reflection which leaks over an outline is as bright as what stands there: nobody sees it. A fire is thousands of times brighter.
- It divides by the mean of the weights. Where few rays met something, that mean is close to zero, and what was added is multiplied by hundreds.

So the media have a blur of their own: taps are kept when they are on the same plane and turned the same way, and nothing is divided by a confidence. **Sixteen taps alone left blots** on the
doors (a cone fifty texels wide): a second pass of twelve taps, a third as wide, fills the gaps between them. It goes back into the target of the march, no image more is held.

## The defect found on the way: reflections lost at contact

`RTR` rejects a ray which hits the triangle it left: a hit under 5 cm whose normal is the normal of the surface. In the shader the normal of the hit was called `worldNormal`, as the one of the
surface, and hid it: the test compared the normal with itself, and dropped EVERY hit under 5 cm. A black line at the foot of anything standing on a polished floor, since 2026-09-13. Fixed by the name
(`scaledHitNormal`). glslang gives no warning for a local which hides another one: caution points § *Shader/GLSL Pitfalls*.

## Parity

- **Unreal Engine 5**: the volumetric fog is not visible in the Lumen reflections ([forum](https://forums.unrealengine.com/t/volumetric-fog-not-visible-in-lumen-reflections/2637138)). **Unity HDRP**:
  the volumetrics are no part of its ray-traced effects ([manual](https://docs.unity3d.com/Packages/com.unity.render-pipelines.high-definition@17.0/manual/ray-tracing-introduction.html)). Read on 2026-12-27.
- **Here**: the volume itself, in both lanes, out of the view too.

## Known gaps

- The sparks, the clouds and the shadow of the smoke are not in the reflections; the surface of the water does not show the fire.
- Screen-space lane: a ray which met nothing on the screen may have met a wall out of it. Nobody knows, and the fire shows through that wall.
- The lamp of the fire keeps its own highlight in a mirror, at the heart of the image.
- Not tried on AMD.

## Cost

RTX 3070 Ti, 1280 × 720, uncapped, one barrel (`VolumetricMediaEffect/reflected`: the march and its two passes of blur). Run `2026-12-27-rtx-3070-ti-fire-in-the-reflections`.

| View | Cost |
|---|---|
| A mirror floor over the whole view, the explosion in it, 60 to 400 ms | 0.22 to 0.29 ms, the same in both lanes |
| The same floor, the explosion behind the camera | 0.04 to 0.09 ms |
| `city`, a street, barrel of 3 m, ray-traced lane | 0.21 to 0.28 ms |
| Nothing burns | no pass recorded |

The direct image of the same explosion takes 1.5 to 2.2 ms. The same view on an Apple M6 (screen-space lane): 0.12 to 0.32 ms; on an RTX 3500 Ada Laptop (Windows, ray-traced lane): 0.24 to 0.31 ms
(runs `2026-12-27-apple-m6-fire-in-the-reflections`, `2026-12-27-rtx-3500-ada-fire-in-the-reflections`). The picture is the same on the three.
