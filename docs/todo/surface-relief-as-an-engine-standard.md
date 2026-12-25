---
id: surface-relief-as-an-engine-standard
title: Surface relief as an engine standard, with an automatic fallback
status: open
priority: unranked
scope: Graphics/Material (Height), Graphics/Geometry (MeshShadingSurface), Saphir/Generator
opened: 2026-12-24
tags: [relief, mesh-shaders, parallax, material, parity]
needs: [nvidia]
---

# Surface relief as an engine standard, with an automatic fallback

## Why

Owner, 2026-12-24: "je veux juste que le relief devienne une norme convenable dans le moteur avec fallback".

Relief as real geometry works today in two places only: a flat grid built for it (`Geometry::DisplacedGridResource`, the
`relief` demo) and the window around the camera on a terrain (`Geometry::HeightfieldDetailSurfaceResource`, `water-world`).
Each asks for its own geometry class, and the material must carry a `ParallaxHandover` band: two materials of the testbed's
store do. Any other surface with a height map gets parallax at most, and the author has to know which case applies.

## The goal

A material says "I have a relief" (a height map and its depth); the engine picks the technique, on every surface and device:

1. near the camera: displaced geometry (task + mesh stages);
   without `VK_EXT_mesh_shader` (MoltenVK, older GPUs), tessellation (`tessellation-as-the-relief-fallback`);
2. farther, or without either: parallax occlusion mapping;
3. far away: the normal map alone.

No setting of the scene, no geometry class to choose, no visible jump between the three.

Unreal Engine 5: Nanite displacement (tessellation), on meshes and landscapes, from the material. Unity HDRP: hardware
tessellation or per-pixel displacement, chosen in the material. Below both today: an ordinary mesh has no displaced geometry.

## The strategy by hardware (owner, 2026-12-24; the distances are to be measured)

"il faut véritablement une bonne stratégie pour le relief en fonction des capacités du matériel". The engine reads the device
once, then the distance decides:

| Device | Near | Middle | Far |
|---|---|---|---|
| `VK_EXT_mesh_shader` | mesh shaders | parallax, or nothing (open point below) | normal map |
| tessellation only (MoltenVK) | tessellation, if its measured cost allows it | parallax | normal map |
| neither, or too slow | parallax | parallax, fading | normal map |

- Today, `Grounds/Sand002`: geometry up to 2 m, shared with the parallax up to 5 m, parallax alone up to 8 m, fading up to 18 m
  (`DefaultParallaxFadeStart` / `End`; no ray march beyond), then the normal map.
- The capability says what is POSSIBLE, not what is affordable: a slow GPU with mesh shaders needs a shorter distance. So the
  distance follows from the quality level (below), whose default depends on the device, and never from a constant written in a
  material.
- The technique chosen is said once in the log.

### One quality slider, in pixels (owner, 2026-12-24)

"il faudra aussi une règlette uniforme de qualité selon la distance et automatiquement selon la résolution".

- DECIDED (owner, 2026-12-24): "le seul settings paramètrable est un niveau de qualité, pour gérer la charge de calcul et tout
  le reste s'automatise". One key, a quality LEVEL. The technique, the distances, the subdivision, the layer count of the
  parallax and the cap on the cost are all derived from the level, the device, the resolution and the material: none of them is a
  setting (`Core/Graphics/Texture/POMIterations` goes away).
- And one switch per technique, to turn it OFF (owner, 2026-12-24: "imaginons que le mesh shader est possible mais la carte
  graphique est naze, qu'on puisse le désactiver"). A technique turned off is treated as absent from the device: the next one of
  the table takes its place. It is also how two techniques are compared on one machine. Nothing else: "ça ne sert à rien
  d'avoir 35 paramètres, si en une seule expression, on gère ça correctement et automatiquement".

  | Key (names proposed, the owner decides) | Values | Default |
  |---|---|---|
  | `Core/Graphics/ReliefMapping/Quality` | `Low`, `Medium`, `High`, `Ultra` | from the device |
  | `Core/Graphics/ReliefMapping/EnableMeshShaders` | boolean | `true` |
  | `Core/Graphics/ReliefMapping/EnableTessellation` | boolean | `true` |
  | `Core/Graphics/ReliefMapping/EnableParallax` | boolean | `true` |

- What a level means, the same for every technique and every material: the size a triangle of the relief may
  have ON THE SCREEN, in pixels. The distance and the resolution then follow by themselves: the engine derives the
  subdivision, and the distance where the geometry stops (where the relief itself falls under about a pixel) from the height
  of the render target, the field of view and the depth of the relief.
- DECIDED (owner, 2026-12-24): the thresholds between the techniques are sizes on the screen too, never metres. "si on fait un
  rendu sur une carte postale, la logique de mètres n'est pas pertinente, ça doit être une distance fonction de la résolution
  qui donne l'échelle de passage aux différentes techniques de relief". The measure is the depth of the relief in pixels,
  `depth × lines / (2 × tan(fov / 2) × distance)`: geometry above a first threshold, parallax down to a second one, the normal
  map below. A material gives the depth of its relief and no distance: `ParallaxHandover`, in metres, goes away, and
  the default fade of the parallax (8 to 18 m) with it.
  Example, 14 mm of relief, 53° of vertical field of view: 1 pixel deep at 23 m on 1620 lines, 10 m on 720, 4 m on 300.
- The engine turns the thresholds into METRES for the resolution, the field of view and the material ("la résolution doit donner
  une distance en mètre pertinente", owner, 2026-12-24): that is the distance the shaders use and the log says.
  ⚠️ That depth is an upper bound, never the height of an OUTLINE: along a rounded crest the ripples hide one another and
  only their tops show. Measured on a crest of `water-world` about 9 m away (76 mm lens, 720 lines, rms / max in pixels):
  14 mm of relief with geometry up to 5 m 0.30 / 0.7 (the noise floor), up to 20 m 0.39 / 1.3; 56 mm up to 20 m 0.66 / 1.7;
  0.14 and 0.31 rms expected from the height map alone. The mesh loses nothing: the relief itself is that low. The thresholds
  are to be tuned on pictures, with this in mind.
- The lines are those of the target being drawn (a reflection, a thumbnail, a capture), not those of the window.
- Today the density is a constant ANGLE (4 mm of quad per metre of distance, `MeshShadingSurfaceDetail`), blind to the
  resolution: about 5 pixels per quad at 1620 lines, so about 2 at 720, triangles paid for and not seen. The handover distances
  are metres written in the material, blind to both.
- The parallax takes the same level: its layer count and its fade follow the size of the relief on the screen.
- Each level carries a cap in triangles, for a slow GPU at a high resolution.
- ⚠️ A shadow map subdivides for the main camera, never for the size of the map.

Unreal Engine 5: Nanite aims at a triangle size in pixels (`r.Nanite.MaxPixelsPerEdge`), its tessellation at a dicing rate in
pixels. Same principle.

### The quality follows the motion too (owner, 2026-12-25)

Generalized to the whole renderer: `quality-level-from-the-view-motion`. The relief is one of its readers (triangle size and cap).

Open point, to decide on a measurement: with the geometry pushed to 10 or 15 m, is the parallax still needed on a device with
mesh shaders? Without it: two techniques instead of three, one handover less.

## What remains

- [ ] First step: the window of a terrain, thresholds in pixels. Owner's report of 2026-12-24, explained: the crest of a dune looks
      smooth in `water-world` (`ground=diamond-square`) at 11.75 m through a 461 mm lens (2.98°), where 14 mm is about 37 pixels on 1620
      lines, and the geometry stops at 5 m. Nothing was lost: a build of 2026-10-19 gives the same crest, and with a band [7, 8]
      the rendered outline follows the height map (r = 0.93 to 0.96, bumps 2.9 mm rms rendered, 2.6 computed).
- [ ] The window caps the distance: `detailWindowSafeRadius()` is 8 m with 0.5 m cells, 20 m with 1.25 m ones, and a band that
      reaches past it cancels the WHOLE window. Shorten the band instead; a long lens will need a larger window (rings of tiles).
- [ ] At 42 mm the ray-traced contact shadows blacken the hollows (26 % of the pixels at the feet, 0 % without them): probably because
      the rays know the smooth ground only, not proven. Not seen at 14 mm.
- [ ] `msUVStep` ignores the UVW scale of the material (0.5 on this sand): the height map is read one mip too blurry.
- [ ] The cost of the geometry at 5, 10, 15 and 20 m: NOT measured (two invalid attempts). It needs a quiet machine, and the
      journal's "relief as geometry up to N m" checked in each launch: `--add-data-directory` does not replace a resource of the
      store, `--data-directory` does.
- [ ] Seen on 2026-12-24, not explained: with 56 mm of relief, thin sky-coloured cracks open in the foreground; a dark line
      follows parts of the crest, whatever the distance of the geometry.
- [ ] A check that fails when it is lost: nothing says today which technique draws a surface. For example a typed console
      command that answers it, and a capture close to the sand.
- [ ] Every terrain, not `water-world` alone; the handover band gets a default when the material gives none.
- [ ] Ordinary meshes (a wall, a rock, a glTF model): the open design question. The 2026-09-22 decision set generic meshlets
      aside as far bigger; to settle again with the owner, with a cost estimate.
- [ ] The distance: 2 to 5 m today. Push it as far as the target GPU allows, measured
      (`mesh-shader-displaced-surface`: the cost still to split).
- [ ] The rays do not see the displaced geometry (reflections, indirect light): say it in the docs, or decide otherwise.

## References

- `mesh-shader-displaced-surface` (the flat grid: decisions, costs) and `mesh-shading-surface-on-heightfield` (the terrain).
- `docs/subsystems/saphir/21-the-mesh-shading-surface.md`; graphics doc `05-5-material-ubo-system.md` § Parallax Occlusion Mapping.
