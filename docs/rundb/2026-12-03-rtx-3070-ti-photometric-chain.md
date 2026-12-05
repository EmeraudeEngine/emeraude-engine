---
id: 2026-12-03-rtx-3070-ti-photometric-chain
title: The photometric chain on seven scenes — pre-exposure, metering against the authored triad, overflow, clipping, and the sRGB swap chain
date: 2026-12-03
kind: measurement
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (GA102)"
    os: "Debian 13, Linux 7.2.9"
    driver: "NVIDIA 620.70.10"
build: Release
heads:
  emeraude-engine: develop@fc80daa0
  emeraude-base: develop@5bd2815
idle: true
supersedes: []
tags: [photometry, exposure, auto-exposure, tone-mapping, pre-exposure, overflow-census, srgb, swap-chain]
---

# The photometric chain on seven scenes

## Goal

The figures of the plan `docs/schemas/photometric-chain.html`: per scene, the pre-exposure the renderer latches, what
the metering measures and the exposure it chooses against the camera's authored triad, whether any scene-radiance
image overflows its half float, how much of the image clips to white or crushes to black (at the scene's exposure and
at ±2 EV), whether manual and auto exposure give the same image for the same exposure — and what the
`Core/Video/EnableSRGB` swap chain does to the image.

## Setup

- The testbed's Release build on the engine and base heads above (built after the engine head; the working tree held
  documentation changes only). Window-less, so the headless swap chain: 1280 × 720, `B8G8R8A8_UNORM`. OpenAL on its
  wave-file driver; a 24 GB memory cap on the process. The validation layer LOADED in every run (`VK_LOADER_DEBUG=layer`
  shows `Insert instance layer "VK_LAYER_KHRONOS_validation"`): 0 `VUID-` in every run, exit code 0 in every run. The
  frame rates below are WITH the layer.
- One settings file, a copy of one development file (NOT the engine's defaults: every effect's own parameters as that
  file holds them; `LightingLane = "Auto"`, the ray-traced lane selected). A second copy differs by
  `Core/Video/EnableSRGB = true` only.
- One process per scene, launched with `--load-demo <scene> [--demo-options <options>] --window-less
  --settings-filepath=<copy> --disable-settings-autosave --enable-log=<scratch> --enable-remote-console=<port>
  --set-vk-layers=VK_LAYER_KHRONOS_validation`.
- Driven through the remote console, 12 s after `The scene '<scene>' successfully loaded`:
  1. `Core.RendererService.getFrameDiagnostics()`; `Core.SceneManagerService.Camera.getActive()` and `getState()`;
  2. `Core.RendererService.setOverflowCensus(1)`, `getFrameDiagnostics()` 3 s later (the census window);
  3. `PostProcess.getStatus()`, `getStatus()` (the frame rate), a `screenshot()` ("start");
  4. `setExposureCompensation(+2)`, a screenshot 2 s later; `(-2)`, a screenshot; back to 0;
  5. an AUTO scene: a screenshot ("auto"), then the metered triad pinned with `Camera.setExposure(entity, component,
     N, t, S)` (which turns auto exposure off), a screenshot ("manual"); a MANUAL scene: a screenshot ("manual"),
     `setAutoExposure(1)`, 6 s, the diagnostics, a screenshot ("auto");
  6. `Core.shutdown()`.
- Exposures are recomputed from the triads and the metered luminance with the code's formulas (EV100 =
  log2(N²/t · 100/S), exposure = 1 / (1.2 · 2^EV100), auto = 0.104 / L inside the sensor's range). Image statistics on
  copies of the PNGs: the mean Rec. 709 luma (0-255); white = a channel at 255; black = every channel ≤ 1.
- Scenes: `sponza`, `forest`, `water-world`, `sky-lab` with `--demo-options time-of-day=12` and `time-of-day=22`,
  `light-and-shadow-debug`, `global-illumination`.

## Results

### The camera, the metering and the exposure

| Scene | Mode | Authored triad | EV100 | E_pre | Metered (nits) | The meter's choice | Its EV100 | Meter − authored | FPS |
|---|---|---|---|---|---|---|---|---|---|
| sponza | auto | f/11, 1/250 s, ISO 100 | 14.88 | 1.953e-3 | 37.16 | ISO 10 176, 1/250 s | 8.22 | +6.66 EV | 50 |
| forest | auto | f/8, 1/125 s, ISO 100 | 12.97 | 3.052e-5 | 2 033 | ISO 100, 1/254 s | 13.99 | −1.02 EV | 42 |
| water-world | auto | f/11, 1/250 s, ISO 100 | 14.88 | 1.221e-4 | 1 528 | ISO 247, 1/250 s | 13.58 | +1.30 EV | 202 |
| sky-lab 12:00 | auto | f/8, 1/125 s, ISO 100 | 12.97 | 6.104e-5 | 2 322 | ISO 100, 1/290 s | 14.18 | −1.21 EV | 638 |
| sky-lab 22:00 | auto | f/8, 1/125 s, ISO 100 | 12.97 | 1.5625e-2 | 2.379e-4 | ISO 12 800 (ceiling), 1/125 s | 5.97 | +7.0 EV (clamped) | 665 |
| light-and-shadow-debug | **manual** | f/16, 1/125 s, ISO 100 | 14.97 | 2.604e-5 | 1 277 (auto switched on) | ISO 313, 1/125 s | 13.32 | +1.65 EV | 90 |
| global-illumination | auto | f/8, 1/125 s, ISO 100 | 12.97 | 9.766e-4 | 109.9 | ISO 910, 1/125 s | 9.78 | +3.19 EV | 192 |

At 22:00 the key asks 0.104 / 2.379e-4 = 437 × the exposure, ~15.0 EV more than ISO 12 800 at f/8, 1/125 s gives.

### Overflow and the brightest texel (the census, before the tone mapping)

| Scene | Frames with a NaN / infinite / ceiling texel | Scene colour peak (chain units) | ÷ E_pre (nits) | Tone-map input peak |
|---|---|---|---|---|
| sponza | 0 / 133 | 116.44 | 59 620 | 29.30 |
| forest | 0 / 123 | 44.38 | 1 454 000 | 9.85 |
| water-world | 0 / 609 | 3.11 | 25 500 | 2.96 |
| sky-lab 12:00 | 0 / 1 924 | 0.951 | 15 580 | 1.017 |
| sky-lab 22:00 | 0 / 2 004 | 4.5e-4 | 0.0289 | 0.0112 |
| light-and-shadow-debug | 0 / 268 | 1.408 | 54 070 | 1.311 |
| global-illumination | 0 / 572 | 0.164 | 168 | 0.357 |

The census also counts the traced GI and reflection traces and the probe irradiance: 0 overflow frame in every one, in
every scene (largest: the sponza GI trace, 2 694 chain units).

### The image (mean luma · white % · black %)

| Scene | start | +2 EV | −2 EV | auto → manual (pinned) | mean abs. difference |
|---|---|---|---|---|---|
| sponza | 132.0 · 2.43 · 0 | 142.2 · 3.11 · 0 | 75.6 · 0.04 · 0 | 132.5 → 132.6 | 0.84 |
| forest | 125.9 · 0 · 0 | 197.2 · 0 · 0 | 55.5 · 0 · 0 | 125.9 → 125.8 | 3.74 |
| water-world | 124.1 · 0 · 0 | 201.0 · 0.08 · 0 | 53.0 · 0 · 0 | 124.4 → 124.1 | 6.09 |
| sky-lab 12:00 | 165.8 · 0 · 0 | 226.1 · 0 · 0 | 86.9 · 0 · 0 | 165.4 → 165.3 | 0.02 |
| sky-lab 22:00 | 0.7 · 0 · 71.08 | 0.7 · 0 · 71.08 | 0.7 · 0 · 71.08 | 0.7 → 0.7 | 0.00 |
| global-illumination | 121.2 · 0 · 0 | 202.3 · 0 · 0 | 49.7 · 0 · 0 | 121.3 → 121.1 | 0.23 |

light-and-shadow-debug (manual): start 82.1 · 0 · 0, +2 EV 130.6 · 0 · 0, −2 EV 36.9 · 0 · 0.01; its auto exposure
switched on brings the mean to 122.8.

### The sRGB swap chain (light-and-shadow-debug, same triad)

| Swap chain | Image mean |
|---|---|
| `B8G8R8A8_UNORM` (default) | 82.1 |
| `B8G8R8A8_SRGB` (`Core/Video/EnableSRGB = true`) | 133.8 |

100 % of the pixels change. Applying the sRGB encoding (IEC 61966-2-1) to the UNORM image predicts the `_SRGB` image
within 0.51 / 255 mean absolute difference (50.4 against the UNORM image itself): the image is encoded twice.

## Observations

- **The `_SRGB` swap chain encodes the tone curve's output a second time** (a defect: item
  `srgb-swap-chain-encodes-the-tone-curve-twice`, high). The final full-screen pass does not know the format; the
  selection outline and the path overlay do. Off by default.
- **No scene overflowed its half float**, with E_pre from 2.6e-5 to 1.6e-2 and scene peaks up to 1.45 million nits
  (the forest): the pre-exposure does its job.
- **Under auto exposure the authored triad is only an anchor**: the meter moved the exposure by −1.2 to +6.7 EV. The
  atrium is authored f/11, 1/250 s, ISO 100 (an outdoor triad) and metered at ISO 10 176.
- **Manual and auto agree**: pinning the metered triad changes the image mean by ≤ 0.3 / 255; the per-pixel difference
  is the scene's own motion (0.02 on the static noon sky, 6.09 on the sea).
- **At night the camera runs out of sensor**: 71 % of the frame black, ±2 EV of compensation changes nothing (the key
  moves inside the same ceiling); the metered average sits near the metering's floor (1e-4 nits per tap).
- **Only the atrium clips** (2.43 %, 3.11 % at +2 EV): its sunlit floor, ~59 600 nits against a white point of
  7.24 / 0.002803 ≈ 2 580 nits at its exposure.
- **The frame rates span 42 to 665 FPS**: the auto exposure's half-float dead band (item
  `auto-exposure-fp16-dead-band`) makes every auto figure valid for this rate and history only.
- Not measured: the 8-bit render targets (1-nit clamp), a windowed surface, any other GPU or OS.

## References

- Plan `docs/schemas/photometric-chain.html` (its `MEASURED` and `SRGB` data are these figures).
- Items `srgb-swap-chain-encodes-the-tone-curve-twice`, `auto-exposure-fp16-dead-band`.
- Earlier runs on the same machine: `2026-12-01-rtx-3070-ti-lighting-lanes-cost.md` (the lanes' costs).
