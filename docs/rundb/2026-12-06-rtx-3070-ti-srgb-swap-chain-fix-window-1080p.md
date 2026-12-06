---
id: 2026-12-06-rtx-3070-ti-srgb-swap-chain-fix-window-1080p
title: The sRGB swap-chain fix on a real surface — a Wayland window takes B8G8R8A8_SRGB and gives the same frame
date: 2026-12-06
kind: ab
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (GA102)"
    os: "Debian 13, Linux 7.2.9, Wayland"
    driver: "NVIDIA 620.70.10"
build: Release
heads:
  projet-alpha: main@85dc40c7
  emeraude-engine: develop@4f535ba9
  emeraude-base: develop@5bd2815
idle: true
supersedes: []
tags: [srgb, swap-chain, tone-mapping, overlay, gizmos, ab, window, wayland]
---

# The sRGB swap-chain fix on a real surface

## Goal

The three runs of 2026-12-05 (`2026-12-05-rtx-3070-ti-srgb-swap-chain-fix.md`, `…-apple-m6-…`, `…-rtx-3500-ada-…`)
were window-less: the headless swap chain takes `B8G8R8A8_SRGB` / `_UNORM` from the setting directly, so
`SwapChain::chooseSurfaceFormat()` was never reached. This run repeats the A/B on a window: which format the surface
gives, and whether the image stays the same.

## Setup

- The Release binary of the heads above (the engine's code is that of `beb74be2`; `ninja: no work to do` before the
  run). A window of 1280 × 720 points on a screen scaled 1.5: a 1920 × 1080 framebuffer, Wayland, present mode
  `VK_PRESENT_MODE_MAILBOX_KHR`. The validation layer loaded in every run (`VK_LOADER_DEBUG=layer`), the wave audio
  driver, a 24 GB memory cap.
- Two settings copies of one development file, differing by `Core/Video/EnableSRGB` only (the window copies of run
  `2026-12-03-rtx-3070-ti-photometric-chain-window-1080p.md`; `Core/Video/ShowInformation` on, so the swap chain
  names its format).
- The protocol of the window-less run otherwise: four launches alternated u1, s1, u2, s2, `--load-demo
  light-and-shadow-debug`; 12 s after the load, three scene captures one second apart, the compass and two captures,
  the menu and two captures, `Core.shutdown()`. The same statistics (Rec. 709 luma mean, closest pairs, the pixels the
  compass and the menu change, > 8 codes).

## Results

Every launch: exit 0, the layer loaded, 0 `VUID-`, no `Recording started`, one `[Error]` (no audio input device in the
wave driver's mode), GPU line "GeForce RTX 3070 Ti". The format line:

- u1, u2 (`EnableSRGB = Off`): `[Info][VulkanSwapChain] The swap-chain will use UNORM surface format (VK_FORMAT_B8G8R8A8_UNORM).`
- s1, s2 (`EnableSRGB = On`): `[Info][VulkanSwapChain] The swap-chain will use SRGB surface format (VK_FORMAT_B8G8R8A8_SRGB).`

No fallback warning.

### Mean luma (/255)

| Launch | scene1 | scene2 | scene3 | compass1 | menu1 |
|---|---|---|---|---|---|
| u1 | 81.84 | 81.84 | 81.84 | 82.35 | 70.60 |
| s1 | 81.86 | 81.87 | 81.85 | 82.37 | 70.71 |
| u2 | 81.84 | 81.84 | 81.84 | 82.35 | 70.60 |
| s2 | 81.86 | 81.86 | 81.86 | 82.37 | 70.71 |

### The scene (closest pair: mean / max absolute difference over RGB, channels more than one code apart)

| Comparison | Result |
|---|---|
| Within one launch (u1, s1, u2, s2) | 0.080 / 146 / 1.68 % · 0.020 / 58 / 0.37 % · 0.086 / 99 / 1.83 % · 0.019 / 80 / 0.36 % |
| Same setting across launches (u1-u2, s1-s2) | 0.073 / 71 / 1.60 % · 0.087 / 54 / 1.87 % |
| UNORM against `_SRGB` (u1-s1, u2-s2, u1-s2, u2-s1) | 0.172 / 118 / 2.21 % · 0.132 / 70 / 1.33 % · 0.132 / 71 / 1.34 % · 0.134 / 85 / 1.33 % |

### The overlays (on the pixels each one changes)

| Layer | Pixels | UNORM against `_SRGB` (u1-s1 · u2-s2) | Floor: UNORM against UNORM (u1-u2) |
|---|---|---|---|
| Compass | 0.35-0.39 % | 2.11 / 135 / 13.3 % · 0.11 / 24 / 2.8 % | 1.87 / 131 / 13.2 % |
| Menu | 25.8 % | 0.348 / 111 / 3.04 % · 0.346 / 112 / 3.07 % | 0.010 / 152 / 0.10 % |

The menu by region (menu1, both pairs): the opaque panel (x 0-470) bit-identical, mean 0, max 0; the panel's soft
edge and drop shadow (x 470-540) 2.47 mean, max 32; the rest of the viewport 0.19 mean. On a side-by-side with the
difference ×8, the rest sits on the translucent "VIEWPORT" label and on the small animated figure, which moves between
launches (the UNORM-against-UNORM floor reaches 152 there).

## Observations

- **A real surface takes the asked format**: the Wayland surface of the NVIDIA driver offers `B8G8R8A8_SRGB` with
  `SRGB_NONLINEAR`; `chooseSurfaceFormat()` takes it without its fallback, and the writers' decode gives the same frame:
  81.84 against 81.86 / 255 (before the fix, the same window went from 81.8 to 133.5).
- UNORM against `_SRGB` per pixel (0.13-0.17) sits slightly above the same-setting floor across launches (0.07-0.09),
  as in the window-less run (0.07-0.13 against 0.08); no structure in the difference image but the overlays' translucent
  pixels and the animated figure.
- The compass's u1 captures differ from every other launch by as much against u2 as against s1 (its phase); u2-s2 is
  0.11.
- **What remains is the blending**, the same as window-less: the drop shadow and the faded label.
- Not measured: the fallback itself (no surface here lacks the format), X11, full screen, a window on macOS and Windows,
  the editor's gizmos.

## References

- Runs `2026-12-05-rtx-3070-ti-srgb-swap-chain-fix.md`, `2026-12-05-apple-m6-srgb-swap-chain-fix.md`,
  `2026-12-05-rtx-3500-ada-srgb-swap-chain-fix.md` (window-less) and
  `2026-12-03-rtx-3070-ti-photometric-chain-window-1080p.md` (the defect on the same window).
- Engine `docs/subsystems/vulkan/02-vulkan-specific-rules.md` § Swap-Chain Format Configuration.
