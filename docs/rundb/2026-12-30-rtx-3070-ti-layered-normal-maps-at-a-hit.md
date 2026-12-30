---
id: 2026-12-30-rtx-3070-ti-layered-normal-maps-at-a-hit
title: The normal maps of the layers at a ray hit — the relief in a mirror against the raster's, and its cost
date: 2026-12-30
kind: measurement
machines:
  - hardware: "Intel Core i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@1b5597e0 (the proof: main@97e4160b)
  emeraude-engine: develop@052787e1 + the working tree of the lot (the proof: develop@fd8de1b8 + the same tree)
  emeraude-base: develop@dc5ffac (the proof: develop@e94e7cb8)
  projet-alpha.data: main@67173c7 (the proof: main@0a1e94b1)
idle: false
supersedes: []
tags: [measurement, validation, materials, layered-material, ray-tracing, reflections, normal-map, triplanar, terrain, bindless]
---

# The normal maps of the layers at a ray hit — the relief in a mirror against the raster's, and its cost

## Goal

A traced reflection showed a layered material with the colour, the gloss and the wetness of its stack and the
normal of its geometry
([2026-12-30-rtx-3070-ti-layered-material-seen-by-the-rays](2026-12-30-rtx-3070-ti-layered-material-seen-by-the-rays.md)).
The lot reads the normal maps of the layers at the hit (graphics doc `63-layered-materials.md` § What the rays see,
The normal maps at a hit). Is the relief a mirror shows the relief the raster draws, turned the same way, for a
layer read on the coordinates and for a triplanar one; does a terrain's ray-tracing proxy give the frame; what
does it change on the shipped ground, and what does it cost on the 8 GB card?

## Setup

- Release, window-less (1280 × 720), its own ports, journal, configuration, cache and CEF folders, the settings
  never written. Exposure pinned (f/8, 1/250 s, ISO 100) for every picture.
- **The proof** (17 launches under the validation layer, "Insert instance layer" read; another session's
  instance could be open beside: functional pictures, no timing): a data directory of the test with
  - a normal map of 60 round bumps and hollows, 1024², tileable, Khronos convention (+Y up), the steepest lean
    2.18;
  - two store materials, grey 0.5, roughness 1, the one with that map at scale 1, the other without;
  - four layered materials of ONE layer: {with, without} × {on the coordinates, `Repeat` 3; triplanar,
    `TileMetres` 1.5}, each on a sphere of 1.5 m of radius with tangents;
  - a polished box (albedo 0.95, metalness 1, roughness 0.01).
- **The control**: the same binary launched with a temporary probe (an environment variable; removed before the
  gate) which keeps `LayeredResource::collectRTArrayTextures()` from naming the normal array: its slot stays
  "none" and the hit takes the geometry's normal, as before the lot.
- **The mirror against the raster**: the testbed's `reflexion-debug subject=cube`, the sphere at (4, 2, 6). One
  launch per material: first the sphere alone, seen by the raster from (11, 1.6, 7) — the image of the eye behind
  the mirror's plane x = 10 — then the box added at (11.5, 1.5, 6) and the sphere seen in its face from
  (9, 1.6, 7). Four pictures averaged per view. Each pixel which shows the sphere is carried to its point of the
  sphere (through the mirror for the second view; the rim left out); the luminance is binned by the normal of the
  sphere (cells of 0.04) and the two views compared per cell on what the relief adds (bumps minus no map).
- **The terrain**: the testbed's `terrain day-duration=100000,forest=false,clouds=false`, a box of 6 m at
  (−6, 307.92, −16), two poses; (a) its ground replaced by one layer of the bump material (`Repeat` 1: a tile of
  8 m), `start-phase=12`; (b) the shipped ground at `start-phase=25` with the box at roughness 0.03 and at 0.01,
  and at `start-phase=6` at 0.01.
- **The cost**: `terrain day-duration=100000,start-phase=25,forest=false`, no validation layer, the GPU
  profiler on in the settings copy, the four poses of the wetness' cost (shore, band, mid, down), at each the
  frames rendered over three windows of 8 s and `getGPUTimings()` reset at the pose. Compared with the three
  launches of the earlier run taken the same morning. Nine launches; five discarded (below).

## Results

### The proof

Every one of the 17 launches: exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`, the journal closed properly.

The sphere, 19 888 pixels in each view, 2188 cells in common (1987 for the control):

| Layer | Mirror against raster, correlation (slope) | The sphere's left and right exchanged | Normal array not named: correlation | Deviation of what the relief adds in the mirror | The same, array not named |
|---|---|---|---|---|---|
| on the coordinates | +0.816 (0.539) | −0.217 | +0.013 | 21.15 of 255 | 0.47 |
| triplanar | +0.884 (0.544) | −0.049 | +0.001 | 19.39 | 0.30 |

- The raster's view, bumps minus no map: deviation 31.68 (coordinates) and 32.30 (triplanar); with the array
  named minus not named: 0.13 of deviation, 0.05 of mean difference.
- The terrain with the bump ground, pose "close", array named against not named: 67 927 pixels differ by more
  than 8 of 255, 66 986 of them in the box x 458 to 834, y 251 to 560 (the mirror's face), 941 elsewhere; the
  luminance deviation of that box 32.4 against 19.7; outside it the mean difference is 0.058. Pose "low": 11 616
  pixels.
- The shipped ground, array named against not named: roughness 0.03 at noon, mean difference 0.170 in the mirror
  and 0.096 on the raster grass beside it; roughness 0.01 at noon, 371 and 693 pixels over 8 of 255 at the two
  poses; `start-phase=6`, 57 and 119 (the pose lies in a hill's shadow at that hour).
- A first attempt put the mirror on the shaded side of the sphere (`reflexion-debug`'s own cube, 6030 pixels):
  what the relief adds there has a deviation of 1.32 in the mirror (0.24 with the array not named), and its
  correlation with the raster's view of the lit side is +0.054. Nothing can be read from it.
- 105 captures added by those launches, 105 proven and deleted.

### The cost

Frames per second, three windows per launch:

| Launch | shore | band | mid | down | Kept |
|---|---|---|---|---|---|
| before, 1 | 126.9 / 127.6 / 127.9 | 150.7 / 150.4 / 149.8 | 128.4 / 128.5 / 128.4 | 162.2 / 162.2 / 162.3 | yes |
| before, 2 | 125.2 / 126.2 / 126.4 | 149.0 / 149.0 / 149.0 | 128.0 / 128.0 / 128.0 | 160.8 / 160.8 / 160.8 | yes |
| before, 3 | 125.0 / 126.0 / 126.2 | 148.7 / 148.7 / 148.6 | 128.2 / 128.1 / 128.1 | 160.7 / 160.7 / 160.7 | yes |
| lot, 1 | 126.7 / 126.8 / 126.5 | 150.1 / 151.1 / 152.0 | 131.6 / 130.9 / 130.1 | 163.6 / 164.5 / 164.2 | yes |
| lot, 2 | 127.4 / 127.4 / 128.0 | 152.2 / 151.4 / 150.9 | 129.2 / 128.1 / 128.9 | 161.8 / 161.4 / 157.1 | yes |
| lot, 3 | 120.7 / 122.2 / 122.0 | 142.7 / 142.7 / 147.4 | 118.9 / 119.0 / 120.0 | 149.0 / 149.3 / 157.9 | no: a compilation started |
| lot, 4 to 6 | 112.7 to 127.1 | 135.2 to 147.5 | 108.2 to 128.3 | 146.2 to 163.0 | no: compilations on 32 then 16 cores |
| lot, 7 | | | | | no: the temporary file system full, other processes |
| lot, 8 | 125.5 / 122.1 / 125.6 | 150.7 / 149.6 / 149.1 | 129.3 / 129.3 / 129.0 | 162.0 / 162.1 / 161.9 | yes |
| lot, 9 | 127.4 / 126.9 / 126.5 | 149.7 / 150.0 / 150.2 | 129.6 / 129.6 / 129.8 | 161.5 / 148.4 / 154.5 | yes |

GPU time per pass, the average over a pose, milliseconds (before: three launches; lot: launches 1, 2, 8, 9):

| Pose | `RTREffect` trace, before | lot | median to median | Frame, before | lot | median to median |
|---|---|---|---|---|---|---|
| shore | 0.299 / 0.304 / 0.306 | 0.347 / 0.336 / 0.347 / 0.341 | +0.040 | 5.763 / 5.843 / 5.867 | 5.824 / 5.754 / 5.817 / 5.868 | −0.022 |
| band | 0.326 / 0.330 / 0.321 | 0.358 / 0.350 / 0.351 / 0.358 | +0.028 | 4.569 / 4.672 / 4.640 | 4.537 / 4.577 / 4.590 / 4.607 | −0.056 |
| mid | 0.215 / 0.210 / 0.215 | 0.248 / 0.238 / 0.263 / 0.249 | +0.034 | 5.946 / 5.973 / 5.983 | 5.854 / 5.887 / 5.904 / 5.900 | −0.080 |
| down | 0.128 / 0.129 / 0.129 | 0.128 / 0.129 / 0.152 / 0.128 | −0.001 | 4.152 / 4.201 / 4.206 | 4.035 / 4.152 / 4.246 / 4.085 | −0.082 |

- `RTGIEffect` trace, median to median: −0.006, −0.010, −0.006, +0.003. `IrradianceProbes`: −0.014 to −0.005.
- 5 captures per launch, proven and deleted; none left.

## Observations

- **The relief of a mirror is the raster's, the right way round**: +0.82 and +0.88 against −0.22 and −0.05 with
  the sphere's sides exchanged, and nothing (0.01, 0.00) without the normal array. The mirror shows about half
  the raster's contrast (slope 0.54): its own blur and tint, as for the colours in the earlier run.
- **A terrain's proxy gives the frame**: the bumps of a ground appear in the mirror, on the face and nowhere
  else.
- **The shipped ground of the testbed gains nothing one can measure at those poses**: its normal maps are finer
  than the footprint of a hit (a tile of 8 m, a relief of a few texels), and the level of detail a hit reads has
  smoothed them out. No gloss is taken from that lost relief (doc 63 § Known gaps).
- **A normal map shows where the sun does**: on a shaded side, under the sky alone, the relief is below the
  noise of the method. A proof of a normal map is lit by a directional light.
- **The cost is in the reflection trace alone**: +0.03 to +0.04 ms (+9 to +16 %) where a layered ground is
  reflected, nothing at the pose where none is; the frame and the frame rate do not move outside their noise.
- **The machine was not idle** (`idle: false`): a browser used about half a core during every launch kept; five
  launches were discarded for compilations and a full temporary file system. Launches 1 and 2 of the lot ran on a
  data directory of the test which lacked the store of the skeletons (five walkers without their feet stage,
  10 `[Error]` lines of that kind, away from the poses); launches 8 and 9 on the shipped data, 0 `[Error]`. The
  two pairs agree.
- The two sides of the cost are not one change apart: the animation lots integrated between them (feet, gaze)
  are in the lot's binary.

Not measured: a mirror which shows a layered ground over the whole screen; a mesh without tangents; the reduced
and the minimal profiles of the table of textures; macOS (no ray-traced lane), Windows, AMD.

## References

- Graphics doc `63-layered-materials.md` § What the rays see, § Proof, § Cost, § Known gaps;
  `06-6-bindless-textures-manager.md` (three arrays per layered material); `docs/reflection-pipeline.md`.
- The item `docs/todo/multi-layer-splat-material.md`, lot 3.
- The earlier run: [2026-12-30-rtx-3070-ti-layered-material-seen-by-the-rays](2026-12-30-rtx-3070-ti-layered-material-seen-by-the-rays.md).
- B. Golus, "Normal Mapping for a Triplanar Shader", 2017 (the whiteout bend shared by the raster and the hit).
