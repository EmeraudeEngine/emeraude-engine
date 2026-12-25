---
id: 2026-12-25-apple-m6-imposter-shadows-validation
title: The shadows of the imposters and the switch at 150 m on Apple M6 - builds, format, validation layer, forest before and after
date: 2026-12-25
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release (Debug for one validation run)
heads:
  projet-alpha: main@f013436e
  emeraude-engine: develop@5be82786
  emeraude-base: develop@0d933b0
idle: true (the first launch of A started while a helper process was closing, a third of a core; the second gives the same numbers)
supersedes: []
tags: [validation, vegetation, lod, imposter, shadows]
---

# The shadows of the imposters and the switch at 150 m on Apple M6

## Goal

Do the far shadows and the closer switch hold on MoltenVK, what do they cost or bring there, and is the ring seen the same morning gone.

## Setup

Screen-space lane, `--window-less` 1280×720, one instance at a time. `terrain`, two launches of each case, alternated, no layer:
A `day-duration=100000,start-phase=25,imposter-distance=250,distant-tree-shadows=false`; B `day-duration=100000,start-phase=25`.

## Results

- Builds Release and Debug: 0 error, 0 warning. clang-tidy: 18 TUs, the one on-purpose finding. cppcheck not run (2.23.0 installed, not 2.22.0).
- `VK_FORMAT_R8G8B8A8_SNORM`, optimal tiling `0x8001dd83`: colour attachment, sampled, linear filter, blit source and destination, all present (read with
  `vkGetPhysicalDeviceFormatProperties`; the choice itself was not observed in a running instance).
- Validation layer loaded, 0 `VUID-`, exit 0, 0 `[Error]`: `terrain`, `city`, `citadel` in Release, `terrain` in Debug.

Images per second, two readings per launch:

| Pose | A | B |
|---|---|---|
| 460 m | 27.9 28.0 - 28.3 28.3 | 39.9 39.8 - 40.1 39.8 |
| 330 m | 23.9 23.9 - 23.9 23.8 | 28.2 28.6 - 28.3 28.6 |
| 760 m | 55.1 55.2 - 54.8 55.0 | 51.8 51.8 - 51.1 51.2 |

Peak footprint, MB: A 5981 and 6089, B 5904 and 5915.

8-bit RGB: zone x 330-500, y 480-600 at 460 m, A 70.7 69.8 42.3, B 54.6 54.5 32.7 (meshes everywhere, the same morning, without far shadows: 61.4 64.0 35.3); conifers of the right edge,
A 22.8 26.5 17.3, B 28.5 32.9 20.9.

Six captures about half a second apart at 330 m, mean difference between two neighbours on grey levels, camera still then moving by 2 m: far slope A 2.11 and 4.72, B 0.53 and 3.76; left
woods A 0.40 and 4.43, B 0.20 and 4.13.

## Observations

- The ring is gone at 460 m. At 330 m a line of hue crosses the left slope, green meshes against browner imposters: the most visible residue.
- The closer switch brings more here (+42 %, +19 %, −7 %) than on the RTX 3070 Ti: the vertices of the last meshes cost this GPU more.
- No shimmer seen in the far shadows. The imposters do not sway, which is part of the steadier pictures; a flicker faster than half a second would escape.
- Not run: the base suite, a window, `city` and `citadel` in Debug. The clouds were not judged (their 3D mips are known wrong there).

## References

- `2026-12-25-rtx-3070-ti-imposter-shadows-and-switch-distance`, `2026-12-25-apple-m6-relief-lot-validation`; graphics topic 24-15e.
