---
id: 2027-01-02-apple-m6-scenes-released-and-cascades-validation
title: "Files opened and refused, scenes deleted while they load, and the sun in cascades, on macOS"
date: 2027-01-02
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release (functional rounds 1 and 2 in Debug too)
heads:
  projet-alpha: main@8614dccb27e97ac4e689fd1c73f73dfde478634e
  emeraude-engine: develop@f5322ecc48e9f10427b047a6e630147a23e10eb5
  emeraude-base: develop@67cebea5bdb2e5d948556da378854352796b1293
  projet-alpha.data: main@7838898650c6c4fde6cedc702eb81d71101702d7
idle: true (cost: CPU 97 % idle, GPU 0 to 3 % before each launch)
supersedes: []
tags: [validation, scenes, viewers, json, gpu-memory, lifetime, shadow-mapping, csm, macos]
---

# Files opened and refused, scenes deleted while they load, and the sun in cascades, on macOS

## Goal

Do the lots of 2027-01-01 (files opened, viewer scenes released, purge of the dependencies, the descriptor set of the tile masks, the sun of the control demos in cascades) hold on macOS,
in the screen-space lane?

## Setup

- The downstream testbed, window-less, its own configuration and caches. Validation layer inserted in 12 launches, absent from the 3 launches which measure a cost.
- Files in a folder whose name has accents and spaces. Memory: what the allocator holds on the device-local heaps, and the count of loaded resources.
- The cascades: `uneven-ground`, `turrets`, `doors`, `deaths`, exposure pinned; cost by `getGPUTimings`, three launches.

## Results

- Release and Debug: 0 error, 0 warning. Base suite: 3576 ran = 3571 passed + 5 skipped. 15 launches: exit 0, 0 `VUID-`, 0 "still held".
- A JSON scene opens under its accented name; one which describes no scene, a broken one and an absent one are refused, each with its reason; no scene is left.
- Three turns of a glTF file (`FlightHelmet`) then a JSON scene, in MiB:

| | Release | Debug |
|---|---|---|
| The glTF file | 293.4 / 293.2 / 298.6 | 286.8 / 286.9 / 286.9 |
| The JSON scene after it | 89.7 / 89.7 / 89.7 | 84.7 / 84.7 / 84.7 |
| That scene deleted | 72.3 each time | 67.3 |

- A scene deleted while it loads: start 58.9 MiB, 4 resources; the glTF deleted at once, 8 s later 66.9 MiB, 4 resources (the 8 MiB are the family `FrameTarget`, 53.97 then 62.26, which comes with the first
  scene and does not grow). 200 textured materials asked for, the scene deleted 0.11 to 0.12 s later, three times: 107.4 / 96.2 / 95.0 MiB at once, 67.4 MiB and 4 resources 12 s later.
- `citadel` then `default`, 4 times, twice: 0 `VUID-`; 352 to 356 frames in each 8 s of `citadel`, 1051 to 1140 in each 4 s of `default`.
- The shadows are whole in the four demos. On a few joints of the tiles, broken lines 1 to 2 pixels wide, as on Linux.

| Cost, ms (three launches) | |
|---|---|
| `SunShadowMapSampler` (cascades 0.140 / 0.050 / 0.034 / 0.031) | 0.261 / 0.261 / 0.260 |
| `DeferredLights` | 0.467 / 0.467 / 0.465 |
| `ScenePass` | 0.793 / 0.790 / 0.793 |
| `Frame` | 4.600 / 4.571 / 4.588 |
| Memory of the family `ShadowMap` | 64.5 MiB, one image |

## Observations

- Dark specks on the far ground of `uneven-ground`, along the edge of a figure which moves (low pose). Reproduced on Linux the same day, gone with the temporal anti-aliasing off: item `taa-specks-around-a-moving-figure`.
- Enlarged 4 times, the darkest part of the shadows between the tiles shows a dot pattern of 1 to 2 pixels; not visible at the normal size.
- The first `citadel` of the first series showed no frame for 8 s. Not explained (pipelines being compiled is a guess).
- The macOS side has no "before" for the descriptor set of the tile masks: this run does not prove that the error ever showed there.
- Not run: the scene and shadow rounds in Debug.

## References

- The runs of 2027-01-01 on the `rtx-3070-ti`: `viewer-scene-memory-released`, `scene-deleted-while-it-loads`, `dependencies-asked-for-after-a-purge`, `descriptor-set-outlives-its-tile-masks`,
  `scenes-from-json-and-unknown-names`, `single-shadow-map-against-cascades`.
