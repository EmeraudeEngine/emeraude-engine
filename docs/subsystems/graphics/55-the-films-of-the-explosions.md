# The films of the explosions (2026-12-27)

> The explosion is doc [50](50-the-volumetric-explosion.md), its light doc [52](52-the-lit-smoke-of-an-explosion.md), its image in a mirror doc
> [53](53-fire-and-explosions-in-the-reflections.md).

A marched explosion costs a millisecond or more, whatever its number of pixels is worth. Eight at once cost what a frame may hold.

Owner decision, 2026-12-27: **the explosions which take the most room on screen stay volumes, the others are drawn by a light version which the engine films by itself**. No image is
prepared by an artist, no file is shipped, and a look which is changed is filmed again. The sprites stay beside them, for the retro style.

## The film

An explosion is a closed form of its age, and every length in it is a share of its radius (`BlastField::momentAt()`). ONE film therefore serves every size, power and place.

- `BlastFilms` (`Effects/Atmosphere/BlastFilms.{hpp,cpp}`): 48 images of 96 × 96, closer to each other at the start, taken 5° above the horizon. Two 3D textures; a filter mixes two images.
- **What is filmed is not a picture but what makes one**: the light of the fire with what the smoke sends back of it, what is hidden, what is sent back of a light along each of the six axes, the share of
  the dust, and how far before the card it all stands. A film is lit by the lights of the frame, as the smoke is.
- Three compute passes an image: the medium on 32³ cells, what the light finds through it on 16³, a ray per texel. **One image per rendered frame**, at the head of the command buffer (`recordAhead()`).
- What makes two films differ is `BlastFilms::Look`: everything which changes the picture except the seed, the size, the power and the flash. On a ground, or a whole ball for a wall and for the air
  (`isOnGround()`). Up to 8 films; past them the one asked for the longest ago gives its place.
- ⚠️ **The fire on the smoke is gathered as `SmokeLightGrid` gathers it**, in 4³ sources with the same formula. A first version followed fourteen rays: its dust was twice as bright, and the whole film 15 to 22 % too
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

`Effects/Shared/BlastCardGLSL.hpp`, in the pass of the media and in the one of the reflections.

- Turned to the eye around the vertical, it leans past 45° from the angle of the film.
- **It has a depth**: each texel stands where its smoke stood. `emWithCards()` lays the marched explosions and at most ten cards as one sheet, without an order between them (M. McGuire and L. Bavoil, *Weighted Blended
  Order-Independent Transparency*, JCGT 2(2), 2013): an order would change at once along a line.
- What stands in the scene leaves only the share of the optical depth before it (after T. Umenhoffer, L. Szirmay-Kalos and G. Szijártó, *Spherical Billboards and their Application to Rendering Explosions*, 2006).
- ⚠️ **The shadow of the sun is read at eight points through the smoke**, moved from a pixel to the next. Read at one point, the shadow of a building drew a hard black outline in the smoke; at four fixed points, four lines. For the same
  reason the distance is a mean over a few texels: it jumps from a billow to the next.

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
- `VolumeCount` at 32 against the version of before: the picture is the same within the noise between two launches of one version (0.02 to 0.04 levels of 255).

## Cost

RTX 3070 Ti, 1280 × 720, uncapped, at rest, ray-traced lane, milliseconds. Barrels of 3 m along a street, held at 250 ms, `VolumetricMediaEffect`:

| Explosions | All volumes, before | 4 volumes (default) | Films alone |
|---|---|---|---|
| 1 | 1.7 | 1.1 | 0.10 |
| 4 | 4.5 to 5.5 | 3.0 to 4.0 | 0.24 |
| 8 | 6.6 to 6.8 | 3.3 to 4.5 | 0.5 |
| 16 | 7.4 to 7.5 | 4.2 to 5.1 | 1.5 |
| 24 | 8.4 to 9.2 | 4.8 to 6.2 | 2.2 |

Eight barrels of 4 m side by side at 18 m, the worst case known, at 1100 ms: the frame goes from 17.4 to 14.1 ms, near the 13.2 to 15.6 of four.

- Filming: 0.27 ms a frame while a film is taken, nothing afterwards.
- GPU memory: 6.75 MiB a film (`rgba16f` and twice `rgba8`), 54 at most.
- One volume alone is cheaper than before too (1.7 to 1.1 ms, `VolumeCount` 32 gives the same 1.1) for the same picture. The cause was not looked for: a change of what the compiler makes of the march is the likely one.

## Parity

- **Unreal Engine 5**: Niagara [bakes a simulation to a flipbook](https://dev.epicgames.com/documentation/unreal-engine/niagara-flipbook-baker-quick-start-guide-in-unreal-engine) that an artist prepares, then draws on sprites.
- **Unity**: the [six-way lighting](https://docs.unity3d.com/Packages/com.unity.visualeffectgraph@17.6/manual/six-way-lighting.html) of the VFX Graph lights such sprites from six baked light maps, prepared in another program.
- **Here**: the same lighting model, plus a depth per texel, and nothing to bake: a preset which is changed is filmed again in 48 frames. The nearest ones are volumes. Equal or better from the side; seen from
  high above, a card is flat as theirs is (Known gaps).

## Known gaps

- **From above** (over 40° or so), the ring of dust becomes a line at the foot of the smoke. The volumes, which are the nearest ones, do not have it.
- Every film shows one shape, mirrored one time out of two: ten films side by side look alike. The volumes each have their own.
- Against a wall, the film is a whole ball which the wall cuts: the dust along the wall is missing.
- The shadow on the ground (doc 52) is still that of the volume, not of the shape of the film.
- The film is a little softer than the volume from close up: one texel covers two pixels at the size where the choice starts, more for a large explosion past the budget.
- Not tested on AMD.
