---
id: 2026-12-07-rtx-3070-ti-photometric-chain-after-dead-band-fix
title: The photometric chain measured again after the dead band's fix — seven scenes window-less and on a 1920 × 1080 window
date: 2026-12-07
kind: measurement
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (GA102)"
    os: "Debian 13, Linux 7.2.9, Wayland session, screen content scale 1.5"
    driver: "NVIDIA 620.70.10"
build: Release
heads:
  projet-alpha: main@24977b16
  emeraude-engine: develop@49936db3
  emeraude-base: develop@5bd2815
idle: true
supersedes: [2026-12-03-rtx-3070-ti-photometric-chain, 2026-12-03-rtx-3070-ti-photometric-chain-window-1080p]
tags: [photometry, exposure, auto-exposure, tone-mapping, pre-exposure, overflow-census, window, wayland]
---

# The photometric chain measured again after the dead band's fix

## Goal

The two runs of 2026-12-03 measured the auto scenes with the half-float adaptation history: their metered figures were
the freezing points of its dead band, which depended on the frame rate (fixed in 49936db3, run
`2026-12-06-rtx-3070-ti-auto-exposure-dead-band-fix.md`). Measure the same scenes again, the same way, with the fix:
the figures of the plan `docs/schemas/photometric-chain.html` (`MEASURED`, `WINDOWED`), and what the fix changed.
Supersedes the two runs for everything but their sRGB swap-chain A/B (not repeated here; that defect was fixed on
2026-12-05 and has its own runs).

## Setup

- The testbed's Release build at the heads above, rebuilt incrementally before the series (0 error, 0 warning) and
  gated (`gate.py commit` over the pushed commit: all OK). No build, no gate, no other instance during the series.
- The 2026-12-03 settings copies, unchanged: the window-less copy (a development file, `LightingLane = "Auto"`, the
  ray-traced lane selected), its window copy (`Core/Video/Window/Width = 1280`, `Height = 720`: 1920 × 1080 on the
  screen scaled 1.5, every window screenshot 1920 × 1080), and a window-less copy with `Core/Video/FrameRateLimit = 390`.
- The 2026-12-03 procedure, unchanged (the earlier run's Setup, steps 1-6): one process per scene, 12 s after
  "successfully loaded" the diagnostics and the camera's state, the overflow census read 3 s later, a screenshot, ±2 EV
  of compensation, then an auto scene's metered triad pinned (a manual scene: its auto exposure switched on for 6 s).
  Window-less (the headless swap chain, 1280 × 720) then on a window (GLFW on Wayland, `B8G8R8A8_UNORM`, MAILBOX).
  The wave audio driver, a 24 GB memory cap, the validation layer requested and proven loaded in every launch.
- The control: the noon sky (`sky-lab`, `time-of-day=12`) three times window-less uncapped, twice window-less capped
  at 390 FPS (the window's rate), three times on the window.
- 20 launches: exit 0, the layer inserted, 0 `VUID-`, no `Recording started`, one `[Error]` each (no audio input device
  in the wave driver's mode). The 100 screenshots were copied, then deleted from the captures folder (each one proven by
  its hash; the folder is back to its previous content).

## Results

### The camera, the metering and the exposure (window-less)

| Scene | Mode | Metered (nits) | The meter's choice | Its EV100 | Meter − authored | Image mean (start) | Pinned: mean abs. diff. | FPS |
|---|---|---|---|---|---|---|---|---|
| sponza | auto | 37.76 | ISO 10 013, 1/250 s | 8.24 | +6.64 EV | 131.8 | 0.88 | 46 |
| forest | auto | 2 037 | ISO 100, 1/255 s | 13.99 | −1.02 EV | 125.5 | 2.62 | 35 |
| water-world | auto | 2 046 | ISO 185, 1/250 s | 14.00 | +0.88 EV | 106.4 | 5.43 | 207 |
| sky-lab 12:00 | auto | 5 355 | ISO 100, 1/669 s | 15.39 | −2.42 EV | 117.0 | 0.05 | 648 |
| sky-lab 22:00 | auto | 2.379e-4 | ISO 12 800 (ceiling), 1/125 s | 5.97 | +7.0 EV (clamped) | 0.7 (71.08 % black) | 0.00 | 667 |
| light-and-shadow-debug | **manual** | 1 278 (auto switched on) | ISO 313, 1/125 s | 13.32 | +1.65 EV | 82.1 (auto on: 122.8) | — | 91 |
| global-illumination | auto | 133.0 | ISO 752, 1/125 s | 10.06 | +2.91 EV | 108.9 | 0.37 | 193 |

The metered value read 12 s and 15 s after the load agree within 1.2 % (the forest, its leaves moving), 0.3 % or
less elsewhere, to the digit on the noon sky: converged. Overflow: 0 frame with a NaN, an infinite or a ceiling texel in every census window and
every channel (the scene colour, the tone-map input, the traced GI and reflections, the probe irradiance), E_pre from
2.6e-5 to 1.6e-2; the brightest scene colour 1.69 million nits (the forest), 64 320 on the atrium. White: 2.43 % of the
atrium (3.11 % at +2 EV), 0 elsewhere.

### What the fix changed (window-less, same settings, scenes and procedure as 2026-12-03)

| Scene | FPS | Metered 2026-12-03 → now | Moved | Image mean 2026-12-03 → now |
|---|---|---|---|---|
| sky-lab 12:00 | ~640 | 2 322 → 5 355 | +1.21 EV | 165.8 → 117.0 |
| water-world | ~205 | 1 528 → 2 046 | +0.42 EV | 124.1 → 106.4 |
| global-illumination | ~192 | 109.9 → 133.0 | +0.28 EV | 121.2 → 108.9 |
| sponza | 46-50 | 37.16 → 37.76 | +0.02 EV | 132.0 → 131.8 |
| forest | 35-42 | 2 033 → 2 037 | +0.00 EV | 125.9 → 125.5 |
| sky-lab 22:00 | ~665 | 2.379e-4 → 2.379e-4 | 0 | 0.7 → 0.7 |
| light-and-shadow-debug (manual) | ~90 | — | — | 82.1 → 82.1 |

### On a 1920 × 1080 window (window-less → window)

| Scene | Metered (nits) | Moved | Image mean | Overflow frames (window) | FPS |
|---|---|---|---|---|---|
| sponza | 37.76 → 54.71 | +0.53 EV | 131.8 → 115.4 | 0 / 85 | 46 → 29 |
| forest | 2 037 → 2 229 | +0.13 EV | 125.5 → 119.7 | 0 / 91 | 35 → 32 |
| water-world | 2 046 → 1 946 | −0.07 EV | 106.4 → 109.8 | 0 / 387 | 207 → 129 |
| sky-lab 12:00 | 5 355 → 5 613 | +0.07 EV | 117.0 → 114.3 | 0 / 1 157 | 648 → 386 |
| sky-lab 22:00 | 2.379e-4 → 4.585e-4 | +0.95 EV (both at the ISO ceiling) | 0.7 → 0.7 | 0 / 1 184 | 667 → 394 |
| light-and-shadow-debug | 1 278 → 1 297 (auto switched on) | +0.02 EV | 82.1 → 81.8 | 0 / 184 | 91 → 62 |
| global-illumination | 133.0 → 125.0 | −0.09 EV | 108.9 → 113.1 | 0 / 335 | 193 → 104 |

### The control: the noon sky per launch

| Run | FPS | Metered (nits) |
|---|---|---|
| Window-less, 1280 × 720, uncapped | 648 · 645 · 645 | 5 355.2 · 5 355.2 · 5 355.2 |
| Window-less, 1280 × 720, capped at 390 FPS | 390 · 390 | 5 355.5 · 5 355.5 |
| A window, 1920 × 1080, uncapped | 386 · 386 · 385 | 5 612.5 · 5 612.5 · 5 612.5 |

On 2026-12-03 the same control read 2 321.6 / 2 163.9 / 2 163.9, 2 981.0 / 2 981.0 and 3 075.6 / 3 051.6 / 3 051.6.

## Observations

- **The dead band had over-exposed the scenes that ran fast.** The noon sky was metered 1.2 EV too dark (its image
  mean drops from 165.8 to 117.0 / 255 now that it is metered right), the sea 0.4 EV, the GI bench 0.3 EV: the scenes at
  190-650 FPS, where the band was widest. The atrium and the forest (under 50 FPS) and the manual bench did not move.
- **The frame rate no longer moves the meter**: the noon sky meters 5 355.2 uncapped and 5 355.5 capped at 390 FPS
  (0.006 %; the residue of float32 at high frame rate, see the Windows run of the same day).
- **The surface still moves it a little**: the window meters −0.09 to +0.13 EV from window-less on five scenes (the noon
  sky +0.07 EV, with the frame rate ruled out by the control). **The atrium moves +0.53 EV** (37.8 → 54.7 nits),
  although it runs under 50 FPS on both surfaces and was +0.55 EV on 2026-12-03 already: not the dead band. The
  resolution of the metering's extract (half the frame) or the atrium's high contrast (a sunlit floor among dark
  arcades) are candidates; not investigated.
- The night meters on the metering's floor either way; its exposure sits at the ceiling, the image does not change.
- The FPS column is with the validation layer.
- Not repeated: the `_SRGB` swap-chain A/B (runs of 2026-12-05 and 2026-12-06). Not measured: X11, full screen, FIFO,
  another GPU or OS (macOS and Windows checked the meter's frame-rate independence only, runs
  `2026-12-07-apple-m6-auto-exposure-dead-band-fix.md` and `2026-12-07-rtx-3500-ada-auto-exposure-dead-band-fix.md`).

## References

- Runs `2026-12-03-rtx-3070-ti-photometric-chain.md`, `2026-12-03-rtx-3070-ti-photometric-chain-window-1080p.md`
  (superseded, but for their sRGB A/B), `2026-12-06-rtx-3070-ti-auto-exposure-dead-band-fix.md` (the fix).
- Plan `docs/schemas/photometric-chain.html` (its `MEASURED` and `WINDOWED` data are these figures).
- `docs/caution-points.md` § *Fixed: the auto-exposure's EMA history was a half float — the meter froze in a frame-rate band*.
