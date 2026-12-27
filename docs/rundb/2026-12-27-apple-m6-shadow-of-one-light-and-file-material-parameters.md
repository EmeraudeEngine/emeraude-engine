---
id: 2026-12-27-apple-m6-shadow-of-one-light-and-file-material-parameters
title: The shadow of one light switched at runtime and the parameters of a file material set live, on Apple M6
date: 2026-12-27
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1 (26C91), as read by an earlier run of 2026-12-26"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357"
build: Release (Debug compiled only)
heads:
  projet-alpha: main@9a58fef5
  emeraude-engine: develop@f846d5da
  emeraude-base: develop@abb0387
  projet-alpha.data: main@f10eeb6
idle: not stated (functional runs; no figure here is a duration)
supersedes: []
tags: [macos, shadows, lights, console, materials, validation]
---

# The shadow of one light switched at runtime and the parameters of a file material set live, on Apple M6

## Goal

Whether the lot measured on Linux (`2026-12-27-rtx-3070-ti-shadow-of-one-light`, `2026-12-27-rtx-3070-ti-file-material-parameters-and-macro-limit`) builds and behaves the same on macOS.

## Setup

- `--window-less`, CEF disabled, screen-space lane, temporal anti-aliasing on, validation layer loaded in every launch (`Insert instance layer "VK_LAYER_KHRONOS_validation"`), exposure pinned for the comparisons.
- A figure is the mean difference per channel out of 255. Draws of a map: its samples in `Core.RendererService.getGPUTimings()`, read twice about 1 s apart while the shadow is off.

## Results

Build, reconfigured: Release, Debug and the base suite, 0 error, 0 warning. Base suite in Release: 3138 run, 3133 passed, 0 failed, 5 skipped; the same counts under ASan / UBSan, 0 report. One test fewer than on Linux:
`IOFileUtils.aPseudoFileIsRefusedNotReadEmpty` is compiled there only.

`light-and-shadow-debug`, noise 0.09:

| Light | shadow off | shadow back | samples of its map while off |
|---|---:|---:|---|
| `Sun0` | 3.48 | 0.13 | 854, then 854 |
| `Bulb1` | 0.16 | 0.10 | 1508, then 1508 |
| `Spot2` | 0.58 | 0.10 | 2251, then 2251 |

Only the shadow of the switched light goes, its light stays; the maps of the two others keep being drawn, and the three are drawn again once back on.

`light-and-shadow-debug` with `particles=cutout`: `listShaderMaterials()` lists `Debug/ParticleRing`; `"nan"`, `"abc"`, an unknown material and a colour of three numbers are refused with a message, the value unchanged;
`"[1.0, 0.0, 0.0, 1.0]"` is accepted, the pale bands of the rings turn red and the list gives the new value.

`terrain`, and `light-and-shadow-debug` with `particles=smoke`: one picture of each, nothing wrong. Every launch: 0 `VUID-`, 0 `[Error]`, exit 0.

clang-tidy on the changed lines: the two `misc-no-recursion` kept on purpose. cppcheck: 0 finding on 16 engine and 4 base files, but it gave up on at least one engine file, on a header the lot does not touch:
`ContactManifold.hpp:343:29 "Syntax Error: AST broken, binary operator is missing operand(s)" [internalAstError]`.

## Observations

- The differences are those of Linux (3.44 to 3.49, 0.18, 0.57 to 0.62).
- The request asked for a colour of three numbers: a mistake of the request, the command asks for four.
- The zero of cppcheck on the engine is not a full result on macOS: projet-alpha's item `cppcheck-gives-up-on-contact-manifold-on-macos`.
- Not run: include-what-you-use, TSan, the other demos.

## References

- `docs/static-analysis-ledger.md`, the lot's row; commits above.
