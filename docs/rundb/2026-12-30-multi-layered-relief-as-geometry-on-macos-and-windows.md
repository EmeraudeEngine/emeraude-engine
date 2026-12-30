---
id: 2026-12-30-multi-layered-relief-as-geometry-on-macos-and-windows
title: macOS and Windows validation of the relief of the layers as geometry, of the hands which hold and of the clips which loop
date: 2026-12-30
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.2.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
  - hardware: "Intel Core i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 26H2, MSVC 14.44"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357."
  - hardware: "the same Windows machine, its Intel integrated GPU"
    os: "Windows 11 26H2, MSVC 14.44"
    driver: "'Intel(R) RaptorLake-S Mobile Graphics Controller', driver 101.7095, Vulkan 1.4.323"
build: Release
heads:
  projet-alpha: main@b26e5995
  emeraude-engine: develop@3b85c211
  emeraude-base: develop@c6f24ab
  projet-alpha.data: main@35623a5
idle: false
supersedes: []
tags: [validation, macos, windows, materials, layered-material, relief, mesh-shader, terrain, animation, hands, gate, cppcheck, clang-tidy]
---

# macOS and Windows validation of the relief of the layers as geometry, of the hands which hold and of the clips which loop

## Goal

Does the tree which gives the layered material its relief as geometry (engine `3b85c211`), with the animation lots
pushed beside it (the hands which hold, the clips which loop), build, pass its gate and run on macOS and on
Windows? On a device without mesh shader, is the layered ground the flat one of before, unchanged?

## Setup

- The four heads of the front-matter, read by each peer from `git log -1`, the trees clean before and after; the
  LFS model `PaladinBareHands.glb` checked on both (3 462 560 bytes, starts with `glTF`; on macOS its sha256
  `0489f8b38adc5142c4fd73e6fa334623847be6a81bd3916c6b0aada2f063945d` equals its LFS oid). Trees reconfigured.
- Round 1: the Release build (Debug too on Windows), the base suite in Release, `GATE_SINCE=HEAD~3 gate.py commit`
  with cppcheck 2.22.0.
- Round 2: Release, window-less (1280 x 720), own ports, configuration, cache and CEF folders, the validation
  layer proven loaded (`Insert instance layer "VK_LAYER_KHRONOS_validation"`) on every launch. The testbed's
  `terrain` (defaults, then `day-duration=100000,start-phase=25,forest=false`, on macOS also `clouds=false`),
  `terrain ground=mud`, `water-world` (defaults, then `sky=skybox`), `animation-debug model=hands`,
  `model=uneven-ground`, `model=fox`.
- macOS compared the binary of before (engine `dda33f8c`) with this one at four poses, the eye 1.6 m above the
  exact surface, 20 degrees down, at (60, -40), (794.29, 1763.57), (1640, -1220) and (420, -160).
- Windows looked at the poses of the Linux run (`2026-12-30-rtx-3070-ti-layered-relief-as-geometry`): grass (0, 0),
  mud (70, -25), border (52, -12), rock (22, -45), gravel bed (-17, 52); the eye at 1.6 m, some looking down 20 to
  60 degrees, some with the eye at 0.6 m; `start-phase` 25 and 8.
- A gate or a build ran beside the Windows launches: no number here is a cost.

## Results

### Build, suite, gate

| | macOS (AppleClang, arm64) | Windows (MSVC 14.44, `/W4 /WX`) |
|---|---|---|
| Release build | 244/244 steps, 0 error, 0 warning | 241/241, exit 0, 0 error, 0 warning |
| Debug build | not built at these heads | 241/241, exit 0, 0 error, 0 warning (no C2026, C1091, C4459, C4127) |
| `-Wdocumentation` check of the touched TUs and of those including a touched header | 191 units, 0 failed | — |
| Base suite, Release | 3380 passed, 0 failed, 5 skipped, 3385/3385 ran | 3376 passed, 0 failed, 6 skipped, 3382/3382 ran |
| Base suite under ASan | not run | MSVC ASan: the same counts, 0 sanitizer report, 0 bad exit |
| Gate | EXIT=2: FAIL clang-tidy (29 TUs, 1 finding), ENV build (clang): no such tree on this machine; the rest OK | EXIT=1: FAIL clang-tidy only (27 TUs, 1 finding); the rest OK; include-what-you-use and build (clang) N/A |
| cppcheck 2.22.0 | 5 + 18 + 5 TUs, 0 finding | 5 + 17 + 5 TUs, 0 finding |
| Review list (unchanged lines, not a verdict, not read through) | 432 findings | 440 findings |

- The one clang-tidy finding is the expected one on both: `src/Testing/test_AnimationHands.cpp:689: random number
  generator seeded with a constant value will generate a predictable sequence of values [cert-msc51-cpp]` (kept
  on purpose, the base's ledger).
- Linux runs 3386 tests: macOS one less (`IOFileUtils.aPseudoFileIsRefusedNotReadEmpty` is under `#if IS_LINUX`),
  Windows four less (the same gap as the round before: 3357 against 3361).
- `HEAD~3` is one commit wider than the lot in the base (`056e8a1` on Windows), exact in the two others.
- The seven new or renamed `.cpp` of the request are all in the macOS build log.

### Run time

| | macOS, Apple M6 (no mesh shader) | Windows, RTX 3500 Ada | Windows, Intel integrated (no mesh shader) |
|---|---|---|---|
| Launches | 6 asked + 6 for the comparisons | 15 | 1 |
| Each launch | exit 0, 0 `ID:VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`, "Log file closed properly" | exit 0, 0 VUID, 0 UNASSIGNED, 0 `[Error]`, 0 `[Fatal]`, journal closed properly | the same |
| `terrain`, the journal | only `[Info][VulkanInstanceService] Mesh shaders not supported by this device.`; the terrain itself writes nothing | `Terrain 'TerrainSceneFloor': mesh-shading detail window enabled, a relief of 240 mm as geometry up to 48 m at most, by its size on the screen.` | only `Mesh shaders not supported by this device.` |
| `terrain ground=mud` | flat, unchanged (below) | `... a relief of 80 mm as geometry up to 48 m at most, by its size on the screen.` | — |
| `water-world` | sand ripples the same by eye with `sky=skybox` | `Terrain 'WaterWorldSceneFloor': mesh-shading detail window enabled, a relief of 14 mm as geometry up to 60 m at most, by its size on the screen.` | — |

- MoltenVK's two warnings are the only validation-side ones on macOS, given by the binary of before too: "Metal
  does not support disabling primitive restart." and "Blending is enabled for attachment with format
  VK_FORMAT_R16_UINT, which does not support it."
- **macOS, before against after, per channel on 255** (the layered ground: flat, the layers textured, no black
  area, no default texture):

  | Ground | Player view | Meadow | Rock | Slope | p99 | Pixels off by more than 16 |
  |---|---|---|---|---|---|---|
  | layers | 0.119 | 0.096 | 0.413 | 0.210 | 2 on all four | 0.015 % at most |
  | `ground=mud` | 0.082 | 0.099 | 0.470 | 0.221 | 2 | none (0.001 % rounded) |

  The shore pose is not comparable by pixel (moving waves); by eye the same ground.
- **Windows, the relief by eye**: on the rock the relief is geometry, bumps with their own silhouette which hide
  what is behind them; on the mud, clods with silhouettes and shadows, very clear under a low sun
  (`start-phase=8`); on the grass a fine relief, visible under the low sun, hardly at noon. No crack between
  tiles in any picture (by eye, no detector run). No regular vertical streak on the rock flanks; the picture is
  still stretched down the steep sides of the bumps, soft at 1.6 m, plain with the eye at 0.6 m.
- `water-world` with its default sky follows the real clock: it was night on both machines (Windows: max 11/255),
  those pictures prove nothing. With `sky=skybox`: the ripples of the sand are there (Windows, the eye at 0.9 m,
  the palms' shadows on them); "unchanged" is proven by eye only on macOS and not on Windows (no picture of
  before at the same pose; the palms are placed differently at every launch and the auto exposure moved, 534 and
  676 nits against 847 and 1970).
- **The hands** (`animation-debug model=hands`), macOS, 14 readings of `getAnimationState` about 3 s apart:
  Swordsman, both hands applied 1.0, holding true, 14/14; Rifleman, both hands 1.0 in 8 readings and 0.0 in 6 (let
  go); Operator, left hand 1.0 in 7, 0.0 with the lever 617 to 662 mm away in 4, between the two in 3 (0.55,
  0.26, 0.45); Witness 0.0, holding false, 14/14. The largest `millimetresAway` with a hand fully applied:
  0.00044728. Windows, by eye: both hands on the green-handled sword through the blow, the witness's hand alone on
  the yellow one, the rifle held with two hands and let go, the hand follows the lever, lets go when it goes out of
  reach and takes it again.
- `uneven-ground`: the walkers cross the slope, the stair and the tiles (macOS, 8 pictures). `fox`: the view is
  filled with orange, then smoke, for about the first minute, on the binary of before too.
- Captures: 92 added and 92 deleted on macOS, 116 and 116 on Windows, each proven by its sha256.

## Observations

- **A terrain on a device without mesh shader said nothing of it**: `TerrainResource::prepareDetailWindow()`
  returned silently, so neither "mesh-shading detail window enabled" nor "no detail window, the material has no
  relief" could appear (both peers). A line was added after this run (graphics doc 63 § The relief as geometry,
  the fallbacks).
- **Dark marks with a hard edge on the relief** (Windows, RTX): small dark patches, a few pixels to about 20
  wide, scattered from a few metres to the horizon, the texture still visible inside; `terrain` with
  `day-duration=100000,start-phase=25,forest=false`, the eye 0.6 m over (22, -45) looking at the ground at
  (40, -52), the right third of the picture (x 1000 to 1280, y 220 to 400) enlarged. Still there with the contact
  shadows, the ambient occlusion, the indirect diffuse, the reflections and the temporal anti-aliasing off
  (cumulative) and with `sun-shadows=classic`; `ground=mud` has them too; not seen at `start-phase=8`. Cause not
  found; recorded in the item `shadow-blots-and-marks-on-low-tilted-tiles`.
- **The data of this lot need the engine of `f1b5d01e` or later**: the previous engine with the new data logs
  "The key 'Arms' of the skeleton description 'Mixamo' is unknown !" (and 'Soma'), drops the whole description,
  and its walkers cannot walk (7 `[Error]` in `terrain` and `water-world`, 57 in `animation-debug`; macOS).
- The ground texture is stretched on the steep rock face on macOS and looks drawn out toward the edges of the
  picture: the same before this lot.
- Not verified: the Debug application at run time, a frame rate, AMD, pixels against Linux, the closing of the
  loops at run time (the base tests only), the ASan suite on macOS.

## References

- The Linux run of the lot: `2026-12-30-rtx-3070-ti-layered-relief-as-geometry`.
- Graphics doc 63 § The relief as geometry; saphir doc 21.
- Items: `multi-layer-splat-material`, `shadow-blots-and-marks-on-low-tilted-tiles`.
