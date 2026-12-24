---
id: 2026-12-24-apple-m6-file-material-part-3-validation
title: Materials written in a file, part 3, on macOS - the cutout, its shadows, the time, the refusals
date: 2026-12-24
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core"
    os: "macOS 27"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b02020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release (Debug built, not launched)
heads:
  projet-alpha: main@82c34272a17aec5932f573a2d858e25ccd3ecf6b
  emeraude-engine: develop@e9fa441aeb33ed4f95a55ca802d79e23fa684871
  emeraude-base: develop@62d4f488f0920f419ce99aaf39cf5c615caa067f
  projet-alpha.data: main@cb62a76fdf76f4751b1d9b4b44c20b616aa8f0d0
idle: unknown (not stated by the report)
supersedes: []
tags: [materials, saphir, cutout, shadows, moltenvk, temporal-aa, iwyu, refusals, peer]
---

# Materials written in a file, part 3, on macOS

## Goal

Does part 3 (engine `e9fa441a`) build and behave on macOS as on Linux
([the Linux run](2026-12-24-rtx-3070-ti-file-material-cutout-time-ray-tracing.md),
[its review refusals](2026-12-24-rtx-3070-ti-file-material-review-refusals.md))? MoltenVK has no ray-traced lane. Recorded from
the peer's report, its lines kept.

## Setup

Release, window-less, `LightingLane=ScreenSpace`, the bench's data archive (sha256 as announced), ports 7780 / 17779, folders of
its own. Scene `light-and-shadow-debug`. A figure is the mean absolute difference per channel, out of 255.

## Results

- Release EXIT=0, 0 error, 0 warning (365/365). Debug EXIT=0, 0 error, 0 warning (365/365), built, not launched. Apple clang 21.0.0.
- `-Wdocumentation -Werror`: 12 TUs (the touched engine `.cpp` and the template guard), 0 failure.
- `GATE_SINCE=HEAD~2 gate.py commit`: EXIT 2. OK touched / template guard / direct stream / trigonometric; ENV builds
  ("release: exit 0, 0 error(s), 0 warning(s)", then the clang sanitizer tree does not exist on that machine); OK base tests
  (3057 passed, 0 failed, 7 skipped, 3064/3064); OK clang-tidy (19 TUs, 0 finding on the changed lines); OK cppcheck
  (projet-alpha 1 TU, engine 16, base 2, 0 finding); **FAIL include-what-you-use**: projet-alpha 0, base 0, engine 15 touched files.
- include-what-you-use, the engine's files:
  - `+ <string_view>`: `ViewMatricesCascadedUBO.cpp`, `ViewMatrices2DUBO.cpp`, `ViewMatrices3DUBO.cpp`, `AbstractVertexStage.cpp`,
    `Generator/Abstract.cpp`, `RenderableInstance/Abstract.cpp` (and `- <ranges>`), `Program.cpp`, `ShadowCasting.cpp`,
    `DirectionalLight.hpp`, `Scene.rendering.cpp`;
  - `ViewMatrices{2D,3D,Cascaded}UBO.hpp`: `+ <ostream>`, `+ Vulkan/DescriptorSet.hpp`, `+ Vulkan/UniformBufferObject.hpp`;
    `- <iosfwd>`, `-` the two forward declarations;
  - `AbstractVertexStage.hpp`: `+ <sstream>`, `- <iosfwd>`;
  - to judge (not all recognised as the standard library's doing): `ShaderResource.hpp` `+ Graphics/TextureResource/Abstract.hpp`
    `-` its forward declaration; `Program.cpp` `+ Graphics/VertexBufferFormat.hpp`; `Renderer.hpp` `+ <ratio>`;
    `ViewMatricesInterface.cpp` `+ Math/Base.hpp`; `RenderableInstance/Abstract.hpp` `+ PathPoints.hpp` `-` its declaration;
    `Unique.hpp` `+ <stdint.h>`, `+` a declaration of `Renderable::Abstract`, `- Graphics/Renderable/Abstract.hpp`,
    `- Math/CartesianFrame.hpp`.
- 19 launches, all: exit 0, "closed properly", the layer proven (`Insert instance layer "VK_LAYER_KHRONOS_validation"`),
  0 `VUID-`. 0 `[Error]` outside the expected refusals.
- **The cutout**, one crate a launch at the same place (two series), standard / file, then two captures of one launch:
  all lights 0.110, one launch 0.103 to 0.116; sun 0.087 / 0.133, one launch 0.095 to 0.139; spot 0.059 / 0.050, one launch
  0.050 to 0.064; bulb 0.005 / 0.004, one launch 0.007 to 0.008; bulb at ISO 6400 0.069, one launch 0.070 to 0.090.
  `StdCutHigh` / `FileCutHigh`: 0.090 / 0.108 / 0.060 / 0.005 (all, sun, spot, bulb). Control `FileCut` / `FileCutHigh`:
  1.85 / 1.47 / 1.36 / 0.095, and 1.22 at ISO 6400.
- **The world-space cutout**: the `FileSlabHalf` crate is cut at mid height and its spot shadow is clearly shorter. Alone,
  Half / All: sun 3.54, spot 2.44 (4.26 % of the pixels > 24), bulb at ISO 6400 2.15; All / Plain: 0.009, 0.006, 0.064. The
  224-byte 2D block goes through MoltenVK without a defect seen.
- **The time** (`FileBlink`): the crate and the shadow blink, the pause freezes them (5 captures over 13 s, 536 frames drawn,
  difference 0.17 to 0.21) and the resume starts again. Not strictly together in the picture: the crate switches from one
  capture to the next, its shadow on the ground follows in a fade. Red of the crate / of the ground in the sun's shadow, one
  capture every 0.28 s (about 13 frames between two):
  - temporal anti-aliasing on: `18/186 231/155 231/112 231/80 231/60 231/48 231/42 231/38`
  - `PostProcess.disable("TemporalAA")`: `18/187 231/39 231/38 231/37 231/36 231/35`
  - `bypassSceneEffects(1)`: `8/189 232/9 232/9`
- **Refusals**: 17 refused, 17 reason lines naming the material and the reason; then 6 of 6. 68 and 24 `[Error]` lines in all,
  no other. The five definitions that must load: 0 `[Error]`.

## Observations

- The shadow's delay comes from the temporal anti-aliasing (a time constant of about 0.45 s, about 20 frames), not from the
  shadow pass. A small residue stays without it (39 towards 35) and goes with the scene effects off: not isolated; not compared
  with an older engine nor with a changing light on a standard material, so neither "old" nor "a defect" is said.
- The warning "is a cutout the rays see whole" is printed on a machine without ray tracing too.
- The noise of one launch is higher than the Linux one (0.005 to 0.027 there).
- Not done: Debug not launched; no ray-traced lane; the reactive-mask series and `FileScroll` not run.

## References

- Item `docs/todo/saphir-surface-materials.md`, part 3; [graphics topic 46](../subsystems/graphics/46-materials-written-in-a-file.md) § Verified.
- [The RTX 3500 Ada run](2026-12-24-rtx-3500-ada-file-material-part-3-validation.md).
