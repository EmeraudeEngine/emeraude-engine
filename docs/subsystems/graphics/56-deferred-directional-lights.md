# Deferred directional lights — the sun shaded once per pixel, with its shadow (Dec 2026)

`Graphics::DeferredLightResolve` shades the directional lights of the eligible materials from the G-buffer, beside the
lamps ([topic 38](38-deferred-punctual-lights.md)): same render pass, same barriers, same cut of the scene pass. An
opaque batch which had two geometry passes (ambient, then sun) keeps ONE. Owner's go: 2026-12-27.

Unreal Engine 5 and Unity HDRP shade the sun once from the G-buffer too; URP does in its deferred path.

## What goes where

| Part | Code |
|---|---|
| Which lights, their pipelines, their draws | `src/Graphics/DeferredLightResolve.directional.cpp`: `selectDirectionalLights()`, `directionalPipeline()`, `recordDirectionalLights()` |
| The fragment shader, one per kind of shadow map (none, classic, cascades) | `Saphir::LightGenerator::deferredDirectionalFragmentShader()` (`LightGenerator.Deferred.cpp`) |
| What the light meets on its way — clouds, sea and caustics, smoke — written ONCE for the forward pass and the resolve | `LightGenerator.LightPath.cpp` |
| The position, the direction and the footprint of a pixel, from its depth | `Graphics/Effects/Shared/DeferredGeometryGLSL.hpp` |
| Who skips what | `Scenes::SkippedLights`: `deferredPunctual`, `deferredDirectional`, `invisible` |

- The shader reads the light's OWN descriptor set (the one its forward pass binds): same uniform block, same shadow map,
  same cloud map. Nothing is copied, nothing can drift.
- The lobes, the cascade choice and the filter are the same functions the forward pass calls. After the move the
  forward GLSL is the same to the byte but for the G-buffer bit (675 shaders of `city`, 220 of `sponza` compared).
- At most `DeferredLightResolve::MaxDirectionalLights` (8); the others keep their forward passes.
- A light skipped by the opaque batches ALWAYS has its pipeline (`prepareDirectionalPipelines()`): a pipeline that fails
  leaves its light forward, with one error in the log.
- The reactive mask of the caustics is the second attachment of the resolve's pass (blended with MAX).

## Which surfaces

Bit 2 (value 4) of the material-properties R LOW nibble, written by the ambient program (`DeferredLightResolve::DeferredDirectionalLightingBit`); the batch side is
`Material::Interface::deferredDirectionalLightingEligible()`. Both follow the lamps' condition. A light which PROJECTS a colour on a
classic map stays forward.

An instance which refuses the shadows (`RenderableInstance::Abstract::disableShadowReceiving()`) sets bit 3 of the same nibble
(`DeferredLightResolve::RefusedShadowsBit`): the resolve lights it without shadow, and the contact shadows spare it too.

## The imposters (distant trees)

A card stands for a tree: its light needs the relief of the tree and the spread of its normals ([topic 24](24-15e-octahedral-imposters-the-last-rung-of-a-tree.md)). The
G-buffer holds both since the second lot of 2026-12-27, without one more attachment.

- **The relief is in the DEPTH.** Every pass of an imposter in a target with a G-buffer writes `gl_FragDepth` where the drawn leaf is
  (`SceneRendering::writesReliefDepth()`), as Unreal's pixel depth offset does for its octahedral impostors. The resolve then finds the leaf, not the card, with
  the code of every other surface; so does whatever rebuilds a position from the depth.
  - The card is drawn with the depth of the FRONT of its sphere (`AbstractVertexStage::enableImposterFrontDepth()`) and the fragment declares
    `depth_greater` (`FragmentShader::enableFartherDepth()`): what is hidden is still thrown away before it is shaded.
  - ⚠️ The light passes are drawn where their depth is the one the ambient pass left: both write it by the same `precise` operations.
  - The depth of a selection (`ShadowCasting.cpp`, `RenderTargetType::SelectionDepth`) takes the front of the sphere, or the grain of
    the relief would hide parts of the selection behind itself.
- **The agreement of the normals is in the G LOW nibble** (`LightGenerator::packedNormalAgreement()`): 15 = one normal, every plain surface;
  below, 0.04 per step down to 0.4. The nibble held the shadow response, a yes or a no: one bit is enough for it (above).
  The two functions which use the agreement are written once for both paths (`LightGenerator::normalSpreadFunctions()`).
- **Their shadow is looked up without the four steps below**: an imposter already casts its shadow from behind itself
  (`StandardResource::ImposterShadowMargin`). With both margins the resolved woods were 5 % brighter than the
  forward ones of the same launch at 760 m, 3 % without the second, and level with those of the program of before.

## ⚠️ The shadow is looked for four depth steps nearer

The forward pass knows the exact position of its fragment. The resolve rebuilds it from the depth buffer, a conventional
32-bit float with a near plane at 0.1 m: one step is 6 mm at 100 m, 0.6 m at 1 km, about 4 m at 2.5 km. A position rounded behind its
own surface is in its own shadow: the far mountains of `terrain` were covered with dark spots.

`emDeferredNearerDepth()` takes the depth four steps nearer to the viewer, for the shadow lookup ONLY. Toward the viewer is always
away from a surface the viewer sees, so the error has one sign. Pixels more than 20 levels too dark on the far slopes, high sun:
4441 with one step, 717 with two, 161 with four.

- **What it costs**: beyond 1.5 km the shadow of a small object starts to thin. On the far island of `water-world`, the palms keep 77 % of
  their shadow; the near shore keeps 98 %.
- **What it gives**: the forward pass shades these far slopes with their own shadow map in thin stripes. The resolve does not: on the pixels
  it lights more, it is at 1 level (median) of the image without any shadow map, the forward pass at 12.
- **The real cure is a reversed depth** (item `reversed-z-depth`), which Unreal and Unity have: a step at 2.5 km is then under
  a millimetre, and these four steps cost nothing.

## Measured (RTX 3070 Ti, 1280×720, Release, [the run](../../rundb/2026-12-27-rtx-3070-ti-sun-in-the-deferred-resolve.md))

| | sponza | terrain | city | citadel |
|---|---|---|---|---|
| Images per second, forward sun | 51.7 | 51.8 | 71.9 | 94.9 |
| Images per second, resolved | 58.4 | 58.7 | 78.5 | 99.4 |
| `ScenePass` + `DeferredLights`, forward (ms) | 5.13 | 8.63 | 3.32 | 3.59 |
| `ScenePass` + `DeferredLights`, resolved (ms) | 2.97 | 6.39 | 2.22 | 3.28 |

`citadel` gains under 5 % of its images: its shadowed lamps keep their forward passes.

**A tile-based GPU gains more** (Apple M6, same size, [the run](../../rundb/2026-12-27-apple-m6-sun-in-the-deferred-resolve.md)): `sponza` 31.0 → 40.2 images
per second (+30 %), `terrain` 31.0 → 35.2, `city` 38.1 → 44.2, `citadel` 43.4 → 45.5. The scene pass is cut in two in every sunlit scene, a store and a
load of its attachments: that cost is there, not isolated, and stays under what the forward passes took. The memory does not move.

Windows ([the run](../../rundb/2026-12-27-multi-windows-sun-in-the-deferred-resolve.md)): +16 %, +16 %, +11 % and +4 % on an RTX 3500 Ada; an Intel
integrated GPU draws `sponza` in 112 ms instead of 168.

**The imposters, afterwards** ([the run](../../rundb/2026-12-27-rtx-3070-ti-sun-of-the-imposters-in-the-deferred-resolve.md)): on top of the table above, `terrain` goes from
59.7 to 71.3 images per second at its launch pose, from 50.5 to 90.4 over its woods at 460 m, from 61.8 to 134.8 at 760 m (scene pass 11.3 → 2.3 ms at 460 m). Same mean light
within 0.4 %, no more shimmer still or in flight, in both lighting lanes. With every screen-space effect the woods are 1.2 % darker at 460 m: these effects now find
leaves instead of a flat card.
[Windows](../../rundb/2026-12-27-multi-windows-sun-of-the-imposters-in-the-deferred-resolve.md), RTX 3500 Ada: 65.6 → 76.2, 38.0 → 92.8 and 41.4 → 102.0 at the same poses; an Intel integrated GPU draws the same
picture. [macOS](../../rundb/2026-12-27-apple-m6-sun-of-the-imposters-in-the-deferred-resolve.md), Apple M6: 35.2 → 37.8, 36.4 → 42.7 and 47.0 → 58.0.
Over the woods the sun's shadow map is then half of the GPU time, and its recording (`Scene::castShadows()`) what the rendering thread does most.

## The two paths compared

- `Core.RendererService.setDeferredDirectionalLights(0|1)` switches them live; `getDeferredLightStatistics()` counts the lights resolved.
  At launch: `Core/Graphics/DeferredDirectionalLights/Enabled` (default true).
- Showing a lane of the material properties (`Core/Graphics/DebugMaterialPropertiesLane`) turns both resolves off: they would add light over it.
- **Foliage differs by isolated pixels, and the forward pass is the one that is off.** On the ivy of `sponza`, about 6000 pixels of the forward
  sun use a normal which is not the one the visible surface wrote, and 1219 receive the sun twice; the G-buffer read by the resolve disagrees with the
  surface on 47. ⚠️ Why the forward pass draws another normal there is NOT explained (the `discard` before the derivatives was
  suspected and ruled out: the same images to the bit with an explicit `demote`).

## Known gaps

- ⚠️ On macOS an imposter lit by a FORWARD pass loses part of its leaves (item [`imposters-lose-leaves-in-a-forward-light-pass`](../../todo/imposters-lose-leaves-in-a-forward-light-pass.md)):
  the sun when the resolve is off, a shadowed or projected lamp, a picture without a G-buffer.
- The lamps resolved from the G-buffer do not read the agreement of the normals yet: a lamp lights an imposter by its mean normal.
- No demo shows a lit opaque object which refuses the shadows: that path is read in the code, never seen in a picture (`paths` and `beams` draw unlit).
- Not measured: AMD; other sizes than 1280×720.
