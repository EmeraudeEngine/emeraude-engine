---
id: 2026-12-28-apple-m6-material-interface-clean-up-validation
title: The material interface clean-up on Apple M6 - builds, analysers, six demos, the Moon equal to the bit with the head of before
date: 2026-12-28
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release (the runs); Release, Debug and the AddressSanitizer tree of the application (the compilation)
heads:
  projet-alpha: main@c733d86
  emeraude-engine: develop@359ee154 (compared for the Moon with the pictures of develop@75278127, run 2026-12-28-apple-m6-material-family-level-validation)
  emeraude-base: develop@cde7bc5
  projet-alpha.data: main@f10eeb6
idle: not reported by the run (no timing taken: builds, analysers, pictures)
supersedes: []
tags: [validation, materials, refactoring, interface, macos, moltenvk, taa]
---

# The material interface clean-up on Apple M6

## Goal

`Material::Interface` lost eight pure virtuals, three other members and one flag, `Material::Abstract` took the
installation, and `Interface.hpp` / `Interface.cpp` lost forward declarations and includes (graphics doc
`61-the-family-level-of-the-materials.md` § What `Interface` keeps). Linux alone had compiled it. Does AppleClang accept
it, the `.mm` and `.mac.cpp` units included, and do the demos of the five material classes still load and draw on
MoltenVK with 0 `VUID-`?

## Setup

No source file added or removed: no reconfiguration.

Round 1: `GATE_SINCE=HEAD~1 python3 tools/gate/gate.py commit` (`HEAD~1` is `75278127` in the engine), then
`python3 tools/gate/gate.py builds debug asan-app` in place of the step the gate could not run, then a separate
`-fsyntax-only -Wdocumentation -Werror` pass on the units of `src/Graphics/Material/` and on the template guard.

Round 2: Release, `--window-less`, one instance at a time, a scratch cache directory, `VK_LAYER_KHRONOS_validation`:
`paths`, `beams`, `sky-lab time-of-day=22` with the Moon's aim (`Camera.setExposure` 11 / 0.01 / 100,
`Act.lookAt(5646, 5504, 6151)`, a 400 mm lens; then `setDynamicSkyGrading(0.4, 1, 0.6, 2)`),
`light-and-shadow-debug particles=cutout`, `relief technique=parallax`, `labyrinth`. One more launch of the Moon with
sixteen pictures per state.

## Results

The gate's verdict, as printed:

```
   OK   include-what-you-use (touched files) (1 s)
   OK   clang-tidy (changed lines) (123 s)
   ENV  build (clang) (0 s)
   OK   build (GCC Release) (64 s)
   OK   touched (0 s)
   OK   template guard (every header listed) (0 s)
   OK   no direct stream access (3 s)
   OK   no direct trigonometric call (3 s)
   OK   no local hides a name at namespace scope (3 s)
   OK   cppcheck (touched TUs) (28 s)
   OK   base tests (Release, sharded) (7 s)
   234 s in all, 1 chain(s) of steps side by side
EXIT=2
```

| Step | What it answered |
|---|---|
| `ENV build (clang)` | the missing `.claude-build-asan` tree, the only `ENV`. `gate.py builds debug asan-app` in its place: both exit 0, 0 error, 0 warning. Release: 0 error, 0 warning. No unit lacks a name it got through `Interface.hpp`, the `.mm` and `.mac.cpp` files of these builds included. The ThreadSanitizer tree was not built |
| cppcheck | OK this time: 8 engine units, 0 finding; 2 base units, 0 finding. The defect which made it give up in the run of the family level is NOT fixed: the unit which includes that header (`Scenes/Manager.console.cpp`) is not in this change |
| include-what-you-use | judged nothing: 13 shared files, Linux decides for them |
| clang-tidy | 10 translation units, 0 finding on the changed lines; review list 308 on unchanged lines, not examined |
| base suite | 3137 passed, 0 failed, 5 skipped, 3142 of 3142 ran |
| `-fsyntax-only -Wdocumentation -Werror` | the 14 units of `src/Graphics/Material/` of the compile database and the template guard (`TemplateInstantiation.mac.mm`): 15 units, 0 failed |

Layer proof: `Insert instance layer "VK_LAYER_KHRONOS_validation"`
(`<app>/Contents/Resources/vulkan/explicit_layer.d/libVkLayer_khronos_validation.dylib`).

Each of the six demos: exit 0, loaded, the layer loaded, 0 `ID:VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`, 0 `[Fatal]`, none
of the four refusal traces of the level, `Log file closed properly`.

| Demo | What the picture shows |
|---|---|
| `paths` | every ribbon drawn |
| `beams` | arcs, red and green lasers, the orange beam, glow on the ground |
| `sky-lab time-of-day=22`, the Moon aimed, 1280 x 720 | whole-frame mean 1.6531 as loaded, 1.8204 after the live grading (the disc turns green). The head of before on the same machine: 1.6538 and 1.822 |
| `light-and-shadow-debug particles=cutout` | banded red and white cut-out sprites, in an overlapping cluster; the known `[Warning]` of 'Debug/ParticleRing' |
| `relief technique=parallax` | cobbled ground with its relief |
| `labyrinth` | tiled floor, dark walls, pools of light; no lamp panel in the spawn view |

**The Moon, across the two heads.** The single pictures of the two heads differed by about 1000 pixels beyond 4 levels.
One more launch of `359ee154` (exit 0, 0 `VUID-`, 0 `[Error]`) with sixteen pictures per state: 8 distinct pictures as
loaded (means 1.6515 to 1.6539) and 6 after the grading (1.8191 to 1.8220). The two pictures taken on `75278127` each
have a twin EQUAL TO THE BIT among them. Two pictures of this one head differ by up to 1261 pixels beyond 4 levels.

Captures: 39 added by the runs (7 + 32), 39 deleted (each proven by sha256), the folder back to its previous content.
Nothing committed or pushed, trees clean. No patch needed.

## Observations

- **On MoltenVK as on the Linux NVIDIA driver, a still night sky draws 8 distinct pictures**, one per phase of the
  temporal anti-aliasing, and a picture of one binary is found equal to the bit among those of the other. Two single
  pictures prove nothing: they differed by about 1000 pixels here, the same binary differs from itself by 1261. A
  single whole-frame mean is good to about 0.003 on this scene.
- The five other demos were judged by eye, with no before / after comparison on macOS. No ray-traced lane there.
- The gate's exit code 2 is the machine's missing tree, as in the run of the family level.

## References

- Graphics doc `61-the-family-level-of-the-materials.md` § What `Interface` keeps, § Proof; item
  `material-family-level-carries-the-gpu-plumbing`.
- The same change on Linux: `2026-12-28-rtx-3070-ti-material-interface-clean-up`. The head of before on this machine:
  `2026-12-28-apple-m6-material-family-level-validation`.
