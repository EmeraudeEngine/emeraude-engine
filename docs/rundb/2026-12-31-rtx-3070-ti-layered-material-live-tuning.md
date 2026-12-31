---
id: 2026-12-31-rtx-3070-ti-layered-material-live-tuning
title: The numbers of a layered material changed while it is drawn
date: 2026-12-31
kind: validation
machines:
  - hardware: "Desktop, Intel Core i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@8c64dd82
  emeraude-engine: develop@ee59deab with the change which carries this file (the live tuning of a layered material)
  emeraude-base: develop@1fd32bb
  projet-alpha.data: main@7838898
idle: true
supersedes: []
tags: [validation, materials, layered-material, console, mcp, live-tuning, terrain]
---

# The numbers of a layered material changed while it is drawn

## Goal

Does `setLayeredMaterialNumber()` change what is drawn AND what the C++ side answers, without a compilation; does
bringing the numbers back give the picture and the definition of before; is every change the reader of the file
refuses refused with its sentence, nothing changed? (Graphics doc 63 § The live tuning; owner, 2026-12-31: "Une
liste + un réglage", "Export JSON à recopier".)

## Setup

- The testbed's demo `terrain`, options `forest=false,start-phase=25,day-duration=100000`, window-less (1280 × 720),
  the validation layer proven inserted, its own configuration, cache and CEF folders, the console on a port of its
  own. The lighting lane selected was the ray-traced one.
- The material `Grounds/TerrainLayers` (seven layers, a wetness with a sheet, a variation).
- The body 22 m above the ground at X 782, Z 1752, looking at the ground at X 770, Z 1738; the exposure pinned
  at f/8, 0.0026 s, ISO 100 (`Camera.setExposure`); 6 s waited after the pose, 2 s after a change, 3 s after the
  way back.
- Pictures compared on their land part alone, the columns 700 to 1279 (417 600 pixels): the sea, on the left, moves
  from one picture to the next (92 576 pixels of the whole frame beyond 8 / 255 between two pictures of before).
- The series, in one launch: the list; two pictures of before; `Layers/0/Repeat` 1 → 4; `Layers/1/Rule/0/Max`
  204 → 230; `BlendDepth` (not in the file) 0.35, `Wetness/Sheet/Depth` 0.2 → 0.3, `Variation/Amplitude` 0.18 → 0.4;
  the definition answered; every number brought back (`BlendDepth` to 0.2, its default); the definition answered
  again and compared with the file; then 32 changes, most of them to be refused.
- A first launch of the same series with the automatic exposure is not kept for the pictures (the way back was read
  3 s after a change of the scene's brightness: mean difference 1.844 against 0.273 between two pictures of
  before, 0 pixel beyond 8 / 255); its answers are the same.
- A third launch ran the MCP conformance bench alone.
- A fourth launch ran the series again on the binary of the change as it is committed: between the second and the
  fourth, `LayeredResource::compose()` and `parseLayer()` were cut into stages and the walk of the numbers rewritten
  (the gate's findings), nothing of what they do. Another window-less instance of the testbed (a physics bench of
  another work lane) ran beside that fourth launch: its pictures are compared, not measured.

## Results

The pictures, against the first picture of before (land part):

| Picture | Pixels beyond 8 / 255 | Mean absolute difference | Largest |
|---|---|---|---|
| before, again | 0 | 0.134 | 4 |
| `Layers/0/Repeat` = 4 | 311 145 | 13.647 | 98 |
| + `Layers/1/Rule/0/Max` = 230 | 417 437 | 69.025 | 148 |
| + `BlendDepth`, sheet depth, variation amplitude | 417 442 | 63.355 | 143 |
| every number brought back | 0 | 0.145 | 4 |

The shares at the point looked at (X 770, Z 1738, altitude 211.86 m), per layer (mud, sand, grass, forest floor,
gravel, rock, rock):

| When | `getGroundLevel()` | `getLayeredMaterialLayersAt()` |
|---|---|---|
| before | 1, 0, 0, 0, 0, 0, 0 | 1, 0, 0, 0, 0, 0, 0 |
| `Layers/0/Repeat` = 4 | 1, 0, 0, 0, 0, 0, 0 | not asked |
| `Layers/1/Rule/0/Max` = 230 | 0, 1, 0, 0, 0, 0, 0 | 0, 1, 0, 0, 0, 0, 0 |
| brought back | 1, 0, 0, 0, 0, 0, 0 | not asked |

- `listLayeredMaterialNumbers()`: 76 numbers; `SliceSize` and the two `Mask` are not among them.
- The definition answered after the way back equals the file, value for value, plus `"BlendDepth": 0.2`.
- A change to the value a number already has answers the number, nothing done.
- Answers of the changes tried afterwards (the command prefixes each with `The layered material
  'Grounds/TerrainLayers' keeps its '<path>': `):

| Path = value | Answer |
|---|---|
| `Layers/0/Repeat` = 0, = 5000 | `layer 0: its 'Repeat' is a number above 0, up to 4096.` |
| `Layers/0/FarRepeat` = 2, = 0 | `layer 0: its 'FarRepeat' is a number above 0 and under its 'Repeat'.` |
| `Layers/9/Repeat` = 2, `Layers/x/Repeat` = 2 | `'9' is not the rank of one of the 7 there (the first is 0).` (and `'x'`) |
| `Layers/0/Material` = 2, `Layers` = 2 | `what the path names is not a number.` |
| `Nothing/There` = 2 | `the definition of the material has no 'Nothing' there.` |
| `SliceSize` = 512, `Layers/3/Mask` = 1 | `this number is read once, when the material is created: write it in the file and load the material again.` |
| `Layers/1/Rule/0/Noise/Scale` = 40 (a noise layer 2 shares) | `with this value the program of the material changes, not its numbers alone (a relief, a far scale, a variation or a sheet of water which appears or disappears, a noise several terms share which one of them leaves): write it in the file and load the material again.` |
| `Layers/2/Rule/0/Noise/Octaves` = 2.5 (added) | the same sentence |
| `Layers/2/Rule/0/Noise/Octaves` = 9 | `term 0 of the rule of layer 2: its noise has 'Octaves' from 1 to 4.` |
| `Layers/1/Rule/0/Min` = 500 | `term 0 of the rule of layer 1: its 'Min' and 'Max' are two numbers, the first not above the second.` |
| `Layers/1/Rule/0/FeatherMax` = -1 | `term 0 of the rule of layer 1: its 'FeatherMin' and 'FeatherMax' are numbers, 0 or more.` |
| `Variation/Amplitude` = 2 | `its 'Variation' has an 'Amplitude' from 0 to 1.` |
| `Wetness/Sheet/Depth` = 0, = 9 | `the 'Sheet' of its 'Wetness' is a JSON object whose 'Depth' is a number of metres above 0, 4 at most.` |
| `Layers/0/ReliefDepth` = 0.02, `Layers/5/ReliefDepth` = 5 (added) | `the relief of a layer goes no deeper than the deepest relief the file gave the stack, which bounds the surfaces drawn with the material: write it in the file and load the material again.` |
| `ParallaxIterations` = 99 | `its 'ParallaxIterations' is a count from 0 to 64.` |
| `BlendDepth` = 7 | `its 'BlendDepth' is a number from 0.01 to 1.` |
| `Bogus` = 1, `Layers/0/Bogus` = 1 | `this number changes nothing of a material in use: nothing reads it.` |
| `Layers/2/Rule/3/Scale` = 90 (a noise of one term), `Variation/Amplitude` = 0, `Wetness/Sheet/Roughness` = 0.2 (added), `Layers/5/TileMetres` = 8, `Layers/0/Porosity` = 0.5 (added), `ParallaxIterations` = 12 (added), `FarTileSize` = 0.05 | accepted, the number answered |

- A material name which is not loaded, the three commands: `No loaded layered material is named 'Grounds/NoSuch'.
  Loaded: 'Grounds/TerrainLayers'.`
- Each launch: exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`, the journal closed properly.
- The fourth launch against the second: the same 187 files in the shader cache, named by the source they are
  compiled from; the same answers, line for line; the same values read back; each of the six pictures against its
  twin, 0 pixel beyond 8 / 255 (mean absolute difference 0.116 to 0.27). Inside the fourth: before / again 0 pixel
  (0.136), `Layers/0/Repeat` 311 124, the rule bound 417 436, brought back 0 pixel (0.136).
- MCP conformance: `2554 checks passed, 0 failed.` (2535 before the three commands).

## Observations

- A whole value is answered as an integer (`"value":4` where the file writes `1.0`): what reads a real number reads
  it the same.
- `Layers/2/Rule/0/Noise/Octaves` = 2.5 is answered by the sentence of the program which changes, not by the
  reader's: the reader of a noise takes a count which is not whole as another noise. Not looked into.
- With a scale of 4 the mud looks coarser at this distance, not finer: its far scale takes over sooner (a tile four
  times smaller on the screen). The same picture a file with that number gives, by construction (one reader, one
  composition); no launch on such a file was made to compare.
- The testbed's file has no `ReliefDepth` in metres: its reliefs come from its materials, and none can be tuned
  (doc 63 § Known gaps).

## References

- Graphics doc 63 § The live tuning, § Known gaps; `docs/ai-runtime-control.md` (the three commands).
- Item `docs/todo/multi-layer-splat-material.md`, point 6.
