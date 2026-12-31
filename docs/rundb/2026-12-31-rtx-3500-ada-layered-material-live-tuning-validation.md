---
id: 2026-12-31-rtx-3500-ada-layered-material-live-tuning-validation
title: The live tuning of a layered material, built and run on Windows
date: 2026-12-31
kind: validation
machines:
  - hardware: "Laptop, Intel Core i7-13850HX 20 cores / 28 threads, 80 GB, GPU NVIDIA RTX 3500 Ada Generation Laptop 12 GB"
    os: "Windows 11"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@8c64dd8236514eaff4fd45186c3fb779899e1336
  emeraude-engine: develop@cc55d4779f25ec1c536c857034d2c11f353cf218
  emeraude-base: develop@1fd32bbbf5e5a713dbbcb634298411851909c2f0
  projet-alpha.data: main@7838898650c6c4fde6cedc702eb81d71101702d7
idle: false
supersedes: []
tags: [validation, materials, layered-material, console, mcp, live-tuning, terrain, windows]
---

# The live tuning of a layered material, built and run on Windows

## Goal

Does the lot of `2026-12-31-rtx-3070-ti-layered-material-live-tuning` compile under MSVC at `/W4 /WX` without a
warning, and do its three commands answer on Windows what they answer on Linux?

## Setup

- The protocol of the Linux run, sent to the Windows peer session: three rounds, nothing committed there.
- MSVC 19.44.35230, `/W4 /WX`, incremental builds on the trees of the head before (11 steps each;
  `LayeredResource.cpp` and `Renderer.console.cpp` compiled in both configurations).
- Round 2: the testbed's `terrain`, options `forest=false,start-phase=25,day-duration=100000`, Release, window-less,
  the validation layer proven inserted, its own ports, configuration and cache folders and a copy of the settings, the
  exposure pinned at f/8, 0.0026 s, ISO 100, the body 22 m above the ground. The ray-traced lane.
- Round 3: `tools/mcp-conformance.py` on another launch, the same options.
- The CPU read 31 % busy just before round 2: no number here is a duration.

## Results

- Release: exit 0, 0 error, 0 warning. Debug: exit 0, 0 error, 0 warning.
- The foundation's suite, Release: 3546 ran, 3540 passed, 6 skipped, 0 failed (the counts this OS gave at an earlier
  head of the foundation; the lot does not change the foundation).
- `listLayeredMaterialNumbers()`: 76 numbers; no `SliceSize`, no `Layers/3/Mask`, no `Layers/4/Mask`; every value
  equal to its `file`. The ground at (770, 1738): surface 211.858856, normal (-0.172722459, 0.896999121,
  0.406890154), the share 1 for the mud.
- `Layers/0/Repeat` = 4: `{"file":1.0,"material":"Grounds/TerrainLayers","path":"Layers/0/Repeat","value":4}`, the
  same shares.
- `Layers/1/Rule/0/Max` = 230: `{"file":204,"material":"Grounds/TerrainLayers","path":"Layers/1/Rule/0/Max","value":230}`;
  `getGroundLevel()`: the sand at 1, the mud at 0; `getLayeredMaterialLayersAt()`: the sand at 1, dominant 1, slope
  26.234, wetness 0.
- `BlendDepth` = 0.35: `"file":null`, `"value":0.35`. `Wetness/Sheet/Depth` = 0.3: `"file":0.2`, `"value":0.3`. The
  definition answered holds `"BlendDepth":0.35`, `"Repeat":4` in the first layer, `"Max":230` in the rule of the
  second and `"Depth":0.3`.
- The four numbers brought back: the share 1 for the mud again; the definition answered, parsed, equals the file plus
  `"BlendDepth":0.2`.
- The 13 changes to refuse and the unknown material name: the expected sentences, compared by a script (the two the
  protocol shortened against the full text of the Linux run file). The definition afterwards is the text of the way
  back.
- The pictures, columns 700 to 1279 (417 600 pixels):

| Pair | Pixels beyond 8 / 255 | Mean absolute difference | Largest | Linux |
|---|---|---|---|---|
| before / before again | 0 | 0.130 | 3 | 0, 0.134 |
| before / `Layers/0/Repeat` = 4 | 312 521 | 13.770 | 102 | 311 145, 13.647 |
| before / + `Layers/1/Rule/0/Max` = 230 | 417 441 | 69.051 | 148 | 417 437, 69.025 |
| before / brought back | 0 | 0.150 | 5 | 0, 0.145 |

- What the peer saw: before, brown mud with fine, small green tufts; with the scale of 4, the same mud with much
  larger and blurrier patches, the tufts several times bigger; with the rule bound, pale orange sand with wind
  ripples over the whole slope, no mud left, only the far top left corner keeps something else. No seam, hole or
  block in either.
- Round 2: exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`, the journal closed properly.
- Round 3: `2554 checks passed, 0 failed.`, exit 0, 0 `VUID-`, 0 `[Error]`, closed properly.
- Seven files added to the captures folder (five pictures, the two of the conformance bench), seven deleted by their
  hash; the folder equal to its listing of before.

## Observations

- No answer differs from the expected one: the decimal written for a float is the same under MSVC's standard library.
- Not run: a Debug launch, the integrated Intel GPU, any timing.

## References

- `docs/rundb/2026-12-31-rtx-3070-ti-layered-material-live-tuning.md` (the Linux run and its protocol).
- `docs/rundb/2026-12-31-apple-m6-layered-material-live-tuning-validation.md` (the same round on macOS).
- Graphics doc 63 § The live tuning.
