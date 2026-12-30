---
id: 2026-12-30-apple-m6-layered-rays-and-rigid-motion-validation
title: macOS validation of the sixth bindless binding, of the cut trace programs and of the animation lot that came with them
date: 2026-12-30
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core"
    os: "macOS 27.2.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
  - hardware: "Desktop, Intel Core i9-14900K 32 threads, 128 GB, GPU NVIDIA GeForce RTX 3070 Ti 8 GB (the probe and the pictures of § Results 5 and 6 only)"
    os: "Debian 13"
    driver: "nvidia 620.70.10"
build: Release
heads:
  projet-alpha: main@14951f9f
  emeraude-engine: develop@d71c90c5
  emeraude-base: develop@c45924c
  projet-alpha.data: main@4d4015e
idle: true
supersedes: []
tags: [validation, macos, materials, layered-material, bindless, ray-tracing, animation, gate, defect]
---

# macOS validation of the sixth bindless binding, of the cut trace programs and of the animation lot that came with them

## Goal

Does the third push of 2026-12-30 (the rays see the layers of a layered material: a sixth binding in the bindless
table, the ray tables, two trace programs cut in two; and the animation lot pushed with it: a rigid motion between
two places, an angle set about an axis, parts that turn) build, pass the base suite and the gate on macOS, and is
the bindless set created with its sixth binding through MoltenVK? Run by the macOS peer from a written request;
recorded here from its report. The device has no ray-traced lane: nothing READS the sixth binding there.

## Setup

- The four heads above, five build trees reconfigured (`-DCMAKE_OSX_ARCHITECTURES=arm64`).
- Round 1: Release, Debug and the application's ASan tree (built, not run); AppleClang
  `-fsyntax-only -Wdocumentation -Werror` on the touched TUs and those including a touched header; the base suite
  in Release and under ASan / UBSan.
- Round 2: `GATE_SINCE=HEAD~2 python3 tools/gate/gate.py commit` with cppcheck 2.22.0 given by `CPPCHECK=`, then the
  cppcheck step alone without it.
- Round 3, Release, window-less, its own ports, configuration, caches and journal, the validation layer proven
  loaded: the testbed's `terrain` (`day-duration=100000,start-phase=25,forest=false,clouds=false`), `default` and
  `animation-debug`, then `terrain` again and `animation-debug` with `model=held-objects` and `model=turning-parts`.

## Results

1. **Builds**: Release, Debug and the ASan application: exit 0, 0 error, 0 warning. `-Woverlength-strings`: 0 on
   `RTR.cpp`, `RTGI.cpp` and `IrradianceProbeVolume.cpp`; the peer checked that the zero means something: with
   `-std=c++20 -Wpedantic`, AppleClang 21.0.0 (clang-2100.5.3.3) accepts a literal of 65535 bytes and refuses one of
   65537 ("exceeds maximum length 65536"). The four new headers: no warning, under the embedded browser's flags
   included. The syntax check: 201 units, 0 failed.
2. **Base suite: one test FAILS**, in Release and under ASan / UBSan:

   ```
   tests-release: 12 shards, 8 s — 3306 passed, 1 failed, 5 skipped, 0 sanitizer report(s), 1 bad exit(s); 3312/3312 tests ran
   tests-asan: 7 shards, 210 s — 3306 passed, 1 failed, 5 skipped, 0 sanitizer report(s), 1 bad exit(s); 3312/3312 tests ran
   test_MathTransformConversions.cpp:666: Expected: ((orientation.rotatedVector(...) - direction).length()) < (1e-3F), actual: 0.00113165705 vs 0.001
   ```

   (`MathTransformAngle.TheAxisDoesNotWanderInTheLongRun`, of the animation lot.) The peer's probes against the
   base's headers, the test TU's flags: the test's orientation in float 0.00113166 after 216000 cycles, 0.00243798
   after 864000, then unchanged up to 5184000; in double 5.4e-14; 64 random facings, axis Z, 216000 cycles each: 37
   of 64 at or over 1e-3, worst 0.0731. With `-DEMERAUDE_PORTABLE_FLOATING_POINT`: the same 0.00113166. With
   `-ffp-contract=fast` (not the cascade's setting): 0.000278695.
3. **Gate**: exit 2. FAIL clang-tidy, 46 TUs, 31 findings, exactly the ones kept on purpose (15 in
   `FBXParser.cpp`; `cppcoreguidelines-macro-usage` 4 + 4 + 6 on the GLSL text macros; 2 on
   `SceneMetaData::rebuild()`). FAIL base tests (2. above). ENV build (clang): no such tree on that machine. OK:
   touched, template guard, direct-io, portable-math, hidden-names, build (GCC Release), cppcheck (1 + 35 + 9 TUs, 0
   finding), include-what-you-use (79 shared files not judged there: Linux decides). The cppcheck step without
   `CPPCHECK=`, exit 2:

   ```
   cppcheck at /opt/homebrew/bin/cppcheck is 2.23.0, not the pinned 2.22.0 (CPPCHECK overrides)
   ```
4. **Runtime**, the same lines in `terrain`, `default` and `animation-debug`:

   ```
   Device update-after-bind budget: 500000 descriptors, set by 'maxPerStageDescriptorUpdateAfterBindSamplers'. Limits: perStageSamplers[500000], setSamplers[500000], perStageSampledImages[1000000], setSampledImages[1000000], perStageResources[1000000].
   The device descriptor budget (1212 descriptors, set by 'maxPerSetDescriptors') cannot host the desired bindless table (4992 descriptors). Reduced to 1D[32], 2D[908], 3D[64], Cube[128], CubeArray[32], 2DArray[16]. A scene needing more textures of one type will fail to register them.
   Bindless textures manager initialized successfully with: 1D[32], 2D[908], 3D[64], Cube[128], CubeArray[32], 2DArray[16] textures.
   ```

   Six launches, each: exit 0, 0 `ID:VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`, the journal closed properly; no
   "Unable to compile shader"; no message about the descriptor counts or the set layout. Two MoltenVK warnings a
   launch, both older than this lot (R16_UINT blending; "Metal does not support disabling primitive restart").
   Pictures: the layers and the wet shore of `terrain` unchanged at the pose of the wetness run, and the five
   `getLayeredMaterialLayersAt` answers identical, text for text, to that run's; `default` as before; in
   `animation-debug` the held objects, the two columns and the turning parts (wheel, drawbridge, sign) are drawn and
   move between two pictures. 18 captures added by the runs, 18 deleted, each proven.
5. **The drift on Linux** (the second machine above; a scratch probe against the base's headers with the test TU's
   flags, `-O3 -O2 -fno-fast-math -ffp-contract=off`, GCC and clang give the same digits): the test's orientation in
   float 0.000599780469 after 216000 cycles, the same at 864000 and 5184000; in double 1.57e-12; 64 facings of
   another generator, axis Z, 216000 cycles: 43 of 64 at or over 1e-3, worst 0.14324.
6. **A comb of thin lines on the sand above the foam**, reported by the peer at the pose of the wetness run (in
   about half of ten pictures, and already in a picture of that run): looked for on Linux, ten pictures 0.7 s apart,
   another instance open on the machine: in 2 of 10 with the temporal anti-aliasing on, in 0 of 10 with it off (a
   second launch). Read by eye.

## Observations

- The reduced profile computed for the device is the one it reads: 32, 908, 64, 128, 32, 16. The set is created
  with its sixth binding and nothing complains. NOT proven there: a 2D array texture written into that binding (no
  trace names such a write, and no lane reads it on that device).
- ⚠️ The base test fails on macOS and passes on Linux **by chance**: with the test's orientation Linux stops at
  0.0006, under the threshold of 1e-3, and macOS at 0.0011, over it; with other orientations both drift by degrees.
  `withAngleAbout()` takes its direction from the orientation it is given: fed its own result cycle after cycle,
  the rounding of each trip accumulates. Not measured: the drift of a part in a running scene. The defect belongs
  to the animation lot; the design choice (a reference kept from the start of the animation) is the owner's.
- The comb is the trail of the temporal anti-aliasing at a moving waterline, not a fight for depth: item
  `taa-smears-the-swell-on-a-shore`.
- Not run: the ray-traced lane (not on that device), the ASan application, the TSan suites, any frame rate.

## References

- `docs/subsystems/graphics/63-layered-materials.md` § What the rays see, § Proof;
  `docs/subsystems/graphics/06-6-bindless-textures-manager.md`; the Linux run
  `2026-12-30-rtx-3070-ti-layered-material-seen-by-the-rays`.
- `docs/todo/taa-smears-the-swell-on-a-shore.md`.
