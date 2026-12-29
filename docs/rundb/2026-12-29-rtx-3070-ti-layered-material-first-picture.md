---
id: 2026-12-29-rtx-3070-ti-layered-material-first-picture
title: The layered material, first picture on a terrain, its refusals and its cost against one material
date: 2026-12-29
kind: measurement
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics adapters (operating system): 2 | 'GA102 [GeForce RTX 3070 Ti]' (vendor 0x10de, device 0x2207, driver nvidia 620.70.10) | 'Raptor Lake-S GT1 [UHD Graphics 770]' (vendor 0x8086, device 0xa780, driver i915)"
build: Release
heads:
  projet-alpha: main@9feb5710 + the working tree of the lot (the `ground` option of the terrain demo)
  emeraude-engine: develop@0cd0cfc6 + the working tree of the lot (not committed when measured)
  emeraude-base: develop@cde7bc5
  projet-alpha.data: main@f10eeb6 + the file of the layered ground
idle: false (a desktop with a browser and two chat applications; GPU at 1 to 16 % before the runs; no build, no gate and no other instance during a run; one instance at a time)
supersedes: []
tags: [measurement, materials, layered-material, array-texture, terrain, cost]
---

# The layered material, first picture on a terrain, its refusals and its cost against one material

## Goal

`Material::LayeredResource` (graphics doc `63-layered-materials.md`) is new: does it load, create its three array
textures and draw without a validation error, on a mesh and on a terrain; is every malformed file refused with its
reason; what does it cost against the single standard material the terrain had?

## Setup

A window-less testbed instance (headless swap chain, 1280 × 720) with its own configuration, cache and log folders,
settings autosave off; the texture cache shared with earlier runs. Every launch but the cost ones:
`--set-vk-layers=VK_LAYER_KHRONOS_validation`, the layer proven loaded
(`Insert instance layer "VK_LAYER_KHRONOS_validation"`).

- **A mesh**: `--load-demo light-and-shadow-debug`, then `addMesh()` of a crate whose mesh file names
  `"MaterialType": "MaterialLayeredResource"`, from a data directory added for the run; camera exposure pinned at
  f/16, 0.008 s, ISO 100. The stack: sand; grass from 0.9 m (fade 0.2); earth from 1.35 m (fade 0.1); rock on slopes
  above 60° (fade 20°) up to 1.1 m (fade 0.2).
- **The refusals**: the same demo; fifteen malformed files and three accepted ones loaded one after the other with
  `Core.ResourcesManagerService.loadResource("MaterialLayeredResource", name)`, then three crates added (the fullest
  stack, a refused one, the four-layer one).
- **A terrain**: `--load-demo terrain --demo-options day-duration=100000,start-phase=25,forest=false,ground=layers`
  (five layers of 1024²: sand, grass, earth, rock on the slopes, rock on the summits), free fly, five poses from
  (0, 310.28, 0), each waited 6 s; the same without `ground=layers`.
- **The cost**: the two terrain launches above WITHOUT the validation layer and with
  `Core/Graphics/GPUProfiler/Enabled` true in the settings copy; three poses in free fly; per pose, the statistics
  cleared, then three windows of 8 s between two readings of `renderedFrame`, then `getGPUTimings()`. Three launches
  of each side, alternated (one material, layered, layered, one material, one material, layered).
  Poses: A `setPosition(0, 350.276, 0)` `lookAt(200, 290.276, 200)`; B `setPosition(0, 510.276, 0)`
  `lookAt(900, 210.276, -400)`; C `setPosition(0, 330.276, 0)` `lookAt(10, 290.276, 10)`.

## Results

- **Mesh**: exit 0, 0 `VUID-`, 0 `[Error]`, the journal closed. First launch on that cache:
  `Compressed 1024x1024 texture to BC5 (11 mip levels, 1365 KB).` 4 times, `... to BC7 ...` 8 times;
  `The layered material 'LayerProof/Stack' holds 4 layer(s) in three array textures of 1024 texels a side.`;
  `Layer 3 ('Rocks/Rocks020') of the layered material 'LayerProof/Stack' does not take from its material: Reflection.`
  The picture: on the vertical faces, rock at the foot, a grass band, earth above.
- **Refusals**: exit 0, 0 `VUID-`; fifteen materials failed, each with one line naming its reason:

  ```
  The resource file "<data>/Materials/LayerProof/NotObject.json" does not hold a JSON object !
  The layered material 'LayerProof/NoLayers' is refused: its 'Layers' is an array of one layer at least !
  The layered material 'LayerProof/EmptyLayers' is refused: its 'Layers' is an array of one layer at least !
  The layered material 'LayerProof/TooManyLayers' is refused: it stacks more than 16 layers !
  The layered material 'LayerProof/BadSlice' is refused: its 'SliceSize' is 512, 1024 or 2048 !
  The layered material 'LayerProof/BadDepth' is refused: its 'BlendDepth' is a number from 0.01 to 1 !
  Layer 0 of the layered material 'LayerProof/UnknownMaterial' is refused: its 'Material' is not a material of the store !
  Layer 0 of the layered material 'LayerProof/ShaderLayer' is refused: its 'Material' is not a standard material (a layer has no surface function and no layers of its own) !
  Layer 0 of the layered material 'LayerProof/SelfLayer' is refused: its 'Material' is not a standard material (a layer has no surface function and no layers of its own) !
  Layer 0 of the layered material 'LayerProof/BadRepeat' is refused: its 'Repeat' is a number above 0, up to 4096 !
  Term 0 of the rule of layer 1 of the layered material 'LayerProof/BadType' is refused: its 'Type' is 'Slope' (degrees) or 'Altitude' (metres) !
  Term 0 of the rule of layer 1 of the layered material 'LayerProof/BadBand' is refused: its 'Min' and 'Max' are two numbers, the first not above the second !
  Term 0 of the rule of layer 1 of the layered material 'LayerProof/NanBand' is refused: its 'Min' and 'Max' are two numbers, the first not above the second !
  Term 0 of the rule of layer 1 of the layered material 'LayerProof/BadFeather' is refused: its 'FeatherMin' and 'FeatherMax' are numbers, 0 or more !
  The 'Rule' of layer 1 of the layered material 'LayerProof/TooManyTerms' is an array of 8 terms at most !
  ```

  Accepted: `'LayerProof/Full' holds 16 layer(s) in three array textures of 512 texels a side.` (16 layers, 8 terms
  on fifteen of them: 137 words), `'LayerProof/RuleOnGround' holds 1 layer(s)` with
  `Layer 0 of the layered material 'LayerProof/RuleOnGround' is the ground, drawn everywhere: its 'Rule' is ignored.`
  The crate of the refused material fails to load
  (`The resource 'LayerProof/CrateBadType' (MeshResource) fails: its dependency 'LayerProof/BadType' (MaterialLayeredResource) failed.`);
  the two others are drawn. Texture report: `Layered/LayerProof/Full/{Albedo,Normal,Data}` BC7_SRGB / BC5_UNORM /
  BC7_UNORM, 512, 16 layers, 10 levels, 5.375 MiB each; `Layered/LayerProof/Stack/…` 1024, 4 layers, 11 levels,
  5.3438 MiB each; `Layered/LayerProof/RuleOnGround/…` 512, 1 layer, 0.33545 MiB each.
- **Terrain, layered**: exit 0, 0 `VUID-`, 0 `[Error]`;
  `The layered material 'Grounds/TerrainLayers' holds 5 layer(s) in three array textures of 1024 texels a side.`;
  no slice compressed (the cache held the four materials' slices from the mesh run; the fifth layer is the fourth's
  material). Texture report: `Layered/Grounds/TerrainLayers/{Albedo,Normal,Data}`, 1024, 5 layers, 11 levels,
  6.6797 MiB each; 23 textures, 242.91 MiB. Pictures looked at: a pale sand band along the shore and the sea bed,
  grass on the gentle ground, brown earth on the slopes, grey rock on the cliffs and on the summits.
- **Terrain, one material** (the default): exit 0, 0 `VUID-`, 0 `[Error]`; 23 textures, 226.21 MiB; the ground of
  before at the same five poses.
- **Cost**, frames per second (three windows of 8 s per launch):

  | Pose | One material, launch 1 / 2 / 3 | Layered, launch 1 / 2 / 3 |
  |---|---|---|
  | A | 173.5 173.6 173.6 / 175.7 173.9 172.9 / 173.6 173.5 173.3 | 169.8 169.8 169.8 / 171.2 170.6 170.7 / 168.4 168.4 168.4 |
  | B | 167.5 167.6 167.4 / 164.4 164.6 164.5 / 164.9 164.9 164.9 | 154.7 154.7 154.6 / 155.4 155.5 155.5 / 153.3 153.4 153.3 |
  | C | 171.5 171.6 171.6 / 170.7 170.8 170.7 / 170.6 170.5 170.6 | 171.8 171.9 171.9 / 173.9 174.0 173.9 / 171.2 171.3 171.3 |

  GPU time, average of a launch, milliseconds:

  | Pose | Zone | One material, launch 1 / 2 / 3 | Layered, launch 1 / 2 / 3 |
  |---|---|---|---|
  | A | `Frame` | 3.884 / 3.886 / 3.857 | 4.039 / 3.988 / 4.073 |
  | A | `ScenePass` | 0.679 / 0.685 / 0.653 | 0.856 / 0.857 / 0.875 |
  | A | `DeferredLights` | 0.240 / 0.230 / 0.224 | 0.220 / 0.228 / 0.238 |
  | B | `Frame` | 4.275 / 4.427 / 4.343 | 4.780 / 4.747 / 4.828 |
  | B | `ScenePass` | 0.931 / 0.945 / 0.946 | 1.395 / 1.398 / 1.418 |
  | B | `DeferredLights` | 0.263 / 0.261 / 0.280 | 0.251 / 0.263 / 0.273 |
  | C | `Frame` | 3.944 / 4.004 / 3.961 | 3.924 / 3.883 / 3.963 |
  | C | `ScenePass` | 0.470 / 0.453 / 0.457 | 0.493 / 0.486 / 0.493 |
  | C | `DeferredLights` | 0.259 / 0.249 / 0.247 | 0.265 / 0.261 / 0.265 |

- The cost launches ran on the binary before a restructuring of the slice composition (no change of the generated
  GLSL but its comments, which lost the names of the materials); the proof launches were run again after it: same
  verdicts, and no slice compressed again on the cache the first binary had filled.
- Captures: every picture taken was copied and deleted by its hash; the captures folder is back to its listing of
  before.

## Observations

- The cost follows what the screen holds: nothing measurable where one layer fills it (C), +0.46 ms of scene pass
  where a kilometre of relief shows every border (B). `DeferredLights` does not move: the lighting reads the
  G-buffer, whatever wrote it.
- Measured at 1280 × 720 only: the scene pass scales with the pixels drawn.
- The borders between layers are sharp level lines and the repetition of each texture shows from afar: expected of
  a rule without a noise term (doc 63 § Known gaps), stated to the owner with the picture.
- The sky of that demo is brown and its sea shows a regular pattern from 600 m up, with both grounds: not this lot.

## References

- Item `docs/todo/multi-layer-splat-material.md`; graphics docs `63-layered-materials.md`, `62-array-textures.md`,
  `61-the-family-level-of-the-materials.md`.
- Earlier runs: `2026-12-29-rtx-3070-ti-surface-program-shared-functions`,
  `2026-12-29-rtx-3070-ti-array-image-shared-by-two-textures`.
