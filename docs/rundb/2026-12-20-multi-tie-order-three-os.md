---
id: 2026-12-20-multi-tie-order-three-os
title: The tie-order lot on Linux, Windows and macOS — the generated GLSL of DamagedHelmet and the city replay
date: 2026-12-20
kind: validation
machines:
  - hardware: "Desktop, Intel Core i9-14900K 24 cores / 32 threads, 128 GB RAM, GPU NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13 (x86-64), GCC 14.2.0"
    driver: "NVIDIA proprietary 620.70.10"
  - hardware: "Laptop, Intel Core i7-13850HX 20 cores / 28 threads, 80 GB RAM, GPU NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB (+ Intel UHD)"
    os: "Windows 11, MSVC 19.44"
    driver: "Nvidia 32.0.15.9658"
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27 (SDK 27.3, AppleClang 21.0.0)"
    driver: "MoltenVK 1.4.2"
build: Release
heads:
  projet-alpha: main@872a66fe
  emeraude-engine: develop@7b591c8a (docs only on top of 009cddfa; macOS with the LinkOrder fix pushed as c4dccbc4)
  emeraude-base: develop@e3ae59b (macOS with the test fix pushed as 10d29f1)
idle: true
supersedes: []
tags: [determinism, tie-order, glsl, replay, cross-platform, peer]
---

# The tie-order lot on Linux, Windows and macOS

## Goal

Item `results-that-depend-on-a-tie-order`: after the material components walk in `ComponentType` order and Saphir's
structures in declaration order, does Windows generate the same GLSL as Linux (MSVC hashes an enumeration with FNV-1a,
which parted the old unordered walk)? And does the recorded city drive still give the same physics digests on the
three OS on these heads?

## Setup

Recorded by the session that owns the repository, from the Windows and macOS lanes' exact lines.
- GLSL: `--load-demo asset-loader --demo-options asset=Models/DamagedHelmet/glTF-Binary/DamagedHelmet.glb
  --window-less`, the validation layer, an empty `--cache-directory`, a settings copy with
  `Core/Graphics/Shader/EnableSourceCodeDump` true and both shader caches off; the helmet loaded, +20 s,
  `Core.shutdown()`. The files of `<cache>/generated-shaders/` compared as a multiset of (name without its trailing
  `_<std::hash of the source>`, which is implementation-defined; sha256 of the content). Linux's 37 files: tarball
  sha256 `df93e544…`, manifest `a81d9c90…`.
- Replay: projet-alpha `--load-demo city --demo-options replay=replay-1797636457.json` (recorded on Linux on
  2026-12-19, sha256 `aca531af…c957a2`, copied into each machine's captures folder for the run, then removed),
  window-less, the validation layer; the verdict line is the engine's own.

## Results

### Generated GLSL of DamagedHelmet

| OS | Result |
|---|---|
| Linux | 37 shaders (the reference; byte for byte the same from the pushed heads before the lot and from the lot) |
| Windows, the lane's own settings | 36/37: `PostProcessing/PostProcessingFragmentShader.frag` differs from line 23, not by line endings — a SETTING: `Core/Graphics/PostProcessing/TemporalAA/Enabled` = true there (CAS sharpening main), false on Linux (FXAA + sharpen) |
| Windows, `TemporalAA/Enabled` = false in the copy | **37/37 identical** (both `OverlayRenderingFragmentShader.frag` variants included) |

### City replay

| OS | Verdict line |
|---|---|
| Linux | `Replay of 'replay-1797636457.json': the same physics digests on all 1162 common cycles.` |
| Windows | `Replay of 'replay-1797636457.json': the same physics digests on all 1162 common cycles.` |
| macOS | `Replay of 'replay-1797636457.json': the same physics digests on all 1162 common cycles.` |

Windows also wrote `replay-1797786166.json` (151 input changes over cycles 0 to 2536, 2536 digests from cycle 0),
removed afterwards; macOS's run lasted about 9 min (36180 cycles: the verdict is written at the act's end) and its own
replay file was removed too.

Every run: the validation layer proven loaded (`Insert instance layer "VK_LAYER_KHRONOS_validation"`), 0 `VUID-`,
exit 0; the one `[Error]` line is the audio input's ("There is no audio input device on the system!", the wave audio
driver). GPU lines: Windows "NVIDIA RTX 3500 Ada Generation Laptop GPU (Performance mode)"; macOS "Apple M6
(Performance mode)", "Driver version : MoltenVK 1.4.2".

## Observations

- The material and Saphir walks no longer depend on the standard library: Windows writes Linux's GLSL.
- A cross-platform GLSL comparison needs the same post-processing keys on both machines (TAA picks the sharpening
  pass): compare with the settings aligned, as for pixels (`visual-measurement` § 2).
- macOS did not build at these heads (libc++ only: `LinkOrder`'s requires-clause, and a base test printing
  `file_time_type`); its replay ran with the two fixes, pushed right after (engine `c4dccbc4`, base `10d29f1`).
- The macOS base suite at those heads: 3048 ran, 3041 passed, 7 skipped (macOS's usual skips), 0 failed; Linux runs
  3050 at `e3ae59b`. The two-test gap is the two tests under `#if IS_LINUX` (the `--gtest_list_tests` of both OS
  compared at base `21835a8`, 3057 against 3055 lines with the 6 `DISABLED_`): `IOFileUtils.aPseudoFileIsRefusedNotReadEmpty`
  (procfs, Linux by nature) and `BaseProcess.noDescriptorIsLeftOpen` (it counts `/proc/self/fd`: no other OS checks
  that `runProcess()` leaks no descriptor).

## References

- Item `results-that-depend-on-a-tie-order`; runs `2026-12-20-rtx-3070-ti-material-and-saphir-order-pixel-ab`,
  `2026-12-20-rtx-3070-ti-tie-order-lot-physics-unchanged`; caution points § "macOS only: a constraint on a
  comparator's DECLARATION…".
