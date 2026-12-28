---
id: 2026-12-28-rtx-3500-ada-material-interface-clean-up-validation
title: The material interface clean-up on Windows - MSVC builds, the gate fully OK, seven demos, and a mesh-shader picture taken before its pipelines
date: 2026-12-28
kind: validation
machines:
  - hardware: "Lenovo laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357."
build: Release (the runs); Release and Debug (the compilation)
heads:
  projet-alpha: main@c733d86
  emeraude-engine: develop@359ee154
  emeraude-base: develop@cde7bc5
  projet-alpha.data: main@f10eeb6
idle: true for the launches (no build or analyser beside them, CPU at 1 % before the series); the base suite ran beside the gate's builds
supersedes: []
tags: [validation, materials, refactoring, interface, windows, msvc, mesh-shaders, pipeline-cache]
---

# The material interface clean-up on Windows

## Goal

`Material::Interface` lost eight pure virtuals, three other members and one flag, and `Interface.hpp` /
`Interface.cpp` lost forward declarations and includes (graphics doc `61-the-family-level-of-the-materials.md`
§ What `Interface` keeps). Does MSVC accept it under `/W4 /WX`, and do the demos of the five material classes still
load and draw with 0 `VUID-` on this driver, the mesh-shader ground included?

## Setup

No source file added or removed: no reconfiguration. Release and Debug were incremental builds (the dependencies of
ninja, no clean rebuild); the library and the application were both linked again.

Round 1: the two builds, then `GATE_SINCE=HEAD~1 python3 tools/gate/gate.py commit` (`HEAD~1` is `75278127` in the
engine) with clang-tidy 21.1.6 taken from a scratch environment, so that its step is a result (the installed one is
23.1.8).

Round 2: Release, `--window-less`, one instance at a time, `VK_LAYER_KHRONOS_validation`: `paths`, `beams`,
`sky-lab time-of-day=22` with the Moon's aim (then `setDynamicSkyGrading(0.4, 1, 0.6, 2)`),
`light-and-shadow-debug particles=cutout`, `relief technique=parallax`, `relief technique=mesh-shaders`, `labyrinth`.
Then two more launches of `relief technique=mesh-shaders`, a warm pipeline cache then an empty one, six pictures each
about 1.5 s apart.

## Results

Release: exit 0, 0 error, 0 warning. Debug: exit 0, 0 error, 0 warning. No C2027, C2079 or C3861: no unit relied on
the removed forward declarations or includes.

The gate's verdict, as printed:

```
   N/A  include-what-you-use (touched files) (0 s)
   OK   clang-tidy (changed lines) (1211 s)
   N/A  build (clang) (0 s)
   OK   build (GCC Release) (511 s)
   OK   touched (0 s)
   OK   template guard (every header listed) (0 s)
   OK   no direct stream access (8 s)
   OK   no direct trigonometric call (20 s)
   OK   no local hides a name at namespace scope (27 s)
   OK   cppcheck (touched TUs) (609 s)
   OK   base tests (Release, sharded) (43 s)
   1211 s in all, 3 chain(s) of steps side by side
```

clang-tidy: 10 translation units, 0 finding on the changed lines. cppcheck: 8 engine units, 2 base units, 0 finding.
Base suite: 3133 passed, 0 failed, 6 skipped, 3139 of 3139 ran, beside the builds: the time limit of the network test
which failed in the run of the family level was not exceeded this time.

Layer proof: `[Vulkan Loader] INFO | LAYER:   Insert instance layer "VK_LAYER_KHRONOS_validation"` (the layer shipped
with the build), in every run.

The seven launches: exit 0, loaded, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]` in both streams and the journal,
0 `[Fatal]`, the journal closed properly, none of the four refusal traces of the level.

| Demo | What the picture shows |
|---|---|
| `paths` | every ribbon (7 visible) |
| `beams` | arcs, red and green beams, the orange polyline, glow and light on the floor |
| `sky-lab time-of-day=22`, the Moon aimed | the Moon with its maria, whole-frame mean 1.6486 (R 2.115, G 1.697, B 1.134). The file has the SAME sha256 as the picture taken on `75278127` on this machine. After the live grading: a green disc, mean 1.8134 (1.952, 2.220, 1.268). One picture per state |
| `light-and-shadow-debug particles=cutout` | red and white cut-out rings, lit; only the known `[Warning]` of 'Debug/ParticleRing' |
| `relief technique=parallax` | cobbled ground, mean 125.8 |
| `relief technique=mesh-shaders` | cobbled ground, mean 127.0 |
| `labyrinth` | tiled floor, walls, lamp light; no lamp panel in the frame |

**The mesh-shader ground, pictures over time on `359ee154`.** Both launches (warm cache, empty cache): exit 0,
0 `VUID-`, 0 `[Error]`. Both settle at R 125.9, G 126.0, B 129.1. On the empty cache the first three pictures are
still moving: means about 245, 158, 129.

Captures: 20 added by the runs (8 for the series, 12 for the check above), 20 deleted (each proven by sha256), the
folder back to its 4432 names. Nothing committed or pushed, no patch needed.

## Observations

- **A correction to the run of the family level on this machine** (`2026-12-28-rtx-3500-ada-material-family-level-validation`):
  its picture of `relief technique=mesh-shaders` on `75278127` was not a settled one. It was bluer (R 115.8, G 123.4,
  B 135.6) and was taken between two `Slow pipeline creation ... cache MISS` lines, on an empty pipeline cache. The
  `75278127` binary was not run again: for that head, the loading stays the likely explanation, not a proven one.
- **On an empty pipeline cache, a picture of the mesh-shader ground needs a longer wait than 8 s** when the machine is
  loaded: the first pictures show the scene before its pipelines exist.
- The Moon's picture equal to the bit across the two heads, with one picture per state, is a lucky phase: the same
  scene draws 8 distinct pictures on the two other platforms (runs of the same day). Its equality proves the two heads
  can draw the same picture; a difference would have proven nothing.
- The Intel GPU of this machine was not run. `terrain` was not in the request.

## References

- Graphics doc `61-the-family-level-of-the-materials.md` § What `Interface` keeps, § Proof; item
  `material-family-level-carries-the-gpu-plumbing`.
- The same change on Linux: `2026-12-28-rtx-3070-ti-material-interface-clean-up`; on Apple M6:
  `2026-12-28-apple-m6-material-interface-clean-up-validation`. The head of before on this machine:
  `2026-12-28-rtx-3500-ada-material-family-level-validation`.
