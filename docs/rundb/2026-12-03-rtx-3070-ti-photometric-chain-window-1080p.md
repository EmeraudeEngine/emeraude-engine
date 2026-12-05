---
id: 2026-12-03-rtx-3070-ti-photometric-chain-window-1080p
title: The photometric chain on a 1920 × 1080 window — the seven scenes again, the sRGB swap chain, and what moves the meter
date: 2026-12-03
kind: measurement
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (GA102)"
    os: "Debian 13, Linux 7.2.9, Wayland session, screen content scale 1.5"
    driver: "NVIDIA 620.70.10"
build: Release
heads:
  emeraude-engine: develop@fc80daa0
  emeraude-base: develop@5bd2815
idle: true
supersedes: []
tags: [photometry, exposure, auto-exposure, dead-band, tone-mapping, srgb, swap-chain, window, wayland]
---

# The photometric chain on a 1920 × 1080 window

## Goal

The window-less run `2026-12-03-rtx-3070-ti-photometric-chain.md` measured the chain on the headless swap chain
(1280 × 720). Does a real surface at 1920 × 1080 change any of it: the pre-exposure, the overflow census, the image at
a given exposure, the meter, the `_SRGB` double encoding? And when a figure moves, is it the resolution, the surface or
the frame rate?

## Setup

- The same binary, settings copies and scenes as the window-less run (same heads; the working tree held documentation
  changes only), launched the same way WITHOUT `--window-less`. The copies differ from the window-less ones by
  `Core/Video/Window/Width = 1280` and `Height = 720` only: on a screen scaled 1.5 that is a 1920 × 1080 framebuffer
  (every screenshot 1920 × 1080; a first trial at 960 × 540 gave 1440 × 810). The `_SRGB` copy also sets
  `Core/Video/EnableSRGB = true`.
- GLFW on Wayland (`VK_KHR_wayland_surface`), surface format `VK_FORMAT_B8G8R8A8_UNORM` (`_SRGB` for the A/B), present
  modes MAILBOX / FIFO offered, MAILBOX selected (vsync on, triple buffering): the frame rate is not capped by the
  screen. The validation layer LOADED in every run (`Insert instance layer "VK_LAYER_KHRONOS_validation"`), 0 `VUID-`,
  exit code 0, no `Recording started` line, the one `[Error]` of every run being the absent audio input device.
- The same console sequence per scene (the window-less run's Setup, steps 1-6). Image statistics on copies of the
  PNGs, same definitions.
- The control (what moved the meter): sky-lab `time-of-day=12`, a static scene, launched again twice window-less
  uncapped, twice window-less with `Core/Video/FrameRateLimit = 390` in a third copy (the window's rate), twice on the
  window.

## Results

### Per scene, window-less → window

| Scene | Mode | E_pre | Metered (nits) | Meter moved | Image mean (start) | White % | Peak (nits) | Overflow frames (window) | FPS |
|---|---|---|---|---|---|---|---|---|---|
| sponza | auto | 1.953e-3 → 9.766e-4 | 37.16 → 54.49 | +0.55 EV | 132.0 → 115.6 | 2.43 → 1.84 | 59 620 → 64 260 | 0 / 85 | 50 → 29 |
| forest | auto | 3.052e-5 → 3.052e-5 | 2 033 → 2 215 | +0.12 EV | 125.9 → 119.8 | 0 → 0 | 1.454e6 → 1.712e6 | 0 / 88 | 42 → 30 |
| water-world | auto | 1.221e-4 → 1.221e-4 | 1 528 → 1 640 | +0.10 EV | 124.1 → 119.9 | 0 → 0 | 25 500 → 30 080 | 0 / 391 | 202 → 131 |
| sky-lab 12:00 | auto | 6.104e-5 → 6.104e-5 | 2 322 → 3 076 | +0.41 EV | 165.8 → 149.4 | 0 → 0 | 15 580 → 15 580 | 0 / 1 173 | 638 → 391 |
| sky-lab 22:00 | auto | 1.5625e-2 → 1.5625e-2 | 2.379e-4 → 4.585e-4 | +0.95 EV (both at the ISO ceiling) | 0.7 → 0.7 | 0 → 0 | 0.0289 → 0.0289 | 0 / 1 183 | 665 → 393 |
| light-and-shadow-debug | **manual** | 2.604e-5 → 2.604e-5 | 1 277 → 1 297 (auto switched on) | +0.02 EV | 82.1 → 81.8 | 0 → 0 | 54 070 → 54 750 | 0 / 184 | 90 → 62 |
| global-illumination | auto | 9.766e-4 → 1.953e-3 | 109.9 → 104.8 | −0.07 EV | 121.2 → 124.1 | 0 → 0 | 168 → 168 | 0 / 332 | 192 → 116 |

On the window, every traced GI / reflection trace and the probe irradiance also had 0 overflow frame. Pinning the
metered triad: mean absolute pixel difference 0.72 (sponza), 3.15 (forest), 6.39 (sea), 0.04 (noon sky), 0.00 (night),
0.18 (GI bench) — the window-less figures were 0.84, 3.74, 6.09, 0.02, 0.00, 0.23.

### The sRGB swap chain on the window (light-and-shadow-debug, same triad)

| Swap chain | Image mean |
|---|---|
| `B8G8R8A8_UNORM` (default) | 81.8 |
| `B8G8R8A8_SRGB` (`Core/Video/EnableSRGB = true`) | 133.5 |

100 % of the pixels change; the sRGB encoding (IEC 61966-2-1) of the UNORM image predicts the `_SRGB` image within
0.52 / 255 mean absolute difference (50.4 against the UNORM image itself) — window-less: 0.51 and 50.4.

### What moved the meter (sky-lab 12:00, metered nits per launch)

| Run | FPS | Metered (nits) |
|---|---|---|
| Window-less, 1280 × 720, uncapped | 638 · 653 · 651 | 2 321.6 · 2 163.9 · 2 163.9 |
| Window-less, 1280 × 720, capped at 390 FPS (`Core/Video/FrameRateLimit`) | 390 · 390 | 2 981.0 · 2 981.0 |
| A window, 1920 × 1080, uncapped | 391 · 390 · 383 | 3 075.6 · 3 051.6 · 3 051.6 |

The first of each three is the scene's series run (the screenshots before it differ), the others the control.

## Observations

- **On a real surface the chain is the same.** The manual scene, whose exposure does not depend on the meter, gives
  the same image (82.1 → 81.8 / 255); no scene overflows; the scene peaks and E_pre agree (E_pre moves one power of
  two where the meter moved: sponza, the GI bench).
- **The `_SRGB` double encoding holds on a Wayland window** (item `srgb-swap-chain-encodes-the-tone-curve-twice`).
- **The auto scenes meter differently, and the cause is the frame rate.** The meter freezes on values reproducible to
  the digit per configuration; capping the window-less run at the window's 390 FPS moves the noon sky's meter from
  2 164 to 2 981 nits (+0.46 EV), within 2.4 % of the window's 3 052. The half float's dead band (item
  `auto-exposure-fp16-dead-band`), not the resolution nor the surface. The night moves too but stays on the metering's
  floor, its exposure at the ISO ceiling either way: the image does not change.
- The FPS column is with the validation layer: 29 FPS on the atrium at 1080p (50 window-less).
- Not measured: X11, full screen, a FIFO (vsync-capped) present mode, any other GPU or OS.

## References

- Run `2026-12-03-rtx-3070-ti-photometric-chain.md` (the window-less run, same heads).
- Plan `docs/schemas/photometric-chain.html` (its `WINDOWED` data are these figures; view "Manual or auto").
- Items `auto-exposure-fp16-dead-band`, `srgb-swap-chain-encodes-the-tone-curve-twice`.
