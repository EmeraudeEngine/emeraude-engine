---
id: 2027-01-02-apple-m6-histogram-metering-and-wet-sand
title: "The histogram metering and the sand behind a wave, on macOS"
date: 2027-01-02
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release (one functional round in Debug)
heads:
  projet-alpha: main@7e1c5fd32108c52978d2ff14694e6461ea7d6841
  emeraude-engine: develop@d5bd6a0ae44609eed0d0c6cec10d39cebac4f6dd (after); f5322ecc (before)
  emeraude-base: develop@67cebea5bdb2e5d948556da378854352796b1293
  projet-alpha.data: main@7838898650c6c4fde6cedc702eb81d71101702d7
idle: true (cost: CPU 97 to 99 % idle, GPU 0 %)
supersedes: []
tags: [validation, auto-exposure, histogram, wetness, ocean, taa, macos]
---

# The histogram metering and the sand behind a wave, on macOS

## Goal

Do the two lots of 2027-01-02 hold on macOS, in the screen-space lane, and what do they cost there?

## Setup

- The downstream testbed, window-less 1280 x 720. 41 launches: 17 with the validation layer inserted, 24 without (cost).
- Cost: `getGPUTimings`, 5 alternated pairs of launches after one which does not count, medians. Shore at the pose of `2027-01-02-rtx-3070-ti-pale-sand-behind-the-waterline`; the metering on `sky-lab`, `time-of-day=12`.

## Results

- Release and Debug: 0 error, 0 warning. Every launch: exit 0, 0 `VUID-`, 0 `[Error]`.
- Metering, `rejected` 0 at every reading:

| Scene | Nits | ISO | Former binary |
|---|---|---|---|
| `sponza` | 313.65 | 1205 | 226.5, ISO 1669 |
| `sky-lab`, noon | 5785.6 | 100 | 5355.4 |
| `sky-lab`, 22 h | 0.018358 | 12800 | 0.000238, ISO 12800 |
| Empty scene, then with its ground | 0, then 1590.246 | 0, then 100 | - |
| `sky-lab`, noon, 1920 x 1080 | 5802.57 (+0.004 EV) | - | - |

- Cost of the metering, ms: `LuminanceHistogram` 0.048; `ToneMappingEffect`, which contains it, 0.052 -> 0.099; the frame 2.624 -> 2.661.
- Cost of the sand, ms: the frame 13.262 -> 13.266, `ScenePass` 4.783 -> 4.776, `DeferredLights` 0.578 -> 0.557: inside the noise.
- The shore, 60 pictures a launch, counted by eye once, not blind: pictures with a pale strip 2 pixels wide and 13 rows long or more, clear + doubtful:

| | Before | After |
|---|---|---|
| 12 frames per second | 11 + 7 | 3 + 3 |
| 60 frames per second | 2 + 5 | 0 + 1 |

- Thin dotted or dark lines, rough counts: 42 and 43 at 12 frames per second, 14 and 14 at 60.

## Observations

- The three clear pictures which are left, looked at again on the raw files, hold thin parallel lines, one per position of the waterline, two of them widening into a small pale patch: not the band of sand the lot
  corrected. Item `taa-thin-lines-on-the-sand`.
- The first launch of `sponza`, its pipelines still compiling, read 3179 nits at 12 s with the frames frozen: a metering is read warm.
- `sponza` reads 56.2 nits on an RTX 3070 Ti in the ray-traced lane: the two lanes do not light it alike, the numbers are not comparable.
- A `screenshot()` the console refused ("No frame was presented within 5000 ms") wrote its picture about 11 s later: the caller never learns its path. Seen once, in Debug.

## References

- Graphics docs 13-12 § 49 and 63; the run `2027-01-02-rtx-3070-ti-pale-sand-behind-the-waterline`.
