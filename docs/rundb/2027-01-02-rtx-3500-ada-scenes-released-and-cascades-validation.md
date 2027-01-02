---
id: 2027-01-02-rtx-3500-ada-scenes-released-and-cascades-validation
title: "Files opened and refused, scenes deleted while they load, and the sun in cascades, on Windows"
date: 2027-01-02
kind: validation
machines:
  - hardware: "Laptop, Intel i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB + Intel UHD"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357."
build: Release (functional rounds 1 and 2 in Debug too)
heads:
  projet-alpha: main@8614dccb27e97ac4e689fd1c73f73dfde478634e
  emeraude-engine: develop@f5322ecc48e9f10427b047a6e630147a23e10eb5
  emeraude-base: develop@67cebea5bdb2e5d948556da378854352796b1293
  projet-alpha.data: main@7838898650c6c4fde6cedc702eb81d71101702d7
idle: true (cost: GPU 0 %, CPU 2 % before)
supersedes: []
tags: [validation, scenes, viewers, json, gpu-memory, lifetime, shadow-mapping, csm, terrain, relief, windows]
---

# Files opened and refused, scenes deleted while they load, and the sun in cascades, on Windows

## Goal

The same as `2027-01-02-apple-m6-scenes-released-and-cascades-validation`, on Windows; and do the hard dark patches on the relief of `terrain` come from the shadow maps?

## Setup

- That run's, with the lane set by default. Layer inserted, except in the launches which measure a cost.
- The patches: the pose and the options of the item `hard-dark-patches-on-terrain-relief-at-noon`, exposure pinned at f/8, 0.008 s, ISO 100, then `Core.RendererService.setShadowMapsEnabled(false)`.

## Results

- Release and Debug: 412 steps each, 0 error, 0 warning (MSVC 19.44, `/W4 /WX`). Base suite: 3573 tests = 3567 passed + 6 skipped. Every launch: exit 0, 0 `VUID-`; `[Error]` only for the files refused on purpose.
- A JSON scene opens under its accented name; the three wrong files are refused, each with its reason; no scene is left.
- Three turns of `FlightHelmet` then a JSON scene, MiB: 304.2 then 96.4 each time; 77.4 once the scene is deleted.
- A scene deleted while it loads: start 68.3 MiB, 4 resources; the glTF deleted at once, twice, 77.3 MiB and 4 resources after 8 s. With textured materials asked for just before:

| Cores | Materials | Resources at once | At the end |
|---|---|---|---|
| all | 200 | 59 | 4 (77.6 MiB) |
| all | 200 | 71 | 4 (77.6 MiB) |
| all | 479 | 1381 | 4 (77.8 MiB) |
| one | 479 | 942 | 4 (77.8 MiB) |
| two | 479 | 1148 | 4 (77.8 MiB) |

- `citadel` then `default`, 4 times, twice: 0 `VUID-`; 7 lights eligible, 4 resolved, 1 directional before each switch; the four pictures of `citadel` differ by 0.07 to 0.12 / 255.
- The shadows are whole in the four demos. Notches of 1 to 2 pixels along two or three joints; the edge of the shadow beside the highest tile is scalloped.
- Flat ground, contrast x 6: very faint regular lines a few pixels apart, 0.27 / 255 of standard deviation (0.06 with the shadow maps off; still there with the screen effects off). Not seen without the contrast.

| Cost, ms (three launches, about 4400 frames each) | |
|---|---|
| The sun's shadow map | 0.196 / 0.204 / 0.194 |
| Cascades 0 to 3 | 0.095+0.061+0.026+0.014 / 0.094+0.070+0.026+0.014 / 0.094+0.061+0.026+0.013 |
| `DeferredLights` | 0.151 / 0.149 / 0.150 |
| `Frame` | 2.003 / 1.968 / 2.002 |
| Memory of the family `ShadowMap` | 64 MiB, one map |

- The dark patches of `terrain`: the same, at the same places, with the shadow maps on and off. The switch acted: 5.4 / 255 of mean difference in that zone, 0.9 once they are back on.

## Observations

- The dark patches are not the shadow maps: they are in the shading of the relief.
- In the first series, one screenshot of `citadel` failed 8 s after a load with a cold cache ("No frame was presented within 5000 ms"); not with a wait of 20 s. Also met on macOS the same day.
- Two turns cannot follow each other without deleting the JSON scene: a file is not viewed while a scene runs, by design.
- Not run: the scene and shadow rounds in Debug.

## References

- `2027-01-02-apple-m6-scenes-released-and-cascades-validation` and the runs it names; `2026-12-30-multi-layered-relief-as-geometry-on-macos-and-windows`.
