---
id: 2026-12-05-rtx-3500-ada-srgb-swap-chain-fix
title: The sRGB swap-chain fix on Windows — the setting off and on give the same frame
date: 2026-12-05
kind: validation
machines:
  - hardware: "Lenovo laptop, Intel Core i7-13850HX (20 cores, 28 threads), 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 (26H2)"
    driver: "Nvidia 32.0.15.9658"
build: Release
heads:
  projet-alpha: main@85dc40c7
  emeraude-engine: develop@beb74be2
  emeraude-base: develop@5bd2815
idle: true
supersedes: []
tags: [srgb, swap-chain, tone-mapping, overlay, gizmos, ab, windows]
---

# The sRGB swap-chain fix on Windows

## Goal

Repeat on Windows the A/B of run `2026-12-05-rtx-3070-ti-srgb-swap-chain-fix.md`: with the fix, every writer of the
swap chain decodes its display codes by the inverse sRGB curve on an `_SRGB` target, so `Core/Video/EnableSRGB` off
and on must give the same image. Recorded from the peer session's report.

## Setup

- MSVC 14.44, Ninja, fresh trees built from detached worktrees of the heads above: Release and Debug, 932 / 932
  steps, 0 error, 0 warning at `/W4 /WX`.
- The same protocol as the Linux run: two settings copies differing by `Core/Video/EnableSRGB` only (checked key by
  key: one difference out of 284), four launches alternated u1, s1, u2, s2, `--window-less`, `--load-demo
  light-and-shadow-debug`, the validation layer loaded; three scene captures, two with the compass, two with the menu
  raised, `Core.shutdown()`. The same statistics.

## Results

Every launch: exit 0, the scene loaded in 4.3 to 4.4 s; "Graphics capable physical device selected: NVIDIA RTX 3500
Ada Generation Laptop GPU (Performance mode)", loader instance version 1.4.363; `Insert instance layer
"VK_LAYER_KHRONOS_validation"`; 0 `VUID-` and 0 `[Error]` in stdout, stderr and the journal. The settings dump:
`EnableSRGB = Off` in u1, u2, `On` in s1, s2; every launch "Headless swap-chain (window-less run): 3 engine-owned
images of 1280x720."

### Mean luma (/255)

| Launch | scene1 | scene2 | scene3 | compass1 | compass2 | menu1 | menu2 |
|---|---|---|---|---|---|---|---|
| u1 | 82.126 | 82.121 | 82.117 | 82.636 | 82.624 | 70.860 | 70.857 |
| s1 | 82.173 | 82.170 | 82.170 | 82.683 | 82.682 | 70.994 | 71.002 |
| u2 | 82.120 | 82.120 | 82.125 | 82.624 | 82.628 | 70.856 | 70.861 |
| s2 | 82.167 | 82.170 | 82.166 | 82.677 | 82.677 | 70.995 | 70.994 |

### The scene (closest pair: mean / max absolute difference over RGB, channels more than one code apart)

| Comparison | Result |
|---|---|
| Within one launch (u1, s1, u2, s2) | 0.088 / 42 / 1.99 % · 0.090 / 64 / 1.88 % · 0.079 / 29 / 1.76 % · 0.087 / 40 / 1.89 % |
| Same setting across launches (u1-u2, s1-s2) | 0.007 / 15 / 0.16 % · 0.006 / 36 / 0.11 % |
| UNORM against `_SRGB` (u1-s1, u2-s2, u1-s2, u2-s1) | 0.071 / 59 / 0.15 % · 0.150 / 28 / 2.14 % · 0.134 / 72 / 1.68 % · 0.080 / 29 / 0.33 % |

### The overlays (on the pixels each one changes)

| Layer | Pixels | UNORM against `_SRGB` (u1-s1 · u2-s2) | Floor (u1-u2 · s1-s2) |
|---|---|---|---|
| Compass | 0.383 % | 0.373 / 44 / 7.9 % · 0.689 / 51 / 9.9 % | 0.226 / 48 / 5.6 % · 0.823 / 50 / 10.5 % |
| Menu | 25.868 % | 0.355 / 36 / 3.14 % · 0.358 / 42 / 3.15 % | 0.010 / 33 / 0.20 % · 0.015 / 40 / 0.23 % |

The menu by region (menu1): the opaque panel (x 0-319) bit-identical in both pairs; the panel's soft right edge and
drop shadow (x 320-351) 3.58 / 33 / 38.4 % against a floor of 0.08, luma 69.47 (UNORM) against 73.15 (`_SRGB`, the
shadow lighter); the translucent "VIEWPORT" placeholder text 0.49 against 0.03; the rest of the viewport 0.15-0.18
against 0.08-0.10. 85 % of the pixels more than one code apart lie outside the > 8 mask (faint translucent pixels).

## Observations

- **The setting no longer changes the image**: `_SRGB` − UNORM = +0.05 / 255 on the scene, the same offset as on
  Linux (82.11 against 82.16), and the per-pixel difference is of the order of the within-launch floor.
- **What remains is the blending**: the drop shadow holds most of it (dark over light, blended on linear values, comes
  out lighter); the opaque panel is equal. The difference appears only between UNORM and `_SRGB`, never between two
  launches of one setting.
- The compass's own floor is high here (two captures of ONE launch differ by 1.07 to 1.81 on its pixels): UNORM
  against `_SRGB` stays inside it.
- ⚠️ Window-less, as on Linux and macOS: the headless swap chain takes its format from the setting
  (`SwapChain::createBaseSwapChain()`); the surface path ("The swap-chain will use … surface format") was not reached.

## References

- Runs `2026-12-05-rtx-3070-ti-srgb-swap-chain-fix.md` (Linux) and `2026-12-05-apple-m6-srgb-swap-chain-fix.md`
  (macOS).
- Engine `docs/subsystems/vulkan/02-vulkan-specific-rules.md` § Swap-Chain Format Configuration.
