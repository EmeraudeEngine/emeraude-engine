---
id: 2026-12-23-rtx-3500-ada-movie-frames-and-default-movie-validation
title: The frames of a movie leased while they are compared and the default movie, on Windows - both hold; a crash found at the shutdown of a capture
date: 2026-12-23
kind: validation
machines:
  - hardware: "Lenovo laptop, i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB (+ Intel UHD, not selected)"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (597.34), driver version 597.34, Vulkan 1.4.329."
build: Release, and Debug where said
heads:
  projet-alpha: main@1c5ea7b0
  emeraude-engine: develop@b228d57c
  emeraude-base: develop@02a97008
idle: true for two of the three crashes, false for the first one (the gate beside it); not stated for the other launches
supersedes: []
tags: [loading, textures, memory, fallback, capture, shutdown, crash, peer]
---

# The frames of a movie leased while they are compared and the default movie, on Windows

## Goal

Two changes proven on Linux (`2026-12-23-rtx-3070-ti-movie-frames-leased-at-their-check.md`): do they hold on Windows? Run by the
Windows peer session, recorded from its report.

## Setup

- The testbed, `--window-less --disable-cef`, one instance at a time. The validation layer was loaded
  (`Insert instance layer "VK_LAYER_KHRONOS_validation"`) on every launch but three of the scene changes, which were run again with it.
- The broken movie: `game-logic` on a scratch data folder (junctions to the stores) whose `fire001` asks for 61 frames of 60.
- The scene changes: `default` / `node-relation` in turn, seven changes, Release, three launches without the layer and three with it.
- The pictures come from `screenshot()` and were looked at.

## Results

**Builds**: Release and Debug, 0 error, 0 warning. **The tools**: clang-tidy 0 on the changed lines (1 TU), cppcheck 0 (1 TU).

| Scene | Exit | `VUID-` | What is drawn |
|---|---|---|---|
| the broken movie, Release | 0 | 0 | a white, very bright square in place of the fire, the noise only just visible; the rest normal |
| the broken movie, Debug | 0 | 0 | a red square, the statue behind it visible through it; the rest normal |
| `water-world`, the cache already filled | 0 | 0 | the water, the sky, the palms |
| `sprite` | 0 | 0 | the fires, the two dancers |
| the scene changes, 6 launches | 0 | 0 with the layer | `Unable to load the movie`: 0 |

The broken movie gives the same four `[Error]` lines in both builds, the first one `The frame #61 image 'Sprites/fire001_061' of movie
'fire001' does not exist !`; none from `TextureCompressorService`, `MipChain` or `AnimatedTexture2DResource`.

**The crash**: `water-world` on an EMPTY cache folder, Release, the layer on, 3 launches of 4: `screenshot()` answers after 5 s `The capture did
not complete in time: its files are still being written.`, `Core.shutdown()` follows within a second, exit 0xC0000005. In order:

- `[VMA] Assertion failed: m_pMetadata->IsEmpty() && "Some allocations were not freed before destruction of this memory block!"`
- `VUID-vkDestroyDevice-device-05137`, one leaked `VkBuffer` (the only `VUID-` of the run);
- `[VMA] Assertion failed: allocator`.

The fourth launch gave the same answer and stopped with exit 0. In total 15 launches: 12 exit 0, 3 this crash.

## Observations

- The crash is not in what this lot changed: a capture still being written is not waited for at shutdown. The same failure was then provoked
  on Linux, with the backtrace: `docs/caution-points.md` § *a shutdown while a capture is being written crashed*.
- Not run: the level of `doom-loader` (no WAD on that machine), the Intel GPU, CEF, a window, the healthy movies and the scene changes in
  Debug, the race itself (the scene changes are a regression check only).

## References

- `docs/caution-points.md` § *an animated texture missing at random after a scene change*.
