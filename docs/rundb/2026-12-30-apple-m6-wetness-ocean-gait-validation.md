---
id: 2026-12-30-apple-m6-wetness-ocean-gait-validation
title: macOS validation of the wetness of the layered material, of the ocean's pixel detail and of the directional gait blend
date: 2026-12-30
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core"
    os: "macOS 27.2.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@3dac184d
  emeraude-engine: develop@f76fbdd3
  emeraude-base: develop@ef0ffa8
  projet-alpha.data: main@00e8d2e
idle: true
supersedes: []
tags: [validation, macos, materials, layered-material, wetness, ocean, animation, gate, console]
---

# macOS validation of the wetness of the layered material, of the ocean's pixel detail and of the directional gait blend

## Goal

Does the push of 2026-12-30 (the wetness of the layered material, `OceanSurfaceParameters::pixelDetailTexels`, the
gait blend by the direction) build, pass the base suite and the gate, and answer the same numbers as Linux on
macOS? Run by the macOS peer from a written request; recorded here from its report.

## Setup

- The four heads above, every build tree reconfigured (sources were added).
- Round 1: Release, Debug and the application's ASan tree; AppleClang `-fsyntax-only -Wdocumentation -Werror` on the
  touched TUs and on those which include a touched header; the base suite in Release and under ASan / UBSan;
  `GATE_SINCE=HEAD~4 python3 tools/gate/gate.py commit`.
- Round 2, Release, window-less, its own ports, settings, caches and journal, `VK_LAYER_KHRONOS_validation` proven
  loaded in every launch: the testbed's `terrain` (`day-duration=100000,start-phase=25,forest=false`), `water-world`
  (`sky=skybox`), `animation-debug`; `tools/mcp-conformance.py` on the `terrain` instance.

## Results

- Builds: 0 error, 0 warning in the three trees; the `static_assert` on 352 and 480 bytes of the view blocks hold.
  The documentation check: 133 units, 0 failed.
- Base suite, Release: 3275 of 3275 ran, 3270 passed, 0 failed, 5 skipped (Linux: 3276 ran, 3272 passed, 4
  skipped). ASan / UBSan: the same counts, 0 sanitizer report. The 95 tests of the gaits, the limbs, the layers and
  the cross-fade pass in both.
- Gate: clang-tidy FAIL on the two findings kept on purpose (`Renderer.console.cpp:1446`,
  `VisualConsoleAdapters.cpp:633`), 45 TUs; build (clang) `ENV` (no ASan tree of the gate on that machine, as
  before); include-what-you-use: the shared files are Linux's; **cppcheck `ENV`**: 0 finding on 10 + 29 + 5 TUs, but
  one TU given up: "emeraude-base/src/Math/Space3D/Contacts/ContactManifold.hpp:343:29: error: Syntax Error: AST
  broken, binary operator is missing operand(s). [internalAstError]", reached from the testbed's
  `src/Builtin/AbstractDemo.cpp`. That machine runs cppcheck 2.23.0, the gate's version is 2.22.0; on Linux with
  2.22.0 the same TU is checked with 0 finding.
- Runtime: lane "Lane selected: ScreenSpace".

| Demo | exit | `ID:VUID-` | `[Error]` | journal closed |
|---|---|---|---|---|
| `terrain` | 0 | 0 | 0 | yes |
| `water-world`, `sky=skybox` | 0 | 0 | 0 | yes |
| `animation-debug` (30 s after the load) | 0 | 0 | 0 | yes |

- `getSea()`'s `waves`: `{"cascades":[0.2776,0.10636,0.013594],"open":0.29759,"sheltered":0.034682}`, as Linux.
- `getLayeredMaterialLayersAt("Grounds/TerrainLayers", 800, y, 1760, 0, 1, 0, 200, waveHeight)`, as Linux in every
  value:

| y, waveHeight | wetness | dominant | masks of the layers |
|---|---|---|---|
| 200.5, 0 | 0.90735 | 1 | 1.0, 1.0, 0.22892, 0.0, 0.0, 0.0, 0.0 |
| 200.5, 0.1 | 1.0 | 1 | the same |
| 201.5, 0.1 | 0.0 | 2 | 1.0, 1.0, 0.70933, 0.0, 0.0, 0.0, 0.0 |
| 201.5, 0.3 | 1.0 | 2 | the same |
| 199.0, 0.3 | 1.0 | 1 | 1.0, 1.0, 0.0, 0.0, 0.0, 0.0, 0.0 |

- The picture of the shore, the eye at (794.29, 204.00, 1763.57) looking at (803.54, 201.92, 1762.83): the sand is
  darker along the waterline, in a band several times wider than the foam line, with a soft upper edge; over a
  minute and from above the band stays in place and follows the waterline. Mean grey level of the sand about 110 in
  the band, 171 to 181 above it. The shadow maps were not switched off to rule a shadow out.
- `water-world`: a sea by day, no repeating ripple pattern in the one picture.
- `mcp-conformance`: "2479 checks passed, 0 failed." twice (Linux: 2480). Its counts: Lifecycle 18, Modern request
  validation 8, HTTP and security 13, Malformed JSON 16, Tools 2413 (362 tools, 178 wrong-target refusals, 19
  constraint refusals, 54 read-only tools executed), Screenshot 4, Keep-alive 3, Notification streams 4.

## Observations

- **A gate cppcheck of another version than 2.22.0 gave up a TU on a header no lot touched**: the step answers
  `ENV` as it must, but nothing refuses the version itself, as the gate does for clang-tidy.
- One conformance check fewer than Linux: which one is not known.
- `animation-debug` is drawn under a brown haze over the whole picture; the gait blend was not judged by eye.
- Not counted: `UNASSIGNED-` as a string of its own. Not run: the ASan application, the TSan suites, any frame
  rate.

## References

- `docs/subsystems/graphics/63-layered-materials.md` § The wetness, `44-the-oceans-sheltered-water.md` § 2a,
  `docs/subsystems/animations/10-gait-blend.md`; the Linux runs `2026-12-29-rtx-3070-ti-layered-material-wetness`
  and `2026-12-30-rtx-3070-ti-ocean-pixel-detail`.
