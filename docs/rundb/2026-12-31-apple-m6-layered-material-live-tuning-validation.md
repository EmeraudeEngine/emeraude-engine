---
id: 2026-12-31-apple-m6-layered-material-live-tuning-validation
title: The live tuning of a layered material, built and run on macOS
date: 2026-12-31
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS (version not reported by the run)"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@8c64dd8236514eaff4fd45186c3fb779899e1336
  emeraude-engine: develop@cc55d4779f25ec1c536c857034d2c11f353cf218
  emeraude-base: develop@1fd32bbbf5e5a713dbbcb634298411851909c2f0
  projet-alpha.data: main@7838898650c6c4fde6cedc702eb81d71101702d7
idle: unknown
supersedes: []
tags: [validation, materials, layered-material, console, mcp, live-tuning, terrain, macos]
---

# The live tuning of a layered material, built and run on macOS

## Goal

Does the lot of `2026-12-31-rtx-3070-ti-layered-material-live-tuning` compile under Apple clang without a warning,
and do its three commands answer on MoltenVK what they answer on Linux?

## Setup

- The protocol of the Linux run, sent to the macOS peer session: three rounds, nothing committed there.
- Apple clang 21.0.0, arm64, Ninja, incremental builds (`LayeredResource.cpp` and `Renderer.console.cpp` compiled in
  both configurations).
- Round 2: the testbed's `terrain`, options `forest=false,start-phase=25,day-duration=100000`, Release, window-less,
  the validation layer proven inserted, its own configuration, cache and CEF folders, the exposure answered pinned at
  f/8, 0.0026 s, ISO 100. The body at (782, 228.977020, 1752), the ground 206.97702 m there and 211.858856 m at
  (770, 1738). The lane is the screen-space one (no ray tracing on this device).
- Round 3: `tools/mcp-conformance.py` on a window-less `terrain`, the same options.

## Results

- Release: exit 0, 0 error, 0 warning. Debug: exit 0, 0 error, 0 warning.
- The foundation's suite, Release: 3549 ran, 3544 passed, 5 skipped, 0 failed (Linux: 3551 ran, 3547 passed,
  4 skipped; the peer's count is the one of its previous round at this head of the foundation, which the lot does
  not change; which two tests differ was not listed).
- `listLayeredMaterialNumbers()`: 76 numbers; no `SliceSize`, no `Layers/3/Mask`, no `Layers/4/Mask`; every value
  equal to its `file`.
- `Layers/0/Repeat` = 4: `{"file":1.0,"material":"Grounds/TerrainLayers","path":"Layers/0/Repeat","value":4}`, the
  shares unchanged (1 for `Grounds/Mud001`).
- `Layers/1/Rule/0/Max` = 230: `{"file":204,"material":"Grounds/TerrainLayers","path":"Layers/1/Rule/0/Max","value":230}`;
  `getGroundLevel()` answers the share 1 for `Grounds/Sand002` and 0 for the mud; `getLayeredMaterialLayersAt()` at
  (770, 211.858856, 1738), normal (-0.172722459, 0.896999121, 0.406890154): the sand at 1.0, every other layer at
  0.0, slope 26.234, wetness 0.0.
- `BlendDepth` = 0.35: `"file":null`, `"value":0.35`. `Wetness/Sheet/Depth` = 0.3: `"file":0.2`, `"value":0.3`. The
  definition answered holds `"BlendDepth":0.35`, `"Depth":0.3`, a `Repeat` of 4 in the first layer and a `Max` of
  230 in the rule of the second.
- The four numbers brought back: the share 1 for the mud again; the definition answered, parsed, equals the file plus
  `"BlendDepth":0.2`.
- The 13 changes to refuse and the unknown material name: each sentence as on Linux (two of them compared on the
  parts the protocol quoted). The definition afterwards is the one of the way back, character for character.
- The pictures, columns 700 to 1279 (417 600 pixels):

| Pair | Pixels beyond 8 / 255 | Mean absolute difference | Largest | Linux (ray-traced lane) |
|---|---|---|---|---|
| before / before again | 0 | 0.092 | 2 | 0, 0.134 |
| before / `Layers/0/Repeat` = 4 | 312 418 | 13.818 | 101 | 311 145, 13.647 |
| before / + `Layers/1/Rule/0/Max` = 230 | 417 424 | 69.140 | 148 | 417 437, 69.025 |
| before / brought back | 0 | 0.119 | 3 | 0, 0.145 |

- What the peer saw: before, brown mud with a fine mottling and small green tufts; with the scale of 4, the same
  mud in much larger, softer patches, coarser and not finer; with the rule bound, pale sand with fine wind ripples
  over the whole slope, no mud left, the thin green edge by the water kept; brought back, the picture of before.
- Round 2: exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`, the journal closed properly.
- Round 3: `2554 checks passed, 0 failed.` Exit 0, 0 `VUID-`, 0 `[Error]`, closed properly.
- Seven files deleted from the captures folder (five pictures by their hash, the two of the conformance bench by
  the listing of before and their creation time); the folder back to its listing of before.

## Observations

- The counts of changed pixels are within 0.5 % of Linux's although the lighting lane differs: the change is the
  ground's own colour.
- No difference in a sentence, a number or a text of the definition: the decimal written for a float (0.35, 0.3)
  is the same under Apple's standard library.

## References

- `docs/rundb/2026-12-31-rtx-3070-ti-layered-material-live-tuning.md` (the Linux run and its protocol).
- Graphics doc 63 § The live tuning.
