---
id: 2026-12-29-apple-m6-layered-material-noise-validation
title: The layered material's noise, far scale and variation verified on macOS, with their cost
date: 2026-12-29
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.2.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@0a1e5998b74b
  emeraude-engine: develop@83b13e6ccea6
  emeraude-base: develop@cde7bc58b5e2
  projet-alpha.data: main@28c3089ab74e
idle: true (97.9 to 99.2 % idle CPU before every launch, a terminal only; no build, no other instance; one sample showed a desktop tool at 31 % of one core at the end of one launch, which agrees with the two others; the GPU load was not sampled)
supersedes: []
tags: [validation, measurement, macos, materials, layered-material, noise, terrain, cost]
---

# The layered material's noise, far scale and variation verified on macOS, with their cost

## Goal

The layered material gained a noise in its rule, a far scale per layer, a variation of the tint and the `ViewSize`
requirement (engine `83b13e6c`, graphics doc `63-layered-materials.md`), written and measured on Linux. Do they
build under AppleClang, pass the gate, draw without a validation error through MoltenVK, and what does the
terrain's layered ground cost on the 16 GB unified-memory device?

## Setup

The heads above, trees clean. Run by the macOS peer session from a written request; nothing committed or pushed
there. This file is written from the lines it reported.

- Round 1: the Release, Debug and ASan application trees built; `-fsyntax-only -Wdocumentation -Werror` on the
  touched units; `GATE_SINCE=HEAD~1 python3 tools/gate/gate.py commit`.
- Round 2 (Release, window-less, own folders and ports, the validation layer proven inserted in each launch):
  a. `terrain` with `ground=layers`; b. `terrain` with its default ground; c. `light-and-shadow-debug` with
  `particles=cutout`. One picture of each at the pose of the request, 45 s after the load.
- Round 3, cost (Release, no validation layer, window-less 1280 × 720, the GPU profiler on in a settings copy):
  six alternated launches, three of each ground; at each of three poses three windows of frames per second, then
  the scene pass average of the GPU zones. A control with the profiler off, one launch of each ground.

## Results

Round 1:

- Release, Debug, ASan application: exit 0, 0 error, 0 warning each. The texture bake tool built in Release and
  Debug (not run).
- `-fsyntax-only -Wdocumentation -Werror` (AppleClang): 28 units, 0 failed.
- The gate: exit 2, from one `ENV` line alone:

```
 OK   include-what-you-use (touched files) (1 s)
 OK   clang-tidy (changed lines) (39 s)
 ENV  build (clang) (0 s)
 OK   build (GCC Release) (15 s)
 OK   touched (0 s)
 OK   template guard (every header listed) (0 s)
 OK   no direct stream access (3 s)
 OK   no direct trigonometric call (3 s)
 OK   no local hides a name at namespace scope (3 s)
 OK   cppcheck (touched TUs) (38 s)
 OK   base tests (Release, sharded) (7 s)
```

  "iwyu: 9 touched shared file(s) not judged here: Linux decides for them" (it judged nothing); "tidy: 6 TU(s), 0
  finding(s) on the changed lines" (320 on unchanged lines in the review list, not read one by one); cppcheck
  1 + 3 + 2 units, 0 finding; base suite 3137 passed, 0 failed, 5 skipped, 3142/3142.

Round 2:

| Launch | Loaded | Exit | `ID:VUID-` | `[Error]` | Journal closed |
|---|---|---|---|---|---|
| a. terrain, `ground=layers` | yes | 0 | 0 | 0 | yes |
| b. terrain, default ground | yes | 0 | 0 | 0 | yes |
| c. `light-and-shadow-debug`, `particles=cutout` | yes | 0 | 0 | 0 | yes |

- a: "The layered material 'Grounds/TerrainLayers' holds 5 layer(s) in three array textures of 1024 texels a
  side." No "Unable to" line in any of the three journals.
- "Compressed" lines: 0 in a, b and c (the cache already held the slices of the previous lot; no cache file was
  added or changed).
- The arrays as before: albedo BC7 sRGB, normal BC5, data BC7, 5 layers, 11 levels, 6.7188 MiB each. Texture total
  244.84 MiB (a), 228.01 MiB (b).
- Pictures, looked at. a: the borders of grass, rock and sand are irregular, no longer level lines; brown earth
  patches of many sizes inside the grass; pale sand along the shores and around the ponds, plus one small pale spot
  in the grass close to the right shore, which the previous picture had at the same place; no tiling visible on
  the far relief; a fine texture grain on the nearest grass. b: the former brown ground; 0.93 / 255 against the
  picture of the previous binary, the difference on the moving water (two pictures 3 s apart in one run differ by
  2.89). c: the rings with their holes; 1.11 / 255 against the previous binary, 1.14 between two pictures of one
  run (the particles move).

Round 3, frames per second (three windows), then the scene pass average in ms:

```
default ground
 p1 low 81.4 81.5 81.4 | 2.034   mid 77.2 77.2 77.2 | 2.622   down 83.2 83.1 83.0 | 1.086
 p2 low 81.2 81.2 81.1 | 2.015   mid 77.1 77.1 77.0 | 2.590   down 83.1 83.2 83.0 | 1.004
 p3 low 81.3 81.2 81.2 | 2.038   mid 77.2 77.2 77.3 | 2.615   down 83.3 83.2 83.3 | 1.075
ground=layers
 p1 low 76.3 76.2 76.2 | 2.757   mid 67.9 67.8 67.9 | 4.082   down 81.4 81.4 81.4 | 1.495
 p2 low 76.2 76.3 76.2 | 2.767   mid 67.8 67.8 67.7 | 4.115   down 81.3 81.2 81.3 | 1.441
 p3 low 76.1 76.3 76.2 | 2.738   mid 67.8 67.7 67.7 | 4.063   down 81.5 81.5 81.4 | 1.361
```

| Pose | Frames per second, default ground (median of three launches) | Layered | Scene pass, default ground | Layered |
|---|---|---|---|---|
| low (40 m up, along the relief) | 81.2 | 76.2 (−6.2 %) | 2.034 ms | 2.757 ms (+0.72) |
| mid (200 m up, over 1 km of relief) | 77.2 | 67.8 (−12.2 %) | 2.615 ms | 4.082 ms (+1.47) |
| down (20 m up, straight down) | 83.1 | 81.4 (−2.0 %) | 1.075 ms | 1.441 ms (+0.37) |

Control, profiler off, one launch of each ground (not a median): default 85.4 / 81.1 / 88.0 frames per second,
layered 80.6 / 71.6 / 86.5 (−5.6 / −11.7 / −1.7 %).

All eight cost launches: exit 0, 0 `[Error]`, the journal closed, no validation layer.

Captures: 6 added, 6 deleted (each proven by its sha256 and absent from the listing of before); the cost launches
took none.

## Observations

- The relative cost of the layered ground is the same as on the Linux desktop device (−7.0 / −13.9 / −3.7 % there),
  and the absolute one about 1.6 to 2.3 times larger (+0.35 / +0.90 / +0.16 ms there).
- The profiler itself takes about 5 % of the frame rate on this device; the relative cost of the ground is about
  the same without it.
- The scene pass average is the profiler's rolling value (about 60 frames), not the mean of the 24 s; "down" is
  its noisiest pose (1.36 to 1.50 ms layered).
- In "mid", 77.2 to 67.8 frames per second is +1.8 ms per frame for +1.47 ms in the scene pass: the rest is not
  attributed.
- The gate's `build (clang)` step answers `ENV` on this machine, and with it the gate exit 2, as in the earlier
  runs (`2026-12-29-apple-m6-layered-material-validation`: no clang sanitizer tree there).
- Not run: a cold texture cache; the refusals of the new keys; a material written in GLSL which asks for
  `ViewSize` (that path is compiled only: its GLSL never reached MSL here); the forest; another resolution; a
  memory footprint; the ASan application binary; the bake tool; the TSan tree.

## References

- `docs/subsystems/graphics/63-layered-materials.md` (§ Cost, § Known gaps).
- `docs/todo/multi-layer-splat-material.md`.
- `docs/rundb/2026-12-29-rtx-3070-ti-layered-material-noise-and-far-scale.md` (the Linux measurement of the same
  heads), `docs/rundb/2026-12-29-apple-m6-layered-material-validation.md` (the previous lot on this device).
