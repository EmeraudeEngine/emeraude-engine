---
id: 2026-12-24-apple-m6-file-material-part-4-validation
title: Materials written in a file, part 4, on macOS - the blended surface, its shadow, the refusals
date: 2026-12-24
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core"
    os: "macOS 27"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b02020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release (Debug built, not launched)
heads:
  projet-alpha: main@82c34272a17aec5932f573a2d858e25ccd3ecf6b
  emeraude-engine: develop@953c96a22f972caa5a474447454b8744b360493f
  emeraude-base: develop@f6567fbd2707581958a79eb3600d2aef20a0c8fc
  projet-alpha.data: main@cb62a76fdf76f4751b1d9b4b44c20b616aa8f0d0
idle: unknown (not stated by the report)
supersedes: []
tags: [materials, saphir, blending, shadows, moltenvk, iwyu, refusals, peer]
---

# Materials written in a file, part 4, on macOS

## Goal

Does part 4 (engine `953c96a2`: a blended surface written as a file, `Normal` and `Add`, its shadow cut at 0.5) build and behave
on macOS as on Linux ([the Linux run](2026-12-24-rtx-3070-ti-file-material-blending.md))? MoltenVK has no ray-traced lane.
Recorded from the peer's report, its lines kept.

## Setup

Release, window-less, `LightingLane=ScreenSpace`, a pinned exposure (16 / 0.008 / 100), the bench's data archive (sha256 as
announced). Scene `light-and-shadow-debug`, one crate a launch. A figure is the mean absolute difference per channel, out of
255, lowest to highest pair.

## Results

- Release EXIT=0, 0 error, 0 warning (258/258). Debug the same, built, not launched. `-Wdocumentation -Werror` on
  `ShaderResource.cpp`: 0.
- `GATE_SINCE=HEAD~1 gate.py commit`: EXIT 2. OK touched, template guard, direct stream, trigonometric; ENV builds (release exit
  0, then the clang sanitizer tree does not exist on that machine); OK base tests (3059 passed, 0 failed, 7 skipped, 3066/3066);
  OK clang-tidy (6 TUs, 0 on the changed lines); OK cppcheck (projet-alpha 1 TU, engine 1, base 4, 0 finding); **FAIL
  include-what-you-use**: engine 1 file, base 2.
- include-what-you-use: the engine's `ShaderResource.hpp` `+1 -1`, the same two lines as part 3, nothing new. Outside this lot
  (the base commit that `HEAD~1` holds there): `test_Time.cpp`, `Time/Statistics/{Abstract,CPUTime,RealTime}.hpp`, `CPUTime.cpp` —
  it asks `CPUTime.hpp` for `<_time.h>`, and `test_Time.cpp` for `<_stdio.h>`, `<_time.h>`, `<string_view>` (Apple's internal
  headers).
- 11 launches: exit 0, "closed properly", the layer proven, 0 `VUID-`, 0 `[Error]` outside the refusals.
- **A glass at opacity 0.6**, standard / file, then inside one launch (standard ; file), then between two launches (standard ; file):

  | Lights | Standard / file | One launch | Two launches |
  |---|---|---|---|
  | all | 0.009 to 0.133 | 0.083 to 0.117 ; 0.084 to 0.122 | 0.012 to 0.119 ; 0.026 to 0.132 |
  | sun | 0.077 to 0.110 | 0.015 to 0.018 ; 0.019 to 0.105 | 0.010 to 0.021 ; 0.087 to 0.107 |
  | spot | 0.045 to 0.068 | 0.004 to 0.052 ; 0.004 to 0.054 | 0.009 to 0.054 ; 0.011 to 0.058 |
  | bulb | 0.004 to 0.008 | 0.007 ; 0.007 to 0.008 | 0.004 to 0.007 ; 0.003 to 0.008 |

  Standard / file stays within the file material's own spread, within 0.010 at the spot. Pixels beyond 4 levels: 0.004 to
  0.085 %, the highest 104 — as many between two captures of one material (0.019 to 0.078 %, the highest 115). On the crate: 5
  levels at most, standard / file like standard / standard and file / file. With the 6 all-light captures of each side
  averaged: signed difference 0.001, the 13 pixels beyond 4 all on the small animated character.
- **At opacity 0.3**, standard / file, then one launch: all 3.18 to 3.25 | 0.080 to 0.126; sun 2.11 to 2.13 | 0.018 to 0.019;
  spot 3.06 to 3.07 | 0.006 to 0.053; bulb 0.134 to 0.140 | 0.007 to 0.008. By eye the difference is the shadow (the standard
  one full, the file one none), as decided.
- By eye: the glass, `Add` and a variant back to `"None"` as expected; a blended surface that reads the view direction casts
  no shadow (its warning once); a blended foliage cuts its shadow at the sun and the spot. 0 `[Error]`.
- **Refusals**: 6 refused, 24 `[Error]` lines, one reason line each (4 on the mode, 2 on the cutout), 18 cascade lines.

## Observations

- Once per blended material and per launch, the warning "is a cutout or a blended surface the rays see whole…" is printed on
  a machine WITHOUT ray tracing.
- The sun-alone pairs fall in two groups (near 0.02 and near 0.10) inside one material too: a spread, not a difference of
  the two materials.
- Not done: Debug not launched; no ray-traced lane, so the materials with a `RayTracing` block were not compared; the standard
  blended foliage was not run; `Multiply` set aside (item `file-material-multiply-filter`).
- 91 captures deleted after their proof, the folder back to its content; settings and pipeline cache unchanged.

## References

- Item `docs/todo/saphir-surface-materials.md`, part 4; [graphics topic 46](../subsystems/graphics/46-materials-written-in-a-file.md) § Verified.
- [The RTX 3500 Ada run](2026-12-24-rtx-3500-ada-file-material-part-4-validation.md).
