# The sparks of an explosion — welding sparks and embers, computed from its age (2026-12-26)

> Item `fire-and-explosion-volumes`. Owner, 2026-12-26: both looks at once, *"Les deux"* — welding sparks AND embers — on a filmed
> mock-up. They belong to the explosion of [`50-the-volumetric-explosion.md`](50-the-volumetric-explosion.md): same component, same named file.

| Family | The usual number | What it does |
|---|---|---|
| Welding sparks (`Look::sparks`) | 640 | small, white hot, thrown mostly along the surface; slowed by the air, they bounce up to 4 times and are out within 1.44 natural times |
| Embers (`Look::embers`) | 95 | larger, orange, carried up by the heat, then they sway and fall slowly, and die on the ground; out within 5.15 natural times |

`sparks` and `embers` multiply the usual number, 0 to 4 (keys `Sparks` and `Embers` of a preset, `setLook` on the console and MCP). An engine older than them refuses a file which holds these keys: data and engine go together. ⚠️ With embers an explosion
LASTS longer than its smoke (`BlastVolume::durationOf()`): a barrel of 4 m goes from 2.6 s to 5.2 s. Once the smoke is gone its volume is no longer marched;
the explosion still counts in the quota of 32.

## How a spark is drawn

**Nothing is simulated.** As the explosion, a spark is a closed form of the age: rank and seed give its throw, the vertex shader
computes its whole flight again at every frame, bounces included. No buffer, no state, no upload: one draw call and 96 bytes of push constants per
explosion, at any frame rate, held or replayed.

| Step | Where |
|---|---|
| Which explosions have sparks to draw, from where, with what light | `VolumetricMedia::gatherSparks()`. Apart from the smoke's gather: they fly far out of its box (`SparkField::reachOf()`) and outlive it |
| The flight: gravity and a drag which follows the speed; the landing by Newton's method on a plane, 6 steps; the bounce | `SparkFieldGLSL`, `Effects/Shared/SparkFieldGLSL.hpp`. ⚠️ `SparkField` (C++) holds the durations and the reach of the same constants |
| The streak: the segment flown while a shutter of 1/60 s is open, 4 vertices | the vertex shader of `VolumetricMedia.cpp`. Under a pixel wide it stays a pixel wide and dims |
| What the smoke lets through | 24 reads of `emBlastField()` between the eye and the spark, per vertex: a spark goes behind the smoke and comes out of it |
| The image | over the march, in ITS render pass (`recordFullscreenPass()`, `drawOver`): no other pass, no other target |

- **The planes they bounce on**: the surface the explosion bursts against and, against a wall or in the air, the ground under it.
  `BlastVolume::build()` finds that ground by a ray cast straight down, 8 radii at most, through what moves. A caller which knows better gives `Firing::ground`.
- **Opaque bodies, never added**: a spark covers its share of the pixel (`ONE`, `ONE_MINUS_SRC_ALPHA`). Added up, hundreds of them passed what a 16-bit
  float holds.
- **Light, lumens first**: the luminance of the fire, times 60 for a welding spark at its brightest, 0.6 for an ember; the hue of the explosion's own ramp, the
  black body or the artist's. ⚠️ Held back at 1000 in the exposed unit (`MaxSparkLight`), all alike: an exposure made for the night turned
  them into tens of thousands, their halos hid their streaks and the fire (`city`). By day nothing is held back.
- **Thickness**: it follows the square root of the size (`SparkField::thicknessOf()`): with the size itself, a missile threw logs.
- **The temporal anti-aliasing** forgets a pixel as much as the spark in it shines (attachment 1, G, `VK_BLEND_OP_MAX`): no trail behind it.

## Verified

Linux, RTX 3070 Ti, 2026-12-26, Release, validation layer loaded, 0 `VUID-`: by night on a beach (`basic-scenery`), a road, a facade and in the
air (`city`), by day on a slope (`terrain`); held at eight ages and filmed at 60 images/s under the temporal anti-aliasing; amounts 0, 1 and 4; 5 and `nan` refused (run
`2026-12-26-rtx-3070-ti-sparks-of-the-explosions`).

macOS (Apple M6) and Windows (RTX 3500 Ada), the same day: 16 pictures each, 0 `VUID-`, each spark at the same place as on Linux. **Cost on a machine at rest**:
none to be seen on either, nor on the RTX 3070 Ti: the pass with and without the sparks differs by less than two readings of the same case (runs `2026-12-26-apple-m6-sparks-of-the-explosions`,
`2026-12-26-rtx-3500-ada-sparks-of-the-explosions`, `2026-12-27-rtx-3070-ti-explosions-at-rest`). NOT run: AMD.

## Parity (Unreal Engine 5, Unity)

- Both simulate sparks on the GPU (Niagara, VFX Graph): a buffer written at every frame, streaks along the velocity, bounces on the depth buffer.
- **Better here**: no memory, no simulation pass, the same picture at any frame rate, a time that can be held; a bounce off screen is right (the depth buffer
  knows only what is seen); the smoke hides a spark exactly.
- **Below**: ours go through whatever is not one of the two planes, a parked car for instance. Theirs also bounce on an uneven ground where it shows. Closing it: a test
  against the depth buffer, or a simulated burst (item `compute-shader-particle-system`).

## Known gaps

- A plane has no end: past the edge of a roof, sparks bounce on the air.
- The clouds and the flames do not hide them; the reflections do not show them (doc 53 § Known gaps).
- They light nothing: the companion light of the explosion is the fire's.
- The sprite mode of an application has none.
