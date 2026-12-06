---
id: 2026-12-05-apple-m6-srgb-swap-chain-fix
title: The sRGB swap-chain fix on macOS — the setting off and on give the same frame on MoltenVK
date: 2026-12-05
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 (Metal 4)"
    os: "macOS 27.2.1"
    driver: "MoltenVK 1.4.2 (AGX com.apple.AGXG18G 362.5.1)"
build: Release
heads:
  projet-alpha: main@85dc40c7
  emeraude-engine: develop@beb74be2
  emeraude-base: develop@5bd2815
idle: true
supersedes: []
tags: [srgb, swap-chain, tone-mapping, overlay, gizmos, ab, macos, moltenvk]
---

# The sRGB swap-chain fix on macOS

## Goal

Repeat on macOS (MoltenVK) the A/B of run `2026-12-05-rtx-3070-ti-srgb-swap-chain-fix.md`: with the fix, every writer
of the swap chain decodes its display codes by the inverse sRGB curve on an `_SRGB` target, so
`Core/Video/EnableSRGB` off and on must give the same image. Recorded from the peer session's report.

## Setup

- Release, arm64, Ninja, the whole cascade built 0 error, 0 warning. `clang -fsyntax-only -Wdocumentation -Werror`
  (the compile commands replayed) on the eleven touched TUs: every one 0 warning.
- The same protocol as the Linux run: two settings copies differing by `Core/Video/EnableSRGB` only, four launches
  alternated u1, s1, u2, s2, `--window-less`, `--load-demo light-and-shadow-debug`, the validation layer loaded;
  three scene captures, two with the compass, two with the menu raised, `Core.shutdown()`. The same statistics
  (Rec. 709 luma mean, closest pairs, masks of the pixels the compass and the menu change, > 8 codes).
- The wave audio driver from s1 on (u1 played its sound on the speakers).

## Results

Every launch: exit 0; "Graphics capable physical device selected: Apple M6 (Performance mode)", "Driver version :
MoltenVK 1.4.2"; `Insert instance layer "VK_LAYER_KHRONOS_validation"`; 0 `ID:VUID-`. `[Error]`: none in u1, one in
s1, u2, s2 ("There is no audio input device on the system!", the wave driver's mode). The settings dump: `EnableSRGB =
Off` in u1, u2, `On` in s1, s2.

### Mean luma (/255)

| Launch | scene1 | scene2 | scene3 | compass1 | compass2 | menu1 | menu2 |
|---|---|---|---|---|---|---|---|
| u1 | 83.107 | 83.103 | 83.103 | 83.627 | 83.617 | 71.809 | 71.806 |
| s1 | 83.099 | 83.099 | 83.100 | 83.619 | 83.619 | 71.907 | 71.910 |
| u2 | 83.107 | 83.107 | 83.106 | 83.617 | 83.622 | 71.806 | 71.809 |
| s2 | 83.101 | 83.101 | 83.102 | 83.616 | 83.616 | 71.911 | 71.908 |

### The scene (closest pair: mean / max absolute difference over RGB, channels more than one code apart)

| Comparison | Result |
|---|---|
| Within one launch (u1, s1, u2, s2) | 0.0815 / 68 / 1.76 % · 0.0074 / 29 / 0.16 % · 0.0058 / 27 / 0.13 % · 0.0055 / 22 / 0.12 % |
| Same setting across launches (u1-u2, s1-s2) | 0.0745 / 28 / 1.68 % · 0.0887 / 21 / 2.02 % |
| UNORM against `_SRGB` (u1-s1, u2-s2, u1-s2, u2-s1) | 0.1466 / 46 / 1.69 % · 0.1717 / 25 / 2.32 % · 0.0809 / 29 / 0.13 % · 0.1666 / 23 / 2.13 % |

### The overlays (on the pixels each one changes)

| Layer | Pixels | UNORM against `_SRGB` (u1-s1 · u2-s2) | Floor (u1-u2 · s1-s2) |
|---|---|---|---|
| Compass | 0.34 % | 0.045 / 40 · 0.009 / 9 | 0.041 / 23 · 0.062 / 58 |
| Menu | 25.85 % | 0.361 / 37 / 3.11 % · 0.360 / 38 / 3.08 % | 0.0075 · 0.0091 |

The menu's opaque panel is bit-identical (mean 0, max 0). The 7831 pixels more than one code apart sit on the panel's
translucent right edge and shadow over the bright floor, and on the translucent "VIEWPORT" label over the brick wall
(the `_SRGB` label is bluer: (138, 87, 70) against (139, 94, 95)). By the menu pixel's luma: below 40 the mean
difference is 0.003, between 80 and 120 it is 6.4.

## Observations

- **The setting no longer changes the image on MoltenVK**: the scene's `_SRGB` mean is 0.005 / 255 below the UNORM
  one, and u1-s2 (0.081) sits on the same-setting floor (0.07-0.09): what separates the other pairs is the phase of
  the temporal cycle, not an encoding offset.
- **What remains is the blending**, as on Linux: translucent overlay pixels over a bright scene, the opaque ones equal.
- ⚠️ **Window-less never queries a surface**: the headless swap chain takes `B8G8R8A8_SRGB` / `_UNORM` from the setting
  directly (`SwapChain::createBaseSwapChain()`), so `chooseSurfaceFormat()` and its fallback were not reached, here
  as in the Linux run. That the `s` launches ran on `_SRGB` is proven by that code path and the `On` line, not by a
  format trace (the headless trace names no format). Whether MoltenVK's surface offers `B8G8R8A8_SRGB` is not tested.

## References

- Run `2026-12-05-rtx-3070-ti-srgb-swap-chain-fix.md` (the same A/B on Linux).
- Engine `docs/subsystems/vulkan/02-vulkan-specific-rules.md` § Swap-Chain Format Configuration.
