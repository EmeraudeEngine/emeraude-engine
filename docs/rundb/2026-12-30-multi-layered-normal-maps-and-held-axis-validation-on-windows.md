---
id: 2026-12-30-multi-layered-normal-maps-and-held-axis-validation-on-windows
title: Windows validation of the normal maps of the layers at a ray hit, of the held axis of a set angle and of the feet and gaze of the animation lots, on two devices
date: 2026-12-30
kind: validation
machines:
  - hardware: "Intel Core i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 26H2, MSVC 14.44"
    driver: "'NVIDIA RTX 3500 Ada Generation Laptop GPU' (vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), Vulkan 1.4.357."
  - hardware: "the same machine, its Intel integrated GPU"
    os: "Windows 11 26H2, MSVC 14.44"
    driver: "'Intel(R) RaptorLake-S Mobile Graphics Controller' (vendor 0x8086, device 0xa788), driver 'Intel Corporation' (101.7095), Vulkan 1.4.323."
build: Release
heads:
  projet-alpha: main@04e4293
  emeraude-engine: develop@dda33f8c
  emeraude-base: develop@dc5ffac
  projet-alpha.data: main@67173c7
idle: false
supersedes: []
tags: [validation, windows, materials, layered-material, ray-tracing, reflections, animation, set-angle, inverse-kinematics, gaze, gate, cppcheck, clang-tidy]
---

# Windows validation of the normal maps of the layers at a ray hit, of the held axis of a set angle and of the feet and gaze of the animation lots, on two devices

## Goal

Do the four heads published on 2026-12-30 build under MSVC, pass the base suite (the test of the axis of a set
angle failed there on the previous heads: the run `2026-12-30-multi-layered-rays-validation-on-windows`), pass the gate, and run on the
ray-traced lane and on the Intel device without a validation error? Run by the Windows peer from a written
request; recorded here from its report. The gate and the Debug build ran beside some launches (`idle: false`): no
timing is reported.

## Setup

- The four heads above, read with `git log -1`, clean before and after; every tree reconfigured. MSVC 14.44,
  `/W4 /WX`.
- Release and Debug; the base suite in Release and under MSVC ASan.
- `GATE_SINCE=HEAD~4 gate.py commit` (base `a7e897b`, engine `d71c90c5`, projet-alpha `2c8b298`), cppcheck 2.22.0
  (an extracted copy).
- Nine launches of the testbed, Release, window-less, the validation layer loaded in each: eight on the NVIDIA
  device, one on the Intel one.

## Results

### Builds

- Release 364/364 and Debug 364/364: 0 error, 0 warning, no C2026, no C1091, the `static_assert` hold.

### The base suite

- Release: 3351 passed, 0 failed, 6 skipped, 3357/3357 ran. MSVC ASan: the same counts, 0 sanitizer report.
- `MathTransformAngle.TheAxisDoesNotWanderInTheLongRun` OK (2409 ms); `FromMatrixKeepsTheAxisNearHalfATurn` and
  `FromMatrixIsUnchangedUnderAThirdOfATurn` OK, both type instances (`MathQuaternion/0` and `/1`).

### The gate

- Exit 1, FAIL on clang-tidy alone: 33 units, 1 finding on the changed lines, `LayerRulesGLSL.hpp:246`, macro
  `EMEN_LAYER_BEND_GLSL` [cppcoreguidelines-macro-usage] (expected, kept on purpose).
- `BindlessTextureManager.cpp` is gone from the verdict. The six `NewDeleteLeaks` of `test_AnimationAdditive.cpp`
  no longer show. The 15 findings of `FBXParser.cpp` do not show because that file is not in `HEAD~4`: not checked.
- The review list (unchanged lines of including units, not a verdict) has 430 entries, read by totals per check;
  it holds one `NewDeleteLeaks`, `Renderer.cpp:1451`, "Potential leak of memory pointed to by field '_Rep'".
- cppcheck: projet-alpha 6, engine 16, base 11 units, 0 finding. Template guard, direct-io, portable-math,
  hidden-names: OK. include-what-you-use and the clang build: N/A on Windows.

### The launches

Every one: exit 0, 0 `VUID-`, 0 `UNASSIGNED`, 0 `[Error]`, 0 `[Fatal]`, "Log file closed properly". No "Unable to
compile", no "The ray tables of the scene are full".

- `reflexion-debug` and `terrain sea-wind=1`: the ray-traced lane, "Reflections: RTREffect", `RTGIEffect`,
  `RTAOEffect`. Bindless line, the same on both devices: "1D[256], 2D[4096], 3D[256], Cube[256], CubeArray[64],
  2DArray[64] textures". Pictures read by eye (3 and 8): no black patch, no NaN square, nothing odd in the
  reflected ground. The relief in a reflection is too faint at these views to say which side it is lit from: not a
  proof.
- `animation-debug model=turning-parts`, 5 min: no axis moved. `getNodePhysics()` 415 times over 299 s (cycles
  1264 to 19222, all angles covered): the wheel's backward vector against the built one, max 0.0000052°, last
  0.0000024°; position constant. The hinge: the X part of its upward and backward vectors exactly 0, position
  constant. The sign is a static entity: seen on pictures only.
- `animation-debug model=uneven-ground`: the near walker has feet applied 1.0 in 275 of 275 readings, `bodyShift`
  −0.162 to +0.039 m; the far one 0.0 in 275. On 27 close pictures and 19 wide ones no foot clearly sunk or
  floating on the slope, the stair and the tiles (by eye, no contact distance measured).
- `animation-debug model=gaze`: with the ball in front the head follows it. The error between the head (the
  watcher's rod, backward) and the ball, seen from the joint, over 216 readings / 80 s (the phase of the course
  fitted, not read): median 1.5° with the ball within 70° of ahead (the witness: 60°). The ball behind: given up
  (watching false in all 12 readings past 130°).
- `terrain` on the Intel device, "ScreenSpace ONLY": 12 pictures, the rock faces as before. The same pose as the
  previous round's build (600, 800, −200): mean difference 0.21 / 255, p99 2, the level of a still scene there. The
  six close rock poses read by eye only.
- Captures: 95 added, 95 proven and deleted.

## Observations

- **The axis of a set angle holds under MSVC**: the test which failed on the previous heads passes, and the wheel
  stays within 5.2e-6° over 18000 cycles (the same worst value as on arm64 the same day).
- ⚠️ **The gaze goes to the other side for about a second** with the ball held near +70°, still `watching` true
  and applied 1.0, on both passes the peer sampled well. Azimuths in degrees, positive toward +X, "clip" = the
  witness playing the same clips:

  | Cycle | Ball | Head | Clip |
  |---|---|---|---|
  | 2754 | 62 | −28 | −105 |
  | 2775 | 55 | −36 | −120 |
  | 4958 | 67 | −58 | −107 |
  | 4980 | 70 | −73 | −119 |
  | 5004 | 70 | 22 | −37 |

  Then back within a few degrees (cycle 5092: 4). It comes with the rest clip swinging the head to −120°. The
  animation doc says that at its limit the head goes with the back, and that a target more than 20° out of reach is
  given up: here the head is up to 148° off and the target still "watched". Cause not looked for; whether Linux
  does the same was not compared. The rod, the witness and the state are read a few cycles apart.
- The white foam stripes on the wet sand are still there (item `taa-smears-the-swell-on-a-shore`).
- Not verified: the Debug application at run time, a frame rate, AMD, pixels against Linux, the reduced bindless
  profile.

## References

- Graphics doc 63 (`docs/subsystems/graphics/63-layered-materials.md`) § What the rays see, § Proof.
- The macOS run of the same heads: `2026-12-30-apple-m6-layered-normal-maps-and-held-axis-validation`.
- The Linux runs: `2026-12-30-rtx-3070-ti-layered-normal-maps-at-a-hit`,
  `2026-12-30-rtx-3070-ti-axis-of-a-set-angle`, `2026-12-30-rtx-3070-ti-feet-on-the-ground-cost`,
  `2026-12-30-rtx-3070-ti-gaze`.
