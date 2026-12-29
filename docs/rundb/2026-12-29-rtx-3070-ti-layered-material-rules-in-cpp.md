---
id: 2026-12-29-rtx-3070-ti-layered-material-rules-in-cpp
title: The rules of a layered material moved to a value class and asked in C++, their agreement with the picture
date: 2026-12-29
kind: validation
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@0a1e5998 + the working tree of the lot (the terrain demo's forest)
  emeraude-engine: develop@83b13e6c + the working tree of the lot (not committed when run)
  emeraude-base: develop@cde7bc5
  projet-alpha.data: main@28c3089
idle: false (a desktop; a load average of 1.4 to 1.8 between the runs; no build, no gate and no other instance during a run, one instance at a time)
supersedes: []
tags: [validation, materials, layered-material, layer-rules, noise, terrain, console]
---

# The rules of a layered material moved to a value class and asked in C++, their agreement with the picture

## Goal

The rule of each layer, the noises and the blend of `Material::LayeredResource` moved to a value class,
`Material::LayerRules`, which writes their GLSL and answers the same question in C++ for a point (graphics doc
`63-layered-materials.md` § The rules asked in C++). Three questions: did the move change the generated program;
does the C++ side agree with what the fragment program draws; does the testbed's terrain plant its forest with it
without changing its default ground?

## Setup

Window-less instances (1280 × 720), own configuration, cache and CEF folders, console 7780, MCP 17779,
`--disable-settings-autosave`, the journal in a scratch folder, `--set-vk-layers=VK_LAYER_KHRONOS_validation`
(proven inserted in each launch).

1. **The move** (the binary with `LayerRules`, before the forest was touched), against the runs of
   `2026-12-29-rtx-3070-ti-layered-material-noise-and-far-scale` (the binary of engine `83b13e6c`):
   - the testbed's `terrain`, `day-duration=100000,start-phase=25,forest=false,ground=layers`, an empty cache
     folder, five poses in free fly; the shader binaries the launch wrote are named `<shader>_<hash of its
     source>.bin`: the two listings are compared;
   - `light-and-shadow-debug` with a scratch data directory: the 13 malformed files and the 2 accepted ones of that
     earlier run loaded by name, three crates added.
2. **The agreement** (`terrain`, default ground, no forest, a scratch data directory): a sphere of radius 1 (192 ×
   96 quads, smooth normals) added by the console at (0, 400, 0) with a scale of 20, drawn with a layered material
   of six layers whose materials are three flat colours (roughness 1, no texture: red, green, blue), slices of
   512²:

   | Layer | Colour | Rule |
   |---|---|---|
   | 0 | red | the ground |
   | 1 | green | altitude 392 to 408, feathers 3 and 3, moved by a noise (amplitude 4, scale 6, seed 11) |
   | 2 | blue | slope 0 to 35, feather 10 above, moved by a noise (amplitude 8, scale 5, seed 12) |
   | 3 | red | `Noise` (scale 7, 4 octaves, seed 13) from 0.55 to 1, feather 0.06 below |
   | 4 | blue | slope 120 to 180, feather 12 below, times `Noise` (scale 9, 2 octaves, seed 14) from 0 to 0.6, feather 0.1 above |
   | 5 | green | altitude above 414, feather 2 below, times slope 0 to 20, feather 5 above |

   Three views in free fly, the eye 70 m from the centre and looking at it: from the side (elevation 0°), from
   above (50°), from below (−40°). For each picture: the ray of a pixel is built from the eye and the forward
   direction the testbed's `getOrientation()` answers and from the camera's vertical field of view (84.999°: 392.88
   pixels of focal length); its first intersection with the sphere gives a world position and a normal;
   `Core.RendererService.getLayeredMaterialLayersAt("LayerProof/Twin", x, y, z, nx, ny, nz)` is asked for it; the
   shares it answers are summed per colour and the largest sum is compared with the strongest channel of the
   pixel. One pixel in two in each direction, inside 0.9 of the sphere's radius (8727 points a view); a pixel
   whose strongest channel is under 12 / 255 is left out. Control: the same with the picture mirrored (one point in
   eight). The outline of the sphere found in the picture is compared with the one the camera's numbers predict.
3. **The forest**: `terrain`, `day-duration=100000,start-phase=25`, with `ground=layers` and with the default
   ground, five poses each.

## Results

1. The move:
   - terrain, `ground=layers`: exit 0, 0 `VUID-`, 0 `[Error]`, the journal closed; "holds 5 layer(s) in three array
     textures of 1024 texels a side"; **165 shader binaries in both runs, the same 165 names** (so the same 165
     source hashes), and the same list of shader names and byte sizes in the two journals;
   - pictures against the earlier run:

     | Pose | Mean difference | Pixels above 16 / 255 | Largest |
     |---|---|---|---|
     | eye | 0.027 / 255 | 0 | 2 |
     | low | 0.080 | 0 | 12 |
     | mid | 0.077 | 0 | 8 |
     | high | 1.349 | 11 593 | 159 |
     | down | 0.087 | 0 | 4 |

     ("high" shows the sea: its moving waves were the whole difference in the earlier run too.)
   - the refusals: exit 0, 0 `VUID-`, 78 `[Error]` lines in both runs, the same answers of the 15 loads, the same 26
     distinct reasons word for word; the three pictures 0.08 to 0.11 / 255 from the earlier ones (2 pixels above
     16 / 255).
2. The agreement (exit 0, 0 `VUID-`, 0 `[Error]`; 9.3 ms per console call):

   | View | Points read | Agree | Too dark, left out | Disagreements: pixels to the colour asked (median, 95th centile, largest) |
   |---|---|---|---|---|
   | side | 8727 | 8707 (99.77 %) | 0 | 1.0, 1.0, 1.0 |
   | above | 8727 | 8714 (99.85 %) | 0 | 1.0, 1.0, 1.0 |
   | below | 7034 | 6927 (98.48 %) | 1693 | 4.1, 13.4, 17.0 |

   - Side and above: every one of the 33 disagreements is one pixel away from a pixel of the colour asked, and the
     lead of that colour over the next in the answer is small (median 0.11 and 0.05 of a share): points on a border.
   - Below, by the strongest channel of the pixel: 12 to 25 / 255: 3407 points, 96 disagreements (94 of them a
     point answered blue and seen red); 25 to 40: 1329 points, 5; 40 to 80: 387 points, 4; above 80: 1911 points, 2.
   - Per dominant layer answered, side view: 1031, 4146, 0, 2478, 1072, 0 points (layers 0 to 5); view from above:
     680, 867, 769, 5151, 0, 1260; view from below: 492, 1558, 0, 1627, 3357, 0. Every layer is the dominant one
     somewhere.
   - Control, the picture mirrored: 55.5 %, 77.8 %, 71.2 % of agreement.
   - The outline: predicted centre (640, 360) and radius 117.13 pixels; found in the view from above (640.05,
     359.95) and 116.38 (673 outline points); the two other views have a dark lower part and their fit is not
     usable ((639.59, 357.58) and 115.02 from the side; no fit from below).
   - The answer at the top of the sphere: slope 0, layer 5 with a mask and a share of 1, every other share 0.
3. The forest (both: exit 0, 0 `VUID-`, 0 `[Error]`, the journal closed):

   | | Default ground | `ground=layers` |
   |---|---|---|
   | Trees (budget 750 000) | 682 602 | 678 199 |
   | Cells | 13 046 | 18 173 |
   | Standable nodes | about 1 816 464 | about 1 036 800 |
   | Woodland threshold | 0.485292 | 0.405808 |
   | Nodes left bare by the ground | 0 | 520 660 |

   Looked at, `ground=layers`: the trees stand on the grass; an earth patch on a slope is bare and the edge of the
   wood follows its border.

A first pass of the agreement placed the rays from the outline of the sphere found in the picture instead of the
camera's field of view: 99.3 % from above, 95.4 % from the side (disagreements up to 4 pixels from the colour
asked), no usable outline from below. The fit is biased wherever the lower part of the sphere is dark; the pass above
replaces it.

**After the corrections of the gate** (the same day, the same heads, the working tree as delivered: the signatures
of `LayerRules` with named structures, a refused rule which leaves no noise behind, no change of an operation), on a
new Release build (exit 0, 0 warning):

- the agreement again: side 8708 / 8727 (99.78 %), above 8714 / 8727 (99.85 %), below 6927 / 7034 (98.48 %,
  1693 left out), mirrored control 55.5 / 77.8 / 71.2 %; exit 0, 0 `VUID-`, 0 `[Error]`. The answers of the C++
  side are the same, point by point, as before the corrections: 8727 of 8727, 8727 of 8727, and 7031 of the 7031
  points of the view from below read in both runs (6 points are on one side only of the darkness threshold);
- the two series of refusals (the one of the first file format, the one of the noise): exit 0, 0 `VUID-`, 96 and
  78 `[Error]` lines, the same reasons word for word as the earlier runs of each series (14 and 13 materials),
  but the one sentence reworded by this lot ("'Rule' of layer N … is refused: it is an array of 8 terms at most");
- the forest with `ground=layers`: 678 199 trees in 18 173 cells, 520 660 nodes left bare by the ground, the same
  numbers; exit 0, 0 `VUID-`, 0 `[Error]`;
- `tools/mcp-conformance.py` on `light-and-shadow-debug`: 2405 checks passed, 0 failed; then the new command by
  hand: a point on flat ground answered; a zero normal, a material which is not loaded, a material refused at its
  load, a `nan` argument and a missing argument each refused with their sentence; a point at 1e30 answered (the
  noises read cell 0 there).

Captures: 45 added by the launches (two of them by the conformance bench), 45 deleted (each proven by its sha256,
the bench's two by the listing of before and their creation time), the folder back to its listing of before.

## Observations

- The move is a move: no shader source changed.
- The two sides agree wherever the picture can be read. The view from below is lit by the bounce of the ground
  only (the sun was low): a blue surface there has almost no blue light to reflect, and its strongest channel
  becomes the red of the specular part. That is a limit of reading a class from a lit picture, not a disagreement
  of the rules; a white light under the sphere would settle it and was not set up.
- What the comparison does not cover: a layer with a height map (flat colours have a neutral height, which is also
  what the C++ side assumes, so the shares are comparable here and would not be across a textured border); the
  footprint of the pixel (at 70 m no octave fades); a slope read from a relief's level of detail.
- With `ground=layers` the grass covers 57 % of the ground a tree could stand on; the budget's threshold adapts,
  so about as many trees stand in more cells (the woods spread over the grass they are left with).
- The default ground's forest is not compared with the binary of before (no earlier count was kept): its code path
  is the former one when the ground is not layered, and it leaves 0 node bare by the ground.

## References

- `docs/subsystems/graphics/63-layered-materials.md` (§ The rules asked in C++, § Proof).
- `docs/todo/multi-layer-splat-material.md`.
- `docs/rundb/2026-12-29-rtx-3070-ti-layered-material-noise-and-far-scale.md` (the runs the move is compared
  with).
