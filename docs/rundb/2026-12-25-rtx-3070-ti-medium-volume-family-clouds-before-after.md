---
id: 2026-12-25-rtx-3070-ti-medium-volume-family-clouds-before-after
title: The clouds before and after the medium volume family, pictures and cost
date: 2026-12-25
kind: ab
machines:
  - hardware: "Intel i9-14900K, 128 GB, NVIDIA RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@407e4be3 (two names changed in Terrain.{hpp,cpp}, uncommitted)
  emeraude-engine: "before: the code of develop@88be56df; after: the same + the lot, uncommitted"
  emeraude-base: develop@4dd1a6b
idle: true
supersedes: []
tags: [clouds, volumetric, post-process]
---

# The clouds before and after the medium volume family, pictures and cost

## Goal

The cloud pass was renamed for its family and the choice of the drawn clouds rewritten (in view, then the nearest). Does one
pixel of a cloud change? Does the pass cost more? Past the quota, are the nearest clouds the ones kept?

## Setup

Two binaries, window-less, 1280×720, no other instance, no build. A desktop session was open (the compositor used the GPU a
little). Depth of field and temporal anti-aliasing off, exposure pinned (`Camera.setExposure`, f/16, 0.008 s, ISO 100).

- `forest` with `sun-effects=false` (7 clouds): 8 headings from (0, 120, 0), one view from inside a cloud, one of the ground.
- `terrain` with `forest=false,sea=false,lens-flare=false,sky=calendar` (32 clouds, the quota): 8 headings from
  (0, 1400, 0), two views from 6000 m. `CelestialClock.stop`, noon.
- `CloudVolume.setLook` with a boiling speed of 0 on every cloud; `Act.freeFly(true)`; each capture taken once
  `Act.getPosition()` and `Act.getOrientation()` stood still, and compared only with captures of the same pose.
- Pictures: two launches of each binary per demo, the validation layer loaded and proven on the first of each.
- Cost: `Core/Graphics/GPUProfiler/Enabled`, no layer, the median of four readings of the ~60-frame average per view; the
  binaries alternated, 3 launches of each on `terrain`, 7 on `forest`.
- Quota: a temporary build with `MaxCloudVolumes` 8 and the 32 clouds of `terrain` kept; both put back afterwards.

## Results

**Pictures.** 0 `VUID-`, 0 `[Error]`, exit 0 on the 8 launches. Pixels of the upper half (sky and clouds only) that differ between
the two binaries, over the 8 headings of each demo and the 4 pairs: **0**. In the cloud: 0 over the whole picture. The pixels
that differ are leaves in the wind and the grain of the ground, as many as between two launches of the former binary:

| View | former / former, mean over 255 | new / former, mean over 255 |
|---|---|---|
| `forest`, 8 headings | 0 to 0.0749 | 0 to 0.0688 |
| `forest`, the ground and its trees | 1.3165 | 0.7973 to 1.2193 |
| `terrain`, 8 headings | 0.0041 to 0.0061 | 0.0014 to 0.0064 |
| `terrain`, from 6000 m | 0.0182, 0.0208 | 0.0213 to 0.0254 |

**Cost of the cloud pass** (median, extremes, ms):

| View | Before | After | Change |
|---|---|---|---|
| `terrain`, heading 3 | 0.732 (0.719 to 0.734) | 0.610 (0.610 to 0.617) | −16.7 % |
| `terrain`, heading 5 | 1.237 (1.228 to 1.271) | 1.087 (1.084 to 1.098) | −12.1 % |
| `terrain`, from 6000 m | 0.749 (0.735 to 0.750) | 0.648 (0.647 to 0.649) | −13.5 % |
| `forest`, heading 0 | 0.827 (0.812 to 0.870) | 0.831 (0.807 to 0.865) | +0.5 % |
| `forest`, in a cloud | 1.418 (1.287 to 1.422) | 1.403 (1.280 to 1.425) | −1.1 % |

The shadow map pass: 0.66 to 0.67 ms before, 0.67 to 0.68 ms after on `terrain`. On `forest` it jumps between 0.14 and 0.26 ms from one
launch to the next, in both binaries.

**Quota.** `Clouds ready: 32 of 32`, then `More than 8 clouds are in view: the farthest ones are not drawn.` In the four views looked
at, the near clouds are all there and the ones missing are the far ones; the shadows on the ground are those of the nearest clouds.

## Observations

- The gain on `terrain` comes from the clouds out of view, no longer tested by every pixel. `forest` has too few clouds to show it.
- At 1280×720 the GPU is hardly loaded and its passes jump between levels from one launch to the next (the shadow map of
  `forest`, whose work did not change). Three launches a side first read as a regression of 6 to 9 % on `forest`: seven did not.
- A first series was thrown away. `Act.setPosition` above the world box is brought back on the next logic cycle, and
  `Act.lookAt` sent at once aims from either position; the physical player of `terrain` falls during the captures without
  `Act.freeFly(true)`.

## Not covered

Windows and macOS, a window, 2880×1620, the two lighting lanes apart (`LightingLane = Auto`, the
lane in use not read back).

## References

- `docs/todo/fire-and-explosion-volumes.md`, lot 1.
- Graphics doc 13-12 § VolumetricMedia, *Which clouds are drawn*.
