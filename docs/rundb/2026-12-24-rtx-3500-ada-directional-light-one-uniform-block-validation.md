---
id: 2026-12-24-rtx-3500-ada-directional-light-one-uniform-block-validation
title: One uniform block for every directional light, on Windows - the sun lights without its shadow maps, in both lanes
date: 2026-12-24
kind: validation
machines:
  - hardware: "Laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, GPU NVIDIA RTX 3500 Ada Generation Laptop 12 GB"
    os: "Windows 11"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (597.34), driver version 597.34, Vulkan 1.4.329."
build: Release, and Debug where said
heads:
  projet-alpha: main@82c34272
  emeraude-engine: develop@133928ab
  emeraude-base: develop@62d4f488
idle: unknown (not stated by the report)
supersedes: []
tags: [lights, shadows, csm, uniform-buffer, console, ray-tracing, msvc, peer]
---

# One uniform block for every directional light, on Windows

## Goal

The change measured on Linux (`2026-12-24-rtx-3070-ti-directional-light-one-uniform-block.md`, and its ray-traced lane in
`2026-12-24-rtx-3070-ti-directional-light-ray-traced-lane.md`): does it build under MSVC, and does the sun light without its shadow
maps there, in both lanes? Run by the Windows peer session, recorded from its report.

## Setup

- The testbed, `--window-less` (1280×720), its own configuration, cache and CEF folders, exposure pinned. Seven launches. The
  validation layer in every one, proven loaded: `Insert instance layer "VK_LAYER_KHRONOS_validation"`.
- a: `light-and-shadow-debug`, the shadow maps on at launch, then `setShadowMapsEnabled(0)`, then `(1)`. b: Shift+R, the editor
  closed. c: the shadow maps off at launch. d: `terrain`, the shadow maps off, cascaded, then `sun-shadows=classic`. e: c in Debug.
- The ray-traced lane (`Lanes resident: ScreenSpace + RayTracing. Lane selected: RayTracing`), `light-and-shadow-debug`: once with
  `PostProcess.bypassSceneEffects(1)` as the request wrote it, once with `bypassSceneEffects(0)` (the ray-traced contact shadows,
  global illumination, reflections and ambient occlusion running), which the peer added: the first says little about that lane.
- MSVC 14.44.35207. The analysers with `GATE_SINCE=HEAD~1`.

## Results

**Builds**, the whole cascade, 348 steps each: Release EXIT 0 (569 s), Debug EXIT 0 (537 s), 0 error, 0 warning.

**Analysers**: guard EXIT 0 (0 missing), direct-io OK, portable-math OK. cppcheck EXIT 0: 13 engine TUs, 0 finding (the testbed 1 TU,
0). clang-tidy EXIT 1: 14 TUs, **1 finding on the changed lines**:

```
src\Scenes\Component\DirectionalLight.cpp:474: either cast from 'unsigned long' to 'std::ptrdiff_t' (aka 'long long') is ineffective, or there is loss of precision before the conversion [bugprone-misplaced-widening-cast]
```

The review list (not a verdict): 343 findings on unchanged lines of 61 including TUs, 284 more TUs set aside by the cap; two analyzer
ones named, `VolumetricScattering.cpp:422` (NullDereference, `frameView`) and `Renderer.cpp:1433` (NewDeleteLeaks), not triaged.

**Mean luminance of the lower half, the sun on | off** (levels of 255; Linux in brackets):

| Case | Windows | Linux |
|---|---|---|
| a, shadow maps on | 169.49 \| 64.63 | 169.8 \| 64.8 |
| a, `setShadowMapsEnabled(0)`; status "Shadow maps: off" | 177.53 \| 66.87 | 177.8 \| 67.0 |
| a, `setShadowMapsEnabled(1)`; status "Shadow maps: on" | 169.49, 0.000 % of the pixels > 24 levels against the start | the start |
| b, Shift+R, the editor closed | 169.49, 0.035 % of the pixels (two captures with nothing changed: 0.033 %); status still "on" | no change |
| c, shadow maps off at launch | 177.53 \| 66.87 | 177.8 \| 67.0 |
| d, `terrain`, cascaded | 73.85 \| 10.21 | 74.0 \| 10.2 |
| d, `terrain`, `sun-shadows=classic` | 73.85 \| 10.21; against cascaded, the sun on: 2 levels at most over the frame | the same |
| e, c in Debug | 177.53 \| 66.87, no assertion, exit 0 | - |
| ray-traced lane, effects bypassed: on / off / on again | 169.49 \| 64.63 / 177.53 \| 66.87 / 169.49, 0.000 % | - |
| ray-traced lane, effects running: on / off / on again | 158.63 \| 61.27 / 166.13 \| 63.20 / 158.59, 0.000 %; Shift+R 0.021 % | not measured with the same protocol |

Every run: 0 `VUID-`, 0 `[Error]`, exit 0, `Log file closed properly`. 40 captures added by the seven runs, 40 proven and deleted.

**Not run there**: the base suite, the Intel GPU, `setRenderToTexturesEnabled()`, Shift+R with the editor open, `water-world`, a
resolution of 0 or `enableShadowCasting(false)`, `light-projection`, `terrain` in Debug or ray-traced, the "before" side of the A/B,
the size refusal of `LightSet::initialize()`.

## Observations

- The sun lights without its shadow maps on the third OS, in both lanes: 177.53 against 66.87 without it. Windows and Linux agree
  within 0.3 level, on two NVIDIA cards of two generations.
- **The clang-tidy finding is a Windows-only one, and it is real as a form**: `CascadeSplitDistancesOffset` is an `unsigned long`
  (a `16UL` in its expression), 32 bits on Windows and 64 on Linux; added to a `uint32_t`, the sum is 32 bits there and widened
  afterwards. No wrong value is possible (the sum is 147 at most). Linux and macOS read 0 on that line. Fixed after this run: the
  index is converted to `size_t` first, as on the line above it (`DirectionalLight::updateCascades()`); the ledger row of the lot
  says so.
- The request's ray-traced protocol bypassed the scene effects: it measured the forward part of that lane only. The peer's added
  run is the one that proves the lane.

## References

- The Linux runs: `2026-12-24-rtx-3070-ti-directional-light-one-uniform-block.md`,
  `2026-12-24-rtx-3070-ti-directional-light-ray-traced-lane.md`; macOS:
  `2026-12-24-apple-m6-directional-light-one-uniform-block-validation.md`.
- `docs/shadow-mapping.md` § *One uniform block for every directional light*; `docs/static-analysis-ledger.md`, the lot's row.
