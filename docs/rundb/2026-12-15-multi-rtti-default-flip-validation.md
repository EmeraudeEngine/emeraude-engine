---
id: 2026-12-15-multi-rtti-default-flip-validation
title: RTTI off by default — a fresh configure on Linux, macOS and Windows
date: 2026-12-15
kind: validation
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (GA102)"
    os: "Debian 13, Linux 7.2.9, GCC 14.2.0"
    driver: "NVIDIA 620.70.10"
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 (Metal 4)"
    os: "macOS 27.2.1, Apple clang (Xcode 27.2)"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b02020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
  - hardware: "Intel Core i7-13850HX (20 cores, 28 threads), 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11, MSVC 19.44 (/W4 /WX)"
    driver: "Nvidia 32.0.15.9658"
build: Release
heads:
  projet-alpha: main@2ca52523
  emeraude-engine: develop@c55ad608
  emeraude-base: develop@32536b9
idle: false
supersedes: []
tags: [rtti, validation, cross-platform, msvc, ubsan, peers]
---

# RTTI off by default — a fresh configure on Linux, macOS and Windows

## Goal

emeraude-base `32536b9` flips the default of `EMERAUDE_DISABLE_RTTI` to `On` and adds `-fno-sanitize=vptr` to its
UBSan options when RTTI is off. Prove that a tree configured WITHOUT the option gets `-fno-rtti` / `/GR-` on every TU,
builds clean, passes the base suite (sanitized too) and runs the testbed, on the three OS. The code itself was
accepted without RTTI before the flip: run `2026-12-15-multi-rtti-free-cascade-validation`.

## Setup

- Linux: the existing `.claude-build-*` trees reconfigured with `cmake -U EMERAUDE_DISABLE_RTTI <dir>` (8 trees, every
  cache `OFF` → `ON`); `tools/gate/gate.py commit`, then `gate.py base-tests --asan --tsan`; two test instances through
  `gate.py instance <demo> --x11 --wait 20` (validation layer, other ports, settings never written). The machine was
  not idle (other sessions).
- macOS and Windows (peer sessions): FRESH trees configured without `-DEMERAUDE_DISABLE_RTTI` (projet-alpha Release,
  base alone with `EMERAUDE_ENABLE_TESTS=On`); macOS also reconfigured its existing ASan + UBSan base tree with
  `-U EMERAUDE_DISABLE_RTTI`. `game-logic` window-less, validation layer, ports 7780 / 17779, settings autosave off,
  sound sent to OpenAL's wave writer.

## Results

| | Linux (GCC 14.2) | macOS (Apple clang) | Windows (MSVC 19.44) |
|---|---|---|---|
| Cache after configure | `ON` (8 trees) | `ON` (fresh), `OFF` → `ON` (ASan tree) | `ON` (fresh, testbed and base) |
| Testbed build | gate `builds`: GCC Release + clang, OK | 956 / 956, 0 error, 0 warning | 943 / 943, 0 error, 0 warning, 0 C4541, 0 D9025 |
| Last RTTI flag per C++ TU | 916 `-fno-rtti`, 0 `-frtti` (Release tree) | base 63/63, engine 505/505, testbed 129/129, third parties + CEF wrapper 228/228 on `-fno-rtti`; 0 TU ends on `-frtti` | base 63/63, engine 516/516, testbed 125/125, CEF wrapper 213/213 on `/GR-` (21 glfw C files carry no flag) |
| Base suite, Release | 2947 / 2947 (2943 passed, 4 skipped) | 2945 / 2945 | 2942 / 2942 (2936 passed, 6 skipped, 6 disabled) |
| Base suite, ASan + UBSan | 2947 / 2947, 0 sanitizer report | 2945 / 2945, 0 sanitizer report (227.96 s) | — |
| Base suite, TSan | 2944 / 2944, 0 report | — | — |
| `game-logic` | exit 0, layer loaded, 0 VUID, 0 `[Error]` | exit 0, layer loaded, 0 VUID | exit 0, layer loaded, 0 VUID, 0 `[Fatal]` |
| Other demo | `light-and-shadow-debug`: exit 0, layer loaded, 0 VUID, 0 `[Error]` | — | — |

- Linux testbed binary: 0 `typeinfo for` symbol defined (`nm -C --defined-only`).
- macOS `game-logic` checks (the trait accessors): F → flashlight colour `[1.0,0.775,0.3996]`; after the batteries
  `[1.0,1.0,0.666]`, `intensityCandela` 3902.2; 0 battery left. Footprint 1416 MB (peak 1610 MB).
- macOS sanitized TUs carry `-fno-rtti -fsanitize=address,undefined -fno-sanitize-recover=all -fno-sanitize=vptr`;
  `gtest-all.cc` (compiled with RTTI) carries `-fno-sanitize=vptr` too.
- Windows: the googletest TUs carry no `/GR` flag (MSVC's default); 6 skips = the same `GTEST_SKIP`s as the earlier
  run (2 file-permission tests, 3 live HTTPS tests, one thread test).
- macOS and Windows: one `[Error]` "There is no audio input device on the system!" — caused by the wave-writer mode
  used to keep the sound off the speakers, not by the change.
- No capture was taken on any machine; every captures folder is unchanged.

## Observations

- **The flip broke the sanitized base suite on Linux before `-fno-sanitize=vptr`**: UBSan's vptr check, compiled into
  googletest (which keeps RTTI), read the vtables of objects an RTTI-free TU built and aborted test discovery with
  "member call on address … which does not point to an object of type 'TestFactoryBase' … invalid vptr". A false
  positive for any binary that mixes RTTI and RTTI-free TUs: base `docs/error-handling.md` § RTTI.
- An existing tree keeps `OFF` in its cache: every tree configured before `32536b9` needs `-U EMERAUDE_DISABLE_RTTI`
  (base `docs/integration.md` § Options).
- MSVC accepted the whole cascade under `/GR-` with no C4541: no RTTI use is left on the Windows-only paths either.

## References

- emeraude-base `32536b9` (the flip), `CHANGELOG.md` § Unreleased; engine `docs/cpp-conventions.md` § No Run-Time
  Type Information.
- Earlier run: `2026-12-15-multi-rtti-free-cascade-validation` (the code without RTTI, before the flip).
