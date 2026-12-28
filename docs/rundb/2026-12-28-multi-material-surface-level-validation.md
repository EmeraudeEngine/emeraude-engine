---
id: 2026-12-28-multi-material-surface-level-validation
title: The surface level of the materials verified on macOS and Windows
date: 2026-12-28
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory"
    os: "macOS 27.2.1"
    driver: "Graphics adapters (operating system): 1 | 'Apple M6' (vendor 0x106b, device 0x0, driver com.apple.AGXG18G 363.5.5); MoltenVK"
  - hardware: "Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB + Intel RaptorLake-S Mobile Graphics"
    os: "Windows 11, MSVC 14.44"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357. / Graphics device: 'Intel(R) RaptorLake-S Mobile Graphics Controller' (Integrated GPU device, vendor 0x8086, device 0xa788), driver 'Intel Corporation' (101.7095), driver version 101.7095, Vulkan 1.4.323."
build: Release (and Debug builds; functional runs)
heads:
  projet-alpha: main@9feb571
  emeraude-engine: develop@e3d9a93f
  emeraude-base: develop@cde7bc5
  projet-alpha.data: main@f10eeb6
idle: false (functional checks; single pictures, no noise floor)
supersedes: []
tags: [validation, materials, family-level, surface-level, macos, windows, intel]
---

# The surface level of the materials verified on macOS and Windows

## Goal

Does engine `develop@e3d9a93f` (`Material::AbstractSurface`, a move) build clean on AppleClang and MSVC, and draw as
the head before it?

## Setup

Trees reconfigured (two sources added). Release and Debug builds, `GATE_SINCE=HEAD~1 gate.py commit`, window-less
launches with the validation layer proven inserted: `light-and-shadow-debug` (also `particles=cutout` and
`particles=smoke`), `relief`, `sky-lab`, `labyrinth`, a crate with a transmission texture.

## Results

**macOS**: Release, Debug and the application's ASan tree: exit 0, 0 error, 0 warning. Gate: every step OK but
`ENV build (clang)` (a tree this machine does not have); clang-tidy 8 TUs, 0 finding on the changed lines; cppcheck 0;
base suite 3137 passed, 0 failed, 5 skipped. `-fsyntax-only -Wdocumentation -Werror`: 43 units, 0 failed. Seven
launches: exit 0, 0 `ID:VUID-`, 0 `[Error]`, the journal closed properly. Against earlier single pictures (mean
absolute difference 0-255, pixels beyond 8): `light-and-shadow-debug` 0.0985, 23; `relief` 0.3246, 0; `labyrinth`
0.0076, 0; the transmission crate 0.0874, 35; cutout sprites 0.1857, 3544 (moving).

**Windows**: Release and Debug (`/W4 /WX`): exit 0, 0 error, 0 warning. Gate exit 0 (include-what-you-use and the
clang build N/A); clang-tidy 8 TUs 0; cppcheck 0; base suite 3133 passed, 0 failed, 6 skipped. Twelve launches: exit 0,
0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`, 0 `[Fatal]`, the journal closed properly. Against `4a29cf5e`, one picture
each (mean, share of pixels beyond 8): NVIDIA `light-and-shadow-debug` 0.124, 0.07 %; `relief` 0.784, 0.66 %;
`sky-lab` 0.020, 0 %; the transmission crate 0.091, 0.02 %; Intel `light-and-shadow-debug` 0.096, 0.01 %. NVIDIA
`labyrinth` under its flickering lamp: the animated panel and a steady one drawn.

## Observations

- **An older defect, Intel GPU under Windows only**: the cutout sprites are drawn in thin curved slices. The same on
  `4a29cf5e` built apart; the 197 scene shaders of the two binaries are identical to the byte. Item
  `cutout-sprites-drawn-in-slices-on-intel-windows`.
- The MSVC build passes `/wd4251` and `/wd4275`: it cannot report an exported class whose member type is not exported
  (the new level holds a `Physics::PhysicalMaterial`).
- macOS: the `labyrinth` picture is the start view, without an animated panel: its 3D coordinates are not proven by
  the picture there.
- A warning in the cutout launches, both Windows GPUs: "The shader material 'Debug/ParticleRing' is a cutout or a
  blended surface the rays see whole: its 'RayTracing' gives neither an 'Opacity' nor a texture as 'Albedo'."
- Not run: the Debug binary at run time, `relief technique=mesh-shaders`, the other demos on the Intel GPU, AMD.

## References

- Graphics doc `61-the-family-level-of-the-materials.md` § The surface level; run
  `2026-12-28-rtx-3070-ti-material-surface-level`.
