---
id: 2026-12-28-apple-m6-material-family-level-validation
title: The family level of the materials on Apple M6 - builds, analysers, seven demos under the validation layer
date: 2026-12-28
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release (the runs); Release, Debug and the AddressSanitizer tree of the application (the compilation)
heads:
  projet-alpha: main@93f7982
  emeraude-engine: develop@75278127
  emeraude-base: develop@cde7bc5
idle: not reported by the run (no timing taken: builds, analysers, pictures judged by eye and the Moon's levels)
supersedes: []
tags: [validation, materials, refactoring, family-level, macos, moltenvk]
---

# The family level of the materials on Apple M6

## Goal

`Material::Abstract` and the move of the five material classes onto it (graphics doc
`61-the-family-level-of-the-materials.md`) were written, compiled and compared on Linux only. Does AppleClang accept
them under its own warnings, do the analysers of the gate agree, and do the demos which carry the five classes load and
draw on MoltenVK with 0 `VUID-`?

The interface clean-up which followed (the members which left `Material::Interface`) is NOT in this head: not covered.

## Setup

Release, Debug, the AddressSanitizer tree of the application and the ThreadSanitizer tree reconfigured (two new source
files: `Material/Abstract.cpp` present in each `build.ninja`). Compiler: Apple clang 21.0.0 (clang-2100.5.3.3).

Round 1: `GATE_SINCE=HEAD~1 python3 tools/gate/gate.py commit`, then `python3 tools/gate/gate.py builds debug asan-app`
in place of the step the gate could not run, then a separate `-fsyntax-only -Wdocumentation -Werror` pass on the eight
translation units of the family and of its template guard.

Round 2: Release, `--window-less`, one instance at a time, a scratch cache directory, `VK_LAYER_KHRONOS_validation`:
`paths`, `beams`, `sky-lab time-of-day=22`, `light-and-shadow-debug particles=cutout`, `relief technique=parallax`,
`labyrinth`, `terrain day-duration=100000,start-phase=25`, one picture each; an eighth launch of `sky-lab
time-of-day=22` with the framing of the run `2026-12-28-rtx-3070-ti-material-family-level-sky-atmosphere` (exposure
f/11, 0.01 s, ISO 100; `lookAt(5646, 5504, 6151)`; a 400 mm lens), one picture before and one after a live
`setDynamicSkyGrading(0.4, 1, 0.6, 2)`.

## Results

The gate's verdict, as printed:

```
   OK   include-what-you-use (touched files) (1 s)
   OK   clang-tidy (changed lines) (103 s)
   ENV  build (clang) (0 s)
   OK   build (GCC Release) (76 s)
   OK   touched (0 s)
   OK   template guard (every header listed) (0 s)
   OK   no direct stream access (3 s)
   OK   no direct trigonometric call (4 s)
   OK   no local hides a name at namespace scope (3 s)
   ENV  cppcheck (touched TUs) (34 s)
   OK   base tests (Release, sharded) (7 s)
   232 s in all, 1 chain(s) of steps side by side
EXIT=2
```

| Step | What it answered |
|---|---|
| `ENV build (clang)` | "asan: no .claude-build-asan (configure it first)": that tree does not exist on this machine. The step named "GCC Release" is AppleClang there. `gate.py builds debug asan-app` in its place: both exit 0, 0 error, 0 warning. The ThreadSanitizer tree was reconfigured, not built |
| `ENV cppcheck` | the known defect of the testbed's board (`ContactManifold.hpp:343:29`, `internalAstError`): 8 engine translation units printed, 0 finding, at least one unit given up - that zero is NOT a proof on macOS |
| include-what-you-use | judged nothing: 17 shared files, Linux decides for them |
| clang-tidy | 11 translation units, 0 finding on the changed lines; review list 456 on unchanged lines, not examined |
| base suite | 3137 passed, 0 failed, 5 skipped, 3142 of 3142 ran |
| warnings | Release and Debug compile the engine with `-Wthread-safety -Wdocumentation -Woverloaded-virtual -Wshadow-all -Werror`, the testbed's units with the same four and `-Werror`: 0 diagnostic |
| `-fsyntax-only -Wdocumentation -Werror` | the eight units: exit 0 (the template guard through `TemplateInstantiation.mac.mm`, which includes the `.cpp`) |

Layer proof: `Insert instance layer "VK_LAYER_KHRONOS_validation"`
(`<app>/Contents/Resources/vulkan/explicit_layer.d/libVkLayer_khronos_validation.dylib`), "validation layer loaded
True" in every run.

The eight launches: exit 0, loaded, 0 `ID:VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`, 0 `[Fatal]`, `Log file closed properly`.
None of the four refusal traces of the level in the seven launches of the list (not searched in the eighth).

| Demo | What the picture shows |
|---|---|
| `paths` | every ribbon drawn (yellow, cyan, white, pink, green, the closed white loop) |
| `beams` | the lightning arcs, the red and green lasers and the orange beam, with their glow on the ground |
| `sky-lab time-of-day=22`, as asked | nearly black (highest level 24, mean 0.87): the Moon is not in the default view. Proves nothing about the surfaces |
| `sky-lab time-of-day=22`, the Moon framed | the textured Moon with its maria. Whole frame 1.6538 (Linux run: 1.648); box of the disc 90.8 / 73.0 / 48.8, standard deviation 87.7 / 72.3 / 49.2 (Linux: 91.7 / 73.8 / 49.3 and 87.8 / 72.5 / 49.3). After the live grading: 1.822 (Linux: 1.816), the disc turns green - the flush reaches the video memory |
| `light-and-shadow-debug particles=cutout` | the red and white banded sprites with their cut-outs, beside the palm, the sphere and the brick wall; a dense cluster with a temporal smear at the edges, single rings hard to separate. One `[Warning]` of `ShaderResource::parseRayTracing`: 'Debug/ParticleRing' gives neither an 'Opacity' nor a texture as 'Albedo' |
| `relief technique=parallax` | the cobbled ground with its relief fills the frame |
| `labyrinth` | the tiled floor, dark walls and pools of light; no lamp panel in the spawn view, the lamps seen by their light only |
| `terrain day-duration=100000,start-phase=25` | grassy slope, forest with leaves and shadows, clouds, and the brown-grey sky the Linux run notes in both binaries; the sea not in view |

Captures: 9 added by the runs, 9 deleted (each proven by sha256), the folder back to its previous content. Nothing
committed, trees clean. No patch needed.

## Observations

- **No before / after comparison of binaries on macOS**: the pictures were judged by eye, the Moon by its levels against
  the Linux run. No ray-traced lane on this machine.
- **The gate's exit code 2 is the machine's, not the change's**: a tree which does not exist there, and the cppcheck
  defect already on the testbed's board. cppcheck's zero on the engine units is not a proof there.
- **The request asked `sky-lab time-of-day=22` without the Moon's framing**: the default view of that hour is a black
  sky. A request about the sky's surfaces gives the exposure, the `lookAt` and the lens.
- The warning of `Debug/ParticleRing` comes from the material's data, not from the level; whether the Linux runs print
  it too was not compared in this run.

## References

- Item `material-family-level-carries-the-gpu-plumbing`; graphics doc `61-the-family-level-of-the-materials.md`.
- The Linux runs of the same day: `2026-12-28-rtx-3070-ti-material-family-level-path-and-beam`, `-sky-atmosphere`,
  `-file-materials`, `-standard-material`.
