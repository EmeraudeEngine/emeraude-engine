# The volumetric explosion — a fireball, its smoke and its dust, and the light they get (2026-12-25)

> Lot 4 of the item `fire-and-explosion-volumes`. A petrol fireball and its dark smoke by default. It stands on the flame:
> [`49-the-volumetric-flame.md`](49-the-volumetric-flame.md) holds the march, the reduced pass and the lumens; this file holds what an
> explosion adds. Its sparks: [`51-the-sparks-of-an-explosion.md`](51-the-sparks-of-an-explosion.md). The light its smoke receives:
> [`52-the-lit-smoke-of-an-explosion.md`](52-the-lit-smoke-of-an-explosion.md). Its image in the reflections:
> [`53-fire-and-explosions-in-the-reflections.md`](53-fire-and-explosions-in-the-reflections.md). Its light version, for the ones which are small on
> screen or too many: [`55-the-films-of-the-explosions.md`](55-the-films-of-the-explosions.md).

An explosion is a closed form of its AGE: nothing is simulated, nothing is remembered. It is drawn at the age of the frame, at any
frame rate, can be held, replayed, or started again with another shape. It costs a component and one entry of a block.

| Piece | Where | What it holds |
|---|---|---|
| The component | `Scenes::Component::BlastVolume`, over `AbstractCombustionVolume` | the look, the emission, the ramp, the companion light, its age; it removes itself once over |
| The field | `Graphics::BlastField` (C++) and `emBlastField()` (`Effects/Shared/BlastFieldGLSL.hpp`) | ⚠️ twins: the same formulas and constants, one never changes without the other |
| The file | `Scenes::BlastPresetResource`, data store `BlastPresets` | a named explosion, edited without a build |
| The march | `Effects::Atmosphere::VolumetricMedia` | the one of the flames: both share a quota of 32 and add up where they overlap |
| Placing one | `BlastVolume::build(entity, name, preset, firing)`, `Toolkit::generateBlast(name, preset, firing)` | the volume and its point light |
| Getting ready | `Scene::expectCombustion()`, or `Scene::expectBlast(preset)`, which has its film taken too (doc [55](55-the-films-of-the-explosions.md)) | the shaders are built on the thread pool while the scene loads. ⚠️ In a scene which announced nothing, they are asked for by the first `detonate`: no frame freezes, but the explosion is not drawn until they are there (§ *The first explosion*) |
| Console, MCP | `BlastVolume.*` (`detonate`, `getState`, `setLook`, `hold`, `repeat`…) | live |

## What can be changed

Every quantity is a ratio or a colour, so a scale never changes the look. `BlastVolume::Look` and `Emission` give the ranges.

| Wish | Values |
|---|---|
| Size | `radius`, metres. ⚠️ The TIME follows it: `naturalTime()` = √(radius / 4 m), so a missile is slower than a grenade. The power follows the surface (`Preset::resizedTo()`): the luminance stays |
| Violence | `violence`: how fast the ball bursts |
| Jets | `jetCount`, `jetLength` (0 = a round ball) |
| Fire | `fireDuration`, `luminousPower`, `contrast`, the two temperatures, or an artist's ramp |
| First instant | `flash`: how much brighter than the fire |
| Smoke | `smokeAmount`, `smokeDuration`, `smokeColor`, `mushroom` |
| Dust | `dust`, `dustColor` |
| Surface or air | `groundContact`: 1 throws the jets off the surface, adds a foot of smoke and the ring of dust; 0 is a whole ball. The surface itself is FOUND, not set (below) |
| Sparks and embers | `sparks`, `embers`: how many, over the usual number (doc 51). ⚠️ With embers it lasts longer than its smoke |
| Another shape | `Firing::seed` |

**A named file.** Every key is optional, an absent one keeps the petrol barrel's. A wrong type, a value out of range or an unknown key
refuses the whole file: a typing error is never a silent default. To keep what was tuned live, save the `preset` that
`BlastVolume.getState` answers. The resource measures its light on the loader's thread, against a surface and in the air
(`Preset::lightCurve`, `airLightCurve`): an explosion built from it costs nothing more.

**Tuning live**: `detonate(name, x, y, z, preset, radius, repeatMS, seed)` with a repetition, then `setLook` / `setEmission`; `hold(entity,
component, ageMS)` stops it at an age, to compare two pictures. ⚠️ The first `detonate` with a preset nobody used yet is refused while
the file loads: call it again.

## The surface it bursts against

Owner, 2026-12-26: *"ben faudrait que ça détecte automatiquement la surface sur laquelle l'explosion se déclenche"*. A missile fired at a facade
burst as on a ground: its jets upward, its dust flat in the air, its fire through the wall.

**Nobody names the surface.** The entity stands where the charge goes off, and `BlastVolume::build()` looks for the nearest wide surface within one
radius among what does not move (`Scene::surfaceNear()`, scenes doc 27): the ground, a wall, a slope, a ceiling. It then moves the entity off it, by
`BlastField::CentreHeight` radii: the ball is there once it has burst, and its light is never in the wall. Nothing near enough: a whole ball, in the
air. A caller that knows better gives `Firing::contact`. `BlastVolume.getState` shows the surface kept.

| | Follows the surface | Stays upright |
|---|---|---|
| The jets, the push of the burst, the ring of dust, the side pressed flat | ✔ | |
| The rise of the hot ball, its rolling, its billows | | ✔: gravity does not turn |
| The foot of smoke | it joins the point of the burst to the ball, wherever the ball has gone | |

- Under a ceiling, the ball rises no farther than the ceiling lets it (`climbOf()`): on a slope hanging over, it slides along.
- **What is behind is not drawn**: nothing past `Shape::depth` behind the surface, 0.02 radius for an entity (a wall, a floor of a building), 0.5
  for the ground, whose hollows fill. The march jumps over what is behind.
- The formulas are the ones of the flat ground with the normal in place of the vertical: on a flat ground, the same pictures to the noise (13
  pictures against the published version: 0.6 to 1.0 of 255 on average, no pixel off by more than 24).
- Proven on Linux (2026-12-26, RTX 3070 Ti), 0 `VUID-` with the layer loaded: a facade and a ceiling on both lighting lanes (`city`,
  `global-illumination`), a tower at every height and its roof (`basic-scenery`). Without the layer: a road, the foot of a building, the
  steepest slope of `terrain` (33°), a missile shot by the player. 60 explosions against walls, ground and nothing, then a change of
  scene while one burns, under ASan and UBSan: no report. macOS (Apple M6, screen-space lane) and Windows (RTX 3500 Ada, ray-traced lane), same
  day: ten surfaces of ten, 0 `VUID-`, the same pictures (runs `2026-12-26-apple-m6-explosion-follows-its-surface`,
  `2026-12-26-rtx-3500-ada-explosion-follows-its-surface`). NOT run: AMD.

## Light

- **Lumens first.** `luminousPower` is the fire at its brightest, the flash of the first instant NOT counted.
- **The light curve** (`BlastField::LightCurve`): the field integrated on 20 × 20 × 20 points at 16 ages, about 25 ms, once per preset. It
  depends neither on the size nor on the seed. The companion light reads it, so the scene is lit by what the picture shows.
- ⚠️ `setLook()` measures it again: to tune, never during a fight. That is why a preset has two curves ready. The one against a surface is
  measured on a flat ground and serves for every surface: against a wall the same picture gives 4 to 9 % less light, under a ceiling 18 %, and
  the curve in time moves by 5 % at most.
- **What the smoke and the dust receive**: the sun, the lamps, their own fire, the other explosions, the sky and the ground, each one dimmed by
  the smoke on its way: doc 52.
- The default tints are choices, measured in daylight: smoke at 0.20, dust at 0.60 / 0.52 / 0.42. A darker smoke (0.10) turned to a black
  hole, a lighter one (0.30) veiled the fire.
- The light kept per pixel stops at 60 000 in the exposed unit: a flash seen with an exposure made for the night passes what a 16-bit
  float holds.

## Two explosions which overlap

⚠️ **They are ONE medium** (2026-12-26). One march over all of them gives it for nothing; but the reduced pass (doc 49) marches the large ones apart
from the small ones, and the two results were laid one over the other, the nearest mean distance first. Where a barrel burned inside the
dust of a missile, that order turned round from one pixel to the next: a hard outline, black pieces of smoke cut out like paper. Seen first on
macOS and Windows, and just as present on Linux. Now what touches a reduced volume JOINS the reduced pass (`gatherCombustion()`, `boxesMayOverlap()`),
at the finest reduction of the group, 2 at least. What stays apart shares no stretch of any ray with it, so the order of the two sheets is right.

| Against one march of every pixel (pixels off by more than 24 of 255) | Before | Joined | Before, ms | Joined, ms |
|---|---|---|---|---|
| The three presets side by side, 450 ms | 1 620 | 72 | 2.6 | 1.8 to 2.6 |
| The same, 1000 ms | 6 278 | 29 | 3.1 | 2.5 |
| Four of them one inside the other, 200 ms | 7 087 | 51 | 6.0 | 3.7 |
| The same, 700 ms | 3 266 | 0 | 7.7 | 6.2 to 6.8 |

Tried and refused: the light turned gradually from one order to the other (wrong in the flash: 38 502 pixels off with the widest turn); each pixel of
the overlap marching its own ray (exact, 11 to 21 ms: seen from inside, the small ones cover the screen too).

**The ring of dust ends in the air, not on a wall.** Its density is thinned toward its edge (`EmBlastDustEdge`), and the bound above it is the one
its noise can reach, 2.53 widths: at 2.2 the highest tongues were cut flat, a straight horizontal line across the smoke behind.

## Several explosions at once

**Together they march no more pixels, each one its own ray, than ONE of them may** (owner's decision, 2026-12-28; `shareEveryPixel()` in `VolumetricMedia.cpp`). The dearest frame of five barrels was the one at 200 ms, where each is still small on
screen: every ball stood under the size where the reduced pass begins (doc [49](49-the-volumetric-flame.md)), so four of them marched every pixel, one through the other. An Apple M6 took 21.2 ms for that frame.

- What an explosion stands (2 = one pixel out of two both ways) is proportional to its width on screen. The squares are added, as their pixels add up; from 4 on, the size at which one alone is reduced, all of them join the reduced pass. No number to tune
  and no setting; at a higher resolution the sum is reached sooner, as the cost is.
- One explosion alone is not concerned, nor a film (it is not marched), nor a flame.
- ⚠️ Not where a nearer explosion already stands three or more: the reduction of the pass is the one of its weakest volume, the small ones would hold the near one down to two and cost more than they save.
- Refused: a default of 2 volumes on macOS (15.6 ms for the same frame, the others drawn by their film). Not needed since: four hold the frame there.
- The picture (four barrels, all of them volumes, exposure pinned, 0 to 255): 0.25 of mean difference at most, against 0.12 between two launches of one program; 191 pixels off by more than 24 at 100 ms, none from 200 ms on. One barrel: the same picture
  as before. ⚠️ Compare with as many explosions as there are volumes: past that number the one drawn by its film changes from a launch to the next.

Unreal's Niagara has a [budget of its own](https://dev.epicgames.com/documentation/unreal-engine/performance-budgeting-using-effect-types-in-niagara-for-unreal-engine): as it is used up, the farthest systems are culled and the number of instances goes down. Unity
HDRP draws the transparent materials which ask for it [in a low-resolution pass](https://docs.unity3d.com/Packages/com.unity.render-pipelines.high-definition@16.0/api/UnityEngine.Rendering.HighDefinition.HDMaterial.RenderingPass.html), chosen by the
material. Here nothing is removed, and the frame chooses.

Five barrels at 200 ms, RTX 3070 Ti, 1280 × 720: the pass from 6.0 to 2.1 ms, the frame from 8.9 to 4.9 ms; nothing changes from 450 ms on, where they were reduced already (run `2026-12-28-rtx-3070-ti-explosions-reduced-together`). On the
Apple M6 the pass goes from 12.6 to 4.4 ms and the frame from 21.2 to 13.9 ms: 60 images a second are held at every age, the dearest one is now 1000 ms (15.0 ms, run `2026-12-28-apple-m6-explosions-reduced-together`).

## Under the temporal anti-aliasing

An explosion lights the whole ground, then dies in a tenth of a second. The history of the ground still held that light when the dust,
which forgets at once, already showed the present: the dust was cut out of the ground by a dark outline. Two changes, each needed:

1. **What only veils asks in step with its opacity** (`flameResponse()`); what glows still asks for everything at once.
2. **The large-change test is more sensitive while a flame or an explosion is in the frame** (owner decision 2026-12-26): `TAA::MediaLargeChangeShare`, 0.3 of
   `TemporalAA/LargeChangeThreshold`. A scene with neither is unchanged, to the instruction.

The light of the ground, over the same film without the anti-aliasing (barrel, radius 4 m, at 15 m, ray-traced lane, 60 images/s; 1.00
is no lag at all):

| After the burst | 90 ms | 120 | 160 | 200 | 250 | 300 | 350 | 400 |
|---|---|---|---|---|---|---|---|---|
| The common threshold | 1.14 | 1.31 | 1.36 | 1.36 | 1.36 | 1.31 | 1.23 | 1.12 |
| **Its share (kept)** | 1.07 | 1.10 | 1.09 | 1.05 | 1.05 | 1.06 | 1.07 | 1.08 |

Tried and REMOVED: a light which fades fast counted as a chain of discontinuities (doc 13-12 § 43). The same table to 0.03, at 60 and at 144
images/s; and a wood fire, which flickers, marked every frame for good.

⚠️ Always look at an explosion with the anti-aliasing ON and in motion: held at an age, the outline does not show.

## Cost

The march is the one of the flames, with three differences: a step of `BlastStepRadii` radii over the step count (an explosion is seen
from farther and its billows are larger than a tongue of flame), a step which grows with the distance (`BlastDistanceStepFactor`, 3 % of it), and
between two jets, where nothing burns, a jump (`EmBlastJetSlope`: how fast a jet can come closer along the ray). The jump exists in
the GLSL only: it changes how many points are read, never what they hold.

One explosion held at an age, Release, 1280 × 720, RTX 3070 Ti, ray-traced lane, by day, `VolumetricMediaEffect` in milliseconds, two launches:

| Explosion | 60 ms | 200 ms | 450 ms | 1 s |
|---|---|---|---|---|
| Barrel, radius 4 m, at 15 m | 0.94 / 0.95 | 0.74 / 0.78 | 0.95 / 1.02 | 1.32 / 1.39 |
| **Five barrels side by side, at 20 m** | | 7.63 / 7.74 | 7.25 / 7.25 | 5.60 / 5.88 |
| Missile, radius 12 m, at 40 m | | 0.56 / 0.60 | | 1.58 / 1.75 |
| Grenade, radius 2 m, at 6 m | | 1.40 / 1.51 | | 1.03 / 1.09 |

Since the two corrections above, one launch: the barrel 0.95 / 0.72 / 1.01 / 1.67 (⚠️ a fifth more at 1 s, on the three machines; cause not looked for), **the five 8.11, 3.32 and 4.09** (those at
the ends, a little farther, no longer march every pixel), the missile 0.57 and 1.69, the grenade 1.42 and 1.07.

The same cases before the corrections on other machines (runs `2026-12-26-rtx-3500-ada-volumetric-explosion`, `2026-12-26-apple-m6-volumetric-explosion`):
RTX 3500 Ada 0.6 to 1.6 ms for one, 5.3 to 6.9 for the five; Apple M6 1.7 to 4.0 for one, **14.6 to 17.1 for the five: a whole image at 60 Hz**. After
them, on the Apple M6 (run `2026-12-26-apple-m6-overlapping-explosions-corrected`): 1.6 to 4.5 for one, the five **15.0 at 200 ms**, 6.6 at 450, 8.9 at 1000.
On the RTX 3500 Ada (run `2026-12-26-rtx-3500-ada-overlapping-explosions-corrected`): 0.6 to 1.7 for one, the five 6.0, 2.3 and 3.0.

⚠️ Taken with the desktop's applications open and idle: an order of magnitude, not a reference (a run on a machine at rest is due). Before
the three differences the barrel took 1.5 to 4.7 ms and the five 11 to 12; against a march four times finer the picture differs by less
than 1 of 255 (RMS), as much as two takes of the same one.

- ⚠️ Five explosions which overlap cost more than five times one: in the overlap every step reads all of them.
- ⚠️ **Load the GPU for 20 s before measuring**: once per launch, about ten seconds into the first heavy load, the driver stretches every long
  pass up to fifteen times (item `long-gpu-passes-stretch-once-after-launch`). Not the explosion's doing: a loop of sines gets it too.

**Verified** (Linux, RTX 3070 Ti, 2026-12-26, validation layer loaded, 0 `VUID-`): every live command and its refusals; ten broken preset
files, each refused with its reason; an artist's ramp named by a preset and given live; both lanes; with and without the anti-aliasing;
`Combustion/Enabled` at false; a flame unchanged under the anti-aliasing (doc 13-12 § 06: 0.22 to 0.25 of trembling, 0.27 before). macOS
(Apple M6, screen-space lane) and Windows (RTX 3500 Ada, ray-traced lane), same day: 0 warning, 0 `VUID-`, the same pictures, no image longer than the
others at the first explosion of a launch. The two corrections of § *Two explosions which overlap* were then checked on both. Never run on AMD.

### The first explosion

`VolumetricMedia` has seven pipelines (six until the sparks) and two noises, and the three compute pipelines of the lit smoke (doc 52), built the same way. They were built in the frame which filed the pass, and an announcement did not change
that (doc 13-12 § 13, the last traps): the first explosion froze the picture, ~0.6 s on the RTX 3070 Ti, about a second on an Apple M6 (four pipelines of 192 to
298 ms, run `2026-12-26-apple-m6-overlapping-explosions-corrected`). They are now jobs of the thread pool (doc 13-12 § 31). `physics-debug`, Release, RTX 3070 Ti (run
`2026-12-26-rtx-3070-ti-first-explosion-built-in-the-background`):

| The longest frame around the first explosion | Shader caches empty | Caches full |
|---|---|---|
| before | 656 ms | — |
| scene which announced nothing | 30 and 31 ms, drawn after 0.30 and 0.37 s | 14.6 ms, drawn after 13 ms |
| scene which announced it | 21 ms, drawn at once | 4.6 ms: a frame like the others |

- The 18 to 20 ms which stay with empty caches are not the fire's: the shader of the deferred punctual lights and a variant of the combine pass, compiled in
  the frame of the first lamp of a scene (doc 38), here the explosion's own light. On an Apple M6 that one costs 115 ms: 884 ms before, 127 after, 14 with the
  system's cache full (run `2026-12-26-apple-m6-first-explosion-built-in-the-background`). RTX 3500 Ada under Windows, the driver's cache not empty: 168 ms before,
  8 after (run `2026-12-26-rtx-3500-ada-first-explosion-built-in-the-background`). Item `logic-stalls-on-runtime-pipeline-compile`.
- ⚠️ An announced scene holds the images of the pass from its loading on, burning or not: 15 bytes per pixel, 13 MiB at 1280 × 720, 53 at 2560 × 1440.

- An explosion fired while the engine is stuck starts when it goes on: a frame adds a third of a second at most to its age (source-tree doc 02, § *Drawing during a pause*). Until 2026-12-27 it could be over
  before its first picture. `hold` on an explosion just over keeps it, its light on again; it answered `held: true` and the entity removed it at the next tick.

⚠️ Reading the cost: a zone the frame no longer records keeps its last value in `getGPUTimings()`; its sample count stands still.

## Parity (Unreal Engine 5, Unity)

- **Common practice of both**: a flipbook baked from a fluid simulation, on a few camera-facing quads (Niagara; VFX Graph, with its
  six-way lighting). Ours has depth: one walks around and through it, it goes behind a wall without a cut, it adds up with a cloud or a
  flame, and its time, its shape and its size change live. A flipbook is cheaper, and its billows come from a real simulation.
- **Their volumes**: Niagara Fluids (simulated in the game) and Heterogeneous Volumes fed by a baked sparse volume texture. ⚠️ Their
  motion is richer than a formula: vortices which break up, a front which wraps around an obstacle. Ours costs no memory per
  explosion and no simulation step, and never collides with the scene.
- **The smoke in the light**: it shades itself and takes the lamps since 2026-12-26, it casts its shadow on the scene since 2026-12-27 (doc 52), the 8 nearest explosions at once. It is in the
  reflections since 2026-12-27 (doc 53).
- **No visual editor** of effects (Niagara, VFX Graph): a named file, the console and MCP.

## Known gaps

- The motion is procedural (above): it closes with a baked or a simulated source, an owner's decision.
- The shadow of the smoke on the scene: doc 52 § Known gaps. What its reflection lacks: doc 53 § Known gaps.
- In a scene which holds a fog (`Fog` slot), the fog puts the smoke where it stands, one distance per pixel: doc [54](54-the-media-in-the-fog.md).
- The surface is an endless PLANE. Past the corner of a building, or over the edge of a roof, the dust goes on flat in the air; the fire
  does not wrap around. On an uneven ground the plane is the mean slope.
- ONE surface shapes it, the nearest. At the foot of a wall, the explosion follows the ground or the wall; the other one hides what is behind it
  as any wall of the scene does, but does not push the fire back.
- An explosion whose surface is destroyed or moves away afterwards keeps it: it is chosen once, at the burst.
- In the flash, under the temporal anti-aliasing, the edges of the jets show a regular dotted pattern of a few pixels, on every machine. Its cause is not
  established under it. Without it, a flash marched at full resolution shows the dither of its own pixels, very faint (2026-12-26); the weave of the reduced
  resolution is corrected (doc 52 § The weave of the march).
