---
id: 2026-12-28-rtx-3500-ada-material-family-level-validation
title: The family level of the materials on Windows - MSVC builds, analysers, eight demos under the validation layer
date: 2026-12-28
kind: validation
machines:
  - hardware: "Lenovo laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357."
build: Release (the runs); Release and Debug (the compilation)
heads:
  projet-alpha: main@93f7982
  emeraude-engine: develop@75278127
  emeraude-base: develop@cde7bc5
  projet-alpha.data: main@f10eeb6 (fast-forwarded by the run, 5 commits: the request did not name it)
idle: false (the first launches ran beside cppcheck or the Debug build: functional checks, no timing kept)
supersedes: []
tags: [validation, materials, refactoring, family-level, windows, msvc]
---

# The family level of the materials on Windows

## Goal

`Material::Abstract` and the move of the five material classes onto it (graphics doc
`61-the-family-level-of-the-materials.md`) were written, compiled and compared on Linux only. Does MSVC accept them at
`/W4 /WX` in Release and in Debug, do the analysers of the gate agree, and do the demos which carry the five classes
load and draw on Windows with 0 `VUID-`?

The interface clean-up which followed (the members which left `Material::Interface`) is NOT in this head: not covered.

## Setup

Release and Debug trees reconfigured (two new source files: `Material/Abstract.cpp` present in both `build.ninja`).

Round 1: the two builds, then `GATE_SINCE=HEAD~1 python3 tools/gate/gate.py commit`, then `gate.py tidy` alone with
clang-tidy 21.1.6 from a scratch environment (`CLANG_TIDY=...`), then the base suite again once the builds were over.

Round 2: Release, `--window-less`, one instance at a time, `VK_LAYER_KHRONOS_validation`: `paths`, `beams`, `sky-lab
time-of-day=22`, `light-and-shadow-debug particles=cutout`, `relief technique=mesh-shaders`, `relief
technique=parallax`, `labyrinth`, `terrain day-duration=100000,start-phase=25`, one picture each; a ninth launch of
`sky-lab time-of-day=22` with the aim of the run `2026-12-28-rtx-3070-ti-material-family-level-sky-atmosphere`
(`setExposure` 11 / 0.01 / 100, `lookAt(5646, 5504, 6151)`, `setLens` 400).

## Results

Builds: Release exit 0, 0 error, 0 warning; Debug exit 0, 0 error, 0 warning. None of C4150, C2027, C4251, C4275,
C4459, C4127, C4661 (the warnings the request listed).

The gate's verdict, as printed:

```
   N/A  include-what-you-use (touched files) (0 s)
   ENV  clang-tidy (changed lines) (0 s)
   N/A  build (clang) (0 s)
   OK   build (GCC Release) (796 s)
   OK   touched (0 s)
   OK   template guard (every header listed) (0 s)
   OK   no direct stream access (47 s)
   OK   no direct trigonometric call (19 s)
   OK   no local hides a name at namespace scope (15 s)
   OK   cppcheck (touched TUs) (1351 s)
   FAIL base tests (Release, sharded) (235 s)
   1432 s in all, 3 chain(s) of steps side by side
```

| Step | What it answered |
|---|---|
| `ENV clang-tidy` | the installed clang-tidy is 23.1.8, not 21.1.6. `gate.py tidy` alone with 21.1.6 from a scratch environment: 11 translation units, 0 finding on the changed lines. The machine's own install was left as it is: the next gate there answers `ENV` again |
| `FAIL base tests` | one test, `NetworkHTTPSClient.aNameResolvingToBothFamiliesReachesAnIPv4OnlyServerWithoutWaiting`, `test_NetworkHTTPSClient.cpp(221)`: `Expected: (elapsed.count()) < (1500), actual: 2198 vs 1500`. A time limit, exceeded while the gate was compiling beside it. Alone: 5 of 5 pass (409 to 1235 ms). The whole suite again after the builds: 3133 passed, 0 failed, 6 skipped, 3139 of 3139 ran |
| cppcheck | OK on the touched translation units |

GPU and layer: the driver line above; `Insert instance layer "VK_LAYER_KHRONOS_validation"` from the build's own
`vulkan/explicit_layer.d`, in every run.

The nine launches: exit 0, scene loaded, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]` in both streams and in the journal,
0 `[Fatal]`, `closed properly` in the journal, none of the four refusal traces of the level.

| Demo | What the picture shows |
|---|---|
| `paths` | every ribbon drawn (7 visible) |
| `beams` | arcs, red and green beams, the orange polyline, with their glow and their light on the floor |
| `sky-lab time-of-day=22`, as asked | nearly black, a few faint stars, no Moon in the frame: the demo's camera looks west, that command cannot prove the Moon |
| `sky-lab time-of-day=22`, the Moon aimed | the Moon drawn with its maria |
| `light-and-shadow-debug particles=cutout` | the red and white rings drawn, cut out, lit. One `[Warning]` of `ShaderResource.cpp`: 'Debug/ParticleRing' is a cutout the rays see whole (its 'RayTracing' gives neither an 'Opacity' nor a texture as 'Albedo') |
| `relief technique=mesh-shaders` | cobbled ground with relief; the log says mesh shaders enabled and "Relief technique: mesh shaders + parallax" |
| `relief technique=parallax` | the same ground by parallax |
| `labyrinth` | tiled floor, walls, lamp light on them; dark, no lamp panel in the frame |
| `terrain day-duration=100000,start-phase=25` | ground, forest, shadows, clouds; the brown-grey sky and the flat-stepped clouds the Linux run notes for both binaries |

Captures: 9 added by the runs, 9 deleted (sha256 equal to the copies), the folder back to its 4432 names. Nothing
committed or pushed, no patch needed.

## Observations

- **One picture per launch, no before / after comparison on Windows**; the NVIDIA GPU only, the Intel one was not run.
- **The two verdicts of the gate which are not OK are the machine's and the suite's, not the change's**: a clang-tidy
  of another version on the path, and a time limit of one network test of the foundation exceeded under the load of the
  gate's own builds (2198 ms against 1500; 409 to 1235 ms alone, the likely cause, not investigated further).
- **The request did not name the head of the data repository**: the file material `particles=cutout` draws with
  (`ParticleRing.glsl`) was in commits the machine did not have yet. A request names every repository a demo reads.
- **The request asked `sky-lab time-of-day=22` without the Moon's aim**: a black sky, which proves nothing about the
  surfaces of the sky material.

## References

- Item `material-family-level-carries-the-gpu-plumbing`; graphics doc `61-the-family-level-of-the-materials.md`.
- The same head on Apple M6: `2026-12-28-apple-m6-material-family-level-validation`.
- The Linux runs of the same day: `2026-12-28-rtx-3070-ti-material-family-level-path-and-beam`, `-sky-atmosphere`,
  `-file-materials`, `-standard-material`.
