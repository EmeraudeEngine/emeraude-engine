---
id: 2026-12-30-multi-layered-volume-noise-validation-on-windows
title: Windows validation of the volume noise of the layered material, of the view blocks counted in size_t and of the additive clips, on two devices
date: 2026-12-30
kind: validation
machines:
  - hardware: "Intel Core i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 26H2, MSVC 14.44"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357."
  - hardware: "the same machine, its Intel integrated GPU"
    os: "Windows 11 26H2, MSVC 14.44"
    driver: "Graphics device: 'Intel(R) RaptorLake-S Mobile Graphics Controller' (Integrated GPU device, vendor 0x8086, device 0xa788), driver 'Intel Corporation' (101.7095), driver version 101.7095, Vulkan 1.4.323."
build: Release
heads:
  projet-alpha: main@c53d1b0d
  emeraude-engine: develop@c059e714
  emeraude-base: develop@a7e897bb
  projet-alpha.data: main@00e8d2ec
idle: false
supersedes: []
tags: [validation, windows, materials, layered-material, noise, animation, gate, console, clang-tidy]
---

# Windows validation of the volume noise of the layered material, of the view blocks counted in size_t and of the additive clips, on two devices

## Goal

Does the second push of 2026-12-30 (a rule noise read over the three coordinates of the world, the view blocks
counted in `size_t`, the additive animation clips) build under MSVC, pass the base suite and the gate, and answer
the same numbers as Linux on Windows? Are the two `bugprone-implicit-widening-of-multiplication-result` findings
of the earlier Windows run
([2026-12-30-multi-wetness-ocean-gait-validation-on-windows](2026-12-30-multi-wetness-ocean-gait-validation-on-windows.md))
gone? Run by the Windows peer from a written request; recorded here from its report. Some launches ran while its
gate was running (`idle: false`): no frame rate of this run is a measurement.

## Setup

- The four heads above, every tree reconfigured, clean before and after. MSVC 14.44, `/W4 /WX`.
- Round 1: Release and Debug; the base suite in Release and under MSVC ASan; `GATE_SINCE=HEAD~2 gate.py commit`
  (`HEAD~2`: engine `f76fbdd3`, testbed `3dac184d`, base `c0fe35ce`), clang-tidy 21.1.6.
- Round 2, Release, window-less, its own ports, journal, configuration, cache and CEF folders, the settings never
  written; "Insert instance layer "VK_LAYER_KHRONOS_validation"" read on every launch. Three launches on the
  NVIDIA device (lane "RayTracing"), two on the Intel one (lanes resident: ScreenSpace only).
  - A. The testbed's `terrain` with a data directory added, which holds a layered material `PeerProof/VolumeNoise`
    (four layers; the rule of layer 2 reads a noise with `"Volume": true`) and a mesh `PeerProof/VolumeSkull`
    which wears it, placed at (0, 400, 0), scale 20; `Core.RendererService.getLayeredMaterialLayersAt()` at five
    points, then pictures from 60 m.
  - B. The testbed's `animation-debug`, default options.
  - C. `tools/mcp-conformance.py` on a fresh `terrain` (NVIDIA device).

## Results

### Round 1

- Release: 0 error, 0 warning. Debug: 0 error, 0 warning.
- "tests-release: 23 shards, 30 s — 3289 passed, 0 failed, 6 skipped, 0 sanitizer report(s), 0 bad exit(s);
  3295/3295 tests ran" (4 tests fewer than Linux, as in every run on this platform).
- "tests-asan: 28 shards, 250 s — 3289 passed, 0 failed, 6 skipped, 0 sanitizer report(s), 0 bad exit(s);
  3295/3295 tests ran".
- The gate, exit 1:

  | Step | Verdict |
  |---|---|
  | include-what-you-use | N/A |
  | clang-tidy (changed lines), 765 s | FAIL |
  | build (clang) | N/A |
  | build (the step's "GCC Release" label; MSVC here) | OK |
  | touched, template guard, no direct stream access, no direct trigonometric call, no local hides a name at namespace scope | OK |
  | cppcheck, 940 s: 7 + 7 + 6 TUs | OK, 0 finding |
  | base tests (Release, sharded), 85 s | OK |

- clang-tidy, 20 TUs, 9 findings on the changed lines:
  - 1 kept on purpose: `src/Console/VisualConsoleAdapters.cpp:785`, `bugprone-easily-swappable-parameters`;
  - 2 in the testbed's `src/Builtin/AnimationDebug.cpp:118, 119`, `modernize-use-designated-initializers`;
  - 6 in the base's `src/Testing/test_AnimationAdditive.cpp:293, 452, 565, 674, 675, 676`,
    `clang-analyzer-cplusplus.NewDeleteLeaks`, "field '_Rep'".
- `bugprone-implicit-widening-of-multiplication-result` on `ViewUBOElementCount`: gone. The gate no longer lists
  it, and the check run alone on `ViewMatrices2DUBO.cpp`, `ViewMatrices3DUBO.cpp` and `ViewMatricesCascadedUBO.cpp`
  gives 0 finding, while the same command on the 2D header of `f76fbdd3` still finds it.
- The review list (330 findings on unchanged lines of 67 TUs) was not triaged.

### Round 2

- Five launches: each exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`, "Log file closed properly", no "Unable to
  compile".
- A. Both "Registered 'PeerProof/...'" lines present. The same answers on both devices, and the same as Linux to
  the digit:

  | Point | Dominant | Masks of layers 0 to 3 | Shares of layers 0 to 3 | Slope |
  |---|---|---|---|---|
  | 3 | 2 | 1.0, 1.0, 0.55196, 0.0 | 0.0, 0.18824, 0.81176, 0.0 | 0.0 |
  | 4 | 3 | 1.0, 0.54034, 0.0, 0.50199 | 0.12592, 0.36217, 0.0, 0.51191 | 0.0 |
  | 5 | 3 | 1.0, 0.63486, 0.0, 1.0 | 0.0, 0.0, 0.0, 1.0 | 0.0 |
  | 6 | 2 | 1.0, 0.98778, 1.0, 0.31699 | 0.0, 0.0, 1.0, 0.0 | 0.0 |
  | 7 | 2 | 1.0, 0.0, 1.0, 0.0 | 0.0, 0.0, 1.0, 0.0 | 59.833 |

  The wetness is 0.0 at the five points. Pictures from 60 m, three sides on the NVIDIA device and two on the Intel
  one: the skull is drawn with patches of gravel (most of it), sand, green-grey rock and a little grass, the same
  patches at the same places on both devices; neither black nor of one flat colour. A small area under each eye
  shows the gravel drawn out in vertical streaks. On the Intel device the first of three pictures failed ("No frame
  was presented within 5000 ms") while the gate was running.
- B. Exit 0, 0 `VUID-`, 0 `[Error]` on both devices. The view is covered most of the time by the explosions of a
  character's salvos on the camera. NVIDIA, 4 pictures over 22 s: two covered, two readable through a haze, in
  which every character and the box are drawn. Intel: 1 picture of 4, covered; the other 3 got no frame within 5 s,
  with the gate running and 78 "Slow pipeline creation" lines on a cold cache.
- C. "2482 checks passed, 0 failed.", the number of Linux. By section: Lifecycle 18, Modern request validation 8,
  HTTP and security 13, Malformed JSON 16, Tools 2416, Screenshot 4, Keep-alive / pipelining / concurrency 3,
  Notification streams 4.

## Observations

- The six `NewDeleteLeaks` findings, and the two of the earlier Windows run in `test_AnimationLayers.cpp`, are
  reported as false positives of the analyser on MSVC's `std::shared_ptr`: a 12-line file with none of the
  cascade's code gets the same message on code which cannot leak (a helper which returns
  `m.has_value() ? std::make_shared< const Big >(*std::move(m)) : nullptr` after an `EXPECT_TRUE`, its result read
  by a test), and none with a plain `return std::make_shared< const Big >()`. Not checked on another machine; no
  rewrite was tried in the tests.
- The streaks under the eyes of the skull are also in the Linux and the macOS pictures
  ([2026-12-30-apple-m6-layered-volume-noise-validation](2026-12-30-apple-m6-layered-volume-noise-validation.md)):
  they follow the mesh, not the device.
- The fix of the view blocks' element count (`size_t` from the first operand) is confirmed by the platform which
  reported the finding.

## Not run

The look of the additive clips, of the shield and of the breathing; the conformance on the Intel device; the Debug
application at run time; any frame rate; AMD.

## References

- The request and the Linux reference answers: `docs/subsystems/graphics/63-layered-materials.md` § Proof.
- The earlier Windows run: [2026-12-30-multi-wetness-ocean-gait-validation-on-windows](2026-12-30-multi-wetness-ocean-gait-validation-on-windows.md).
- The macOS run of the same push: [2026-12-30-apple-m6-layered-volume-noise-validation](2026-12-30-apple-m6-layered-volume-noise-validation.md).
