---
id: 2026-12-24-rtx-3500-ada-file-material-part-4-validation
title: Materials written in a file, part 4, on Windows - the blended surface, its shadow, the rays, the refusals
date: 2026-12-24
kind: validation
machines:
  - hardware: "Laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, GPU NVIDIA RTX 3500 Ada Generation Laptop 12 GB"
    os: "Windows 11"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (597.34), driver version 597.34, Vulkan 1.4.329."
build: Release, and Debug where said
heads:
  projet-alpha: main@82c34272a17aec5932f573a2d858e25ccd3ecf6b
  emeraude-engine: develop@953c96a22f972caa5a474447454b8744b360493f
  emeraude-base: develop@f6567fbd2707581958a79eb3600d2aef20a0c8fc
idle: unknown (not stated by the report)
supersedes: []
tags: [materials, saphir, blending, shadows, ray-tracing, refusals, msvc, peer]
---

# Materials written in a file, part 4, on Windows

## Goal

Does part 4 (engine `953c96a2`: a blended surface written as a file, `Normal` and `Add`, its shadow cut at 0.5) build and behave
on Windows as on Linux ([the Linux run](2026-12-24-rtx-3070-ti-file-material-blending.md)), in both lighting lanes? Recorded
from the peer's report, its lines kept.

## Setup

The bench's data archive (9023 bytes, its sha256 as announced). Scene `light-and-shadow-debug`, one crate a launch (x = 1.5),
3 captures with all the lights, then the sun, the bulb and the spot alone, 2 each. A figure is the mean absolute difference per
channel, out of 255.

## Results

- Builds, 254 steps each, MSVC 14.44.35207: Release EXIT 0 (473 s), Debug EXIT 0 (449 s), 0 error, 0 warning.
- `GATE_SINCE=HEAD~1 gate.py commit`: EXIT 0, every step OK (include-what-you-use and the clang sanitizer build N/A on Windows).
  clang-tidy 6 TUs, 0 on the changed lines (the designated-initializer finding of part 3 is gone); cppcheck engine 1 TU, base 4,
  projet-alpha 1, 0 finding; base suite 3063/3063 ran, 3057 passed, 0 failed, 6 skipped. The review list: 246 in 53 TUs, 196 set
  aside; not triaged.
- 13 launches, each: exit 0, 0 `VUID-`, the layer proven, "closed properly". 0 `[Error]` outside the refusals.
- **A glass at opacity 0.6, lane without ray tracing**:

  | Lights | Standard, one launch | File, one launch | Standard / file |
  |---|---|---|---|
  | all | 0.009 to 0.092 | 0.014 to 0.104 | 0.019 to 0.115 (the highest pixel 81, at most 0.12 % beyond 4) |
  | sun | 0.009 (one pair) | 0.011 (one pair) | 0.103 to 0.108 (the highest 69, 0.08 % beyond 4) |
  | bulb | 0.006 | 0.004 | 0.001 to 0.006 |
  | spot | 0.052 | 0.045 | 0.045 to 0.055 |

- **The same, ray-traced lane, the file material with its `RayTracing` block**: all 0.095 to 0.115 | 0.098 to 0.131 | 0.032 to
  0.121 (the highest 60, at most 0.07 % beyond 4); sun 0.114 | 0.115 | 0.086 to 0.130; bulb 0.002 | 0.002 | 0.004 to 0.005 (the
  highest 3); spot 0.049 | 0.061 | 0.016 to 0.067.
- **Control, the file material without the block**, standard / file: all 0.386 to 0.410 (0.99 % beyond 4), sun 0.448 to 0.504
  (3.2 %), bulb 0.069 to 0.072, spot 0.294 to 0.310 (0.56 %).
- **At opacity 0.3, lane without ray tracing**: all 0.079 to 0.115 | 0.019 to 0.129 | 3.183 to 3.250 (the highest 190, 9.4 %
  beyond 4); sun 0.012 | 0.109 | 2.107 to 2.116 (6.1 %); bulb 0.004 | 0.001 | 0.137 to 0.138; spot 0.053 | 0.005 | 3.063 (6.8 %).
  By eye: the shadow (the standard one full, the file one none), as decided.
- By eye: the glass transparent, `Add` brighter, the variant back to `"None"` opaque. A blended surface that reads the view
  direction: both lanes, no shadow, its warning once. A blended opaque and a blended foliage: a cut shadow, both lanes. 0
  `[Error]`.
- **Refusals**: six refused, 24 `[Error]` lines, one reason each (four on the mode, two on the cutout).
- **Debug**: the glass, the view-direction surface and the foliage in the lane without ray tracing; the glass with its block,
  `Add` and the foliage in the ray-traced lane: no assertion, 0 `[Error]`.

## Observations

- ⚠️ The sun alone, standard / file, is ten times its one-launch figure — but that figure is ONE pair. Other launches give 0.109
  for the same pair with nothing changed, and 0.114, 0.115 in the ray-traced lane: a pair falls near 0.01 or near 0.10. Read as
  the spread; no more captures were taken. A few pixels pass 4 levels inside one launch too (0.04 to 0.07 %).
- Not run: the Intel integrated GPU, the part 3 series on this head, a blended foliage without its block, the live editing of
  a blended material, the base suite under the address sanitizer.
- 75 captures added, proven, deleted. Settings unchanged.

## References

- Item `docs/todo/saphir-surface-materials.md`, part 4; [graphics topic 46](../subsystems/graphics/46-materials-written-in-a-file.md) § Verified.
- [The Apple M6 run](2026-12-24-apple-m6-file-material-part-4-validation.md).
