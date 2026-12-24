---
id: 2026-12-24-rtx-3500-ada-file-material-part-3-validation
title: Materials written in a file, part 3, on Windows - the cutout, its shadows, the time, the rays, the refusals
date: 2026-12-24
kind: validation
machines:
  - hardware: "Laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, GPU NVIDIA RTX 3500 Ada Generation Laptop 12 GB"
    os: "Windows 11"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (597.34), driver version 597.34, Vulkan 1.4.329."
build: Release, and Debug where said
heads:
  projet-alpha: main@82c34272a17aec5932f573a2d858e25ccd3ecf6b
  emeraude-engine: develop@e9fa441aeb33ed4f95a55ca802d79e23fa684871
  emeraude-base: develop@62d4f488f0920f419ce99aaf39cf5c615caa067f
idle: unknown (not stated by the report)
supersedes: []
tags: [materials, saphir, cutout, shadows, ray-tracing, refusals, msvc, peer]
---

# Materials written in a file, part 3, on Windows

## Goal

Does part 3 (engine `e9fa441a`) build and behave on Windows as on Linux
([the Linux run](2026-12-24-rtx-3070-ti-file-material-cutout-time-ray-tracing.md),
[its review refusals](2026-12-24-rtx-3070-ti-file-material-review-refusals.md))? Recorded from the peer's report, its lines kept.

## Setup

Detached clean worktrees at the heads above; the bench's data archive (10201 bytes, its sha256 as announced); the bench's
launch script adapted (paths, no numpy, one capture about every 2.3 s, own caches). Scene `light-and-shadow-debug`. A figure is
the mean absolute difference per channel, out of 255: closest / median / farthest pair.

## Results

- Builds, 361 steps each, MSVC 14.44.35207: Release EXIT 0 (565 s), Debug EXIT 0 (533 s), 0 error, 0 warning.
- `GATE_SINCE=HEAD~2 gate.py commit`: EXIT 1. OK: touched, template guard, direct-io, portable-math, builds (release; asan N/A
  on Windows), base tests (3061/3061 ran, 3055 passed, 0 failed, 6 skipped), cppcheck (engine 16 TUs, base 2, projet-alpha 1:
  0 finding). N/A: include-what-you-use. FAIL: clang-tidy, 19 TUs, 1 finding on the changed lines:
  `src\Graphics\Material\ShaderResource.cpp:1874: use designated initializer list to initialize 'RTTextureSlot' [modernize-use-designated-initializers]`
  (the `outSlots.push_back({...})` of `collectRTTextures()`).
- Review list (unchanged lines, not a verdict): 352 in 66 TUs, 295 TUs set aside; not triaged.
- 16 launches: the validation layer proven in each (`Insert instance layer "VK_LAYER_KHRONOS_validation"`), exit 0, 0 `VUID-`,
  "Log file closed properly". `[Error]` lines: only those of the two refusal launches.
- **The cutout** (`StdCut, StdCutHigh, StdCut` against `FileCut, FileCutHigh, FileCutSame`, 8 captures a side):
  standard, one launch 0.009 / 0.130 / 0.162 (max 70, 0.20 % > 4); file, one launch 0.012 / 0.132 / 0.163 (max 70, 0.21 % > 4);
  standard / file 0.009 / 0.129 / 0.163 (max 70, 0.21 % > 4).
- **The world-space cutout** (`FileSlabHalf, All, Plain`): 0 `[Error]`; each light alone, the shadow of `FileSlabHalf` is the one
  of half a crate (clear for the spot and the sun, visible for the bulb once amplified x6). `FileSlabAll` against
  `FileSlabPlain`: all lights 0.078 to 0.121; sun 0.071 to 0.102; spot 0.012 to 0.047; bulb 0.000 to 0.005; 0 % > 24 everywhere.
- **The time** (`FileBlink`), mean level, 8 captures then 3 in a pause:
  crate front `41.1 130.1 41.0 41.2 130.2 41.0 130.2 130.2 | 130.2 130.1 130.2`;
  sun shadow `125.7 13.8 127.7 88.4 18.4 127.0 13.2 69.6 | 12.6 12.7 12.8`. Crate and shadow blink together and the pause
  freezes both (whole frame in the pause: 0.138 to 0.164, max 76).
- **The rays** (ray-traced lane, mirror ground, 3 captures a side): standard, one launch 0.011 / 0.051 / 0.052; file, one launch
  0.049 / 0.056 / 0.073; standard / file 0.012 / 0.052 / 0.076 (max 44, 0.07 % > 4). Control, standard against the file material
  without its block: 4.289 / 4.319 / 4.324 (11.6 % > 4, 4.41 % > 24).
- **Refusals**: 17 refused with 17 distinct reason lines; then 6 with 6. Each refusal writes four `[Error]` lines (the reason,
  two of the resource chain, one "failed to load"): 68 and 24. The five definitions that must load: 0 `[Error]` in both lanes.
- Debug, for the assertions: lane without ray tracing `FileCut, FileSlabHalf, FileBlink`, ray-traced `FileCut, FileRock,
  FileGlow`: no assertion, 0 `VUID-`, exit 0.

## Observations

- The clang-tidy finding was not reported by the Linux run of the same clang-tidy version; it is fixed with part 4.
- The spread of ONE launch is about six times the Linux one (median 0.130 against 0.020); cause not looked for.
- Captures 3 and 7 of the blink show the crate switched and its shadow half way: the peer's reading, not proven there, is the
  temporal anti-aliasing still converging on the ground. The Apple M6 run of the same day measured it.
- Not run: the Intel integrated GPU, `FileWorld`, the reactive-mask series, `FileOpaqueCut`, `FileCutOpacity`, `FileMetal`, a
  live reload of these materials.

## References

- Item `docs/todo/saphir-surface-materials.md`, part 3; [graphics topic 46](../subsystems/graphics/46-materials-written-in-a-file.md) § Verified.
- [The Apple M6 run](2026-12-24-apple-m6-file-material-part-3-validation.md).
