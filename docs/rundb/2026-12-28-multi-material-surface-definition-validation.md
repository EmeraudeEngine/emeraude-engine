---
id: 2026-12-28-multi-material-surface-definition-validation
title: The description level of the materials verified on macOS and Windows
date: 2026-12-28
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory"
    os: "macOS 27.2.1"
    driver: "Graphics adapters (operating system): 1 | 'Apple M6' (vendor 0x106b, device 0x0, driver com.apple.AGXG18G 363.5.5); MoltenVK"
  - hardware: "Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB + Intel RaptorLake-S Mobile Graphics"
    os: "Windows 11, MSVC 14.44"
    driver: "'NVIDIA RTX 3500 Ada Generation Laptop GPU', driver 621.47, Vulkan 1.4.357 / 'Intel(R) RaptorLake-S Mobile Graphics Controller', driver 101.7095, Vulkan 1.4.323"
build: Release (and Debug builds; functional runs)
heads:
  projet-alpha: main@9feb5710
  emeraude-engine: develop@fffd2f70
  emeraude-base: develop@cde7bc5
  projet-alpha.data: main@f10eeb6
idle: false (functional checks; single pictures, no noise floor, exposure not pinned)
supersedes: []
tags: [validation, materials, family-level, surface-definition, macos, windows, intel]
---

# The description level of the materials verified on macOS and Windows

## Goal

`Material::SurfaceDefinition` (engine `fffd2f70`) was written and proven on Linux
(`2026-12-28-rtx-3070-ti-material-surface-definition`). Do Apple clang and MSVC compile it without a warning, and do
the materials read through it draw and answer the same on the two other systems?

## Setup

Each machine: the four heads pulled, every tree reconfigured (two new sources), the cascade built, the gate
`GATE_SINCE=HEAD~1 gate.py commit`, then launches window-less with the validation layer proven loaded
(`Insert instance layer "VK_LAYER_KHRONOS_validation"`), own cache folders, the settings never written:
`light-and-shadow-debug`, `relief` `technique=parallax`, `labyrinth`, and
`Core.RendererService.getStandardMaterialState(name)` on materials of the scene.

## Results

| | macOS, Apple M6 | Windows, RTX 3500 Ada and Intel |
|---|---|---|
| Builds | Release, Debug and the application's ASan tree: exit 0, 0 error, 0 warning (the ASan binary not launched) | Release and Debug, `/W4 /WX`: exit 0, 0 error, 0 warning, link included (the build passes `/wd4251 /wd4275`: those two cannot show) |
| `-fsyntax-only -Wdocumentation -Werror` | 81 units, 0 failed (all of `Graphics/Material` and the units including the touched headers directly) | — |
| Gate: clang-tidy 21.1.6 | 7 TUs, exactly the 2 findings kept on purpose (`SurfaceDefinition.hpp`, `component()` and `slot()`) | 7 TUs, exactly the same 2 |
| Gate: cppcheck | engine 4 TUs, base 2 TUs, 0 finding | engine 5 TUs, base 2 TUs, 0 finding |
| Gate: the other steps | OK; `build (clang)` is `ENV` (no such tree on that machine); include-what-you-use judges nothing there (Linux decides for the shared files) | OK; include-what-you-use and `build (clang)` are N/A |
| Base suite | 3137 passed, 0 failed, 5 skipped | 3133 passed, 0 failed, 6 skipped |
| Launches | 5: the three demos and two crates whose transmission is a texture | 8: the three demos on each device, `relief` and `labyrinth` again on the RTX in the screen-space lane |
| Each launch | loaded, exit 0, 0 `VUID-`, 0 `[Error]`, `Log file closed properly` | loaded, exit 0, 0 `VUID-`, 0 `UNASSIGNED`, 0 `[Error]`, 0 `[Fatal]`, `Log file closed properly` |

Pictures, single captures against each machine's own captures of older heads (mean absolute difference in levels of
255):

- macOS: `light-and-shadow-debug` 0.0805 (against `e3d9a93f`), `relief` parallax 0.0745, `labyrinth` 0.0764; the
  transmission crates 0.0688 and 0.1141.
- Windows, RTX: `light-and-shadow-debug` 0.071 and 0.135, `labyrinth` at its start pose 0.038 and 0.048, at a pose
  with a flickering lamp 0.137 to 0.762, `relief` parallax 0.586 to 0.789. Intel: `light-and-shadow-debug` 0.067 to
  0.087. The lamp panels of the labyrinth are drawn on both devices.
- Windows, Intel against the RTX in the screen-space lane: 1.61 for `relief`, 0.32 to 2.01 for `labyrinth` (against
  the RTX's default lane the means differ by 12.6 and up to 15: the lane, not the device).

The states: `getStandardMaterialState` answered on every material asked. The first 16 hexadecimal digits of the
sha256 of the answer, the same on Linux (read in the whole-store file of the Linux run), macOS and Windows (both
devices):

| Material | Characters | sha256 (first 16) | Read on |
|---|---|---|---|
| `Grounds/Pavement003` | 2502 | `08dfcd2730010fad` | Linux, macOS, Windows |
| `Walls/Bricks001` | 2232 | `309a7bcde0953b7d` | Linux, macOS, Windows |
| `Grounds/Pavement002` | 2247 | `297e49f1e56b8834` | Linux, macOS, Windows |
| `Walls/Cement009` | 1996 | `53b5a61c4a364205` | Linux, Windows |

## Observations

- The state a material holds once read is the same to the byte on the three systems, for the four materials compared.
- Not covered on either machine: the 40 proof files and the 10 to refuse, a whole-store comparison, the Debug binary
  at run time, a sanitizer run, `normal-map-debug` (the orientation of the normal maps is judged by "the same picture
  as before"). Untested on AMD.
- The Windows tidy review list holds 312 findings on unchanged lines of 53 TUs, the macOS one 290 of 54: counts only,
  not read.

## References

- Run `2026-12-28-rtx-3070-ti-material-surface-definition`; graphics doc 61 § The description level.
