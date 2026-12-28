---
id: 2026-12-28-rtx-3070-ti-material-family-level-sky-atmosphere
title: The sky material moved onto the family level, compared pictures of the day sky and of the Moon, RTX 3070 Ti
date: 2026-12-28
kind: ab
machines:
  - hardware: "Intel i9-14900K, 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@46a0a6d7
  emeraude-engine: develop@672706f6 ("before"), develop@672706f6 with the family level `Material::Abstract` and the move of `PathResource`, `BeamResource` and `SkyAtmosphereResource`, uncommitted at the time of the run ("after")
  emeraude-base: develop@cde7bc5
idle: true (load average 1.6 at the start and 1.1 at the end, no build, no gate, no other instance; text searches in the sources ran in the same session during the series; pictures alone, no timing)
supersedes: []
tags: [materials, refactoring, family-level, sky, moon, taa]
---

# The sky material moved onto the family level, compared pictures

## Goal
`SkyAtmosphereResource` loses its own copy of the GPU plumbing and inherits it from `Material::Abstract` (graphics doc
`61-the-family-level-of-the-materials.md`). It is the first material moved which binds more than its block: the
atmosphere's parameters, three tables and the surfaces of the Moon and of the planet, written by the point of extension
`writeDescriptorSet()`. Does any picture change, as loaded and after the grading is changed live (the path of the
flush)?

## Setup
Two binaries: the build of `develop@672706f6` kept aside ("before"), the build of the working tree ("after"). Two
scenes of the demo `sky-lab` (projet-alpha), each launched four times in the order before, after, before, after, the
same script:

```
./projet-alpha --load-demo sky-lab [--demo-options time-of-day=22] --disable-settings-autosave \
  --enable-log=<scratch>/journal.log --config-directory=<scratch>/cfg --cache-directory=<scratch>/cache \
  --cef-cache-directory=<scratch>/cef --enable-remote-console=7780 --enable-mcp=17779 \
  --set-vk-layers=VK_LAYER_KHRONOS_validation --window-less
```

`VK_LOADER_DEBUG=layer` (the layer's insertion read in the log), a copy of the settings (`LightingLane = Auto`), the
texture cache linked. The clock of the demo is frozen by default (`time-scale` 0). After the wait: the exposure pinned,
the commands "before", sixteen `Core.RendererService.screenshot()` 0.6 s apart (1280 × 720), the live command, four
seconds, sixteen more, `Core.shutdown()`.

| Scene | Options, wait | Exposure | Before the first series (`Core.SceneManagerService.`) | Live command |
|---|---|---|---|---|
| The day sky | defaults (16:30, the sun in view), 15 s | `Camera.setExposure(FixedCamera3, FixedCamera, 8, 0.0025, 100)` | nothing | `setDynamicSkyGrading(1, 0.6, 0.4, 0.5)` |
| The Moon | `time-of-day=22` (the Moon 33° up, 99.8 % lit), 12 s | `Camera.setExposure(FixedCamera3, FixedCamera, 11, 0.01, 100)` | `Act.lookAt(5646, 5504, 6151)` (the Moon's direction read from `CelestialClock.getState`), `Camera.setLens(FixedCamera3, FixedCamera, 400)` | `setDynamicSkyGrading(0.4, 1, 0.6, 2)` |

The Moon scene is there for the surfaces: its disc, 145 pixels wide through the 400 mm lens, is drawn from the 2K
surface map the material binds.

Comparison: every picture of one pool (the two launches of a binary, 32 pictures) is paired with its closest picture in
the other binary's pool, in both directions; the same between the two launches of one binary gives the noise. Mean
absolute difference over the three channels, 0 to 255. "Pixels > 4" is, for a picture, the SMALLEST count of pixels
beyond 4 levels over the other pool.

## Results
Every one of the eight launches: exit code 0, 32 pictures, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]` line,
`Insert instance layer "VK_LAYER_KHRONOS_validation"` present, `Log file closed properly`. Every command answered
`ok=True`.

The day sky, closest picture in the other pool:

| Series | Pairing | Minimum | Median | Maximum | Pixels > 4, worst picture | Pictures without a twin |
|---|---|---|---|---|---|---|
| As loaded | after (32) in before (32) | 0.00442 | 0.00862 | 0.01098 | 0 | 0 |
| | before (32) in after (32) | 0.00442 | 0.00848 | 0.00999 | 0 | 0 |
| | noise: before 1 in before 2 | 0.00514 | 0.00881 | 0.01131 | 9 | 0 |
| | noise: before 2 in before 1 | 0.00514 | 0.00840 | 0.01021 | 0 | 0 |
| | noise: after 1 in after 2 | 0.00564 | 0.00860 | 0.01112 | 1 | 0 |
| | noise: after 2 in after 1 | 0.00564 | 0.00908 | 0.01064 | 2 | 0 |
| Graded live | after (32) in before (32) | 0.00017 | 0.00022 | 0.00049 | 0 | 0 |
| | before (32) in after (32) | 0.00017 | 0.00024 | 0.00208 | 4 | 0 |
| | noise: before 1 in before 2 | 0.00021 | 0.00024 | 0.00035 | 0 | 0 |
| | noise: before 2 in before 1 | 0.00021 | 0.00025 | 0.00243 | 11 | 0 |
| | noise: after 1 in after 2 | 0.00021 | 0.00026 | 0.00360 | 7 | 4 of 16 |
| | noise: after 2 in after 1 | 0.00021 | 0.00024 | 0.00328 | 7 | 2 of 16 |

Mean of the sixteen pictures of a launch, whole frame: as loaded 117.678 to 117.684 picture by picture in the four
launches; graded live 71.5170 / 71.5165 (before) and 71.5166 / 71.5162 (after). No two pictures of the day sky are equal
to the bit, in one launch or across them (32 distinct pictures a binary).

The largest set of pixels beyond 4 levels between two pictures is the same across the binaries and inside one: 87
pixels, rows 346 to 466, columns 504 to 619, the sun's disc and its glow.

The Moon:

| Series | Distinct pictures, before | Distinct pictures, after | Equal to the bit across the binaries | Mean, before | Mean, after |
|---|---|---|---|---|---|
| As loaded | 8 | 8 | 8 of 8 | 1.6481 / 1.6481 | 1.6480 / 1.6479 |
| Graded live | 8 | 8 | 8 of 8 | 1.8156 / 1.8154 | 1.8160 / 1.8154 |

A launch of sixteen pictures holds 6 to 8 of the 8. In the box of the disc (columns 569 to 714, rows 289 to 430) the
mean is 91.7 / 73.8 / 49.3 with a standard deviation of 87.8 / 72.5 / 49.3: the maria are drawn. The pairing by the
closest picture gives 0.00000 in both directions; between the two launches of one binary it gives 0.00000 too, but up to
0.019 (724 pixels beyond 4) for a picture whose phase the other launch did not catch.

## Observations
- No difference between the two binaries above what two launches of one binary show, on the day sky as loaded and
  graded live. On the Moon the eight pictures a binary can draw are the same to the bit in both, before and after the
  live change: the surfaces, the tables and the atmosphere's block are bound as they were, and the flush writes the
  same values.
- The live changes are drawn: the mean of the day sky goes from 117.68 to 71.52 in both binaries, the Moon's from 1.648
  to 1.816.
- A still night scene draws EIGHT pictures, one per phase of the temporal anti-aliasing's jitter, each equal to the bit
  from one launch to the next and from one binary to the next. Counting the distinct pictures and their intersection is
  a sharper proof there than a mean difference. The day sky never repeats a picture.
- The day sky as loaded is thirty times noisier (0.009) than the graded one (0.0002), in both binaries. Not explained
  by this run: nothing drifts over the sixteen pictures (the mean stays within 0.006).

## References
- Graphics doc `docs/subsystems/graphics/61-the-family-level-of-the-materials.md` (§ Proof).
- Item `docs/todo/material-family-level-carries-the-gpu-plumbing.md`.
- The first run of the lot: `2026-12-28-rtx-3070-ti-material-family-level-path-and-beam.md`.
