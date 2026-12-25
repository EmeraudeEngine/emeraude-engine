# The perceptual quality factor of an image — one number, one distance curve, readable by every algorithm

> Owner, 2026-12-25: *"Je veux que ce système soit un point central dans le moteur, ce niveau de calcul basé sur la
> perception en mouvement"*; *"tout les algos qui se basent sur la distance doivent suivre le même schéma avec cette
> exponentialité"*; *"il faut que ce terme « qualité requise » soit accessible à tout les niveaux quand il s'agit de construire
> une image"*; the name, `PerceptualQualityFactor`, is the owner's choice of the same day. The rule is axiom 9 of [`05-3-core-axioms.md`](../../agents/05-3-core-axioms.md) § Constraints.

## The idea

While the picture moves fast the eye cannot see its details; when it stops, it can. The renderer computes ONE number per frame,
from 1 (the picture rests) to 0 (it moves too fast), and every algorithm asks it how far to go. The goal is a panorama which
feels smooth in the hand, not a doubled frame rate.

- At rest, an algorithm goes as far as the player's setting, never beyond it.
- A capture and a recording are always at 1, unless the factor is forced.
- It never applies when the camera goes straight ahead: the point it goes to does not move, and the eye holds on to it.

**The brain must not be surprised** (owner, 2026-12-25: *"le cerveau ne doit pas être « surpris »"*, *"c'est la fluidité de ce
qu'on regarde qui est important et son homogénéité"*). An algorithm is judged on this first, on its speed after:

- no jerk: the SLOWEST frames of a panorama count, not the average alone;
- nothing changes in the foreground, neither while turning nor at the stop;
- no change of colour or of light: the mean colour of an area stays the same with the factor at 1 and at 0;
- the fast way first, the soft way back.

## The two values

| Value | Where | What it is |
|---|---|---|
| The perceptual quality factor | C++: `FrameView::perceptualQualityFactor()`, `ViewMatricesInterface::perceptualQualityFactor()`, `Geometry::LODView::perceptualQualityFactor`. Any scene shader: `perceptualQualityFactor` of the view block (`UniformBlock::Component::PerceptualQualityFactor`) | Computed once per rendered frame, before its first pass: `Renderer::latchPerceptualQualityFactor()` → `Graphics::PerceptualQualityFactor` |
| The distance curve | `Graphics::distanceDetailShare({nearness, level})` (`Graphics/PerceptualQualityFactor.hpp`) | 1 in the foreground, then `nearness ^ (MovingHardening × (1 − level))`: one level of detail more taken away at each doubling of the distance |

**The perceptual quality factor.** It is a constant for the image: 1 at rest, 0 when it moves too fast. An algorithm may ignore it, and
is then drawn as before: they are connected one at a time, each with its measurement and the owner's eyes. The speed is that of the stillest of nine points of the picture, 10 m away, in screen heights per second: the
same at every resolution and frame rate. Full detail below 0.25, none above 1.5, soft in between; down in 0.15 s, back in 0.4 s;
back to 1 at a cut, a teleport, another scene.

**The curve.** `nearness` = the distance where the foreground ends / the distance of the thing. An object with a size is the
foreground while its radius / distance is above 0.28 (`ForegroundScreenSize`, `Scene.rendering.cpp`); a surface without one, up to
10 m (`ForegroundDistance`). ⚠️ The foreground NEVER changes with the motion: the first trial took two levels away everywhere,
and the owner saw the near trees pop back at each stop, though it was as fast.

## Adding an algorithm

1. It counts samples, rays or steps → `detailCount({setting, leastShare}, level)`: never above the setting, never 0.
2. It thins out with the distance → `distanceDetailShare()` on the size or the distance it already uses. Never a curve of its own.
3. Measure the gain with the factor forced to 1, then to 0, in ONE launch
   (`Core.RendererService.setPerceptualQualityFactorOverride(0)`, -1 gives it back to the camera; the captures are drawn with a
   forced factor too, `getFrameDiagnostics()` says `forced`); compare the pictures: the foreground first, then the MEAN COLOUR of
   each area, then the slowest frames of a panorama.

⚠️ Traps:
- A value read when a pipeline or a target is BUILT cannot follow it.
- An effect with a temporal history may flicker when its count changes: look at it at each change of quality.
- It is latched before the first pass of the frame, shadow maps included: one number for the whole image. Never compute it, or a
  part of it, later in the frame.
- What OUTLIVES the image is drawn at full quality: a reflection probe, a baked texture (their view block says 1), a capture, a
  recording. A capture armed in the middle of a frame takes the next one.
- Two pictures of a forest differ by the wind alone (up to 40 % of the pixels of a band by more than a third): compare
  1 against 0 with 1 against 1.

## Who reads it

| Algorithm | How |
|---|---|
| The models of the view, trees included | `Scene::selectViewLODLevel()`: one level more each time an object is half as large, through every level it holds; an instanced set is chosen for its NEAREST object |
| Their shadows | The same ladder from the viewer, plus the instance's own bias |
| The relief of a ground (mesh shading) | The side of a triangle, `msTargetQuad()`: the exponent is pushed (`relief.w`, `distanceHardening()`) |
| A material written in a file | `"Requires": ["PerceptualQualityFactor"]` gives `i.perceptualQualityFactor` to `surface()` ([topic 46](46-materials-written-in-a-file.md)) |
| RTGI, RTAO, SSAO, SSGI, screen-space contact shadows, GI denoiser, volumetric clouds (the steps toward the sun only) and light, depth of field, motion blur | `detailCount()` |

Not connected, on purpose: the CDLOD terrain (its ranges already double at each level; 52 000 triangles in view on `terrain`,
nothing to gain); the imposter distance (a closer switch darkened the near forest when it was tried, before the light of the meshes and of the imposters was made
to agree the same day; `terrain` switches at 150 m instead of 250 since, at every speed: [topic 24-15e](24-15e-octahedral-imposters-the-last-rung-of-a-tree.md)); the size
of the reflection targets (fixed when they are built).

## Measured

2026-12-25, RTX 3070 Ti, Release, 2880×1620, ray-traced lane, each comparison inside ONE launch
([why](../../caution-points.md)), drawing order by distance band in both columns ([the run](../../rundb/2026-12-25-rtx-3070-ti-perceptual-quality-factor.md)). ⚠️ The milliseconds of this first table are the
`Frame` zone of the GPU profiler, which leaves the shadow maps OUT (they are recorded in their own command buffer): a real frame
of `terrain` lasts 6 to 8 ms more. The images per second and the frame durations count everything.

| Scene | Factor held at 1 | Following the motion, or held at 0 |
|---|---|---|
| `terrain`, forest from the ground, still | 40.6 ms | 33.0 ms (held at 0) |
| `terrain`, panorama of 3 s at about 120°/s, twice | 40.8 and 41.0 ms, 23 images/s | 35.9 and 35.9 ms, 26 images/s |
| The same, frame durations: 95th centile / worst | 56.4 / 75.9 and 55.9 / 74.5 ms | 48.8 / 66.4 and 49.7 / 65.1 ms |
| `water-world`, beach, 24 mm | 19.5 ms | 17.0 ms (held at 0) |
| `water-world`, dune, 130 mm / 461 mm | 15.9 / 13.6 ms | 14.5 / 12.3 ms (held at 0) |

- **The relief of a ground gains nothing by itself** (`ScenePass` 5.21 → 5.18 ms on the beach): almost all its triangles are in the
  foreground, which does not change. The gain of `water-world` comes from the lighting effects. In exchange the sand stays: 0.05 %
  of its pixels differ by more than a third, against 33 % with the former flat bias (which took 1.2 ms more).
- **`sponza`, first view, still** (whole frames): 66.4 ms at 1, 56.0 at 0.5, 45.6 at 0 (15.0 → 21.9 images/s). RTGI alone gives
  it back: its trace goes from 38.9 to 19.8 ms, its à-trous filter from 3.3 to 1.8. The mean colour does not move, no pixel changes
  by more than 40 levels (a dark picture: pinned exposure). The ray-traced reflections (4.7 ms) do not read the factor yet. The owner,
  factor held at 1 then following the motion in the same window: no new defect, *"c'est juste plus fluide avec les bugs du
  raytracing connus"*.
- **The shadows of a forest with two more models, kept for them** ([shadow-mapping](../../shadow-mapping.md)), whole frames, three times
  each in one launch: 49.7 → 47.5 ms at 1, 41.7 → 38.9 ms at 0. From above, the crowns get 2 to 3 % lighter: a coarser
  caster lets a little more light through. Switched live before the owner's eyes: *"ça change très légèrement et c'est pareil […]
  c'est acceptable à la première vision"*.
- Eight models per tree in `terrain` instead of six were tried and taken back: seen from above, the light green trees lost 20 % of
  their light in motion (each level halves the leaves and enlarges them). A tree whose far model changes colour cannot follow
  this number.

## Unreal Engine 5 and Unity

Both adapt the resolution to the GPU time (dynamic resolution), and some samples adapt the shading rate to the velocity. No
general number that every algorithm reads was found in either. References: M. Reddy, *Perceptually Modulated Level of Detail for
Virtual Environments*, PhD thesis, University of Edinburgh, 1997; L. Yang et al., *Visually Lossless Content and Motion Adaptive
Shading in Games*, Proc. ACM Comput. Graph. Interact. Tech. 2(1), article 6, 2019 (abstracts read).

## Known limits

- To circle around a point much farther than 10 m, above all under a zoom, counts as a motion.
- A character followed by the camera stays sharp to the eye while the scene moves.
- It does not look at the frame time: it lightens a panorama, it does not guarantee a frame rate.
