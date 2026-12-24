---
id: 2026-12-24-rtx-3070-ti-animated-sprite-one-traced-quad
title: An animated sprite traced as 120 coincident quads, against one
date: 2026-12-24
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@82c34272
  emeraude-engine: develop@953c96a2 (reference), the same with the instrument below (one quad)
  emeraude-base: develop@f6567fb
idle: false (no other instance of the application at any sampled state; the machine's load was not recorded)
supersedes: []
tags: [ray-tracing, sprite, blas, alpha-test, performance]
---

# An animated sprite traced as 120 coincident quads, against one

## Goal

The item `rt-sprite-trace-cost` measured on 2026-09-26 that one burning fire (one animated sprite and one shadow-less point
light) triples the frame of the ray-traced lane, without attributing it. Two questions:

1. which of the two costs, the sprite or its light;
2. is the cost the 120 coincident quads an animated sprite puts in its acceleration structure (a lead found by reading:
   `SpriteResource::prepareGeometry()` bakes one quad group per frame slot, `SpriteResource::MaxFrames` = 120, and
   `Geometry::Interface::buildAccelerationStructure()` makes one geometry of each)?

## Setup

- Scene: the testbed's `game-logic`, the camera left at the spawn, the fire (`fire001`, 60 frames, additive, a cylindrical
  billboard 4 m wide) burning at full size: every state is read in the first 21 s after the load, the fire starts to shrink at 30 s.
- Two binaries of the same tree, kept side by side:
  - **reference**: the heads above;
  - **one quad**: the same plus a measurement INSTRUMENT, not a delivery: in `Geometry::Interface::buildAccelerationStructure()`, a
    geometry with 3D primary texture coordinates and several sub-geometries gets ONE geometry in its structure, built from
    `subGeometryRange(0)`.
- Launch, one configuration folder a launch, the caches shared by the launches of the series and warmed by a first launch that
  is not counted:

  ```
  stdbuf -oL -eL ./projet-alpha --load-demo game-logic --window-less --disable-audio --disable-settings-autosave \
    --enable-log=<scratch>/journal.log --config-directory=<scratch>/cfg --cache-directory=<scratch>/cache \
    --enable-remote-console=<port> --enable-mcp=<port> --cef-cache-directory=<scratch>/cef \
    --set-vk-layers=VK_LAYER_KHRONOS_validation
  ```

- Settings: a copy of the developer's, with `Core/Graphics/GPUProfiler/Enabled` true. `LightingLane` `Auto`
  (`PostProcess.getStatus()`: `Lane selected: RayTracing.`, `IndirectDiffuse: RTGIEffect`, `Reflections: RTREffect`,
  `AmbientOcclusion: RTAOEffect`, `ContactShadows: off` — the scene has no main directional light); pixel doubling on for the
  three traced effects; irradiance probes 16 × 8 × 16, 128 rays a probe.
- `Headless swap-chain (window-less run): 3 engine-owned images of 1280x720.`
- Five states a launch, driven through the console: the sprite hidden by
  `Visual.setDrawDistance(FireSprite, Flame, 0, 0.01)` (the draw and the ray-tracing lists honour the far limit), shown by
  `(…, 0, 0)`; the light switched by `PointLight.setEnabled(<fire>/effects, Light, 0|1)`. For each state: 1.5 s to settle,
  `Core.RendererService.getGPUTimings(reset)`, 2.5 s, then the `avg` column of `getGPUTimings()`.
- Three launches of each binary, alternated (reference, one quad, reference, …). A launch waits for 20 consecutive seconds
  without any other instance of the application, and each state records whether one appeared: none did.

## Results

Median of the three launches (smallest – largest), milliseconds on the GPU. `Frame` is the whole frame; the three others are
the consumers of the acceleration structure.

| State | Zone | Reference (120 quads) | One quad |
|---|---|---|---|
| sprite + light (4 s) | `Frame` | 9.661 (9.551 – 10.116) | 4.913 (4.785 – 5.028) |
| | `RTREffect/trace` | 2.057 (2.011 – 2.063) | 0.255 (0.252 – 0.256) |
| | `RTGIEffect/trace` | 2.892 (2.878 – 3.010) | 0.440 (0.434 – 0.475) |
| | `IrradianceProbes` | 0.839 (0.819 – 0.889) | 0.309 (0.306 – 0.331) |
| sprite only (8 s) | `Frame` | 10.018 (8.999 – 10.250) | 5.243 (5.189 – 5.608) |
| | `RTREffect/trace` | 2.416 (1.924 – 2.443) | 0.285 (0.278 – 0.416) |
| | `RTGIEffect/trace` | 3.107 (2.699 – 3.177) | 0.568 (0.524 – 1.222) |
| | `IrradianceProbes` | 0.759 (0.729 – 0.804) | 0.340 (0.305 – 0.368) |
| light only (12 s) | `Frame` | 5.200 (4.962 – 5.258) | 5.071 (4.847 – 5.151) |
| | `RTREffect/trace` | 0.262 (0.250 – 0.276) | 0.263 (0.253 – 0.266) |
| | `RTGIEffect/trace` | 0.559 (0.442 – 0.616) | 0.459 (0.424 – 0.486) |
| | `IrradianceProbes` | 0.336 (0.303 – 0.355) | 0.329 (0.306 – 0.333) |
| neither (17 s) | `Frame` | 4.666 (4.611 – 4.815) | 4.837 (4.577 – 4.855) |
| | `RTREffect/trace` | 0.260 (0.247 – 0.295) | 0.255 (0.250 – 0.256) |
| | `RTGIEffect/trace` | 0.566 (0.439 – 0.580) | 0.437 (0.420 – 0.456) |
| | `IrradianceProbes` | 0.313 (0.308 – 0.369) | 0.366 (0.328 – 0.398) |
| sprite + light again (21 s) | `Frame` | 11.002 (10.047 – 11.021) | 5.230 (4.986 – 5.353) |
| | `RTREffect/trace` | 2.226 (2.049 – 2.248) | 0.267 (0.262 – 0.270) |
| | `RTGIEffect/trace` | 3.410 (3.034 – 3.519) | 0.494 (0.481 – 0.546) |
| | `IrradianceProbes` | 1.135 (1.061 – 1.168) | 0.335 (0.312 – 0.339) |

- `ScenePass` (1.8 to 2.4 ms), `TLASBuild` (0.26 to 0.43 ms) and `RTAOEffect/trace` (0.017 ms) are the same in every state of
  both binaries.
- Frames averaged in a 2.5 s window: 215 to 256 with the sprite on the reference, 392 to 443 with one quad, 409 to 466 without
  the sprite.
- Every launch: exit 0, `Log file closed properly`, 0 `VUID-`, 0 `[Error]`, the validation layer proven loaded
  (`Insert instance layer "VK_LAYER_KHRONOS_validation"`).

## Observations

- **The 120 coincident quads are the whole cost.** With one quad, the three consumers of the structure are back to what they
  cost without the sprite, within the spread of the launches: the reflections go from 2.06 to 0.26 ms (8 times), the indirect
  diffuse from 2.89 to 0.44 ms (6.6 times), the probes from 0.84 to 0.31 ms, the frame from 9.7 to 4.9 ms. One alpha-tested
  quad the size of the fire costs nothing that this run can see.
- **The light costs nothing**: "light only" is "neither" on both binaries.
- **No sprite-and-light interaction**: on the reference, "sprite + light" is not above "sprite only". The warm-up launch of the
  series had suggested one; another instance had started beside it, and it is not counted.
- One launch out of three is off on one state (one quad, first launch, "sprite only": 1.222 and 0.416 ms): the median ignores it.
- **Not the item's numbers**: the measurement of 2026-09-26 was taken in a 2880 × 1620 window, 4.5 times the pixels of the
  headless 1280 × 720. Its ratios (reflections 9 times, indirect diffuse 4 times) and these (8 and 6.6 times) agree; its absolute
  values (27 to 29 ms, 12 to 13 ms) were not reproduced here. The window-less size is a constant of the engine.
- A point of attention the lead revealed: an animated sprite also took 120 rows of the sub-geometry table of the ray-tracing
  scene data (`SceneMetaData::MaxRTSubGeometries`, 16 384): 136 animated sprites filled it.
- **No picture was compared.** That a ray reads the same frame of the animation through group 0 as through the 119 others
  (the frame comes from the material's per-frame bindless slot, the third texture coordinate is not read by a hit) is known by
  reading only: the delivered change owes a picture of a reflected flame, before and after.

## References

- The item `rt-sprite-trace-cost` (`docs/todo/`), which holds the owner's decision of 2026-12-24: an animated sprite is traced as
  one quad.
- [`docs/caution-points.md`](../caution-points.md), § *Every sub-geometry of a renderable is TRACED*.
