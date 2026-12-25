---
id: 2026-12-25-apple-m6-relief-lot-validation
title: The relief and quality-factor lot on Apple M6 - builds, validation layer, lamps of sponza at night, forest
date: 2026-12-25
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "MoltenVK 1.4.2, driver com.apple.AGXG18G 363.5.5"
build: Release (the Debug tree built, not run)
heads:
  projet-alpha: main@c2b16c64
  emeraude-engine: develop@150469d0
  emeraude-base: develop@4dd1a6b
idle: true for the images per second
supersedes: []
tags: [validation, lighting, vegetation, clouds, memory]
---

# The relief and quality-factor lot on Apple M6

## Goal

Does MoltenVK honour `invariant gl_Position` now that the light passes test the depth without a margin, and does the lot hold on a 16 GB machine.

## Setup

Release and Debug reconfigured (Apple clang 21.0.0). Screen-space lane, `--window-less` 1280×720, one instance at a time. `sponza`: the depth resolve pass against the
forward pass, same pose. Its lamps at night: `sun=animated,day-duration=80`, captures from 98 s after the launch, f/2.8, 1/30 s, ISO 6400.

## Results

- Builds: 374 / 374 in each configuration, 0 error, 0 warning. clang-tidy: 58 TUs, 0 on the changed lines. cppcheck: no verdict (2.23.0 installed instead of 2.22.0, an
  `internalAstError` on a header the lot does not touch). include-what-you-use: 30 engine files, mostly `<string_view>` to add.
- Validation layer loaded, 0 `VUID-`, exit 0, 0 `[Error]`: `terrain`, `sponza`, `water-world`, `city`, `animation-debug`, `light-and-shadow-debug`.
- Lamps of `sponza` at night (99.1 and 99.8 % of the light), forward against the mean of the two resolves around it, two directions: energy 1.0006 and 0.9998; pixels
  under half their light 0.0081 and 0.0008 % of the lit ones; over 1.5 times 0.0106 and 0.0011 %.
- `terrain`, images per second, two readings of one launch: 460 m 27.8 - 27.9, 330 m 23.6 - 23.9, 760 m 53.0 - 53.1.
- Peak footprint of the main process (`phys_footprint_peak`), GB: `sponza` 8.2, `terrain` 6.2, `city` 3.9 to 4.0, `water-world` 2.2, `light-and-shadow-debug` 1.7,
  `animation-debug` 1.6. Swap did not move.
- `terrain` at 460 m, imposters against meshes just behind the switch: leafy slope 73.7 72.5 45.6 against 61.4 64.0 35.3 (8-bit RGB); conifers 48.3 58.2 37.6 against
  43.8 52.0 33.6; in front of the switch 55.9 54.5 31.6 against 55.7 54.4 31.3.

## Observations

- `invariant gl_Position` is honoured: no dark speckle, no missing light.
- The same comparison by DAY proves nothing: with the 22 lamps off, the picture of `sponza` does not change (mean level 204.3 and 204.2).
- The limit of the imposters was visible at 460 m: the end of the tree shadows, and leafy imposters 10 to 20 % brighter and less green. Taken up the same day
  (`2026-12-25-rtx-3070-ti-imposter-shadows-and-switch-distance`), not run again on this machine.
- Once, in `city`, `screenshot()` answered without a path; not reproduced in two more launches.
- Not run: the Debug binary, a window, the base suite, any comparison with the build of before.

## References

- `2026-12-25-rtx-3070-ti-light-passes-without-a-margin`; graphics topic 24-15e.
