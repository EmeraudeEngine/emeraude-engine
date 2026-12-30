---
id: 2026-12-30-multi-layered-parallax-of-the-layers
title: The parallax of the layers of a layered material, proof against the relief as geometry and cost, with and without mesh shader
date: 2026-12-30
kind: measurement
machines:
  - hardware: "Intel Core i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
  - hardware: "the same machine, its Intel UHD Graphics 770 forced (no mesh shader)"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'Intel(R) Graphics (RPL-S)' (Integrated GPU device, vendor 0x8086, device 0xa780), driver 'Intel open-source Mesa driver' (Mesa 25.0.7-2+deb13u1), driver version 25.0.7, Vulkan 1.4.305."
build: Release
heads:
  projet-alpha: main@a40c0549
  emeraude-engine: develop@5657b8a2 + the working tree of the lot ("before": develop@5657b8a2)
  emeraude-base: develop@c5064f5
  projet-alpha.data: main@35623a5
idle: false
supersedes: []
tags: [measurement, materials, layered-material, relief, parallax, mesh-shader, terrain, cost, intel-igpu]
---

# The parallax of the layers of a layered material, proof against the relief as geometry and cost, with and without mesh shader

## Goal

The stack of a layered material gets a parallax: one march over the relief its layers dig, mixed by the shares of
the picture. Does it draw the relief the geometry draws, where the geometry does not (a device without mesh
shader, the band between 4 and 1 pixel of depth); does a stack without relief keep its programs; and what does it
cost?

## Setup

- `terrain`, `--demo-options forest=false,start-phase=25,day-duration=100000`, window-less (1280 × 720), its own
  configuration, cache and CEF folders, the exposure pinned for the pictures.
- The count of steps: the stack of the demo gives no `ParallaxIterations`, so the setting
  `Core/Graphics/Texture/POMIterations` (4). Copies of the data directory which differ by `TerrainLayers.json`
  alone set the key to 0, 16, 64, 65, −1, `"deep"` and 4.5, and one sets every `ReliefDepth` to 0 ("flat").
- The device without mesh shader: `Core/Video/VulkanDevice/ForceGPU = "Intel(R) Graphics (RPL-S)"`.
- Proof runs: under `VK_LAYER_KHRONOS_validation`, nine poses at 1.2 to 2 m over the ground (mud, mud border, mud
  from above, far mud, gravel bed, rock slope, far rock, grass, sand).
- "Before": the same heads without the working tree of the lot, built Release in a second tree.
- Cost, first series: no validation layer, `Core/Graphics/GPUProfiler/Enabled`, five poses (grass, mud, rock slope,
  the slope from farther, 200 m up), three windows of 8 s per pose after 6 s, the statistics cleared at each pose.
  Twelve launches: before × 3, 4 steps × 3 and 0 steps × 2 on the RTX 3070 Ti, 0 steps × 2 and 4 steps × 2 on the
  Intel GPU.
- Cost, second series (the regimes): fifteen short launches alternated on the RTX 3070 Ti (before × 6,
  4 steps × 6, 0 steps × 3), two poses (mud, grass), two windows of 8 s.
- The machine: a desktop in use. First series: load average 0.69 to 3.86, no compiler, a browser at about 14 % of
  the GPU. Second series: load average 1.25 to 11.35 (falling from a build ended before it), a browser at 11 to
  30 % of the GPU at rest, and a compiler seen on 9 of 96 samples (20:51 to 20:54, one to four processes: during
  the second triplet of launches). Hence `idle: false`.
- ⚠️ Found after the series: another session ran the commit gate in the same checkout from 20:53:59 (a build,
  then cppcheck until after the series: load average up to 10). Its build RELINKED the engine library and the
  application of the lot's tree at 20:54:06, with an uncommitted change of its own to a MIDI file-format header of
  emeraude-base. So the launches of the lot from "0 steps 2" on ran that binary, and ran beside the analysers. The
  "before" tree was not touched. The set of shader binaries of the lot is the same before and after the relink.

## Results

### Proof

Every launch of the run: exit 0. Under the validation layer: 0 `VUID-`, 0 `UNASSIGNED-`; 0 `[Error]` except in the
three refusals.

RTX 3070 Ti, journal: "mesh-shading detail window enabled, a relief of 240 mm as geometry up to 48 m at most".
Pixels beyond 16 of 255 between 4 steps and 0 steps, of 921 600: 0 at the near poses, 2 268 on the rock slope
(rows 302 to 546), 52 on the far rock, 16 along the gravel bed.

Intel GPU, journal: "no detail window, the device has no mesh shader. The CDLOD draws the whole ground, its relief
is the parallax of the material." 128 000 to 275 000 pixels beyond 16 between 4 steps and 0 steps, at every pose.

Mean absolute difference (of 255) between the lower half of the Intel picture and the same pose on the RTX
3070 Ti, where the relief is geometry:

| Pose | 0 steps | 4 steps | 16 steps |
|---|---|---|---|
| mud | 9.364 | 3.369 | 3.348 |
| mud, border with the grass | 9.476 | 3.165 | 3.228 |
| gravel bed | 13.026 | 6.059 | 6.028 |
| rock slope | 15.606 | 5.891 | 5.900 |
| mud from above | 8.092 | 2.706 | 2.705 |
| grass | 14.122 | 7.788 | 7.838 |

Shader binaries of the demo (names: a hash of the generated GLSL), before against the lot: the flat ground, 172
names, 172 common; the demo's ground, 187 names, 125 common, 62 changed.

The key: 64 and 4.5 accepted (0 `[Error]`); 65, −1 and `"deep"` refused: "[Error] … The layered material
'Grounds/TerrainLayers' is refused: its 'ParallaxIterations' is …" (the wording of that day, changed since to "a
count from 0 to 64"), 26 `[Error]` lines, the terrain logs "unable to load its detail window, the CDLOD draws the
whole ground", exit 0, 0 `VUID-`.

### Cost, Intel GPU (medians of two launches; the two within 0.1 ms)

| Pose | Frames per second, 0 → 4 steps | ScenePass (ms) |
|---|---|---|
| grass | 12.8 → 12.4 | 15.575 → 17.953 |
| mud | 11.5 → 11.4 | 19.794 → 21.111 |
| rock slope | 9.7 → 9.4 | 25.477 → 30.470 |
| rock slope, farther | 9.8 → 9.6 | 26.845 → 29.729 |
| 200 m up | 9.9 → 9.8 | 36.389 → 36.380 |

### Cost, RTX 3070 Ti, first series (ScenePass avg, ms, per launch)

| Pose | Before 1, 2, 3 | 4 steps 1, 2, 3 | 0 steps 1, 2 |
|---|---|---|---|
| grass | 1.695 (median) | 1.814, 1.341, 1.285 | 1.742 (median) |
| mud | 1.718, 1.741, 1.753 | 1.867, 1.111, 1.076 | 1.784, 1.792 |
| rock slope | 2.020, 2.057, 2.022 | 2.309, 1.906, 1.897 | 2.112, 2.091 |
| rock slope, farther | 1.887 (median) | 2.179, 1.883, 1.844 | 1.977 (median) |
| 200 m up | 2.103 (median) | 2.146, 2.162, 2.147 | 2.242 (median) |

Frames per second, medians: before 129.6 / 126.6 / 114.1 / 118.5 / 130.6; 4 steps per launch: grass 126.1, 134.2,
137.4; mud 123.7, 136.2, 139.9; rock 110.6, 114.5, 116.7; farther 115.5, 118.5, 118.3; 200 m up 131.3, 130.4,
131.4; 0 steps 127.9 / 125.3 / 113.9 / 117.5 / 129.9. Shadow maps: 2.27 to 2.39 ms on every side at eye height.

### Cost, RTX 3070 Ti, second series (per launch, in the order run)

| Launch | ScenePass mud (ms) | ScenePass grass (ms) | Shadow maps, mud (ms) | Frames per second, mud | grass |
|---|---|---|---|---|---|
| before 1 | 1.775 | 1.730 | 2.417 | 127.2, 127.2 | 129.3, 129.6 |
| 4 steps 1 | 1.103 | 1.278 | 2.346 | 137.7, 138.7 | 137.0, 138.0 |
| 0 steps 1 | 1.789 | 1.740 | 2.370 | 124.8, 125.2 | 127.5, 127.7 |
| before 2 | 1.742 | 1.678 | 2.402 | 126.2, 126.4 | 127.9, 129.1 |
| 4 steps 2 | 1.793 | 1.772 | 2.377 | 124.0, 125.3 | 127.6, 126.7 |
| 0 steps 2 | 1.059 | 1.274 | 2.378 | 131.0, 136.9 | 130.7, 129.2 |
| before 3 | 1.796 | 1.756 | 2.420 | 118.3, 124.2 | 125.2, 125.7 |
| 4 steps 3 | 1.133 | 1.291 | 2.429 | 136.1, 135.9 | 133.2, 129.9 |
| 0 steps 3 | 1.787 | 1.762 | 2.406 | 124.4, 125.5 | 127.6, 127.9 |
| before 4 | 1.735 | 1.703 | 2.403 | 127.8, 127.9 | 129.6, 129.0 |
| 4 steps 4 | 1.086 | 1.293 | 2.357 | 138.7, 139.0 | 136.3, 136.5 |
| before 5 | 1.024 | 1.245 | 2.382 | 140.0, 139.7 | 136.6, 136.9 |
| 4 steps 5 | 1.097 | 1.291 | 2.366 | 139.1, 139.2 | 135.1, 135.7 |
| before 6 | 1.732 | 1.685 | 2.380 | 125.5, 125.9 | 127.7, 128.1 |
| 4 steps 6 | 1.809 | 1.757 | 2.364 | 125.2, 125.3 | 126.3, 127.0 |

Every launch of one side loaded the same set of shader binaries (one hash of the sorted names per side: the 4 steps
and the 0 steps share theirs).

## Observations

- **4 steps are enough**: 16 bring nothing measurable (the five bisections and the linear crossing).
- **Two regimes of the scene pass, from launch to launch, in the binary of before too** ("before 5"): about 1.05
  or 1.75 ms on the mud. Same picture (0 pixel beyond 4 of 255 between two launches of the two regimes), same list
  of profiler zones, same shader names, same journal but for counts of staging releases. Low regime: 1 launch of
  9 before, 7 of 14 with the lot (the two series). The first series alone suggested the lot made the pass FASTER:
  it compared two regimes. Cause not found.
- Inside a regime the lot costs about 0.05 ms of scene pass at eye height on the mud and the grass, the march
  0.01 to 0.04 ms of it; on the rock slope about 0.3 ms from one launch only.
- Neither the other session's gate nor its relink decided the regime: both regimes are seen before 20:54 (launch
  "4 steps 1" low, "before 1" high) and after it, on both trees. The GPU zone times of the launches run beside
  the analysers are those of the launches run before them (before: 1.775 and 1.742, then 1.735 and 1.732); the
  frames per second of that part are not to be trusted to the unit.
- A cost series must not run from a tree another session may build: the launches of the lot ran from the shared
  tree. A copy of the binary folder, or a tree of the series' own, would have kept it apart.
- The captures folder: back to its content of before for this run's files; 13 pictures created between 20:29 and
  20:32 by something else were left untouched.

## References

- Graphics doc 63 § The parallax of the layers, § Proof, § Cost, § Known gaps.
- Item `multi-layer-splat-material` (step 5).
- Earlier runs: `2026-12-30-rtx-3070-ti-layered-relief-as-geometry` (the geometry this parallax completes),
  `2026-12-30-multi-layered-relief-as-geometry-on-macos-and-windows`.
