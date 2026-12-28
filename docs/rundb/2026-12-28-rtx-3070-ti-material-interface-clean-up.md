---
id: 2026-12-28-rtx-3070-ti-material-interface-clean-up
title: The material interface keeps only what is called through it, compared pictures, RTX 3070 Ti
date: 2026-12-28
kind: ab
machines:
  - hardware: "Intel i9-14900K, 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@93f79828
  emeraude-engine: develop@672706f6 ("before": the build kept aside, older than the family level itself), develop@75278127 with the interface clean-up, uncommitted at the time of the run ("after")
  emeraude-base: develop@cde7bc5
idle: true (no build, no gate, no other instance during the series; load average 6.7 at the start, left by the build ended a minute before, the processors 99 % idle at that moment; 0.9 at the end; pictures alone, no timing)
supersedes: []
tags: [materials, refactoring, family-level, interface, taa]
---

# The material interface keeps only what is called through it, compared pictures

## Goal
`Material::Interface` loses what nothing calls through it: the six members of the installation move to
`Material::Abstract` (three of them private, not virtual any more), `UBOIndex()`, `UBOAlignment()`, `UBOOffset()`,
`usingNormals()`, `usingTangentSpace()` and the flag `UseNormalVectors` are removed, and `createDescriptorSet()` loses
a parameter nothing read (graphics doc `61-the-family-level-of-the-materials.md` § What `Interface` keeps). Does any
picture change, as loaded and after a value is changed live, on a demo of each of the five material classes?

The binary of before is the one of the four runs of the family level: this run compares the level AND the clean-up
against the code of before both.

## Setup
The same script and the same commands as the runs `2026-12-28-rtx-3070-ti-material-family-level-path-and-beam`,
`-sky-atmosphere`, `-file-materials` and `-standard-material`, one configuration per class: for each, four launches in
the order before, after, before, after.

```
./projet-alpha --load-demo <demo> [--demo-options <options>] --disable-settings-autosave --enable-log=<scratch>/journal.log \
  --config-directory=<scratch>/cfg --cache-directory=<scratch>/cache --cef-cache-directory=<scratch>/cef \
  --enable-remote-console=7780 --enable-mcp=17779 --set-vk-layers=VK_LAYER_KHRONOS_validation --window-less
```

Per launch: the exposure pinned, sixteen `Core.RendererService.screenshot()` 0.6 s apart (1280 x 720), the live
commands, sixteen more, `Core.shutdown()`.

| Series | Class | Demo and options | Changed live |
|---|---|---|---|
| paths | `PathResource` | `paths`, the turning path hidden | a colour, a width, a luminance |
| beams | `BeamResource` | `beams` | two beams off, the arcs frozen, a colour, a width, a luminance |
| Moon | `SkyAtmosphereResource` | `sky-lab time-of-day=22`, `lookAt(5646, 5504, 6151)`, a 400 mm lens, f/11 0.01 s ISO 100 | `setDynamicSkyGrading(0.4, 1, 0.6, 2)` |
| crates | `ShaderResource` | `light-and-shadow-debug`, two crates with file materials of a data directory added for the run | a tint, a roughness, the amplitude of a `displace()` |
| particles | `ShaderResource` | `light-and-shadow-debug particles=cutout` (instanced sprites, moving: statistics) | a band height, a colour |
| relief | `StandardResource` | `relief technique=parallax` | two store crates added |
| labyrinth | `StandardResource` | `labyrinth`, under a flickering lamp (`Act.setPosition(-6, 0.01, 67.4)`, `Act.lookAt(-6, 3.94, 66)`) | the lamp switched off |

Comparison: every picture of one pool (the two launches of a binary, 32 pictures) is paired with its closest picture in
the other binary's pool, in both directions; the same between the two launches of one binary gives the noise. Mean
absolute difference over the three channels, 0 to 255. The particles move: the mean pictures of the launches, pair by
pair.

NOT run again here: `terrain`, `relief technique=mesh-shaders`, the day sky of `sky-lab`.

## Results
Every one of the 28 launches: exit code 0, 32 pictures, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]` line,
`Insert instance layer "VK_LAYER_KHRONOS_validation"` present, `Log file closed properly`, every command answered
`ok=True`.

Closest picture in the other pool (median and maximum of the mean absolute difference; the worst picture's smallest
count of pixels beyond 4 levels):

| Series | Across the binaries, both directions: median, maximum, pixels > 4 | Between two launches of one binary: median, maximum, pixels > 4 | Pictures without a twin across the binaries |
|---|---|---|---|
| paths, as loaded | 0.00029 and 0.00030; 0.00043; 20 | 0.00021 to 0.00031; 0.01903; 1281 | 0 of 64 |
| paths, changed live | 0.00034; 0.00045; 21 | 0.00028 to 0.01556; 0.01671; 1167 | 0 of 64 |
| beams, as loaded (the arcs move) | 0.372 and 0.380; 1.874; 67409 | 0.522 to 0.644; 2.638; 75454 | 0 of 64 |
| beams, frozen and changed live | 0.00211 and 0.00212; 0.00252; 0 | 0.00231 to 0.00241; 0.08497; 5777 | 0 of 64 |
| crates, as loaded | 0.0213 and 0.0229; 0.0277; 73 | 0.0254 to 0.0263; 0.0808; 63 | 0 of 64 |
| crates, changed live | 0.0212 and 0.0234; 0.0268; 33 | 0.0251 to 0.0256; 0.0818; 80 | 0 of 64 |
| relief, as loaded | 0.361 and 0.389; 0.522; 2405 | 0.426 to 0.489; 0.565; 3485 | 0 of 64 |
| relief, two crates added live | 0.272; 0.360; 776 | 0.330 to 0.372; 0.436; 1569 | 0 of 64 |
| labyrinth, the lamp on (it flickers) | 0.110 and 0.130; 0.373; 207 | 0.098 to 0.647; 0.932; 94154 | 0 of 64 |
| labyrinth, the lamp off | 0.0069 and 0.0074; 0.0115; 41 | 0.0069 to 0.0085; 0.0156; 145 | 0 of 64 |

The Moon: a binary draws 8 distinct pictures as loaded and 8 graded live (one per phase of the temporal
anti-aliasing); the 8 of before and the 8 of after are equal to the bit, in both states. Mean of a launch: 1.6481,
1.6481 (before), 1.6482, 1.6477 (after); graded live 1.8158, 1.8153, 1.8156, 1.8160.

The particles (mean pictures of the launches, pair by pair; pixels beyond 16 levels):

| State | Mean of a launch, before | after | Inside a binary | Across the binaries |
|---|---|---|---|---|
| As loaded | 84.5362 / 84.5455 | 84.5466 / 84.5638 | 0.0815 (159) and 0.1288 (920) | 0.0542 to 0.1494 (7 to 1388) |
| Changed live | 84.7395 / 84.7374 | 84.7425 / 84.7385 | 0.0577 (10) and 0.0941 (204) | 0.0516 to 0.0917 (8 to 228) |

The flickering panel of the labyrinth (the crop 540-740 x 260-450 over the sixteen pictures of a launch):

| Launch | Lamp on: lowest, highest, distinct levels | Lamp off: lowest, highest |
|---|---|---|
| before 1 | 157.954, 162.070, 16 | 4.553, 4.567 |
| after 1 | 153.336, 162.213, 16 | 4.553, 4.566 |
| before 2 | 153.319, 161.230, 16 | 4.553, 4.565 |
| after 2 | 159.127, 162.675, 16 | 4.552, 4.564 |

Captures: 896 pictures written by the 28 launches, 896 deleted from the captures folder (each proven by its hash
against the copy), the folder back to its 2272 names.

## Observations
- No pairing across the binaries is farther than two launches of one binary are, in any of the ten paired series; every
  picture finds its twin. The Moon is equal to the bit.
- The particles as loaded: the second launch of the binary of after is the farthest of the four (0.129 to 0.149 from
  the three others, 920 to 1388 pixels), the first one sits at 0.054 and 0.069 from the two launches of before. The
  spread of one binary on that moving scene reached 0.157 (1608 pixels) in the run `-file-materials`: a launch, not the
  binary.
- A pool of 32 pictures of a thin line does not always hold the eight phases twice: the noise rows of `paths` and of the
  frozen `beams` show pictures 0.017 and 0.085 away from the other launch of the SAME binary, while every picture has a
  twin in the other binary's pool.
- What this run does not prove: `terrain` and the mesh-shader ground were not run again; macOS and Windows have not
  compiled the clean-up at the time of the run.

## References
- Graphics doc `61-the-family-level-of-the-materials.md` § What `Interface` keeps, § Proof; item
  `material-family-level-carries-the-gpu-plumbing`.
- The four runs of the level: `2026-12-28-rtx-3070-ti-material-family-level-path-and-beam`, `-sky-atmosphere`,
  `-file-materials`, `-standard-material`.
