---
id: 2026-12-24-rtx-3070-ti-directional-light-one-uniform-block
title: One uniform block for every directional light - a cascaded sun lights again without shadow maps
date: 2026-12-24
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release; two launches with AddressSanitizer (clang)
heads:
  projet-alpha: main@82c34272
  emeraude-engine: develop@26af2983 (before; docs only since, develop@fa92bcfb), the same + this change, uncommitted (after)
  emeraude-base: develop@62d4f48
idle: false (two or three instances of the series at a time, builds and analysers beside them; the exposure is pinned, so the load does not move the means)
supersedes: []
tags: [lights, shadows, csm, uniform-buffer, console]
---

# One uniform block for every directional light

## Goal

A cascaded sun drawn by a pass without shadow added no light. Does ONE block layout for the cascaded and the classic sun repair every road to
that pass, and does it leave the pictures with shadows as they were? Do the two console commands which replace Shift+R work on a running scene?

## Setup

- The testbed, `--window-less` (1280×720), one configuration and cache folder a launch, the validation layer proven loaded, the setting
  `Core/Graphics/PostProcessing/LightingLane` at `ScreenSpace`, `Core/Graphics/ShadowMapping/Enabled` at the value of the case.
- Exposure pinned at f/16, 1/100 s, ISO 100, `PostProcess.bypassSceneEffects(1)`. The sun switched by `DirectionalLight.setEnabled()`.
- Scenes: `light-and-shadow-debug`; `terrain` with `day-duration=100000,start-phase=25,forest=false,clouds=false,sea=false` (+ `sun-shadows=classic`);
  `water-world`, the player on a seabed at 3.4 m of depth, `setSeaLight(0|1)`.
- Resolution 0 and `enableShadowCasting(false)` at runtime: two builds of `light-and-shadow-debug` changed for the test, outside the repository.
- "Pixels": the share of the pixels whose largest channel difference exceeds 24 levels.

## Results

Mean luminance of the lower half of the frame, / 255, sun on / sun off:

| Scene | Case | Before | After |
|---|---|---|---|
| `light-and-shadow-debug` | cascaded, shadow maps on | 169.76 / 64.76 | 169.77 / 64.76 |
| | cascaded, off at launch | 67.01 / 67.01 | 177.82 / 67.01 |
| | the same, `light-projection=true` | 34.53 / 34.53 | 169.77 / 34.53 |
| | cascaded, resolution 0 | not run | 177.26 / 64.76 |
| | cascaded, stops casting at runtime | not run | 177.26 / 64.76 |
| `terrain` | cascaded, shadow maps on | 66.94 / 10.19 | 66.94 / 10.19 |
| | cascaded, off | 10.19 / 10.19 | 73.97 / 10.19 |
| | classic, off | 73.97 / 10.19 | 73.97 / 10.19 |
| `water-world` | cascaded, on, the sea's light on (three captures) | 97.07, 98.32, 97.50 / 4.33 | 97.09, 97.70, 96.61 / 4.34 |
| | cascaded, on, the sea's light off | 128.88 | 128.87 |
| | cascaded, off, the sea's light on (three captures) | 2.42, 2.42, 2.42 / 2.42 | 104.45, 108.04, 106.14 / 2.42 |
| | cascaded, off, the sea's light off | 2.42 | 139.64 |

- `setShadowMapsEnabled(0)` then `(1)`: the picture of the start, 0.029 % of the pixels on `light-and-shadow-debug` (0.045 % between two captures
  with nothing changed), 0 % on `terrain`. Launched with the setting off, then `(1)`: 169.76, the value with shadows.
- `setRenderToTexturesEnabled(0)`, `offscreen-rendering` in front of its screen (f/2, 1/8 s, ISO 3200): two captures differ by 1.021 % of the pixels
  while the screen's camera turns, by 0.000 % once off; on again, the screen moves (1.137 %). The scene loaded while they are off: drawn, no
  `VUID-`, the screens live once on.
- Shift+R, editor open, a cube selected: 45.25 % of the pixels before (the shadows went with the gizmo), 0.54 % after (the gizmo). Editor closed:
  45.24 %, then 0.000 %.
- AddressSanitizer (`--disable-cef`), `light-and-shadow-debug` with the live switches and `water-world` without shadow maps: 0 error, the means
  above (within a level on `water-world`, whose waves move).
- `water-world`: before and after have the same view; the launches with the shadow maps and those without do not (the horizon is about 25 pixels
  apart, a strip of sky enters the measured half: 4.33 against 2.42 without the sun). Compare a row with itself, not the rows.
- Every launch of the table: 0 `VUID-`, exit 0, `Log file closed properly`.

## Observations

- The former block gave no message: the descriptor was valid, the shader read a matrix where the light wrote its colour. A size check now stands in
  `LightSet::initialize()`.
- The colour projection of a cascaded sun is not drawn, with or without shadow maps (a contract: `docs/shadow-mapping.md`).
- The sanitized binary aborts inside CEF at its start (`munmap_chunk(): invalid pointer`): run it with `--disable-cef`.
- A build of the tree beside an instance whose folder links to it makes the CEF helper report `The binary path is empty`: the helper's file
  was replaced while it ran. The measured process is not concerned.

## References

- [`../shadow-mapping.md`](../shadow-mapping.md) § *One uniform block for every directional light*.
- Item [`../todo/light-shadow-runtime-toggle.md`](../todo/light-shadow-runtime-toggle.md).
