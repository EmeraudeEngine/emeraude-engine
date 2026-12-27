# The lit smoke of an explosion — the lamps, the fire and the sun through the smoke (2026-12-26)

> Item `fire-and-explosion-volumes`, lot 6. Owner, 2026-12-26: a small grid of light per explosion rather than a ray at each step, then the look on a
> filmed mock-up of a street by night. It lights the smoke and the dust of [`50-the-volumetric-explosion.md`](50-the-volumetric-explosion.md); a
> flame has no smoke and takes none of it.

Before, the smoke and the dust received the sun on the side they face and the sky, and nothing else: black by night under a street lamp.

| Light | Where it is worked out |
|---|---|
| The four strongest lamps on the explosion | at each point of the march, so a lamp a metre away stays sharp; the grid only holds what the smoke hides of each |
| The sun | at each point, shaded by the cascaded shadow map; the grid holds what the smoke hides of it |
| Up to six other lamps, the fire of the explosion, the sky and the ground | in the grid |
| Another explosion or a flame | its companion light is a lamp like the others, as large as its fire. ⚠️ An explosion never takes its OWN companion light: its fire is in its grid already |

## How it works

`Effects::Atmosphere::SmokeLightGrid`, owned by `VolumetricMedia`, three compute passes in front of the march (GPU zone `VolumetricMediaEffect/smoke`), explosions
taken eight by eight (`BatchSize`):

1. **The medium**: the field of the explosion read on 32³ points of its box: its extinction, its glow.
2. **The fire**: 4³ sources, each one the glow of its part of the box, its centre and its spread.
3. **The light**: on 16³ points, a ray through the medium toward each lamp, the sun and each source of the fire, and fourteen directions for the
   surroundings. It writes the tile of the explosion in two textures: `SmokeLight` (rgb = light, a = what is left of the sun) and `SmokeOpenings` (what is left of
   each of the four lamps).

The march reads them with `emSmokeLight()` (`Effects/Shared/SmokeLightGLSL.hpp`), a file shared by the C++ and the shaders.

- **What is left of a light through the smoke** is a sum of three exponentials, not one: `0.65 e^-τ + 0.25 e^-0.35τ + 0.10 e^-0.12τ`. Light which is
  scattered several times goes deeper than a straight ray (M. Wrenninge et al., *Oz: The Great and Volumetric*, SIGGRAPH 2013 talks).
- **`EmSmokeGain` = 2.8**: how much more the smoke sends back than one bounce gives, the same for the sun and the lamps. The mock-up had 1.6; by day the
  smoke then lost up to 58 % of the light the owner had accepted. At 2.8 the top of the smoke and the dust keep 0.95 to 1.23 of it, the heart 0.72 to
  0.75: it now shades itself. At 4.0 the dust passes 1.5 to 1.75.
- **The lamps** are read on the CPU (`gatherLamps()`): the point and spot lights of the `LightSet`, with the state, the beam and the draw distance the objects
  get. Ten per explosion, sorted by what they give at the nearest point of its box.
- ⚠️ A lamp gives its light through a wall, as it does on objects when it casts no shadow.
- ⚠️ The tile of an explosion is its index in the block of the frame, AFTER `gatherCombustion()` has put the volumes of the reduced pass first.
- ⚠️ The glow of the grid is kept relative to the hottest soot: in the exposed unit, a flash seen by night passes what a 16-bit float holds.

## The shadow of the smoke on the ground and on the walls (2026-12-26)

Owner, 2026-12-26: the sun AND the lamps cast it, not the sun alone.

A shadow map per light would be needed to do it the usual way, and a lamp which casts none has none. Here the smoke itself is kept, coarse, and every lit
surface follows its own ray toward the light through it: one texture for every light, and a shadow between two neighbouring explosions for nothing more.

1. **`Effects::Atmosphere::SmokeShadowGrid`**, owned by `VolumetricMedia`: one compute pass (GPU zone `VolumetricMediaEffect/smokeShadow`) writes how much the smoke and
   the dust stop the light, in 1/m, on 32³ cells of the box of each explosion, then on 16³ (the averages). Four explosions share a tile, one per channel; two tiles. A second
   image, never filtered, holds where each box stands, where the light of the explosion stands, and the way back from the main view to the world. The 8 explosions nearest the
   camera (`MaxCasters`), IN VIEW OR NOT: the shadow of an explosion behind the camera falls in front of it. The farthest ones fade as they come to the edge of the quota
   (`NearestVolumes::presence()`): two explosions which change places are both at zero.
2. **`emSmokeShadow()`** (`Effects/Shared/SmokeShadowGLSL.hpp`), one text for the two shaders which light the surfaces: the materials (`LightGenerator`, every kind of
   light) and the deferred lamps (`DeferredLightResolve`). A bit per explosion; the ray against each box; a read for one cell and a half of what it
   crosses, 24 at most, in the coarser cells past two explosions; then the same law as the smoke itself (`EMEN_SMOKE_OPENING_GLSL`).
3. **How the shaders find it**: `smokeShadow` of the view block (`Graphics::SmokeShadow`: the bits, and the bindless 3D slots of the two images). No bit: one test on
   a uniform, nothing else is read.

The order of a frame: `Scene::updateVideoMemory()` gathers the explosions (`Scene::prepareSmokeShadow()`) and tells every view; `Scene::recordSmokeShadow()`
writes the grid at the head of the main command buffer, before the post-process stack changes its effects; then the scene is drawn.

- ⚠️ An explosion never shades the light it gives: what its smoke stops of it is counted in its light curve already. The shader knows it by its place, 5 cm around
  the entity: another lamp put exactly there would go through that smoke.
- ⚠️ **Every light of a pixel looks through every smoke**: the cost is their product, and an explosion is a lamp too. Three bounds hold it: the quota, the coarser cells, and no
  shadow for a light too weak to be seen (`EMEN_SMOKE_SHADOW_LEAST_LIGHT_GLSL`: under 0.002 lux times the pre-exposure, white paper sends back less than a thousandth of the
  white of the screen). The last one weighs the most: the lamp of a dying explosion gives 0.005 cd at 1 s and cost as much as at its brightest.
- ⚠️ Tried and dropped: twelve steps on every ray (a low sun went over a thin jet: 3.4 out of 255 rms against 64 steps, 0.3 now); cells averaged over 4 a side (the shade
  leaked on the wall beside a lamp).
- ⚠️ The gather asks the effect which drew the frame BEFORE: the first frame of an effect has no shadow.
- ⚠️ A view which outlives the image (a texture rendered once) gets no bit: the shadow of an explosion long over would stay in it.

## Cost

Memory of the light in the smoke: 3.5 MiB for the 32 explosions, once, whatever burns: four textures of the `EffectTarget` family (66 images and 102.92 MiB before, 70 and 106.44 after,
`getGPUMemory`, `game-logic`).

Time, Release, 1280 × 720, RTX 3070 Ti, machine at rest, a barrel of 4 m at 15 m (run `2026-12-27-rtx-3070-ti-explosions-at-rest`): the three passes take 0.06 to 0.07 ms; the march
reads two textures and four lamps more per step, and the whole `VolumetricMediaEffect` goes from 0.93–2.04 ms to 1.05–2.01: 0.12 ms more at most.

The shadow on the scene: 0.75 MiB more. Its pass takes 0.01 to 0.03 ms, the rest is paid by the lit surfaces. What it adds to `ScenePass` with barrels side by side, `city` by night,
machines at rest (runs `2026-12-27-rtx-3070-ti-explosions-at-rest`, `2026-12-27-rtx-3500-ada-shadow-of-the-smoke`, `2026-12-27-apple-m6-shadow-of-the-smoke`; ⚠️ `DeferredLights` is a zone INSIDE `ScenePass`: never add the two):

| Explosions | RTX 3070 Ti, 300 ms, in full fire | 1100 ms | RTX 3500 Ada, 300 ms | 1100 ms | Apple M6, 300 ms | 1100 ms |
|---|---|---|---|---|---|---|
| 1 | 0.1 ms | 0.2 ms | 0.1 ms | 0.1 ms | none to be seen | none to be seen |
| 4 | 0.8 ms | 0.1 ms | 0.8 ms | 0.3 ms | 1.6 ms | 0.1 ms |
| 8 | **2.9 ms** | 0.7 ms | **2.7 ms** | 0.6 ms | **6.5 ms** | 0.8 ms |

⚠️ The dear case is the product lamps × smokes: in full fire each explosion is a strong lamp too, and each lit pixel asks each lamp about the smoke of the eight. Without any shadow the
eight already take a frame of 14 ms on the RTX 3070 Ti and 34 on the Apple M6 (doc 50 § Cost).

What the two limits save (the 8 nearest, no shadow for a light too weak to be seen), ⚠️ on a desktop in use, an order of magnitude:

| Explosions | At 1 s, all of them cast, no light left out | At 1 s, as it is | At 250 to 530 ms, as it is: each fire is a strong lamp |
|---|---|---|---|
| 1 | 0.08 ms (finest cells) | 0.07 ms | 0.08 ms |
| 4 | 1.4 ms (finest cells) | 0.53 ms | 0.7 ms |
| 8 | 5.2 ms (finest cells) | 0.57 ms | 2.9 ms |
| 16 | 10.9 ms (coarser cells) | 0.83 ms | 5.5 ms |
| 32 | 27.2 ms (coarser cells) | 0.85 ms | 8.7 ms |

## Verified

Linux, RTX 3070 Ti, 2026-12-26 (run `2026-12-26-rtx-3070-ti-lit-smoke-of-the-explosions`), validation layer loaded, 0 `VUID-`, both lighting lanes: `city` by day and by night, on the road, near a lamp, against a facade; an
explosion which lights the smoke of its neighbour; 33 explosions at once (one over the quota); an explosion in motion until it removes itself; a flame alone
(`game-logic`), unchanged. ASan and UBSan (clang): 40 explosions by night, a change of scene while they burn, 0 report. The 64 sources of the fire against the closed form, outside of the smoke, at 4 to 20 m: 0.7 to 1.3. Apple M6 (screen-space lane): the same look, 0 `VUID-`, 2.0 to 4.3 ms for a barrel at 15 m, 0.05 to 0.13 of them for the three passes (run
`2026-12-26-apple-m6-lit-smoke-of-the-explosions`). RTX 3500 Ada
on Windows (ray-traced lane): the same look, 0 `VUID-`, 1.0 to 2.1 ms (run `2026-12-26-rtx-3500-ada-lit-smoke-of-the-explosions`). Not run on AMD.

The shadow on the scene: Linux, RTX 3070 Ti, 2026-12-27 (run `2026-12-27-rtx-3070-ti-shadow-of-the-smoke`), validation layer loaded, 0 `VUID-`, both lighting lanes: day and
night, a facade, 33 explosions, a wood fire alone, line lights. Against 64 steps on every ray: 0.3 to 0.4 out of 255 rms by day, 0.1 to 0.4 by night. ASan and UBSan: 0 report.
macOS, Apple M6, screen-space lane, the same day (run `2026-12-27-apple-m6-shadow-of-the-smoke`): the same shadow at the same places, 0 `VUID-`. Windows,
RTX 3500 Ada, both lanes, the same day (run `2026-12-27-rtx-3500-ada-shadow-of-the-smoke`): the same, 0 `VUID-`. NOT run on AMD.

⚠️ The shadow is read by every lit shader: the first launch after the update prepares them all again, one after the other (294 pipelines and 26 s on Windows, 334 and 50 s on the
Apple M6), and no volumetric explosion can be drawn meanwhile. The next launches do not pay it (item `logic-stalls-on-runtime-pipeline-compile`).

## Parity (Unreal Engine 5, Unity)

- **Heterogeneous Volumes** (Unreal): the same principle, a lighting cache per volume. Theirs casts the shadow of the volume on the scene when a light asks for it, through a shadow map of its
  own; ours does it for every light with one grid.
- **Six-way lighting** (Unity, VFX Graph): the light of six directions baked in a flipbook. Cheap, right from afar; nothing in it knows a lamp INSIDE the
  smoke, and the fire of the smoke does not light it as it burns.

## ⚠️ The weave of the march, and the nine rays read back (2026-12-26)

- **Symptom**: a regular pattern of dots, 4 to 5 pixels apart, in the dust and on the edges of the smoke. It was there before the grid of light.
- **Mechanism**: the march starts at a place of its own for each reduced pixel (interleaved gradient noise, Jimenez 2014). That noise spreads its values evenly over
  THREE by three pixels. The reduced image was read back between its FOUR rays: the mean of four keeps the pattern.
- **Fix**: `readReducedSheet()` reads nine rays, weighted by the quadratic B-spline. Hardly softer than the four: a variance of 1/4 of a reduced pixel against 1/6.
- **Measured** against a march with 21 times as many steps (`city`, barrel of 4 m, 1280×720, no temporal anti-aliasing), the error of the details under one pixel by night,
  out of 255: 1.09 → 0.72 at 570 ms, 1.08 → 0.79 at 1000 ms, 1.13 → 0.89 at 1600 ms. By day that number does not move (0.64 → 0.66 at 1000 ms) while the dots are
  gone to the eye.
- **Tried and dropped**: sixteen rays (cubic B-spline): 0.66, 0.71, 0.82, a little softer by day, seven more reads per pixel and per image. A march by slices which end exactly
  on the surfaces: 5 to 10 % less error at best, the weave still there. No cost to be seen for the nine (run `2026-12-26-rtx-3070-ti-weave-of-the-march`).

## Known gaps

- What a traced ray sees (indirect light, reflections), the shafts of light, the probes and the textures drawn from another view do not see the shadow of the smoke; neither do
  the flames, the clouds and the smoke of a neighbouring explosion.
- Marched at full resolution (far away, or in the flash), the smoke keeps a weave of one pixel (doc 50 § Known gaps). At a reduced resolution a very faint grid is left in
  the dust nearest the camera, about 8 pixels across (1.6 out of 255 rms of detail against 2.0 before the nine rays, the same on Linux and Windows).
- Past eight explosions at once, the farthest ones cast no shadow on the scene: 2.6 out of 255 rms against all of them, with 16 side by side by night.
- Light scattered several times has no direction left: a lamp behind the smoke does not brighten its rim.
