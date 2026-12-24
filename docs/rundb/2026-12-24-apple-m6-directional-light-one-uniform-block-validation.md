---
id: 2026-12-24-apple-m6-directional-light-one-uniform-block-validation
title: One uniform block for every directional light, on macOS - the sun lights without its shadow maps, cascaded equals classic
date: 2026-12-24
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.2.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b02020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release, and Debug where said
heads:
  projet-alpha: main@82c34272
  emeraude-engine: develop@133928ab
  emeraude-base: develop@62d4f488
idle: unknown (not stated by the report)
supersedes: []
tags: [lights, shadows, csm, uniform-buffer, console, moltenvk, peer]
---

# One uniform block for every directional light, on macOS

## Goal

The change measured on Linux (`2026-12-24-rtx-3070-ti-directional-light-one-uniform-block.md`): does it hold on MoltenVK, where the
block of a directional light now ends with four `mat4`? Do the two console commands which replace Shift+R answer the same? Run by the
macOS peer session, recorded from its report.

## Setup

- The testbed, `--window-less` (1280×720), the screen-space lane (the only one there), exposure pinned,
  `PostProcess.bypassSceneEffects(1)`. One launch a case, five launches: a + b, c, d twice, e.
- The validation layer in the five launches, proven loaded: `Insert instance layer "VK_LAYER_KHRONOS_validation"` (the one of the
  build, `.app/Contents/Resources/vulkan/explicit_layer.d`).
- a: `light-and-shadow-debug`, the shadow maps on at launch, then `setShadowMapsEnabled(0)`, then `(1)`. b: `keyPress(82, 1)` (Shift+R),
  the editor closed. c: the shadow maps off at launch. d: `terrain`, cascaded, then `sun-shadows=classic`. e: c in Debug.
- Apple clang 21.0.0, SDK 27.2, arm64. The analysers with `GATE_SINCE=HEAD~1`.

## Results

**Builds**: Release EXIT 0, 0 error, 0 warning; Debug the same. `-fsyntax-only -Wdocumentation -Werror`: the 10 touched `.cpp`, 0 failure;
the 7 touched `.hpp`, included together in one TU, 0 failure.

**Analysers**: `guard`, `direct-io`, `portable-math` EXIT 0. clang-tidy EXIT 0, 14 TUs, 0 finding on the changed lines. cppcheck EXIT 0,
13 engine TUs, 0 finding. include-what-you-use, run alone: EXIT 1, 7 engine files:

| File | It asks | Verdict |
|---|---|---|
| `AbstractLightEmitter.cpp`, `DirectionalLight.hpp`, `Scene.rendering.cpp`, `Toolkit.hpp` | + `<string_view>` | the known Apple-libc++ suggestion, not applied |
| `LightSet.cpp` | + `"Graphics/SharedUniformBuffer.hpp"` | Apple-libc++ only (a `std::shared_ptr` of the forward-declared type is assigned): Linux reports the file clean, not applied |
| `Renderer.console.cpp` | − `<variant>` | Linux reports the file clean with it, not applied |
| `ViewMatricesCascadedUBO.hpp` | `<ostream>`, `"Vulkan/DescriptorSet.hpp"`, `"Vulkan/UniformBufferObject.hpp"` instead of `<iosfwd>` and the two forward declarations | the forward declarations compile on the three OS (the destructor is out of line), Linux reports the file clean, not applied |

The change touches no `#include` line of `LightSet.cpp` nor of `Renderer.console.cpp`.

**The sun**, mean luminance of the lower half of the frame, / 255, sun on / sun off:

| Case | macOS | Linux (the run named in Goal) |
|---|---|---|
| a, shadow maps on at launch | 169.5 / 64.7 | 169.8 / 64.8 |
| a, after `setShadowMapsEnabled(0)` | 177.6 / 66.9 | 177.8 / 67.0 |
| a, after `setShadowMapsEnabled(1)` | 169.5 (sun on) | 169.8 |
| c, shadow maps off at launch | 177.6 / 66.9 | 177.8 / 67.0 |
| d, `terrain`, cascaded | 73.9 / 10.2 | 74.0 / 10.2 |
| d, `terrain`, `sun-shadows=classic` | 73.9 / 10.2 | 74.0 / 10.2 |
| e, c in Debug | 177.6 / 66.9, 0 assertion | not run in this form |

- `getStatus()`: `Shadow maps: on`, then `off`, then `on`; `Renders to textures: on` all along.
- a, the shadows back: against the picture of the start, mean 0.011, 0.019 % of the pixels beyond 24 levels. The noise between two
  identical captures: 0.023 and 0.051 %.
- b, Shift+R, the editor closed: mean 0.000, 0.000 %, the picture and the status unchanged.
- d, cascaded against classic, pixel by pixel: sun on mean 0.000, largest difference 2 levels; sun off 0.
- The shadow maps switched off while running (a) against off at launch (c): identical pictures, largest difference 0.
- The five launches: exit 0, 0 `VUID-`, 0 `[Error]`, `closed properly` in the journal, 0 assertion.

## Observations

- At most 0.3 level from Linux. The four `mat4` at the end of the block show no problem on MoltenVK.
- Not run there: `setRenderToTexturesEnabled()`, the refusal of `LightSet::initialize()` on a wrong size (no fault planted), d in Debug,
  the ray-traced lane (absent on this machine), a window. One launch a case. The state of before was not measured again with this
  protocol.
- 19 captures added by the run, each proven by its sha256 and deleted.

## References

- The change: emeraude-engine `develop@133928ab`. Topic: [`docs/shadow-mapping.md`](../shadow-mapping.md) § *One uniform block for every
  directional light*. Ledger: [`docs/static-analysis-ledger.md`](../static-analysis-ledger.md), the row of the lot.
- The Linux run: [`2026-12-24-rtx-3070-ti-directional-light-one-uniform-block.md`](2026-12-24-rtx-3070-ti-directional-light-one-uniform-block.md).
