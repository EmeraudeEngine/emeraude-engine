---
id: 2026-12-29-rtx-3070-ti-heightfield-masks
title: Four painted masks on a terrain, their clipmap, and the layers they paint
date: 2026-12-29
kind: validation
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@248f354e + the working tree of the lot (the terrain demo's masks; not committed when run)
  emeraude-engine: develop@b2469f5d + the working tree of the lot (not committed when run)
  emeraude-base: develop@cde7bc5
  projet-alpha.data: main@28c3089 + one line of the working tree (the layer painted by the mask 0)
idle: false (a desktop with its usual applications; a load average of 1.4 to 2.0 between the launches, raised by each launch's own loading; no build, no gate and no other instance during a launch, one instance at a time)
supersedes: []
tags: [validation, terrain, heightfield, masks, clipmap, materials, layered-material, layer-rules, cost]
---

# Four painted masks on a terrain, their clipmap, and the layers they paint

## Goal

A terrain now owns four 8-bit masks (`Geometry::HeightfieldMasks`), read by the fragment program through a clipmap
laid on the levels of its heights, and a layer of a layered material names the mask which paints it (graphics docs
`64-heightfield-masks.md` and `63-layered-materials.md` § The painted masks). Questions: is a painted edge drawn
where it was painted, at every level the camera reads; does the clipmap follow the camera; does the stack order
hold; does the C++ side agree with the picture; did anything change for a material without a mask; what do the
masks cost.

## Setup

Window-less instances (1280 × 720), own configuration, cache and CEF folders, console 7780, MCP 17779,
`--disable-settings-autosave`, the journal in a scratch folder, `--set-vk-layers=VK_LAYER_KHRONOS_validation`
(`Insert instance layer "VK_LAYER_KHRONOS_validation"` read in each launch), except the cost launches (no layer,
`Core/Graphics/GPUProfiler/Enabled` in a settings copy).

The scene is the testbed's `terrain` (16 384 m a side, heights of 1 m, masks of 4 m: 4 097² points), always with
`day-duration=100000,start-phase=25`. Proof data added by `--add-data-directory`:

- an image of 4 097² pixels (one pixel per mask point), RGBA, with rectangles in metres from the centre of the
  terrain: red X 400 to 800, Z −300 to 300; green X −800 to −400, Z 100 to 700 and X 600 to 1 000, Z 200 to 500;
  blue X 400 to 800, Z −900 to −500 and X 400 to 500, Z −300 to −200; alpha X −800 to −400, Z −700 to −100. The
  testbed gives the red, the green and the blue to the masks 0, 1 and 2 and does not read the alpha;
- a proof stack of flat colours put in place of the terrain's own file for these launches: layer 0 blue (the
  ground), layer 1 green painted by the mask 1, layer 2 red painted by the mask 0, layer 3 green painted by the
  mask 2. No layer has a rule.

Launches:

1. **Edges** (`ground=layers,forest=false,sea=false,paint=<the image>`): the camera straight above a painted edge
   (free fly, tilted by half a metre along the edge), the mean colour of the four centre pixels read; the place
   where the colour flips is found by bisection between two points 8 m on each side, down to 0.25 m. From 1 500 m
   and from 6 000 m. Then eight points, read from 1 500 m.
2. **Walk** (same options): the camera moves across the painted zones in steps of 50 m at 1 500 m and of 100 m at
   6 000 m; at each stop the colour under it is compared with the layer the image and the stack order give. A stop
   within 16 m of an edge is left out.
3. **A forest and a painted zone** (`ground=layers,sea=false,paint=<the image>`, a stack of three layers: a blue
   ground, the store's grass without a rule, a flat green layer painted by the mask 1): the forest is planted, two
   pictures from 1 400 m above the two green rectangles.
4. **The floor of a forest** (`ground=layers`, the terrain's own six layers, no image): the forest writes a disc
   into the mask 0 under each tree. Against the same launch with the five layers of `28c3089`.
5. **The refusals and a mesh** (`light-and-shadow-debug` with proof materials): five wrong `Mask` values, a
   fractional one, a stack with a painted layer asked by `getLayeredMaterialLayersAt()` and drawn on a crate.
6. **Nothing else changed**: `terrain` with the five layers of `28c3089` (no mask) and with its default ground,
   five poses, against the launches of `2026-12-29-rtx-3070-ti-layered-material-rules-in-cpp` and
   `2026-12-29-rtx-3070-ti-layered-material-noise-and-far-scale`; `light-and-shadow-debug` with the proof
   materials of those lots, against the launch of the first one: the picture and the names of the shader binaries
   written in an empty cache folder (`<shader>_<hash of its source>`).
7. **An unknown image** (`ground=layers,paint=<a name the store does not have>`).
8. **Cost**: `forest=false,ground=layers` with the six layers (one painted, the masks uploaded) against the five
   layers of `28c3089` (no mask clipmap), three launches each, alternated; three poses, the frames counted over
   8 s three times, `getGPUTimings()` read at each pose.
9. `tools/mcp-conformance.py` on an instance with `ground=layers`.

## Results

Every launch: exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, "Log file closed properly". `[Error]` lines: none, but the
30 lines of the five refusals of launch 5, the 78 of the older refusals of launch 6 (as in its reference), and
those of launch 7.

**1. Edges.** "The painted zones 'LayerProof/Paint' (4097 x 4097) give 3 mask(s) to the ground." — "mask clipmap
uploaded (5120 KiB, 20 copies)".

| Edge | Painted at (m) | Found between (m), from 1 500 m | Error | Found between (m), from 6 000 m | Error |
|---|---|---|---|---|---|
| mask 0, X rising | 398 | 397.75 – 398.00 | −0.125 | 396.25 – 396.50 | −1.625 |
| mask 0, X falling | 802 | 801.75 – 802.00 | −0.125 | 802.50 – 802.75 | +0.625 |
| mask 0, Z rising | −302 | −302.00 – −301.75 | +0.125 | −300.75 – −300.50 | +1.375 |
| mask 0, Z falling | 302 | 302.00 – 302.25 | +0.125 | 301.50 – 301.75 | −0.375 |
| mask 1, Z rising | 98 | 98.00 – 98.25 | +0.125 | 99.75 – 100.00 | +1.875 |
| mask 1, Z falling | 702 | 702.00 – 702.25 | +0.125 | 701.00 – 701.25 | −0.875 |
| mask 1, X rising | −802 | −802.25 – −802.00 | −0.125 | −803.25 – −803.00 | −1.125 |
| mask 1, X falling | −398 | −398.25 – −398.00 | −0.125 | −398.00 – −397.75 | +0.125 |
| mask 2, Z rising | −902 | −902.25 – −902.00 | −0.125 | not asked | |

(A rectangle starts at an even metre and the mask is linear between two points 4 m apart: the half share is 2 m
before the first painted point, hence 398 for 400.)

| Point (X, Z) | Painted there | Colour read (R, G, B) | Layer expected |
|---|---|---|---|
| (700, 0) | mask 0 | 239, 28, 30 | 2, red |
| (700, 250) | masks 0 and 1 | 237, 41, 27 | 2 over 1, red |
| (900, 350) | mask 1 | 33, 241, 33 | 1, green |
| (450, −250) | masks 0 and 2 | 44, 238, 43 | 3 over 2, green |
| (600, −700) | mask 2 | 35, 242, 32 | 3, green |
| (−600, −400) | the alpha of the image, not read | 29, 28, 238 | 0, blue |
| (0, 0) | nothing | 24, 22, 228 | 0, blue |
| (−2 000, 3 000) | nothing | 16, 15, 147 | 0, blue |

**2. Walk.** 1 500 m: 73 stops compared, 73 agree, 6 left out. 6 000 m: 34 compared, 34 agree, 6 left out.

**3. A forest and a painted zone.** "678988 trees (budget 750000) in 10900 cells"; "7892 by the ground (another
layer than the forest floor shows most)". From above, the flat green region under the camera: 138 × 205 pixels for
the rectangle of 400 × 600 m, 26 268 pixels inside it (3 pixels off each side) of which 17 are not flat green, all
on its outline; 152 × 111 pixels for the one of 400 × 300 m, 15 330 pixels of which 55 are not flat green, all
within one pixel of its outline. Trees stand against the four sides of both.

**4. The floor of a forest.** With the painted layer and without it, the same forest: "678199 trees (budget
750000) in 18173 cells", "woodland threshold 0.405808", "520660 by the ground". With it: "forest floor painted
under the trees: 2246115 points of the ground's mask 0 (4 m apart), 13.3814 % of the map"; the material "holds 6
layer(s)".

**5. The refusals and a mesh.**

| File | `Mask` | Answer |
|---|---|---|
| `BadMaskRange` | 4 | refused: "its 'Mask' is one of the four masks of a surface, from 0 to 3" |
| `BadMaskNegative` | −1 | refused, the same |
| `BadMaskType` | "red" | refused, the same |
| `BadMaskTwice` | two layers name 1 | refused: "its 'Mask' already paints a layer under it (a mask paints one layer)" |
| `BadMaskTwiceGround` | the ground and a layer name 0 | refused, the same |
| `BadMaskFraction` | 1.5 | loaded, read as 1 (the integer reading of the foundation truncates) |

`getLayeredMaterialLayersAt("LayerProof/Painted", …)` (a blue ground, a green layer with an altitude rule, a red
layer painted by the mask 0; a material has no masks): at 2 m the green layer, share 1, the red one share 0; at
0.5 m the ground, share 1. A crate drawn with it: 11 530 pure pixels, 11 530 green, 0 red.

**6. Nothing else changed.**

- Meshes: 348 shader binaries on each side, 347 with the same name; the one which differs is
  `MaterialSurface Materials-LayerProofViewSize` (the unit which checks a material written in GLSL). The picture:
  mean difference 0.089, 20 pixels above 8 / 255, the largest 26.
- The terrain, rows 400 to 719 of the picture (the ground), against the earlier binary:

| Pose | Five layers without a mask: mean, pixels above 8 / 255, largest | Default ground: the same |
|---|---|---|
| start | 0.188, 0, 4 | 0.206, 0, 4 |
| down | 0.190, 0, 4 | 0.207, 0, 4 |
| eye | 0.205, 0, 3 | 0.347, 0, 4 |
| low | 0.181, 0, 3 | 0.208, 0, 3 |
| mid | 0.212, 0, 5 | 0.237, 1, 9 |
| high | 3.187, 34 714, 186 | 3.932, 38 295, 177 |

  The pose `high` shows the animated sea and the clouds in those rows: its largest regions of difference are in
  the sea; three launches of the default ground (three binaries of the lot) differ from each other there by
  44 374 to 81 561 pixels of the whole picture, three of the five layers by 40 596 to 62 826.
- The names of the shader binaries of a terrain all changed (165 on each side, 102 the same: those which are not
  a terrain's): the surface block of a heightfield has a new member and its set a new binding.

**7. An unknown image.** "The painted zones 'LayerProof/DoesNotExist' are not an image of the store !", "There is
no ground to stand the player on !", "Unable to create the built-in scene 'terrain' !", "Unable to load the
built-in scene 'terrain' !"; the application stays up without a scene and stops cleanly.

**8. Cost** (medians of three launches; the three values of each side in brackets).

| Pose | Scene pass, five layers, no mask (ms) | Scene pass, six layers, one painted (ms) | Frames per second |
|---|---|---|---|
| low | 1.027 [1.013, 1.027, 1.075] | 1.100 [1.082, 1.178, 1.100] | 160.2 → 161.0 |
| mid | 1.837 [1.837, 1.798, 1.865] | 1.947 [1.933, 1.971, 1.947] | 142.0 → 140.9 |
| down | 0.634 [0.653, 0.599, 0.634] | 0.637 [0.637, 0.650, 0.627] | 163.5 → 167.2 |

Video memory of the masks: 5 120 KiB, whatever the terrain's size (five clip levels of 512² texels of four bytes).

**9. MCP conformance.** "2405 checks passed, 0 failed."

## Observations

- The first formula written for the painted layers (`rule × (1 − authority) + mask`, the rules lowered where
  something is painted) was dropped on its first picture: in the fade of a painted border the rule of the layer
  underneath was already lowered while the paint did not cover it yet, and the GROUND showed as a ring around every
  painted patch. The painted layers are laid over the finished stack instead (doc 63 § The painted masks). The
  launches above are those of the final formula.
- The cost compares two stacks which differ by a layer AND by the masks: the two are not told apart. At the pose
  `low` the slowest launch without masks (1.075 ms) and the fastest with them (1.082 ms) are 0.007 ms apart: the
  difference there is at the edge of the spread of the launches; at the pose `mid` they are 0.068 ms apart.
- A store answers its default image for a name it does not know: the testbed asks `isResourceExists()` first. The
  first version of the lot painted the ground with that default image and reported nothing.
- An image loaded without an alpha comes with an opaque alpha: read as a mask it paints the whole terrain. The
  testbed reads three channels for that reason.
- The launches 1 to 6 ran on the engine sources as they are delivered; the testbed's `Terrain.cpp` then changed in
  two places only (the unknown image refused, the ground kept after its masks are accepted), and the launches 7
  to 9 ran after that.
- Not run: `CDLODTerrainResource::masksAt()` (no caller); a terrain seen from 12 km (the testbed's terrain is not
  drawn from there); macOS, Windows, the Intel and AMD devices; the mesh-shading surface.
- The captures folder of the application is back to its listing of before the lot (the pictures were copied to a
  scratch folder and deleted by their hash; the two files of the conformance tool by their creation time).

## References

- Item `docs/todo/multi-layer-splat-material.md` (the mask lot).
- Graphics docs `64-heightfield-masks.md`, `63-layered-materials.md` § The painted masks; saphir doc 19.
- Earlier runs: `2026-12-29-rtx-3070-ti-layered-material-rules-in-cpp`,
  `2026-12-29-rtx-3070-ti-layered-material-noise-and-far-scale`.
