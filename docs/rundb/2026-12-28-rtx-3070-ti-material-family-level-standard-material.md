---
id: 2026-12-28-rtx-3070-ti-material-family-level-standard-material
title: The standard material moved onto the family level, compared pictures on four scenes, RTX 3070 Ti
date: 2026-12-28
kind: ab
machines:
  - hardware: "Intel i9-14900K, 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@46a0a6d7
  emeraude-engine: develop@672706f6 ("before"), develop@672706f6 with the family level `Material::Abstract` and the five material classes moved onto it, uncommitted at the time of the run ("after")
  emeraude-base: develop@cde7bc5
idle: true (load average 1.2 at the start of the first series, 1.0 at the start of the second, 0.8 at the end; no build, no gate, no other instance; during the series: text files read and written, one `git fetch` of three repositories; pictures alone, no timing)
supersedes: []
tags: [materials, refactoring, family-level, standard-material, parallax, mesh-shaders, flush, taa]
---

# The standard material moved onto the family level, compared pictures on four scenes

## Goal
`StandardResource` loses its own copy of the GPU plumbing and inherits it from `Material::Abstract` (graphics doc
`61-the-family-level-of-the-materials.md`). Its components, the count of parallax layers and the UV transforms are
prepared by `prepareCreation()`, its layout is keyed by `descriptorSetLayoutIdentifier()` and declared by
`declareDescriptorSetLayout()`, its textures are written by `writeDescriptorSet()`, `releaseCreation()` brings it back
to a neutral material. Does any picture change: with parallax occlusion mapping, with mesh shaders (the block and the
height map read by the mesh stage), with materials created while the scene is drawn, on a forest, and when a value
changes on every frame?

## Setup
Two binaries: the build of `develop@672706f6` kept aside ("before"), the build of the working tree ("after"). Four
scenes of projet-alpha, each launched in the order before, after, before, after, the same script:

```
./projet-alpha --load-demo <demo> [--demo-options <options>] --disable-settings-autosave \
  --enable-log=<scratch>/journal.log --config-directory=<scratch>/cfg --cache-directory=<scratch>/cache \
  --cef-cache-directory=<scratch>/cef --enable-remote-console=7780 --enable-mcp=17779 \
  --set-vk-layers=VK_LAYER_KHRONOS_validation --window-less
```

`VK_LOADER_DEBUG=layer` (the layer's insertion read in the log), a copy of the settings (`LightingLane = Auto`), the
texture cache linked. After the settle: the exposure pinned, the commands "before", sixteen
`Core.RendererService.screenshot()` 0.6 s apart (1280 × 720), the live commands and their wait, sixteen more,
`Core.shutdown()`. `M` is `Core.SceneManagerService`.

| Scene | Options | Settle | Exposure | Before | Live, then its wait |
|---|---|---|---|---|---|
| `relief`, parallax | `technique=parallax` | 12 s | `Camera.setExposure(Head, Eyes, 8, 0.0035, 100)` | — | first series: `M.addMesh("Furnitures/Crate", "LiveCrate", -1.2, 0.5, 3.5, 1.0)`, `M.addMesh("Items/Emerald", "LiveEmerald", 1.0, 0.6, 3.0, 1.0)`; second series: `M.addMesh("Furnitures/Crate", "LiveCrateA", -0.7, 0.5, 2.0, 1.0)`, `M.addMesh("Furnitures/Crate", "LiveCrateB", 0.9, 0.5, 2.9, 1.0)`; 10 s |
| `relief`, mesh shaders | `technique=mesh-shaders` | 12 s | the same | — | the same two series |
| `terrain` | `day-duration=100000,start-phase=25` | 25 s | `Camera.setExposure(Head, Eyes, 8, 0.008, 100)` | — | — (it moves: statistics) |
| `labyrinth` | — | 15 s | the demo's own (manual: f/2.8, 1/30 s, ISO 400) | `M.Act.setPosition(-6, 0.01, 67.4)`, `M.Act.lookAt(-6, 3.94, 66)`, 3 s | `M.SpotLight.setEnabled(LabyrinthLamp576, LabyrinthLamp, false)`; 4 s |

- **`relief`**: one ground filling the picture, one standard material (colour, normal, height). `technique=parallax`
  takes the count of parallax layers from the settings in `prepareCreation()`. With `technique=mesh-shaders` the mesh
  stage reads the block and the height map: the layout's identifier carries `MeshBinding<n>` and the stages of both
  bindings include the mesh stages (`Mesh shaders detected and enabled (VK_EXT_mesh_shader): task stage yes, multiview
  yes, at most 256 vertices and 256 primitives per mesh workgroup.` in the log of both binaries). The meshes added live
  are the application's (`Furnitures/Crate`: the standard material `Woods/Wood010`; `Items/Emerald`: the default
  standard material): their materials are created while the scene is drawn.
- **`terrain`**: the ground, the forest (alpha-tested leaves, wind), the octahedral imposters, the sea, the clouds.
  Two launches of each binary first, then two more (a scene which moves needs more than two launches to tell its
  noise): four launches of each.
- **`labyrinth`**: the camera stands under the flickering lamp of cell 1458 (the closest to the spawn, `The flickering
  lamp the closest to the spawn hangs at (-6, 3.94, 66).`) and looks up at its panel. The panel's material is a standard
  material of its own (`Visual.getState(LabyrinthFlickeringPanel577, LabyrinthFlickeringPanel)` answers
  `"renderable":"Mesh(LabyrinthFlickeringPanel,LabyrinthLampPanel1458)"` in the four launches), linked to the lamp
  (`AbstractLightEmitter::linkEmissiveMaterial()`): the lamp's animated intensity writes the panel's emission on every
  frame, through the flush of the changed values. Switching the lamp off writes the emission to zero.

Comparison of a still scene: every picture of one pool (the two launches of a binary, 32 pictures) is paired with its
closest picture in the other binary's pool, in both directions; the same between the two launches of one binary gives
the noise. Mean absolute difference over the three channels, 0 to 255. "Pixels > 4" is, for a picture, the SMALLEST
count of pixels beyond 4 levels over the other pool. Comparison of `terrain`: the mean picture of each launch, pair by
pair; the pairs inside one binary are the noise.

## Results
Every one of the 28 launches of the series: exit code 0, every picture taken (32, or 16 on `terrain`), 0 `VUID-`,
0 `UNASSIGNED-`, 0 `[Error]` line, `Insert instance layer "VK_LAYER_KHRONOS_validation"` present,
`Log file closed properly`. Every command answered `ok=True`. Eight probe launches of the "after" binary came before
(camera state, entity lists, the lamp's entity): the same verdict; four commands misspelt in two of them were refused
by the console (a command which does not exist, an object path without its parent).

### `relief`, pictures paired with their closest twin

| Scene | Series | Mean of a launch (before 1, before 2, after 1, after 2) | After in before: farthest twin, pixels > 4 | Before in after | Between two launches of one binary: farthest twin, pixels > 4 |
|---|---|---|---|---|---|
| parallax | as loaded (first) | 128.4592, 128.4572, 128.4522, 128.4542 | 0.50943, 2338 | 0.52918, 3144 | 0.38652 to 0.60188, 830 to 5214 |
| parallax | as loaded (second) | 128.4540, 128.4556, 128.4525, 128.4515 | 0.51686, 4165 | 0.55132, 3329 | 0.51408 to 0.60432, 2356 to 6552 |
| parallax | a crate and the gem added live | 12.0814, 12.0844, 12.0828, 12.0827 | 0.06965, 85 | 0.07147, 99 | 0.07140 to 0.10499, 90 to 124 |
| parallax | two crates added live | 101.6456, 101.6386, 101.6444, 101.6498 | 0.43568, 1779 | 0.42913, 1921 | 0.46758 to 0.49439, 2530 to 3245 |
| mesh shaders | as loaded (first) | 120.0832, 120.0850, 120.0777, 120.0826 | 0.51307, 2363 | 0.41824, 698 | 0.45761 to 0.57867, 1201 to 3856 |
| mesh shaders | as loaded (second) | 120.0799, 120.0822, 120.0771, 120.0824 | 0.37660, 391 | 0.41744, 443 | 0.44988 to 0.46934, 1243 to 1316 |
| mesh shaders | a crate and the gem added live | 12.2802, 12.2819, 12.2820, 12.2798 | 0.07153, 85 | 0.07092, 72 | 0.06409 to 0.11827, 91 to 179 |
| mesh shaders | two crates added live | 91.5719, 91.5704, 91.5734, 91.5820 | 0.45769, 2024 | 0.37390, 760 | 0.39403 to 0.45895, 668 to 1844 |

Every picture has a twin (0 without one, in the sixteen comparisons). Closest twins across the binaries: one picture
equal to the bit (mesh shaders, as loaded, first series), 0.00002 (mesh shaders, two crates) and 0.00018 (parallax,
crate and gem); inside one binary: equal to the bit once (two "before" launches, parallax, second series), 0.00006 once
(two "after" launches, parallax, first series).

### `labyrinth`

The lamp on (it flickers: levels of two crops over the sixteen pictures of a launch):

| Launch | The panel (540–740 × 260–450): lowest, highest, distinct levels | The wall its lamp lights (20–260 × 220–440): lowest, highest |
|---|---|---|
| before 1 | 154.430, 161.366, 16 | 47.039, 53.458 |
| after 1 | 154.185, 158.290, 16 | 44.313, 51.257 |
| before 2 | 66.876, 158.680, 16 | 10.554, 50.983 |
| after 2 | 154.360, 158.643, 16 | 47.774, 50.998 |

The lamp switched off live (the picture stands still):

| | Value |
|---|---|
| Mean of a launch (before 1, before 2, after 1, after 2) | 10.0907, 10.0916, 10.0920, 10.0909 |
| The panel's crop, lowest to highest, each of the four launches | 4.553 to 4.568 |
| After in before: farthest twin, pixels > 4 | 0.01371, 0 |
| Before in after | 0.01238, 1 |
| Between two launches of one binary | 0.01287 to 0.01504, 1 to 8 |

### `terrain`, the mean pictures of the eight launches pair by pair

Level of a launch (mean of its sixteen pictures; lowest and highest picture): before 109.812 (109.168, 110.679),
109.790 (109.153, 110.649), 109.781 (109.164, 110.622), 109.776 (109.191, 110.582); after 109.767 (109.200, 110.578),
109.787 (109.180, 110.616), 109.801 (109.141, 110.671), 109.798 (109.166, 110.655).

| Pairs | Count | Mean absolute difference: lowest, median, highest | Pixels beyond 16 levels: lowest, median, highest |
|---|---|---|---|
| inside one binary | 12 | 0.5483, 0.8836, 1.1554 | 60, 1548, 5113 |
| across the binaries | 16 | 0.3822, 0.8199, 1.2042 | 7, 1074, 5959 |

With the first two launches of each binary alone, the pairs inside one binary were 0.9247 and 0.8984 (1776 and 1555
pixels) and the four pairs across 0.6732 to 1.2042 (346 to 5959 pixels).

### The captures folder
Every screenshot was copied, then deleted from the user's captures folder once its sha256 equalled its copy's (804
pictures, probes included). The folder's listing after the series equals the listing taken before the first run of the
lot: 2272 names, none added, none missing.

## Observations
- No difference above what two launches of one binary show, in any of the comparisons. On `relief` that noise is large
  (0.4 to 0.6 of a level, thousands of pixels beyond 4): a ground of high-contrast relief under the temporal
  anti-aliasing never repeats a picture. The proof there is no sharper than that noise; the pictures equal to the bit or
  at 0.00002 across the binaries say more than the bounds do.
- The sharp measurement is the `labyrinth` with its lamp off: 0.014 of a level, the two binaries alike, on a value
  written by the flush (the panel's emission, from the animated one to zero).
- With its lamp on, the panel flickers in the four launches, sixteen distinct levels in sixteen pictures: the value
  written on every frame reaches the video memory in both binaries. The ranges are not comparable launch to launch (the
  flicker's phase; one launch caught a deep dip), only that they move.
- `Items/Emerald` at scale 1 is far larger than the scene: its shadow covers the ground (mean 128 → 12). That first
  live series compares a ground in shadow, where the noise is five times lower (0.07 to 0.12); the second series, two
  crates, shows the materials created live in the picture.
- Two launches of each binary were not enough on `terrain`: the four pairs across went up to 5959 pixels beyond 16
  levels against 1776 inside one binary. With four launches of each, a pair inside one binary reaches 5113: the first
  reading was the noise's own spread, sampled twice.
- Seen in passing, the same in both binaries, not studied: at `start-phase=25` the sky of `terrain` is a brown grey and
  its clouds show flat steps.
- No console command changes a value of a standard material: the live side of this proof went through the lamp's link
  to its panel.

## References
- Item `docs/todo/material-family-level-carries-the-gpu-plumbing.md`.
- Graphics doc `docs/subsystems/graphics/61-the-family-level-of-the-materials.md` § Proof.
- Earlier runs of the lot: `2026-12-28-rtx-3070-ti-material-family-level-path-and-beam`,
  `2026-12-28-rtx-3070-ti-material-family-level-sky-atmosphere`,
  `2026-12-28-rtx-3070-ti-material-family-level-file-materials`.
