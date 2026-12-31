---
id: 2026-12-31-rtx-3070-ti-ground-and-detail-window-draw-order
title: The two regimes of the scene pass over a terrain are the draw order of the ground and of its detail window
date: 2026-12-31
kind: ab
machines:
  - hardware: "Desktop, Intel Core i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (mesh shader: the terrain draws its detail window)"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@adf95710
  emeraude-engine: develop@72558673 with a throwaway probe in Scene.rendering.cpp (the first series); the same without the probe and with the change which carries this file (the second series)
  emeraude-base: develop@48ac427 (the first series); develop@eaef976 with one line of CMake which concerns MSVC alone (the second)
  projet-alpha.data: main@35623a5
idle: false
supersedes: []
tags: [ab, measurement, validation, scenes, render-lists, terrain, mesh-shader, overdraw, defect]
---

# The two regimes of the scene pass over a terrain are the draw order of the ground and of its detail window

## Goal

The scene pass of the demo `terrain` cost one of two prices from one launch to the next, with the same picture
(graphics doc 63 § Cost; runs `2026-12-30-multi-layered-parallax-of-the-layers` and
`2026-12-30-multi-layered-parallax-on-macos-and-windows`): on the mud 1.02 to 1.13 ms or 1.72 to 1.87 ms. Only the
devices which draw the terrain's mesh-shading detail window showed it. What decides the regime of a launch, and does
sorting the ground at the edge of its detail window remove the slow one?

## Setup

`./projet-alpha --load-demo terrain --demo-options forest=false,start-phase=25,day-duration=100000
--disable-settings-autosave --enable-log=<scratch> --config-directory=<scratch> --cache-directory=<scratch>
--cef-cache-directory=<scratch> --enable-remote-console=7780 --enable-mcp=17779 --set-vk-layers= --window-less`, a
settings copy with `Core/Graphics/GPUProfiler/Enabled=true`. No validation layer in the cost launches. Journal:
"Terrain 'TerrainSceneFloor': mesh-shading detail window enabled, a relief of 240 mm as geometry up to 48 m at most,
by its size on the screen."

Free fly, three poses, each held 6 s, the profiler's statistics cleared, then the average of the zone `ScenePass` over
8 s (`Core.RendererService.getGPUTimings()`): `grass` (eye height at (0, 0), looking at (12, 4)), `mud` (eye height at
(70, -25), looking at (82, -31)), `high` (200 m above (0, 0): nothing hides anything, the control).

**First series, the probe.** A throwaway change in `Scene::populateRenderLists()`: with the environment variable
`EM_PROBE_GROUND_ORDER=d` the ground is inserted at 64 m and its detail window at 0 (the window drawn first); with `g`
the reverse; without it nothing is forced. In every case one trace line gives, for the ground and for the window, the
low 16 bits of the addresses of their material and of their geometry, the hash of the material's layout, and the two
instance flags of the key. Order: d, g, d, g, then four launches without the variable.

**Second series, the change.** The probe removed; the ground sorted at the edge of its detail window
(`GroundLevelInterface::nearestDrawnDistance()`). Eight launches, nothing forced; then one launch with
`--set-vk-layers=VK_LAYER_KHRONOS_validation`, the exposure pinned (11, 0.008, 100) and a picture at the twelve poses of
the run `2026-12-31-multi-layered-parallax-shares-of-the-march`.

**The machine was NOT at rest**: other work compiled during both series (load average 2.6 to 37.7 over 32 threads), and
other instances of the application started on the same graphics card during some launches. The launches concerned are
named below. The gap between the regimes (0.5 to 0.8 ms) is far above what the load moves at the eye-height poses of a
launch alone on the card; the pose `high` is not.

## Results

**First series** (`ScenePass`, average, ms). In every launch the two have the same material, the same layout hash
(11354), lit, no model vertex buffer: the same pipeline bits and the same distance band (both inserted at 0), so the
address of the geometry decides.

| Launch | Forced | Geometry of the ground / of the window (low 16 bits) | Drawn first | grass | mud | high |
|---|---|---|---|---|---|---|
| 1 | window first | 30048 / 49248 | window | 1.278 | 1.082 | 9.908 ¹ |
| 2 | ground first | 40992 / 42384 | ground | 1.772 | 1.907 | 4.165 ¹ |
| 3 | window first | 41072 / 40384 | window | 1.324 | 1.127 | 2.307 |
| 4 | ground first | 58272 / 61360 | ground | 1.783 | 1.858 | 2.261 |
| 5 | no | 52416 / 22272 | window (smaller address) | 1.283 | 1.097 | 2.236 |
| 6 | no | 44480 / 52992 | ground (smaller address) | 1.795 | 1.884 | 2.264 |
| 7 | no | 51776 / 35776 | window | 1.303 | 1.118 | 4.514 ¹ |
| 8 | no | 58272 / 54144 | window | 1.297 | 1.092 | 2.153 |

¹ another instance of the application ran on the card at that moment (two at the end of launch 1, one at the end of
launch 2): not a figure of this run.

Eight launches of eight: the window first gives 1.08 to 1.13 ms on the mud and 1.28 to 1.32 ms on the grass; the ground
first 1.86 to 1.91 ms and 1.77 to 1.80 ms. Without a forced order, the smaller address of the two geometries is drawn
first, and names the regime four times of four. At 200 m up the launches alone on the card stay within 2.15 to 2.31 ms
whatever the order.

Each launch: the application exits 0, 0 `[Error]` line, the journal closed properly. No picture taken.

**Second series** (`ScenePass`, average, ms):

| Launch | grass | mud | high | Other instances on the card |
|---|---|---|---|---|
| 1 | 1.317 | 1.089 | 2.273 | none |
| 2 | 1.293 | 1.098 | 2.263 | none |
| 3 | 1.306 | 1.115 | 2.385 | none |
| 4 | 1.339 | 1.094 | 2.133 | none |
| 5 | 1.303 | 2.568 ¹ | 4.572 ¹ | three at its end |
| 6 | 1.296 | 2.478 ¹ | 6.301 ¹ | two at its end |
| 7 | 1.334 | 1.105 | 4.464 ¹ | two at its end |
| 8 | 2.513 ¹ | 1.185 | 2.295 | one at its start (the card at 6 % before the launch) |

¹ shared card: neither regime (the slow one is 1.77 to 1.80 ms on the grass, 1.86 to 1.91 ms on the mud), not a figure of
this run.

On the launches alone on the card at the pose: grass 1.29 to 1.34 ms in seven of seven, mud 1.09 to 1.19 ms in six of
six. No launch in the slow regime. Without the change one launch in two is (this run: 1 of 4 unforced; the runs of
2026-12-30: 8 of 9 for one binary, 7 of 14 for another on this machine, 8 of 15 under Windows).

**The picture does not change.** The validation launch: exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]`, the layer
inserted, the journal closed properly, twelve pictures, twelve deleted from the captures folder, none left. Against the
pictures of the published binary on the same device (the launch `final-rtx` of the run of the shares), mean absolute
difference of the lower half, in levels of 255: 0.09 to 0.20 at the nine land poses (two launches of one binary: 0.1 to
0.4). At the three shore poses the sea moves (40.07, 66.59 and 12.99; two launches of one binary: 41.75, 64.35 and
28.61); on the crop of grass and sand of `shore-low` ((0,330)-(320,570)) 0.84, against 0.58 to 0.67 between three older
launches of that device, the excess on the same rows 225 to 238 in each.

## Observations

- **The cause**: `RenderBatch::createStateSorted()` orders two standard opaques of the same pipeline bits and the same
  distance band by the low 16 bits of the address of their material, then of their geometry. The ground of a terrain
  and its detail window share the material and were both inserted at a distance of 0: the heap decided, at each launch,
  which was drawn first. There is no depth pre-pass: the ground drawn first is shaded where the relief of the window,
  nearer, then hides it; a third of the scene pass at eye height, nothing from above.
- The scenes doc 15 said that the address order "shows only at exact coplanarity". It also shows in the COST, wherever
  two opaques of one band hide one another.
- A measurement on a machine which shares its card is read launch by launch: three launches of sixteen gave figures of
  neither regime. The figures at rest are to be taken on another machine.
- Not done here: the same series on a second device (Windows, RTX 3500 Ada) at rest; the far edge case (a camera outside
  its window against the border of the grid: both at 0 again).

## References

- Scenes doc 15 § *The ground and its detail window*; graphics doc 63 § Cost; `docs/caution-points.md` § *Scenes — two
  costs for one picture, from one launch to the next*.
- Owner decision 2026-12-31: "A : sol à sa vraie distance" (against stable identifiers in the key of every opaque, and
  against a depth pre-pass).
- Earlier runs: `2026-12-30-multi-layered-parallax-of-the-layers`, `2026-12-30-multi-layered-parallax-on-macos-and-windows`.
