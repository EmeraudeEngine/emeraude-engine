# The volumetric flame — a fire drawn in the air, and the light it gives (2026-12-25)

> Lot 3 of the item `fire-and-explosion-volumes`. A wood fire by default. The explosions share its march: doc 50. The lit smoke of the
> explosions: doc 52. The image of a flame in a mirror: doc [53](53-fire-and-explosions-in-the-reflections.md); the water does not show it.

A flame is one procedural field — how much soot, how hot — in the box of a component. It costs a component and one entry of a
block: no texture and no resource per fire.

| Piece | Where | What it holds |
|---|---|---|
| The light of a field | `Graphics::CombustionGrid` | what leaves a grid of points through their own soot; the flame and the explosion share it |
| The component | `Scenes::Component::FlameVolume`, over `AbstractCombustionVolume` (over `AbstractMediumVolume`, like `CloudVolume`) | the look (ratios), the emission (lumens, contrast, temperatures), an artist's ramp, the companion light |
| The field | `Graphics::FlameField` (C++) and `emFlameField()` (`Effects/Shared/FlameFieldGLSL.hpp`) | ⚠️ twins: the same formulas and constants, one never changes without the other |
| The march | `Effects::Atmosphere::VolumetricMedia`, slot `LocalMedia` | the pass of the clouds, plus a reduced pass for the near flames |
| Placing one | `Toolkit::generateFlame(name, size, emission, look)` | the entity (not collidable), the volume and its point light |
| Settings | `Core/Graphics/PostProcessing/Combustion/Enabled`, `Combustion/StepCount` (192) | read at launch; the clouds keep `Clouds/*` |
| Console, MCP | `FlameVolume.*` (`getState`, `setEmission`, `setLook`…) | live |

## Lumens first

The author gives a luminous power; the temperatures only set the colour (owner, 2026-12-24).

- **What the volume emits** = `lumens / (4π × volume of the box × mean light)`. The mean light is the field integrated over the box
  for an emission of 1, with the ramp, the contrast and the soot's own absorption: `FlameField::meanLight()`, about 0.2 ms, computed
  again only when the look, the ramp or the proportions change.
- **The companion light** gives the same power, in the same colour, at the same moment. It is the ONLY light of the volume for the
  rest of the scene: a flame without a light shines and lights nothing, and the indirect diffuse never reads the volume.
- **The flicker** is the field itself, integrated on a grid of 16 × 20 × 16 points, 10 times a second and AHEAD of the time, then
  interpolated: a flame is a function of the time, so the light has no delay. ⚠️ A coarser grid (8 × 12 × 8) flickers by itself:
  steps three times longer than the true ones.
- ⚠️ The speed of the flames follows the UNSCALED box (`phasesAt()`): the time multiplies it, so a dying fire that shrinks would race.

## The march

A pixel first marches the clouds as before; the flames of its ray come as ONE sheet — a light, a transmittance, a mean distance —
composited at that distance. A cloud before the fire hides it, a cloud behind it does not.

**The step** is a fifth of a fold: `StepCount` counts steps across the WIDTH of a flame. Near the camera it shrinks (0.75 % of the
distance, down to an eighth); where a pixel is wider than a fold it follows the pixel. ⚠️ Half a fold already draws the grain of the
dither over the flame, and a step tied to the diagonal of the box or to the distance alone gives it to the small fires.

**The empty space is jumped**: `emFlameField()` answers how far around the point no soot can be. ⚠️ Whole steps only: a jump of the
exact distance lands every pixel on the same surface and undoes the dither.

**The reduced pass** (owner, 2026-12-25). Near a fire the folds span many pixels: marching each pixel buys nothing.
- The frame chooses by itself, per flame, from the size of the folds at the back of the flame: 1 ray out of 1, 2, 3 or 4 pixels both
  ways (`Parameters::greatestCombustionReduction`; at 8 the outlines turn to stairs). No setting.
- Several explosions which are small one by one are reduced together (doc [50](50-the-volumetric-explosion.md), *Several explosions at once*).
- The flames which stand it are marched into two half-size images: light with transmittance, and where the sheet stands with where
  the march stopped. The rule of the reduced passes holds (doc 13-12 § 45): the ray of a reduced pixel is the one of the FIRST full
  pixel of its block.
- The full pass reads its four neighbours; each one counts as far as it stopped where this pixel's own ray stops. When none does — a
  thin bar, the outline of an object — the pixel marches its own ray. No halo, no missing edge.
- A flame much smaller on screen than the nearest one keeps every pixel, rather than holding the reduction of the near one down.
  ⚠️ Unless its box touches the one of a reduced volume: two media which overlap are marched together or not at all (doc 50, *Two
  explosions which overlap*).

⚠️ Without a flame in the frame, the clouds' own shaders run (four variants: cascades × combustion). Their preprocessed text was
compared with the one of before the flames: the same calculation, constants and one array size renamed.

## Cost and proof

RTX 3070 Ti, driver 620.70.10, Release, 1280 × 720 headless, `game-logic`, one 4 m fire, median of 40 frames of the pass:

| Distance | Every pixel, 64 steps over the diagonal | Reduced pass, 192 steps over the width |
|---|---|---|
| out of view | 0.03 ms | 0.04 ms |
| 5.5 m | 0.32 ms | 0.44 ms |
| 3 m | 1.55 ms | 0.6 ms |
| 1.5 m | 2.90 ms | 0.9 ms |

- Three flames and two clouds, the camera in the fire: about 4 ms. 1440p: not measured.
- Against every pixel at 512 steps, clouds before and behind, twelve thin bars across the fire: mean error 0.08 to 0.13 / 255.
- The light: over time the companion light averages 250 cd for 239 expected at 3 000 lm. The PICTURE holds it too: the candelas summed
  over the pixels of a flame at 30 000 lm, seen from three sides, 15 paused frames, are 0.96 of the light's of the same moment
  (0.84 to 1.17: a flame does not shine the same in every direction, its light does). So the GPU field and its CPU twin agree.
- An artist's ramp from a file: drawn, its light takes its colour; an unknown name is refused. 0 `VUID-` on both lanes.
- macOS and Windows (2026-12-25): both build without a warning, 0 `VUID-`, the switch between sprite and volume live. The pass, median of
  40 frames, two launches:

| Distance | Apple M6 | RTX 3500 Ada |
|---|---|---|
| out of view | 0.05 ms | 0.04 ms |
| 5.5 m | 0.69 ms | 0.44 ms |
| 3 m | 1.05 to 1.13 ms | 0.56 ms |
| 1.5 m | 1.82 to 1.89 ms | 0.79 ms |

- ⚠️ Both showed thin straight lines across the flame that Linux did not: the temporal anti-aliasing, off in the settings of the Linux
  machine. The flame now says what it asks of the history (graphics doc 13-12 § 06, *A volumetric flame asks for a CLIP*). Look at an
  effect with the anti-aliasing ON before calling it proven.
- NOT run: AMD.

## Parity (Unreal Engine 5, Unity)

- Unreal: Niagara Fluids and Heterogeneous Volumes for a hero fire, flipbooks baked from a simulation for the others; Unity: VFX
  Graph flipbooks with six-way lighting. Both light the scene with a light set by hand; here the light IS the picture's own power.
- Unreal draws its translucency and its heterogeneous volumes at a reduced resolution too, on a setting; here the frame chooses.
- ⚠️ BELOW them: the motion. Noise and curls have no vortex and no rolling smoke, a baked simulation does. Lot 7 (flipbooks baked
  from volumes) and the owner's decision close that gap, not this lot.

## Known gaps

- The two images of the reduced pass exist as soon as the pass does, in a scene of clouds without a flame too: 11 MB at 1440p, unless
  `Combustion/Enabled` is off.
- The first pass of a session with flames grows their noise on the CPU, about 70 ms.
- Up close the core is a flat yellow: the tone mapper never whitens a bright colour (item `tone-mapper-never-desaturates-highlights`).
- Seen near, some tongues have a side almost straight and vertical: it comes from the field itself (the CPU twin draws it too), and a noise
  twice as fine does not remove it for eight times the memory.
- With the temporal anti-aliasing on, a barrel moving inside the fire leaves a faint outline of its last positions for a few frames (seen on
  Linux, cause not established; dark bands before the flame asked for its clip). Look at it again with the item
  `taa-lines-under-the-horizon`, which is about moving objects too.
- 8 flames and explosions a ray, 32 a frame: past them the farthest disappear at once, without a fade.
