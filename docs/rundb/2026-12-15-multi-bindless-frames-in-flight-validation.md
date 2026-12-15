---
id: 2026-12-15-multi-bindless-frames-in-flight-validation
title: Consolidation lot B2 (bindless slots rewritten under frames in flight) validated on macOS and Windows
date: 2026-12-15
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.2.1"
    driver: "MoltenVK 1.4.2 (Vulkan 1.3.357)"
  - hardware: "Intel Core i7-13850HX (20 cores, 28 threads), 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 (26H2), MSVC 19.44.35230"
    driver: "NVIDIA 32.0.15.9658"
build: Release
heads:
  projet-alpha: main@2ca52523
  emeraude-engine: develop@a01c4b9f
  emeraude-base: develop@e2597dc
idle: true
supersedes: []
tags: [bindless, vulkan, frames-in-flight, animated-texture, peers, macos, windows]
---

# Consolidation lot B2 (bindless slots rewritten under frames in flight) validated on macOS and Windows

## Goal
Compile engine `a01c4b9f` (lot B2: graphics doc 06-6 § Slots rewritten while frames are in flight) where Linux never
compiles it (the macOS and Windows branches of `Overlay/Surface.cpp`, `Vulkan/Image.{hpp,cpp}`), and run the three demos
the lot concerns with the validation layer loaded.

## Setup
- Builds: macOS Release in two trees (one still configured with RTTI on, one fresh with the default RTTI off) plus
  `clang -fsyntax-only -Wdocumentation -Werror` on the 8 touched TUs in both; Windows Release and Debug, MSVC `/W4 /WX`,
  RTTI off (the default).
- Runtime, Release, one instance at a time: `--load-demo <id> --window-less --disable-settings-autosave
  --enable-log=<scratch> --enable-remote-console=7780 --enable-mcp=17779 --set-vk-layers=VK_LAYER_KHRONOS_validation`,
  `VK_LOADER_DEBUG=layer`, the sound sent to OpenAL's wave writer; about 25 s after the load, then `Core.shutdown()`.
  On macOS the runtime binary is the RTTI-on tree's.
- Demos: `doom-loader`, `liminal`, `water-world`, no options.

## Results
| Check | macOS (Apple M6) | Windows (RTX 3500 Ada) |
|---|---|---|
| Release build | EXIT 0, 584/584, 0 error, 0 warning (both trees) | EXIT 0, 574/574, 0 error, 0 warning, C4661 0, D9025 0 |
| Debug build | — | EXIT 0, 707/707, 0 error, 0 warning |
| `-Wdocumentation -Werror`, 8 TUs | RC 0 in both trees | — |
| Validation layer loaded | "Insert instance layer "VK_LAYER_KHRONOS_validation"" | same line |
| Lanes | `LightingLane = Auto`, ScreenSpace only (no RT on MoltenVK) | "Lanes resident: ScreenSpace + RayTracing." |
| `doom-loader` | **not run**: "WAD file not found: "/usr/share/games/doom/doom.wad"", the scene is not created | loaded in 3.1 s, 0 VUID; "Map E1M1 materialized: 55 textures, 8 light levels."; 13 WAD animated textures created as `AnimatedTexture2DResource` with the ray-traced lane resident |
| `liminal` | active after 3 s, 0 VUID, exit 0 | loaded in 3.1 s, 0 VUID, exit 0 |
| `water-world` | active after 4 s, 0 VUID, exit 0 | loaded in 4.1 s, 0 VUID, exit 0 |
| `[Error]` | one per run: "There is no audio input device on the system!" (the wave-writer mode) | the same single line |
| Captures added | 0 | 0 |

- Windows: the WAD was copied from the Linux machine (sha256 `6fdf3618…ce2e7f` on both ends) to the path the demo
  hard-codes, on the scratch drive; without it the demo does not load (5 `[Error]`, from "WAD file not found").
- macOS, every run (also in the runs of the same morning, before B2): "The device descriptor budget (1212 descriptors,
  set by 'maxPerSetDescriptors') cannot host the desired bindless table (4928 descriptors). Reduced to 1D[32],
  2D[956], 3D[32], Cube[128], CubeArray[32]." No registration failure in `liminal` or `water-world`.

## Observations
- The per-frame animated slots ran with the ray-traced lane on Windows (the readers are the RT shaders): 0 VUID. As on
  Linux, the layer cannot see this class of hazard (the `UPDATE_AFTER_BIND` exemption): no regression proven, not
  the fix.
- The animated-texture path is NOT exercised on macOS (no WAD there).
- macOS: each animated 2D texture now takes `MaxFramesInFlight` (5) of the 956 2D slots MoltenVK leaves; a scene with
  many animated textures fills that table five times faster than before (graphics doc 06-6 § Slots rewritten while
  frames are in flight).
- Untested on AMD.

## References
- Engine commit `a01c4b9f` (develop); graphics doc 06-6 § Slots rewritten while frames are in flight;
  `docs/static-analysis-ledger.md` (the lot B2 row); `docs/caution-points.md` § *A descriptor set larger than
  maxPerSetDescriptors must be confirmed by vkGetDescriptorSetLayoutSupport*.
