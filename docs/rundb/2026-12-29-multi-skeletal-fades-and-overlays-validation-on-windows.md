---
id: 2026-12-29-multi-skeletal-fades-and-overlays-validation-on-windows
title: The cross-fade of the skeletal clips and the clips over a part of the body, verified on Windows, on two GPUs
date: 2026-12-29
kind: validation
machines:
  - hardware: "Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB + Intel UHD (Raptor Lake-S)"
    os: "Windows 11 (26H2)"
    driver: "'NVIDIA RTX 3500 Ada Generation Laptop GPU', driver 621.47, Vulkan 1.4.357; 'Intel(R) RaptorLake-S Mobile Graphics Controller', driver 101.7095, Vulkan 1.4.323"
build: Release
heads:
  projet-alpha: main@e4150b8b
  emeraude-engine: develop@72b382f6
  emeraude-base: develop@2a761527
  projet-alpha.data: main@e3df506d
idle: not reported (nothing was timed)
supersedes: []
tags: [validation, windows, animation, skeletal, cross-fade, overlay, clang-tidy]
---

# The cross-fade of the skeletal clips and the clips over a part of the body, verified on Windows, on two GPUs

## Goal

Both had only been compiled and run on Linux: do they compile under MSVC, do their tests pass, do their console commands answer
the same on Windows? Recorded from the peer session's report, its lines quoted. The same lot on macOS:
`2026-12-29-apple-m6-skeletal-fades-and-overlays-validation.md`.

## Setup

The four heads above, trees clean before and after, every tree configured again. MSVC 14.44, `/W4 /WX`, Release and Debug; the
base suite in Release and under MSVC's AddressSanitizer; `GATE_SINCE=HEAD~6 gate.py commit`. Three window-less launches of the
testbed's `animation-debug`, `VK_LAYER_KHRONOS_validation` proven inserted on each: the commands below on the NVIDIA then on the
Intel GPU, then the two conformance tools on the NVIDIA one.

## Results

- Builds: 0 error, 0 warning, in Release and in Debug.
- Base suite: "tests-release: 23 shards, 25 s — 3211 passed, 0 failed, 6 skipped, 0 sanitizer report(s), 0 bad exit(s); 3217/3217
  tests ran"; "tests-asan: 28 shards, 256 s", the same counts. `AnimationLayers.*`: 26 passed in both; the other animation
  tests: 22 in both.
- Gate: exit 1 by clang-tidy alone (12 findings, below). cppcheck 6 + 10 + 4 TUs, 0 finding; include-what-you-use and the clang
  build do not apply there; every other step OK.
- clang-tidy 21.1.6, 20 TUs, on the changed lines:

| Findings | Where | Reading |
|---|---|---|
| 2 `bugprone-easily-swappable-parameters` | `VisualConsoleAdapters.cpp`, the handlers of `Visual.playClip` and `Visual.playOverlay` | kept on purpose, known |
| 8 `modernize-use-designated-initializers` | `VisualConsoleAdapters.cpp`, the `amongChoices()` lists of `playClip`, `setOverlay` and `playOverlay` | true; the Linux run cannot see them (below). With `{.value = …, .label = …}` on the 8 lines: 8 before, 0 after, on a scratch copy MSVC compiles |
| 2 `clang-analyzer-cplusplus.NewDeleteLeaks` | emeraude-base `test_AnimationLayers.cpp`, "Potential leak of memory pointed to by field '_Rep'" | the control block of a `std::make_shared` returned by `branchOf()` |

- `playClip` on a paladin with a fade of 0.5 s. NVIDIA, at once: `"fading":true`, `run_1` 0.99674 and `slash_1` 0.0032593, the
  numbers of macOS. Intel, at once: `run_1` 1.0 and `slash_1` 0.0 (no logic cycle had passed yet). One second later on both:
  `slash_1` alone at 1.0.
- `playOverlay` on a revenant, the same answers on both GPUs: refused before `setOverlay` with one `[Error]` ("The clip 'run'
  cannot start on the overlay 2 (no joints, or a wrong duration: a fade of 0.1 s, a return of 0.2 s), refused !"). After
  `setOverlay(2, Spine1)`: `strike_1` on the overlay, weight 1.0, while the main layer went from `idle` to `fire` by itself. After
  `releaseOverlay`: weight 0.0, no layer. An overlay out of range: "Argument 'overlay' expects 0 to 2, got '3'."
- Both launches: exit 0, the journal closed, 0 `VUID-`, 1 `[Error]`, the refusal above. Third launch: "6590 checks passed, 0
  failed" (console), "2458 checks passed, 0 failed" (MCP), 0 `VUID-`, 0 `[Error]`, exit 0.

## Observations

- The 8 designated initializers: the check does not see a brace list given to a `std::vector` of the GNU standard library and
  sees it with the Microsoft one (known since the mask clipmap, `docs/static-analysis-ledger.md`). A Linux zero of this check
  proves nothing for `amongChoices()`.
- The 2 leaks: not confirmed by a leak detector there (MSVC's AddressSanitizer has none). On Linux the 26 tests of
  `AnimationLayers` run under GCC's AddressSanitizer, whose leak detector is on by default: 0 report.
- The picture taken during the overlay is a full yellow frame on both GPUs: the revenant's rockets burst on the player, who holds
  the camera. Nothing to do with the clips.
- "Slow pipeline creation" warnings: 15 on the NVIDIA GPU (60 to 120 ms each), 60 on the Intel one (52 to 723 ms each).

Not run: the look of the fades, of the overlays and of the blows over the gait; the player moving around the combatants; the
conformance tools on the Intel GPU; the Debug application; the frame rate; an AMD GPU.

## References

- The topic docs: `docs/subsystems/animations/08-skeletal-cross-fade.md`, `09-skeletal-overlays.md`.
- The verdicts of the tools: `docs/static-analysis-ledger.md`, the rows of the two lots.
