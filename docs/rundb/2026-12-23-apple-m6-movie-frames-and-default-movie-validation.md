---
id: 2026-12-23-apple-m6-movie-frames-and-default-movie-validation
title: The frames of a movie leased while they are compared and the default movie, on macOS - the default movie is drawn, no movie refused
date: 2026-12-23
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.2.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b02020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release, and Debug where said
heads:
  projet-alpha: main@1c5ea7b0
  emeraude-engine: develop@b228d57c
  emeraude-base: develop@02a97008
idle: unknown (not stated by the report)
supersedes: []
tags: [loading, textures, memory, fallback, peer]
---

# The frames of a movie leased while they are compared and the default movie, on macOS

## Goal

Two changes proven on Linux (`2026-12-23-rtx-3070-ti-movie-frames-leased-at-their-check.md`): do they hold on macOS? Run by the
macOS peer session, recorded from its report.

## Setup

- The testbed, `--window-less --disable-cef`, one instance at a time, the validation layer proven loaded at the nine launches:
  `Insert instance layer "VK_LAYER_KHRONOS_validation" (…/libVkLayer_khronos_validation.dylib)`.
- The broken movie: `game-logic` on a scratch data folder whose `fire001` asks for 61 frames of 60 (10275 resources registered, as
  with the normal data).
- The scene changes: `default` / `node-relation` in turn, seven changes, 5 s apart, three launches, Release.
- The pictures come from `screenshot()` and were looked at.

## Results

**Builds**: Release and Debug, 0 error, 0 warning; `-Wdocumentation -Werror` on `MovieResource.cpp` and `AnimatedTexture2D.cpp` with
both sets of options, 4 of 4.

**Every launch**: exit 0, 0 `VUID-`, no crash report.

**The broken movie**

| Launch | In place of the fire | The rest of the scene |
|---|---|---|
| Release, picture at 8 s | a square, very overexposed: mean 254.8, minimum 238, 6 % of its pixels under 255 | normal |
| Debug, picture at 8 s | a plain red surface | not conclusive: no ground, a statue with a blue material (read by the peer as a scene still loading) |
| Debug again, picture at 40 s | a plain green square | normal |

The same four `[Error]` lines at the three launches, the first one `The frame #61 image 'Sprites/fire001_061' of movie 'fire001' does not
exist !`; none from `TextureCompressorService`, `MipChain` or `AnimatedTexture2DResource`.

**The healthy movies**, Release, normal data, one picture at 10 s each: `water-world` (water, foam, islands, sky), `doom-loader` (the level),
`sprite` (the two dancers, the row of flames): all drawn, `Unable to load the movie` 0 / 0 / 0.

**The scene changes**: 21 loads, `Unable to load the movie` 0 / 0 / 0.

Everywhere else the only `[Error]` is the missing audio input device.

**The tools**: clang-tidy 0 on the changed lines (1 TU), cppcheck 0 (1 TU); include-what-you-use asks for `<string_view>` in
`MovieResource.hpp`, not on Linux (`docs/static-analysis-ledger.md`).

## Observations

- The race itself was NOT provoked: no debugger (the developer mode of that machine is off), no ThreadSanitizer. The scene changes are a
  regression check; the code of before passed the same ones on Linux.
- Not run: the other refusals of `checkFrames()`, a real window, CEF, the healthy movies in Debug, the healthy fire of `game-logic` for
  comparison. One picture per demo shows that the sprites are drawn, not that their animation advances.

## References

- `docs/caution-points.md` § *an animated texture missing at random after a scene change*,
  `docs/subsystems/resources/03-resources-specific-rules.md`.
