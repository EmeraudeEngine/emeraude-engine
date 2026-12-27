# The films of the explosions (2026-12-27)

> The explosion is doc [50](50-the-volumetric-explosion.md), its light doc [52](52-the-lit-smoke-of-an-explosion.md), its image in a mirror doc
> [53](53-fire-and-explosions-in-the-reflections.md).

A marched explosion costs a millisecond or more, whatever its number of pixels is worth. Eight at once cost what a frame may hold.

Owner decision, 2026-12-27: **the explosions which take the most room on screen stay volumes, the others are drawn by a light version which the engine films by itself**. No image is
prepared by an artist, no file is shipped, and a look which is changed is filmed again. The sprites stay beside them, for the retro style.

## The film

An explosion is a closed form of its age, and every length in it is a share of its radius (`BlastField::momentAt()`). ONE film therefore serves every size, power and place.

- `BlastFilms` (`Effects/Atmosphere/BlastFilms.{hpp,cpp}`): 48 images of 96 × 96, closer to each other at the start, taken 5° above the horizon. Two 3D textures; a filter mixes two images.
- **What is filmed is not a picture but what makes one**: the light of the fire with what the smoke sends back of it, what is hidden, what is sent back of a light along each of the six axes, and how far before the card it all
  stands. A film is lit by the lights of the frame, as the smoke is.
- **The dust along the surface is not in it** (since 2026-12-27, the same day): a ring which lies flat, filmed from 5°, is a band. It is marched (below).
- Three compute passes an image: the medium on 32³ cells, what the light finds through it on 16³, a ray per texel. **One image per rendered frame**, at the head of the command buffer (`recordAhead()`).
- What makes two films differ is `BlastFilms::Look`: everything which changes the picture except the seed, the size, the power, the flash and the dust. On a ground, or a whole ball for a wall and for the air
  (`isOnGround()`). Up to 8 films; past them the one asked for the longest ago gives its place.
- ⚠️ **The fire on the smoke is gathered as `SmokeLightGrid` gathers it**, in 4³ sources with the same formula. A first version followed fourteen rays: the whole film was 15 to 22 % too
  bright. Change the two together (`SurroundingsShaderMain`, `FireShaderMain` and `LightShaderMain`).

`Scene::expectBlast(preset)` announces a preset while the scene loads: its film is then taken before the first explosion. Without it the first explosions of a look are volumes until the film is whole, 48 frames later.

## The choice

`BlastLevels` (`Effects/Atmosphere/BlastLevels.{hpp,cpp}`), once per frame:

- the `Combustion/VolumeCount` largest ones on screen are volumes (default 4 with the high-quality defaults, 2 otherwise; 0 = films alone; 32 = every one a volume, and nothing is filmed);
- under a radius of 38 pixels, always the film;
- an explosion out of view counts for half its size: the camera may turn to it;
- one which was given to its film becomes a volume again only if its size grew by 1.25 since, so two of the same size never change places back and forth. ⚠️ What is compared is the size the choice used, the share of
  what is out of view included: with the plain radius, an explosion left behind the camera stayed a film once the camera came back to it;
- from one to the other, a fade of 0.2 s.

The number follows the settings of the build and not the perceptual quality factor: that one follows the motion of the picture, and a turn of the camera would change every explosion.

## The card

`Effects/Shared/BlastCardGLSL.hpp`, in the reduced pass of the media and in the one of the reflections.

- Turned to the eye around the vertical, it leans past 45° from the angle of the film.
- **Its foot is round** (`EmCardFoot`): seen from higher than it was filmed, the smoke at a height stands before the card by the half of a disc, the less the higher, and the ray meets it lower. Without it the smoke ends on a straight line on
  the ground.
- **It has a depth**: each texel stands where its smoke stood. `emWithCards()` lays the marched explosions and at most ten cards as one sheet, without an order between them (M. McGuire and L. Bavoil, *Weighted Blended
  Order-Independent Transparency*, JCGT 2(2), 2013): an order would change at once along a line.
- What stands in the scene leaves only the share of the optical depth before it (after T. Umenhoffer, L. Szirmay-Kalos and G. Szijártó, *Spherical Billboards and their Application to Rendering Explosions*, 2006).
- ⚠️ **The shadow of the sun is read at eight points through the smoke**, moved from a pixel to the next. Read at one point, the shadow of a building drew a hard black outline in the smoke; at four fixed points, four lines. For the same
  reason the distance is a mean over a few texels: it jumps from a billow to the next.

## The dust, marched

`Effects/Shared/BlastDustGLSL.hpp`, `emBlastDustSheets()` (owner, 2026-12-27: the dust live, the film kept for the fire and the smoke).

- The noise of the volume itself (`emBlastDust()`): the same ring, at the same place, for the same seed. Its bounds are a slab along the surface between two cylinders (`emBlastDustBounds()`), so a ray knows at once where it may meet it.
- **Two sheets**: the dust before the middle of the ring, then the dust past it. The card stands between them.
- No grid of light stands for such an explosion: what hides the sun, a lamp or the fire is taken from the shape of the ring (an ellipse of mean density `EmDustMeanDensity`) and of the ball (a sphere).
- At most 28 steps, no shorter than 0.15 radius; half as many in a reflection (the picture moves by one level of 255).
- ⚠️ **The density of a step is the mean of its two ends.** The noise taken as a line between two points (pre-integration) gave no grain at all, and lost up to 40 % of the ring: most of the ring is the peaks of its noise, and a line cuts
  them. ⚠️ The points are dithered: at places which do not move from a pixel to the next, the edge of the ring is cut in layers.

## Where they are drawn: the reduced pass, never the full one

⚠️ **The code of the films in the full pass tripled the cost of four VOLUMES** (0.7 to 2.2 ms, no film in view): a shader as long slows every pixel down, those which draw nothing included. The films and their dust are drawn by the
reduced pass, one ray out of 2, 3 or 4 pixels each way, and the full pass reads them back with the volumes.

- The reduction is the one the volumes ask for; without any, the least one a film of the view needs, 2 at least (`gatherCombustion()`).
- `reducedRange()` says where the reduced pass may meet something: the boxes of its volumes, and a sphere around each film (`EmBlast.light.w`). The two passes share it.
- ⚠️ Where none of the nine reduced rays stopped where the pixel's own ray does (a lamp post before the smoke), a volume is marched again at full resolution. A film is not, its code is not there: the ray which stopped the nearest is
  taken, as far as what it met stands before the surface (nearest-depth filter: J. Jansen and L. Bavoil, *Fast Rendering of Opacity-Mapped Particles using DirectX 11 Tessellation and Mixed Resolutions*, NVIDIA 2011).

## Trying it

`city`, or any demo: `BlastVolume.detonate(A, 24, 0.6, -24, barrel, 4, 0, 1)`, `BlastVolume.hold(A, A, 700)`. A settings copy with `Core/Graphics/PostProcessing/Combustion/VolumeCount` at 0, then at 32: the same explosion as a
film, then as a volume. The journal says when a film is whole.

## Proof

Run `2026-12-27-rtx-3070-ti-films-of-the-explosions`: the film against the volume, `city`, exposure pinned, several seeds of the volume.

- What the fire adds at 100 ms, in linear light, film over volume: 1.05 / 1.05 / 1.09.
- The mean colour of the pixels it changes by day, film then volume: 0.098 / 0.042 / 0.022 and 0.093 / 0.041 / 0.022 at 250 ms, 0.071 / 0.038 / 0.023 and 0.070 / 0.040 / 0.026 at 700 ms,
  0.048 / 0.039 / 0.041 and 0.054 / 0.041 / 0.039 at 1500 ms.
- On the ground, against a wall, in the air, by day, by night, in both lanes: 0 `VUID-` with the validation layer loaded, 0 `[Error]`. Ten explosions at once, the camera moved to the farthest ones and back, a colour changed live (one film
  more), the slot switched off and on.
- The marched dust (run `2026-12-27-rtx-3070-ti-live-dust-of-the-films`): the light of the ring is 0.89 to 0.97 of that of the volume, from near the ground to high above, at 250 and 700 ms. Against a wall, in the air, by night, in the fog, in a mirror on the ground
  and in the windows of `city` (the last two in both lanes): 0 `VUID-`, 0 `[Error]`.
- `VolumeCount` at 32 against the version of before: the picture is the same within the noise between two launches of one version (0.02 to 0.04 levels of 255).

## Cost

RTX 3070 Ti, 1280 × 720, uncapped, at rest, screen-space lane, milliseconds: `media/full`, `media/reduced` and `media/reflected` added, the dust marched. Barrels of 4 m side by side, held at 300 and 1100 ms (run
`2026-12-27-rtx-3070-ti-live-dust-of-the-films`):

| Explosions | Films alone, 300 / 1100 ms | With the dust of the film, before | 4 volumes (default), 300 / 1100 ms |
|---|---|---|---|
| 0 | 0.09 | 0.14 | 0.09 |
| 1 | 0.39 / 0.42 | 0.25 / 0.25 | 1.26 / 1.48 |
| 4 | 0.99 / 1.21 | 0.46 / 0.46 | 4.05 / 5.94 |
| 8 | 1.73 / 1.94 | 1.32 / 0.93 | 6.70 / 5.99 |

- The marched dust costs 0.15 ms for one filmed explosion and 1.0 ms at most for eight. With the default, the frame changes by 0.5 ms at most (eight at 300 ms not compared: a spike in the series of before).
- Films against volumes, the dust still in the film: one barrel 0.10 against 1.7 ms, eight 0.5 against 6.7, twenty-four 2.2 against 8.4 to 9.2 (`media/full`, ray-traced lane, run `2026-12-27-rtx-3070-ti-films-of-the-explosions`).
- Ten barrels held at 250 ms, the dust still in the film, `VolumetricMediaEffect` for all volumes, 4 volumes, films alone: Apple M6 8.1, 7.2, 2.6 ms; RTX 3500 Ada 4.4 to 4.9, 3.3, 0.6 ms (runs
  `2026-12-27-apple-m6-films-of-the-explosions` and `2026-12-27-rtx-3500-ada-films-of-the-explosions`). On the M6 the four volumes left are most of the cost; a default of 2 was not measured there. The marched dust on the RTX 3500 Ada: 0.29 ms
  for one filmed explosion, 1.09 for eight, the ring as the volume's from the three heights (run `2026-12-27-rtx-3500-ada-live-dust-and-lit-smoke`); on the
  M6 0.73 and 2.68 ms, and 10.0 ms for eight with the four volumes of the default (run `2026-12-27-apple-m6-live-dust-and-lit-smoke`).
- Filming: 0.27 ms a frame while a film is taken, nothing afterwards.
- GPU memory: 6.75 MiB a film (`rgba16f` and twice `rgba8`), 54 at most.

## Parity

- **Unreal Engine 5**: Niagara [bakes a simulation to a flipbook](https://dev.epicgames.com/documentation/unreal-engine/niagara-flipbook-baker-quick-start-guide-in-unreal-engine) that an artist prepares, then draws on sprites.
- **Unity**: the [six-way lighting](https://docs.unity3d.com/Packages/com.unity.visualeffectgraph@17.6/manual/six-way-lighting.html) of the VFX Graph lights such sprites from six baked light maps, prepared in another program.
- **Here**: the same lighting model, plus a depth per texel, and nothing to bake: a preset which is changed is filmed again in 48 frames. The nearest ones are volumes. The dust lies on the ground from every side, where a card of theirs is flat.
  Both draw such translucents at a reduced resolution too.

## Known gaps

- Every film shows one shape, mirrored one time out of two: ten films side by side look alike. The volumes each have their own.
- Against a wall, the film is a whole ball which the wall cuts. Its dust lies along the wall, as that of the volume.
- The smoke of a film covers about a quarter less of the picture than that of the volume at 900 ms, for the same light (two seeds, from 15° above, 16 m away). The cause was not looked for.
- From high above (40° and more), the smoke of a film stays narrower at its foot than that of the volume, and a hole may show the road behind it.
- The shadow on the ground (doc 52) is still that of the volume, not of the shape of the film.
- The film is a little softer than the volume from close up: one texel covers two pixels at the size where the choice starts, more for a large explosion past the budget.
- Not tested on AMD.
