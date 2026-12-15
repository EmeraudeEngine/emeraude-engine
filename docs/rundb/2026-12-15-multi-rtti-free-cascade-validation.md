---
id: 2026-12-15-multi-rtti-free-cascade-validation
title: The cascade without RTTI — builds, base suite and testbed runs on Linux, macOS and Windows
date: 2026-12-15
kind: validation
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (GA102)"
    os: "Debian 13, Linux 7.2.9, GCC 14.2.0"
    driver: "NVIDIA 620.70.10"
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 (Metal 4)"
    os: "macOS 27.2.1, Apple clang (Xcode 27.2)"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b02020a), driver 'MoltenVK' (1.4.2), Vulkan 1.3.357; AGXG18G 362.5.1"
  - hardware: "Intel Core i7-13850HX (20 cores, 28 threads), 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11, MSVC 19.44 (/W4 /WX)"
    driver: "Nvidia 32.0.15.9658"
build: Release
heads:
  projet-alpha: main@2be54719
  emeraude-engine: develop@c23f532a
  emeraude-base: develop@ca2665b9
idle: false
supersedes: []
tags: [rtti, validation, cross-platform, msvc, peers]
---

# The cascade without RTTI — Linux, macOS and Windows

## Goal

Accept the RTTI removal (engine groups A `fd163e39`, B `146f7c62`, C + D `121abc83`; testbed trait accessors
`2be54719`) on the three OS before emeraude-base flips `EMERAUDE_DISABLE_RTTI` to `On` by default: every tree builds
with and without RTTI, the base suite passes without RTTI, and the no-RTTI testbed binary behaves as the RTTI one.
Functional checks, not measurements (the Windows machine was building in parallel; `idle: false`).

## Setup

- Per OS: the usual RTTI tree (Windows: Release and Debug) and a fresh `.claude-build-nortti` (Release,
  `-DEMERAUDE_DISABLE_RTTI=On`) of the whole cascade; emeraude-base alone with tests, without RTTI; macOS also
  `clang -fsyntax-only -Wdocumentation -Wnewline-eof -Werror` on 21 touched TUs.
- Runtime on the no-RTTI binary, window-less, validation layer loaded, other ports, settings untouched:
  - `game-logic`: `keyPress(70)` (flashlight on), `SpotLight.getState(FlashlightNode, Flashlight)`,
    `Act.setPosition` onto the two batteries (5, 0, 2), (6, 0, 2), `getState` again, `listEntities()`; onto the three
    health packs (5, 0, 0), (6, 0, 0), (7, 0, 0); `mouseWheel(640, 360, -1)` then `keyPress(82)` (reload), five more
    notches to the sword, `keyPress(82)`;
  - `city`: `keyPress(69)` twice (board, step out);
  - `animation-debug`, `asset-loader` (defaults), and on Linux `light-and-shadow-debug`, `collision-debug`,
    `water-world`, `particles`.

## Results

| | Linux | macOS | Windows |
|---|---|---|---|
| RTTI tree | 0 error, 0 warning | 956/956, 0 / 0 | Release and Debug 943/943, 0 / 0 |
| No-RTTI tree | 0 / 0, links | 956/956, 0 / 0; 926/947 TUs `-fno-rtti`, 0 `-frtti` (the other 21: GLFW C / Objective-C) | 943/943, 0 / 0, no C4541; `/GR-` last on every base (63), engine (516), testbed (125) and CEF wrapper (213) line |
| Base suite without RTTI | 2947 / 2947 | 2945 / 2945 (the two Linux-only tests absent) | 2942 / 2942 (6 skipped, 6 disabled; googletest's own TUs keep MSVC's default RTTI) |
| `-Wdocumentation` | — | RC 0 on 21 TUs | — |
| Flashlight before / after the batteries | `[1.0,0.775,0.3996]` → `[1.0,1.0,0.666]`, 3902.2 cd | same | same |
| Batteries / health packs left | 0 / 0 | 0 / 0 | 0 / 0 |
| Reload | "Reloading weapon 'RocketLauncher' ..."; none on the sword | same | same |
| `city` | "Driving (E to step out; the turn keys cycle the car's views)." / "Stepped out of the car." | same | same |
| `VUID-` / `[Fatal]` | 0 / 0 in every run | 0 / 0 | 0 / 0 |

- The only `[Error]` on macOS and Windows: "There is no audio input device on the system!" — the OpenAL wave-writer
  mode used to keep the sound off the speakers (expected).
- Linux sizes and symbols (`nm`, Release): `libEmeraude.so` 78.33 → 77.22 MB, `_ZTI` 2908 → 1316 (exported 857 → 16;
  the rest comes from the statically linked third-party libraries, not attributed one by one), `_ZTS` 2912 → 1307; the
  testbed executable 5.85 → 5.56 MB, `_ZTI` 616 → 0.
- Linux: the no-RTTI binary matched the RTTI one — same pickups, boarding, reload and flashlight state; the
  `asset-loader` capture mean identical to the bit, `animation-debug` within 0.4 / 255 (the scene's temporal noise).
- Memory footprint, macOS no-RTTI (peak): `game-logic` 1391 MB, `city` 4009 MB, `animation-debug` 1644 MB,
  `asset-loader` 1363 MB, `particles` 1025 MB.
- A downstream application, same engine head: Linux GCC 14 links without RTTI and passes its 821 integration tests;
  Windows MSVC `/GR-` builds its four targets, 0 C4541. One third-party crypto library it uses passes
  `std::type_info` through its API: the five files that include it keep `-frtti` on GCC / Clang.

## Observations

- Windows' `/GR-` is the residue detector (C4541 under `/WX`); Linux and macOS report the same leftovers as hard
  errors. None was left.
- Targets compiled without the cascade's options keep their compiler's default RTTI (googletest's TUs; vendored
  third-party libraries of a downstream application): harmless, nothing of ours derives from their polymorphic
  classes or queries their types.
- `particles`: dark sharp-edged sprites at the base of the fire column, on Linux and macOS, with and without RTTI —
  the demo's known look (owner, 2026-12-15).

## References

- `docs/cpp-conventions.md` § No Run-Time Type Information; emeraude-base `docs/error-handling.md` § RTTI and
  `docs/integration.md` § Options.
- `docs/rundb/2026-12-15-i9-14900k-rtti-group-a-skeletal-dispatch.md` (the group A A/B).
