---
id: 2026-12-27-rtx-3070-ti-file-material-displace-wind-skin-instances
title: Materials written in a file - displace() in the wind, on one layer, on a skinned mesh, on instances, in a camera and in a probe
date: 2026-12-27
kind: validation
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads (36 MB of L3), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@e139d5fc + a bench added to three demos for this run, removed since
  emeraude-engine: develop@363d9b72 + the lot this run verifies, not committed at the time of the run
  emeraude-base: develop@be18a82 + the lot this run verifies, not committed at the time of the run
idle: false (functional runs, up to two instances side by side; no figure here is a duration)
supersedes: []
tags: [materials, saphir, displacement, wind, skinning, instancing, render-to-texture, motion-vectors]
---

# Materials written in a file - displace() in the wind, on one layer, on a skinned mesh, on instances, in a camera and in a probe

## Goal

The five cases [the first run](2026-12-24-rtx-3070-ti-file-material-displace.md) left out: is the object moved by `displace()` still the picture of the same object really moved, and do its motion
vectors follow it?

## Setup

- `--window-less` (1280×720), validation layer loaded, exposure pinned (f/8, 0.004 s, ISO 100), the scene in a pause but for the motion vectors.
- `displace()`: `d.position += uLift.xyz + uShake.xyz * sin(i.time * 12.0);` with a tint which shows where the material is. In one launch: at rest twice (the noise), lifted by the function,
  then the function at 0 and the node really moved by the same distance.
- A figure is the mean absolute difference per channel out of 255 **in a box around the object**, then the share of the pixels beyond 8 levels in that box.
- `light-and-shadow-debug` with a tree and palms of two layers in the wind, four crates and small trees in one `MultipleVisuals`; `animation-debug` with a skinned model, still then playing a clip;
  `offscreen-rendering` with a surveillance camera (a 2D render to texture) and a reflection probe (a cubemap), read by `dumpRenderTarget()`.

## Results

| Case | Lane | Noise | Lifted against at rest | Lifted against really moved |
|---|---|---|---|---|
| Tree, wind, both layers | screen-space | 0.118, 0.00 % | 19.958, 44.17 % | 0.857, 1.53 % |
| | `None` | 0.715, 0.67 % | 20.602, 44.05 % | 0.201, 0.73 % |
| Palm, wind, both layers | screen-space | 0.061, 0.00 % | 23.548, 35.14 % | 0.806, 2.75 % |
| | `None` | 0.213, 0.02 % | 25.528, 34.57 % | 0.133, 0.23 % |
| Skinned model, still | screen-space | 0.090, 0.01 % | 25.945, 40.16 % | 0.134, 0.21 % |
| | `None` | 0.076, 0.02 % | 30.576, 39.33 % | 0.113, 0.19 % |
| Skinned model, a clip stopped by the pause | screen-space | 0.126, 0.01 % | 27.354, 37.49 % | 0.134, 0.09 % |
| Crates, instanced | screen-space | 0.209, 0.02 % | 38.544, 78.42 % | 0.256, 0.06 % |
| | `None` | 0.198, 0.10 % | 43.132, 67.35 % | 0.163, 0.02 % |
| Surveillance camera, 1024² | `None` | 0.000 | 6.134, 2.51 % | 0.338, 0.13 % |
| Reflection probe, face +X | `None` | 0.000 | 11.317, 6.32 % | 0.705, 0.39 % |

- One displaced layer beside a plain one: only the bark rises, the leaves stay (looked at).
- The small trees of the `MultipleVisuals`: at the same place, their leaves apart (2.7 to 3.1): the scene ran for one tick of wind between the two captures.
- **Motion vectors** (temporal anti-aliasing on, its `DebugView` 1: blue = the length of the reprojection), the function shaking the object by 0.25 to 0.35 m: the tree, the palm, the crates and the skinned model,
  still or playing its clip, turn blue as a whole; a palm without the function stays uncoloured, and all of them once the shake stops.
- 0 `VUID-` in every run, one `[Error]` line (no audio input device with the sound sent nowhere).

## Observations

- In the wind, the screen-space lane leaves 0.8 where the lane without effects leaves the noise: the geometry is right, an effect differs. Not isolated: the crates stood at another place in the
  two pictures of that launch, which changes the light they send around them.
- What is left in the camera and in the probe is the tilt of the crates which had fallen on uneven ground: lifted along their own axis, moved along the world's.
- ⚠️ Compare a skinned model in a lane without rays: the rays see the undisplaced geometry (topic 46 § Known gaps), and the ray-traced lane gives 0.79 over the whole picture for that reason.
- ⚠️ An instanced entity moved during a pause is not drawn at its new place before the scene runs again: item `instances-moved-in-a-pause-are-not-drawn`. One tick was run between the two pictures.
- ⚠️ A probe is suspended while a reflection effect of the screen runs (`setSuspendableByPostProcessReflections()`): it only shows a change in the lane `None`.
- Not run: macOS, Windows, AMD.

## References

- Topic doc `docs/subsystems/graphics/46-materials-written-in-a-file.md` § *Moving the vertices*.
