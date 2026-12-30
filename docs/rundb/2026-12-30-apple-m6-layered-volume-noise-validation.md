---
id: 2026-12-30-apple-m6-layered-volume-noise-validation
title: macOS validation of the volume noise of the layered material, of the view blocks counted in size_t and of the additive clips
date: 2026-12-30
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core"
    os: "macOS 27.2.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@c53d1b0d
  emeraude-engine: develop@c059e714
  emeraude-base: develop@a7e897b
  projet-alpha.data: main@00e8d2e
idle: true
supersedes: []
tags: [validation, macos, materials, layered-material, noise, animation, gate, console]
---

# macOS validation of the volume noise of the layered material, of the view blocks counted in size_t and of the additive clips

## Goal

Does the second push of 2026-12-30 (a rule noise read over the three coordinates of the world, the view blocks
counted in `size_t`, the engine default of the ocean's pixel detail, the additive clips of the skeletal animator)
build, pass the base suite and the gate on macOS, and does a material whose noises are volumes compile, draw and
answer the same numbers as Linux? Run by the macOS peer from a written request; recorded here from its report.

## Setup

- The four heads above, five build trees reconfigured (sources were added).
- Round 1: Release, Debug and the application's ASan tree; AppleClang `-fsyntax-only -Wdocumentation -Werror`; the
  base suite in Release and under ASan / UBSan; `GATE_SINCE=HEAD~2 python3 tools/gate/gate.py commit`.
- Round 2, Release, window-less, its own ports, settings, caches and journal, the validation layer proven loaded
  in the three launches. No material of the store has a volume noise: the peer wrote two files in a scratch data
  directory given by `--add-data-directory` — a layered material of four store layers (`Grounds/Sand002`,
  `Grounds/Grass001` under an `Altitude` band of 395 to 405 m with a volume noise of 6 m, `Rocks/Rocks020` under
  a volume `Noise` term of 7 m and four octaves, `Grounds/gravels001` under a plane `Noise` term of 9 m, a volume
  `Variation` of 30 m) and a mesh which puts it on the store geometry `Items/Skull` — then, in the testbed's
  `terrain` (`day-duration=100000,start-phase=25,forest=false`): `loadResource()`, `addMesh(..., 0, 400, 0, 20)`,
  25 s, five `getLayeredMaterialLayersAt()`. Then `animation-debug`, and `tools/mcp-conformance.py` on a fresh
  `terrain`.

## Results

- Builds: 0 error, 0 warning in the three trees. The documentation check: 135 units, 0 failed.
- Base suite, Release: 3298 of 3298 ran, 3293 passed, 0 failed, 5 skipped (Linux: 3299 ran, 3295 passed, 4
  skipped). ASan / UBSan: the same numbers, 0 sanitizer report. The 118 tests of the five animation suites pass in
  both.
- Gate, exit 2: clang-tidy FAIL on the one finding kept on purpose (`VisualConsoleAdapters.cpp:785`), 20 TUs, no
  `modernize-use-designated-initializers` and no `bugprone-implicit-widening-of-multiplication-result`, on the
  changed lines or in the review list; build (clang) `ENV` (no ASan tree of the gate on that machine, as before);
  cppcheck (2.23.0 there) OK, 0 finding on 7 + 7 + 6 TUs, no `internalAstError` (the TU it gave up in the run
  `2026-12-30-apple-m6-wetness-ocean-gait-validation` is not touched by this range); everything else OK.
- Runtime, lane "Lane selected: ScreenSpace": three launches, each exit 0, 0 `ID:VUID-`, 0 `UNASSIGNED-`, 0
  `[Error]`, the journal closed.
- The log holds "Registered 'PeerProof/VolumeNoise' in 'Materials' store" and "Registered 'PeerProof/VolumeSkull'
  in 'Meshes' store"; `addMesh()` answers "Mesh 'PeerProof/VolumeSkull' placed at (0, 400, 0) as 'VolumeSkull'
  (scale: 20).".
- `getLayeredMaterialLayersAt("PeerProof/VolumeNoise", x, y, z, nx, ny, nz)`, equal to Linux in every value:

| Point, normal | slope | dominant | masks of the four layers | shares |
|---|---|---|---|---|
| (7.55, 401.6, −3.5), (0, 1, 0) | 0.0 | 2 | 1.0, 1.0, 0.55196, 0.0 | 0.0, 0.18824, 0.81176, 0.0 |
| (−30.63, 391.18, 21.46), (0, 1, 0) | 0.0 | 3 | 1.0, 0.54034, 0.0, 0.50199 | 0.12592, 0.36217, 0.0, 0.51191 |
| (13.46, 405.29, 5.84), (0, 1, 0) | 0.0 | 3 | 1.0, 0.63486, 0.0, 1.0 | 0.0, 0.0, 0.0, 1.0 |
| (−19.82, 396.95, −10.87), (0, 1, 0) | 0.0 | 2 | 1.0, 0.98778, 1.0, 0.31699 | 0.0, 0.0, 1.0, 0.0 |
| (100.75, 410, −250.5), (0.5, 0.5, 0.7) | 59.833 | 2 | 1.0, 0.0, 1.0, 0.0 | 0.0, 0.0, 1.0, 0.0 |

- The picture, four poses at about 60 m: the skull is drawn with patches of the four materials (gravel over most
  of it, rock and sand on the top, sand on the nose and a cheekbone, grass under the nose and on the chin); not
  black, not one colour. From (35, 420, 45) a small rectangle under one eye socket shows the gravel stretched into
  vertical stripes: the Linux picture from the same pose shows the same rectangle (the layers are read through the
  mesh's texture coordinates, which are degenerate there; not the noise).
- `animation-debug` (default model): under a brown haze at 30, 60 and 90 s; the additive clips not judged by eye.
- `mcp-conformance`: "2482 checks passed, 0 failed.", as Linux. Tools 2416 (362 tools).

## Observations

- A material whose program holds both the plane and the volume functions compiles and draws through MoltenVK, and
  the C++ side answers the same bits as on Linux x86-64: the volume hash is portable to arm64.
- The one check macOS counted fewer in the run before (2479 against 2480) is gone on these heads: 2482 on both.
- Not run: the ASan application, the TSan suites, any frame rate; the cost of a volume noise on that device.

## References

- `docs/subsystems/graphics/63-layered-materials.md` § The noise, § Proof; the Linux run
  `2026-12-30-rtx-3070-ti-layered-material-volume-noise`.
