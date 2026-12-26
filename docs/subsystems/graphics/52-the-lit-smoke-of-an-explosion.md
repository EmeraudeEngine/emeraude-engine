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

## Cost

Memory: 3.5 MiB for the 32 explosions, once, whatever burns: four textures of the `EffectTarget` family (66 images and 102.92 MiB before, 70 and 106.44 after,
`getGPUMemory`, `game-logic`).

Time, Release, 1280 × 720, RTX 3070 Ti, a barrel of 4 m at 20 m, ⚠️ on a desktop in use: an order of magnitude. The three passes take 0.05 to 0.10 ms; the march
reads two textures and four lamps more per step, and the whole `VolumetricMediaEffect` goes from 0.86–1.65 ms to 1.11–1.75. The run on a machine at rest is due.

## Verified

Linux, RTX 3070 Ti, 2026-12-26 (run `2026-12-26-rtx-3070-ti-lit-smoke-of-the-explosions`), validation layer loaded, 0 `VUID-`, both lighting lanes: `city` by day and by night, on the road, near a lamp, against a facade; an
explosion which lights the smoke of its neighbour; 33 explosions at once (one over the quota); an explosion in motion until it removes itself; a flame alone
(`game-logic`), unchanged. ASan and UBSan (clang): 40 explosions by night, a change of scene while they burn, 0 report. The 64 sources of the fire against the closed form, outside of the smoke, at 4 to 20 m: 0.7 to 1.3. Apple M6 (screen-space lane): the same look, 0 `VUID-`, 2.0 to 4.3 ms for a barrel at 15 m, 0.05 to 0.13 of them for the three passes (run
`2026-12-26-apple-m6-lit-smoke-of-the-explosions`). Not run on Windows nor AMD.

## Parity (Unreal Engine 5, Unity)

- **Heterogeneous Volumes** (Unreal): the same principle, a lighting cache per volume. Theirs also casts the shadow of the volume on the scene; ours does not yet.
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

- The smoke casts no shadow on the ground nor on the walls.
- Marched at full resolution (far away, or in the flash), the smoke keeps a weave of one pixel (doc 50 § Known gaps). At a reduced resolution it is gone: see below.
- Light scattered several times has no direction left: a lamp behind the smoke does not brighten its rim.
