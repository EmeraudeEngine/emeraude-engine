---
id: 2026-12-29-rtx-3070-ti-layered-material-triplanar
title: The triplanar layers of the layered material, their conventions proven on a box
date: 2026-12-29
kind: validation
machines:
  - hardware: "Desktop, Intel Core i9-14900K 24 cores / 32 threads, 128 GB, GPU NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@336e772f (the binary was built one documentation commit earlier)
  emeraude-engine: develop@e2924a94, plus the working tree of the lot (not committed when the run was made)
  emeraude-base: develop@eed2a2b
  projet-alpha.data: main@6a90082 (the two rock layers of the terrain's file changed in the working tree for the terrain launches)
idle: false   # load average 4 to 9: another session was running static analysis. No cost was measured; every comparison has its noise floor from the same launch
supersedes: []
tags: [validation, layered-material, triplanar, tangent-frame, normal-map-convention, refusals, terrain]
---

# The triplanar layers of the layered material, their conventions proven on a box

## Goal

A layer of `Material::LayeredResource` may be read on the three planes of the world (`"Projection": "Triplanar"`).
Are the three frames right (no mirror, no quarter turn, the relief lit from the right side)? Are the new keys
refused when they are wrong? Does a material written in GLSL get `TangentFrame`? Does the terrain still draw, and
its forest still count the same trees?

## Setup

Window-less instances (1280 x 720), the validation layer loaded, their own ports, configuration, cache and
journal; a data directory added for the proof assets (`--add-data-directory`). One instance at a time.

- **The box**: an OBJ box of 3 m placed at (0, 4, 0) in `light-and-shadow-debug` by `addMesh`, whose texture
  coordinates were written to EQUAL the three projections of a triplanar layer of 2 m tiles (per face
  `u = dot(p, T) / 2`, `v = -dot(p, B) / 2` with the frames of doc 63). Four one-layer materials: a rock
  (`Rocks/Rocks020`) and a brick wall, each read on the coordinates (`"Repeat": 1`) and read triplanar
  (`"TileMetres": 2`). Exposure pinned (f/8, 0.0035 s, ISO 100). Four poses, three captures each, 0.7 s apart:
  "plus" from (5, 9.6, 5.5) sees +X +Y +Z; "minus" from (-5.5, 2.0, -5) sees -X -Y -Z, in the shade; "plus-x"
  faces +X; "minus-z" faces -Z.
- **The measure**: per pose, the number of pixels of 921 600 whose largest channel difference is above 8 / 255,
  for the closest pair of captures between the two readings, against the closest pair of the reading on the
  coordinates with itself (the scene's own noise: a walking figure, a moving light, the temporal cycle).
- **The refusals**: 15 files loaded by `ResourcesManager.loadResource("MaterialLayeredResource", name)`.
- **`TangentFrame` from GLSL**: a `surface()` which colours by what `i.tangentFrame` is (green: three columns of
  length 1, `transpose(frame) * i.worldNormal` = (0, 0, 1), `cross(N, T) = B`; yellow: the same with
  `cross(N, T) = -B`; red: a column not of length 1; blue: the normal does not come back), on a store crate,
  opaque and as a cutout (`AlphaThreshold`), then on the box.
- **The terrain**: the testbed's `terrain` with `day-duration=100000,start-phase=25`, its two rock layers as
  `"Projection": "Triplanar", "TileMetres": 16, "FarTileMetres": 80` (the sizes its `Repeat` 0.5 and `FarRepeat`
  0.1 gave on a heightfield whose coordinate 1 is 8 m), without and with its forest.

## Results

**The box, pixels over 8 / 255 (closest pairs)**

| Material | Pose | Coordinates against themselves | Coordinates against triplanar |
|---|---|---|---|
| rock | plus | 27 | 20 |
| rock | minus | 1063 | 164 |
| rock | minus-z | 150 | 127 |
| rock | plus-x | 12 | 0 |
| brick | plus | 58 | 24 |
| brick | minus | 437 | 761 |
| brick | minus-z | 227 | 0 |
| brick | plus-x | 17 | 12 |

The 761 pixels of the brick's "minus" pose lie in the rectangle (913, 555)-(962, 635): the walking figure of the
scene, not the box. Mean absolute differences: 0.02 to 0.13 / 255 between the readings, 0.01 to 0.09 between two
captures of one reading. Every launch: exit 0, 0 `VUID-`, 0 `[Error]`.

**The refusals**: 13 refused, each with the message of its case; 2 accepted.

- "its 'Projection' is "UV" or "Triplanar"" (a third word; a number);
- "a triplanar layer gives 'TileMetres', the size of its tile in metres, from 0.01 to 100000" (absent; 0.001;
  1000000; a string);
- "a triplanar layer gives its scales in metres ('TileMetres', 'FarTileMetres'), not 'Repeat' or 'FarRepeat'"
  (each of the two);
- "its 'FarTileMetres' is a number above its 'TileMetres', up to 100000" (under; equal; 1000000);
- "'TileMetres' and 'FarTileMetres' are the scales of a layer whose 'Projection' is "Triplanar"" (each of the
  two, on a layer of the coordinates);
- accepted: `"Projection": "UV"` written out; a triplanar layer with its two scales. 0 `VUID-`.

**`TangentFrame` from GLSL**: both materials compile and draw (0 `VUID-`, 0 `[Error]`), the cutout with its holes
and its shadow. No red, no blue: the columns are of length 1 and the normal comes back as (0, 0, 1) everywhere.
The crate is green on its sides and YELLOW on its top and on thin strips of its mouldings: that asset mirrors its
texture there. The box, whose coordinates are mirrored nowhere, is green on +X, +Y and +Z (and on -X and -Y in
the shade; -Z was lost in the haze of its pose).

**The terrain**: without forest and with it, exit 0, 0 `VUID-`, 0 `[Error]`. The forest is the one of before:
"=> 678121 trees (budget 750000) in 19874 cells, 20789 entities, 55365 instanced visuals and as many imposters
(switch at 150 m)", "=> woodland threshold 0.374078 for ~897936 standable nodes", "698732 by the ground". The
load traces "Layer 5 ('Rocks/Rocks020') ... does not take from its material: Reflection." and the same for layer
6: nothing about a scale, that material giving none. Three faces of 58 degrees photographed from 45 m and 15 m
with each reading (auto exposure, one capture each: pictures for the eye): on the coordinates the grain of the
rock runs down the slope, triplanar it does not.

## Observations

- The equality on the box proves the placement of the three planes and, on the lit faces (+X, +Y, +Z, -X), the
  normal: a mirrored or turned frame would move every brick, and a relief bent the wrong way would change the lit
  faces of the rock.
- **A tangent frame is not always right-handed**: where a mesh mirrors its texture, `cross(N, T) = -B`. The
  triplanar reading does not depend on it (it only needs the frame's transpose to be its inverse); a `surface()`
  written in GLSL must not assume it.
- First try of the proof shader: a variable named `flat`, a reserved word of GLSL. The engine answered with the
  compiler's line and drew the material in magenta, as stated in doc 46.

## Not run

The cost of a triplanar layer (the machine was not quiet); -Y and -Z of the box in direct light; a moving object;
a triplanar layer on a mesh whose normals are smoothed across an edge; macOS, Windows, AMD.

## References

- `docs/subsystems/graphics/63-layered-materials.md` § The triplanar layers; doc 46 (`TangentFrame`); the item
  `multi-layer-splat-material`.
