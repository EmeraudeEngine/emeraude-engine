---
id: 2026-12-30-multi-layered-rays-validation-on-windows
title: Windows validation of the layered material seen by the rays and of the rigid motion of the animation lot, on two devices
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
  projet-alpha: main@14951f9
  emeraude-engine: develop@d71c90c5
  emeraude-base: develop@c45924c
  projet-alpha.data: main@4d4015e
idle: false
supersedes: []
tags: [validation, windows, materials, layered-material, ray-tracing, reflections, bindless, animation, rigid-motion, gate, cppcheck, clang-tidy]
---

# Windows validation of the layered material seen by the rays and of the rigid motion of the animation lot, on two devices

## Goal

Does the third push of 2026-12-30 (a ray which hits a layered material lays its stack: the ray tables of the
scene, a sixth entry of the bindless table of textures, the programs of the rays cut in two literals; with it the
animation lot's rigid motion in the base) build under MSVC, whose limits on a string literal the cut was made for
(C2026 at 16380 bytes per piece, C1091 at 65535 joined), pass the base suite and the gate, and run on the
ray-traced lane without a validation error? Run by the Windows peer from a written request; recorded here from its
report. One launch ran while its gate was running (`idle: false`): nothing of this run is a cost.

## Setup

- The four heads above, every tree reconfigured, clean before and after ("dirty=0"). MSVC 14.44, `/W4 /WX`.
- Release and Debug; the base suite in Release (not under ASan: not asked);
  `GATE_SINCE=HEAD~2 gate.py commit`, clang-tidy 21.1.6.
- Release, window-less, its own ports and folders, the settings never written; "Insert instance layer
  "VK_LAYER_KHRONOS_validation"" read on the launches. Nine launches: the testbed's `terrain`, `reflexion-debug`
  and `animation-debug` on the NVIDIA device, `terrain` on the Intel one, then five more on the NVIDIA device
  (`terrain` with `sea-wind=1` twice, `reflexion-debug` again, `animation-debug` with `model=held-objects` and
  with `model=turning-parts`).

## Results

### Builds

- Release 542/542 and Debug 542/542: 0 error, 0 warning each.
- The string literals: no C2026, no C1091; `RTR.cpp`, `RTGI.cpp` and `IrradianceProbeVolume.cpp` compile, their
  `static_assert` on `MaxProgramLiteralBytes` hold.
- The macros of `RTLayeredGLSL.hpp` and `LayerRulesGLSL.hpp` inside the literals compile, and the programs run
  (below).
- The `static_assert` on `offsetof` (`tableOffset`, `surfaceMasksOffset`) and on `sizeof(GPURTMaterialData)` hold.

### The base suite, Release: one test fails

- "3302 passed, 1 failed, 6 skipped", 3309/3309 ran.
- `test_MathTransformConversions.cpp(666)`, `MathTransformAngle.TheAxisDoesNotWanderInTheLongRun`: "Expected:
  ((orientation.rotatedVector(Vector< 3, float >{0.0F, 0.0F, 1.0F}) - direction).length()) < (1e-3F), actual:
  0.00113165705 vs 0.001". Deterministic.
- The loop replayed in a scratch program (MSVC, `/O2 /fp:precise`, the header of `c45924c`):

| Simulated time | `float` | `double` |
|---|---|---|
| 0.1 h | 0.000161638 | |
| 0.5 h | 0.000639800 | |
| 1 h | 0.001131657 | 3.5e-12 |
| 2 h | 0.002437982 | |
| 5 h, 10 h | 0.002437982 | 3.6e-12 (10 h) |

- With `EMERAUDE_PORTABLE_FLOATING_POINT`: the same digits.

### The gate (`GATE_SINCE=HEAD~2`, `commit`): FAIL on two steps

- The base tests: the failure above.
- clang-tidy 21.1.6: 43 TUs, 38 findings. 31 are the ones kept on purpose on Linux (`FBXParser.cpp` 15, the GLSL
  macros 4 + 4 + 6, `SceneMetaData::rebuild` 2). The 7 others:
  - `BindlessTextureManager.cpp:460`: "use designated initializer list to initialize 'VkDescriptorPoolSize'
    [modernize-use-designated-initializers]";
  - `test_AnimationAdditive.cpp:293, 452, 565, 674, 675, 676`: "Potential leak of memory pointed to by field
    '_Rep' [clang-analyzer-cplusplus.NewDeleteLeaks]" (six, on MSVC's `shared_ptr`).
- cppcheck with the installed program answers ENV (exit 2): "cppcheck at C:\Program Files\Cppcheck\cppcheck.exe
  is 2.23.0, not the pinned 2.22.0 (CPPCHECK overrides)". With the official 2.22.0 extracted beside (its SHA-256
  checked against the release) and given through `CPPCHECK`: testbed 1 TU, engine 33 TUs, base 9 TUs, 0 finding
  each.
- Every other step OK or N/A.

### Run time

- Nine launches, each one: exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`, 0 `[Fatal]`, the journal closed
  properly, no "Unable to compile", no "The ray tables of the scene are full".
- The table of textures, the same line on both devices: "Bindless textures manager initialized successfully with:
  1D[256], 2D[4096], 3D[256], Cube[256], CubeArray[64], 2DArray[64] textures."
- The lanes on the NVIDIA device (`getStatus`): "Lane selected: RayTracing.", "IndirectDiffuse: RTGIEffect",
  "Reflections: RTREffect"; the journal: "Irradiance probe volume ready: 16 x 8 x 16 probes, 1.5 m apart, 128 rays
  per probe (262144 rays per frame), enabled."
- `terrain`: grass, earth, rock, sand and gravel on the ground, the same on both devices. With `sea-wind=1`,
  facing the shore, the traced reflections on and then `disable("Reflections")`: on minus off is grey-white under
  the rock hills far away, pink under the sand, the colour of the sky on open water; below the sand the mean RGB is
  161/150/133 with the reflections and 150/144/130 without. Neither one flat colour nor black.
- `reflexion-debug`: the first launch gave an almost white picture (mean 250 of 255) while 10 textures were
  compressed for the first time, pipelines were built and the gate ran beside; launched again, 4 pictures of 4 are
  normal (means 126 to 134), the sphere, the dragon and the palm correct.
- `animation-debug`: `held-objects` shows two bending columns carrying their objects and a paladin holding sword
  and shield; `turning-parts` shows the wheel, the drawbridge and the sign turning between two pictures.
- 44 captures added, 44 proven and deleted; the user's settings unchanged (hashes).

## Observations

- **The base test fails on Windows with the digits macOS gave** (0.00113165705; run
  [2026-12-30-apple-m6-layered-rays-and-rigid-motion-validation](2026-12-30-apple-m6-layered-rays-and-rigid-motion-validation.md)).
  Linux passes it at 0.000599780469 for that one facing, and 43 of 64 other facings reach 1e-3 or more there: a
  defect on the three platforms, not a tight threshold. The growth stops (0.00244 from 2 h on), and the portable floating-point mode
  gives the same digits: the C library's trigonometry is not the cause.
- **The Intel device does not take the reduced profile** of the table of textures (the same capacities as the
  NVIDIA one): the reduced capacities of the 2D array entry are not exercised on this machine.
- **The cppcheck results of this platform since 2026-12-24 came from 2.23.0**, installed that day: wherever an
  earlier Windows run says 2.22.0 for cppcheck, it was 2.23.0. This run is the first one of this platform with
  2.22.0. The gate's refusal of another version (2026-12-30) is what showed it.
- The shore's reflection in the sea is faint from the views taken, and the default wind hides it under the foam
  and the swell; the rock just below the shore was not isolated from the noise of the waves.
- The hard white stripes of foam on the wet sand show on the Intel device as well (item
  `taa-smears-the-swell-on-a-shore`).
- The white first picture of `reflexion-debug` is most likely an exposure which had not settled; not proven, not
  reproduced on the second launch.

Not verified by this run: a frame rate, the Debug application at run time, the base suite under ASan, AMD, a pixel
comparison with Linux.

## References

- Graphics doc `63-layered-materials.md` § What the rays see, § Proof; doc `06-6-bindless-textures-manager.md`.
- The Linux run of the lot:
  [2026-12-30-rtx-3070-ti-layered-material-seen-by-the-rays](2026-12-30-rtx-3070-ti-layered-material-seen-by-the-rays.md).
- The fix of the failing test (a quaternion taken from a matrix near half a turn, an axis held from cycle to
  cycle): [2026-12-30-rtx-3070-ti-axis-of-a-set-angle](2026-12-30-rtx-3070-ti-axis-of-a-set-angle.md).
- `docs/static-analysis-ledger.md`: the row of the lot, the Windows findings.
