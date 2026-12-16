---
id: 2026-12-15-multi-iwyu-debt-builds-validation
title: Consolidation lot C1 (the IWYU debt emptied) built on macOS and Windows
date: 2026-12-15
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 (Metal 4)"
    os: "macOS 27.2.1, Apple clang (Xcode/CLT 27.2), libc++, Ninja, arm64"
    driver: "n/a (build only)"
  - hardware: "Intel Core i7-13850HX (20 cores, 28 threads), 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11, MSVC 19.44.35230 and its STL (/W4 /WX)"
    driver: "n/a (build only)"
build: Release + Debug
heads:
  projet-alpha: main@e9f5c2ef
  emeraude-engine: develop@450b74e4
  emeraude-base: develop@e2597dc
idle: false
supersedes: []
tags: [iwyu, includes, cross-platform, msvc, libc++, peers]
---

# Consolidation lot C1 (the IWYU debt emptied) built on macOS and Windows

## Goal

Engine `450b74e4` removes includes from 41 files, several of them shared headers that other files reached transitively
(`ViewMatricesInterface.hpp`, `ResourceTrait.hpp`, `StoreTexture.hpp`, `Scenes/Toolkit.hpp`, `DeferredDestructor.hpp`,
the camera effects). Linux proved GCC and clang with libstdc++. The question: does any file rely on a transitive
include that libc++ or MSVC's STL does not provide, and do the files Linux never compiles (`.mm`, `.mac.cpp`,
`Window.windows.cpp`, the `IS_MACOS` / `_WIN32` branches) still build?

## Setup

Each peer fast-forwarded to the heads above and built, one after another, in its own scratch trees:
1. projet-alpha Release (the whole cascade);
2. projet-alpha Debug;
3. `EmeraudeTextureBake` in Release, built by name (`EXCLUDE_FROM_ALL`; `tools/texture-bake/MaterialBake.cpp` changed).

No reconfigure was needed (no source added or removed); no runtime run (the lot changes includes only).
Errors and warnings were counted with a grep on each build's log.

## Results

| Machine | Build | Steps | Exit | Errors | Warnings |
|---|---|---|---|---|---|
| Apple M6 | Release (incremental: 397 C++ and 10 `.mm` recompiled) | 404/404 | 0 | 0 | 0 |
| Apple M6 | Debug (full rebuild: 923 C++, 25 `.mm`, 3 `.mac.cpp`) | 956/956 | 0 | 0 | 0 |
| Apple M6 | `EmeraudeTextureBake` Release | 3/3 | 0 | 0 | 0 |
| RTX 3500 Ada | Release (397 TUs) | 400/400 | 0 | 0 | 0 |
| RTX 3500 Ada | Debug (397 TUs) | 400/400 | 0 | 0 | 0 |
| RTX 3500 Ada | `EmeraudeTextureBake` Release | 3/3 | 0 | 0 | 0 |

Trace lines (Windows): `[400/400] Linking CXX executable Release\projet-alpha.exe`,
`[400/400] Linking CXX executable Debug\projet-alpha.exe`, `[3/3] Linking CXX executable Release\EmeraudeTextureBake.exe`.

## Observations

- `src/Window.windows.cpp`, which include-what-you-use cannot analyse on Linux (the lot's residue), compiled clean in
  both Windows configurations.
- The macOS Debug tree was rebuilt in full because its cache was first reconfigured onto the default RTTI setting, so
  every `.mm` and `.mac.cpp` file was compiled against the lot's headers under libc++.
- Every tree ran the default configuration (`EMERAUDE_DISABLE_RTTI` on).

## References

- Ledger: `docs/static-analysis-ledger.md`, row "Consolidation lot C1" and § include-what-you-use.
- Campaign: `docs/todo/consolidation-campaign-2026-12.md`, lot C, entry 1.
