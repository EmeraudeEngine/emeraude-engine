---
id: 2026-12-30-rtx-3070-ti-layered-material-seen-by-the-rays
title: The layered material seen by the rays — the rule, the masks and the wetness at a hit, and their cost
date: 2026-12-30
kind: measurement
machines:
  - hardware: "Intel Core i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@2c8b298f
  emeraude-engine: develop@22484b07 + the working tree of the lot
  emeraude-base: develop@c45924c
  projet-alpha.data: main@4d4015e
idle: true
supersedes: []
tags: [measurement, validation, materials, layered-material, ray-tracing, reflections, global-illumination, probes, terrain, bindless]
---

# The layered material seen by the rays — the rule, the masks and the wetness at a hit, and their cost

## Goal

A ray which hit a layered material saw a grey dielectric. The lot gives the three programs of the rays (the traced
reflections, the diffuse bounce, the probes) the stack itself: a table per material and per scene, a sixth entry of
the bindless table of textures for the array textures, one shared text which lays the stack at a hit (graphics doc
`63-layered-materials.md` § What the rays see). Does a hit lay the SAME stack as the raster and as the C++ twin of
the rules, with the painted masks and the wetness, without a validation error, and what does it cost on the 8 GB
card?

## Setup

- Release, GCC, the validation layer `VK_LAYER_KHRONOS_validation` proven inserted for every launch but the cost
  ones, window-less (1280 × 720), the ray-traced lane selected (`RTGIEffect`, `RTREffect`, `RTAOEffect`,
  `RTContactShadows`), settings never written, folders of its own for the configuration and the caches.
- Every picture at a pinned exposure (`Camera.setExposure`, f/8, 1/250 s, ISO 100), the pose re-applied before it,
  taken 20 s after the scene is laid.
- Test data added for the run (`--add-data-directory`), none of it shipped: materials `LayerProof/TwinMirror` (the
  six flat-colour layers and four noises of the C++ twin's proof, scaled to a sphere of 1.5 m of radius),
  `GreenOverRed` and `RedOverGreen` (two flat layers, the rule exchanged), `WetTwin` (one flat layer of porosity 1,
  a wetness `HeightAboveWater` up to 5.9 m with a noise of amplitude 0.5), `Mirror` (a standard material: albedo
  0.95, roughness 0.03, metalness 1); a box of 3 m carrying `Mirror`; an image `LayerProof/Checker` (4097², its red
  channel a checker of 16 m squares).
- The twin: `Core.RendererService.getLayeredMaterialLayersAt(material, x, y, z, nx, ny, nz[, waterLevel, waveHeight])`,
  asked at the point of the sphere each pixel shows (the ray of the pixel, reflected on the mirror's plane for a
  pixel of the reflection).
- The rule test: `reflexion-debug` with `subject=cube`, the sphere at (4, 2, 6), the eye at (−4, 1.655, 6); the
  mirror is the polished face of the demo's cube at z = 1.25. A pixel's class is the dominant channel of
  (pixel − background), the background being the median of the face's pixels which reflect the sky beside the
  sphere's picture.
- The terrain tests: the testbed's `terrain` with `day-duration=100000,start-phase=25,forest=false,clouds=false`,
  the mirror box at (−6, 307.92, −16) scaled by 2, the eye at (−6, 310.92, −7) looking at (−6, 308.42, −16); the
  wetness sphere at (−636, 205.2, −124) with a mirror box at (−640, 205, −130), the sea at 200 m.
- The bounce test: `reflexion-debug`, a sphere of 2.5 m of radius at (9, 2.6, 6), the floor read under it.
- The cost: the same binary WITHOUT the validation layer, the GPU profiler on, the shipped layered ground of
  `terrain`, the four poses and the protocol of the wetness run (`2026-12-29-rtx-3070-ti-layered-material-wetness`:
  windows of 8 s per pose), three launches. The side of before: the three launches of the plane noise of the run
  `2026-12-30-rtx-3070-ti-layered-material-volume-noise`, taken earlier the same day on the binary of before. The
  machine: a desktop with a browser, load average under 1, no build, no other instance.

## Results

Every validated launch: exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]` line, "Log file closed properly", no
"Unable to compile"; the pictures copied, then deleted from the captures folder, each proven by its sha256 (none
left).

### The rule at a hit against its C++ twin

| What is read | Points | Agree with the twin | Control (left and right exchanged) |
|---|---|---|---|
| The sphere seen directly | 3854 | 99.66 to 99.74 % | |
| The sphere in the mirror | 1510 | 84.4 % | 47.6 % |
| The sphere in the mirror, the reflection program built with the means in place of the slices | | 84.3 % | |

The misses of the mirror by distance to the nearest border the twin predicts:

| Distance | under 3 px | 3 to 5 | 5 to 8 | 8 to 12 | beyond 12 |
|---|---|---|---|---|---|
| Agree | 61 % | 86 % | 94 % | 99.3 % | 100 % |

The first reading of the mirror, by the dominant channel of the raw pixel, agreed at 36 %: the polished face lays a
bluish veil over what it reflects.

### The slices and their means

The reflected ground of `terrain` in the mirror box, the zone of the mirror (190 × 320 pixels), 0 to 255:

| Reflection program | Mean (R, G, B) | Standard deviation |
|---|---|---|
| The slices (the lot) | 92.8, 111.0, 43.8 | 12.5, 12.9, 6.9 |
| The means in place of the slices (a temporary build, removed) | 93.8, 112.0, 44.2 | 9.2, 9.8, 6.0 |
| The slices, after the programs were cut in two constants | 92.8, 111.0, 43.8 | 12.5, 12.9, 6.9 |

The whole picture before and after the cut: a mean absolute difference of 0.35 of 255 (another launch).

### The painted masks at a hit

`terrain paint=LayerProof/Checker` against the unpainted terrain, the same pose: the painted squares appear in the
mirror as two zones with straight edges; outside them the reflection is unchanged. Read on the pictures, not counted.

### The wetness at a hit

Wet or dry by brightness, on the lit upper part of the sphere (normal Y above 0.15):

| What is read | Points | Agree with the twin | Control (exchanged) |
|---|---|---|---|
| The sphere seen directly | | 92.1 % | 52.6 % |
| The sphere in the mirror | 2450 | 89.7 % | 83.7 % |

The wet border stands at the same height on the sphere and in its reflection.

### The diffuse bounce

The floor under the sphere, green over red minus red over green, 0 to 255:

| Zone | R | G | B |
|---|---|---|---|
| The band under the sphere | −2.93 | +1.36 | −0.39 |
| The whole lower floor | −1.75 | +0.55 | |

The two pictures taken before the sphere is added are equal within 0.01.

### The cost

Frames per second, three launches each:

| Pose | Before | With the layers at the hits |
|---|---|---|
| shore | 127.7, 126.2, 127.0 | 127.6, 126.2, 126.0 |
| band | 151.1, 149.3, 150.4 | 150.4, 149.0, 148.7 |
| mid | 129.0, 127.7, 129.7 | 128.4, 128.0, 128.1 |
| down | 161.8, 160.3, 162.2 | 162.2, 160.8, 160.7 |

GPU zones, the difference over the four poses: `Frame` +0.03 to +0.10 ms; `IrradianceProbes` +0.064 to +0.082 ms
(about 0.29 ms before, 0.36 ms after); `RTREffect` trace −0.006 to +0.047 ms; `RTGIEffect` trace +0.002 to
+0.022 ms; `TLASBuild` unchanged.

### The length of the programs

Once their pieces are joined: the reflection program 89542 bytes and the bounce program 76321 with the stack, over
the 65535 a compiler must take (clang refuses them under `-Woverlength-strings`; GCC says nothing). Cut in two
constants each: 28742 + 60802 and 29004 + 47318; the probes' trace program is 58223 in one piece.

## Observations

- The rule at a hit is the twin's: beyond 8 pixels from a border the reflection agrees at 99 % and more. What the
  mirror loses is at the borders, and the same loss shows with a standard material on the ground (`ground=mud`): it
  is the blur of the reflection pipeline, not the stack.
- The mirror's exchanged control of the wetness test is high (83.7 %): by brightness the method separates poorly
  in a reflection; the border's height is the proof there, the count only says nothing contradicts it.
- The bounce test moves the floor by 1 to 3 levels of 255: small, of the right sign in both channels, and absent
  without the sphere. It does not separate the bounce program from the probes.
- The sky of `terrain` at `start-phase=25` is dark brown in these pictures. Not looked into; not part of the lot.
- A terrain is hit on its ray-tracing proxy, sunk by the relief depth: the height above the water a hit computes
  is lower than the drawn surface's by that much. Not measured.
- The side of before of the cost is not the same day's binary minus this lot alone: three commits of animation
  code lie between the two.
- One launch of the series was refused by the harness because another instance of the application was running on
  the machine; it was run again once that instance had ended. The last functional launch (after the cut of the
  programs) ran beside such an instance: its picture is compared for its mirror zone only, no timing was taken.
- Not run: macOS (no ray-traced lane; the sixth entry of the bindless table on MoltenVK), Windows, AMD; a
  reflection at a grazing angle; a mirror which shows a layered ground over the whole screen, for the cost.

## References

- Item `docs/todo/multi-layer-splat-material.md` (What remains, 3).
- Graphics docs `63-layered-materials.md` § What the rays see, § Proof, § Cost; `64-heightfield-masks.md`;
  `06-6-bindless-textures-manager.md` (binding 5); `docs/reflection-pipeline.md`.
- `docs/caution-points.md` § *MSVC caps a single string literal* (the joined limit).
- Earlier runs: `2026-12-29-rtx-3070-ti-layered-material-rules-in-cpp` (the twin's sphere, seen directly),
  `2026-12-29-rtx-3070-ti-layered-material-wetness`, `2026-12-30-rtx-3070-ti-layered-material-volume-noise`.
