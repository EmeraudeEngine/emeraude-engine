---
id: 2027-01-02-rtx-3070-ti-luminance-histogram-metering
title: "The auto-exposure metered on a histogram: the black background, the two resolutions, the percentiles, the cost"
date: 2027-01-02
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "nvidia 620.70.10"
build: Release
heads:
  projet-alpha: main@631172a8
  emeraude-engine: develop@4b36b56d + the change of this run (before - 59b945c1, the same metering code as 4b36b56d)
  emeraude-base: develop@2c016c5
idle: "true for the seven scenes of the plan and for the GPU times (one instance at a time); false for the others, up to four instances side by side"
supersedes: [2026-12-07-rtx-3070-ti-photometric-chain-after-dead-band-fix]
tags: [exposure, auto-exposure, metering, tone-mapping, resolution]
---

# The auto-exposure metered on a histogram

## Goal

Does a black background still fool the automatic exposure? Does the same scene still meter differently at 1280 × 720 and 1920 × 1080? Do the two percentiles leave out what they say? What does it cost? And the figures of the plan
`docs/schemas/photometric-chain.html` measured again.

## Setup

- The testbed, `--window-less --set-vk-layers=VK_LAYER_KHRONOS_validation`, own configuration, caches and ports. The console resizes the headless swap-chain (`Core.WindowService.resize(1920, 1080)`), every size read on a screenshot.
- **Bare**: no demo active (`Stage.unloadAct(1)`), `createScene(Probe, 100, Obs, 0, 5, 20)` then `setGround(default)`: a ground under 5000 lx, no sky.
- Metered: the median of five `getFrameDiagnostics()` from 12 s after the load on, auto exposure on.
- **Expected**: computed apart. Five pinned exposures of the same view, 4 EV apart, give the luminance of each pixel (the tone curve inverted); the average between the percentiles of the lit ones is then computed.
- The seven scenes of the plan: the procedure of its sheet, one instance at a time. `water-world` with `sky=skybox`.
- GPU times: `Core/Graphics/GPUProfiler/Enabled`, the atrium, one instance at a time.

## Results

### Before, expected, after (1280 × 720)

| Scene | Before (nits) | Expected | After | Exposure moved |
|---|---|---|---|---|
| bare | 0.156 | 1598 | 1590 | from ISO 12 800 1/60 s to ISO 100 1/1623 s |
| sponza | 37.6 | 56 | 56.2 | −0.58 EV |
| forest | 2006 | 2693 | 2715 | −0.44 EV |
| sky-lab, `time-of-day=12` | 5356 | 5814 | 5824 | −0.12 EV |
| global-illumination | 121 | 138 | 138.5 | −0.19 EV |
| light-and-shadow-debug, auto switched on | 1328 | 1360 | 1358 | −0.03 EV |
| sky-lab, `time-of-day=22` | 0.000238 | 0.0114 | 0.01145 | none, ISO 12 800 either way |
| water-world, by night | 0.000102 | 0.000353 | 0.000360 | none, at the ceiling either way |

The bare ground is a white surface: 5000 lx on it are 1592 nits by calculation. The program of before at 1920 × 1080, the same day: bare 0.350, sponza 55.4, forest 2220, global-illumination 110 nits.

### The two resolutions

| Scene | 1280 × 720 → 1920 × 1080, 2026-12-07 | Now | The gap then, now | The meter's choice | Image mean, white pixels | FPS |
|---|---|---|---|---|---|---|
| sponza | 37.76 → 54.71 | 56.51 → 56.52 | +0.53 EV, **+0.00 EV** | ISO 6691.5, 1/250 s | 114.5, 1.77 % | 56, 30 |
| forest | 2037 → 2229 | 2702 → 2689 | +0.13 EV, **-0.01 EV** | ISO 100, 1/338 s | 108.8, 0.0 % | 51, 39 |
| water-world, `sky=skybox` | 2046 → 1946 | 2148 → 2152 | -0.07 EV, **+0.00 EV** | ISO 176, 1/250 s | 103.7, 0.0 % | 226, 140 |
| sky-lab, `time-of-day=12` | 5355 → 5613 | 5821 → 5835 | +0.07 EV, **+0.00 EV** | ISO 100, 1/728 s | 112.3, 0.0 % | 630, 361 |
| sky-lab, `time-of-day=22` | 0.0002379 → 0.0004585 | 0.01145 → 0.01157 | +0.95 EV, **+0.02 EV** | ISO 12800, 1/125 s | 0.7, 0.0 % | 644, 368 |
| light-and-shadow-debug (manual; auto switched on) | 1278 → 1297 | 1358 → 1344 | +0.02 EV, **-0.01 EV** | ISO 294.5, 1/125 s | 122.5, 0.0 % | 145, 87 |
| global-illumination | 133 → 125 | 139.2 → 140.6 | -0.09 EV, **+0.01 EV** | ISO 718.6, 1/125 s | 101.2, 0.0 % | 177, 103 |

The figures of 2026-12-07 at 1920 × 1080 were taken on a window. Overflow: 0 frame in every census window, at both sizes. The noon sky over several launches: 5821.0, 5823.5, 5821.0 nits uncapped (630 FPS for the first), 5823.4 capped at 60 FPS, 5835.0 twice at 1920 × 1080.

### The black picture (bare, and the same under AddressSanitizer: identical)

| Step | Metered | ISO | Picture, upper / lower third |
|---|---|---|---|
| a new scene with nothing in it, 2 s | 0 (no measurement) | 0 | 0 / 0 |
| `setGround()`: the first value read | 1590.2452 | 100 | 0 / 102, no white pixel |
| the eye turned to the void, 3 s | 1590.2452, held | 100 | 0 / 0 |
| back on the ground | 1590.2452 | 100 | 0 / 102 |

Two values were read over the whole sequence, 0 then 1590.2452: no transient, no flash.

### The percentiles (a temporary console command on `Camera::setMeteringPercentiles()`, removed since)

| Asked | Kept | sponza: expected / metered | sky-lab noon: expected / metered |
|---|---|---|---|
| 10, 90 | 10, 90 | 55.6 / 56.1 | 5814 / 5824 |
| 0, 100 | 0, 100 | 59.2 / 59.4 | 5666 / 5677 |
| 0, 50 | 0, 50 | 16.3 / 16.7 | 2899 / 2903 |
| 50, 100 | 50, 100 | 214.2 / 214.1 | 11 075 / 11 101 |
| 80, 98 | 80, 98 | 479.3 / 472.8 | 13 962 / 14 017 |
| 40, 90 | 40, 90 | 111.4 / 112.6 | 8896 / 8915 |
| 99.9, 100 | 99, 100 | 4019 / 3929 | 14 097 / 14 017 |
| 0, 0 | 0, 1 | 2.0 / 2.2 | 1672 / 1704 |
| 90, 10 | 90, 91 | — / 472.3 | — / 14 017 |
| −5, 500 | 0, 100 | 59.2 / 59.4 | 5666 / 5679 |

### The cost (sponza, the zone of the whole tone mapping, average)

| Size | Before | After | The histogram alone |
|---|---|---|---|
| 1280 × 720 | 0.057 ms | 0.064 ms | 0.020 ms |
| 1920 × 1080 | 0.090 ms | 0.093 ms | 0.033 ms |

Memory: the half-resolution RGBA16F chain (4.4 MB at 1920 × 1080) is replaced by one buffer of 2 KiB.

### Cleanliness

Every launch: exit 0, 0 `VUID-`, 0 `[Error]`, 0 frame refused by the meter. One launch under the synchronization validation (announced by the layer: "Current Validation Enabled: … Synchronization"): 0. AddressSanitizer and UBSan: 0 report.

## Observations

- The bare ground is drawn at 102 / 255, where f/8, 1/125 s, ISO 100 gives about 134: a meter places the only lit thing on middle grey, as a light meter does of a white sheet.
- A night sky moves between the two sizes: nearly all of it is black, a few pixels decide, and the size of a star follows the resolution. The exposure is at its ceiling either way.
- `global-illumination`: a character crosses the picture now. Pinned against automatic, the pixels differ by 9.6 levels on average, 0.6 in the upper third where it does not pass.
- With four instances side by side, the atrium metered 54.5 at 1920 × 1080, 56.5 alone: item `traced-lighting-level-depends-on-the-machine-load`.
- `Core/Video/Window/Width` / `Height` do not size a window-less run: three launches meant for 1920 × 1080 were at 1280 × 720, and were thrown away.
- Not run: macOS, Windows, AMD, Debug, a real window.

## References

- Graphics doc 13-12 § 49; the items `automatic-exposure-is-fooled-by-a-black-background` and `metering-depends-on-the-render-resolution`, closed by this run.
- Runs `2026-12-31-rtx-3070-ti-new-camera-with-hdr`, `2026-12-07-rtx-3070-ti-photometric-chain-after-dead-band-fix`.
