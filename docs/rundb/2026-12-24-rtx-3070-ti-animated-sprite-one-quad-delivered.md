---
id: 2026-12-24-rtx-3070-ti-animated-sprite-one-quad-delivered
title: An animated sprite as one quad, its frame in the push constants - the delivered change
date: 2026-12-24
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@82c34272
  emeraude-engine: develop@953c96a2 (before), the same with the change this file is committed with (after)
  emeraude-base: develop@f6567fb
idle: "timings: true, the machine quiet; image runs: false, builds of other work were running"
supersedes: []
tags: [ray-tracing, sprite, shadow, reflection, saphir, performance]
---

# An animated sprite as one quad, its frame in the push constants - the delivered change

## Goal

The change makes an animated sprite ONE quad on 2D coordinates (it was 120 coincident quads) and moves the rule "3D
coordinate = (UV, frame index)" into the vertex stage, for every pass. Five questions:

1. do the generated shaders change anywhere else than expected;
2. does a sprite keep its shadows, and do they follow its animation;
3. does its traced reflection follow the animation;
4. does an animated cutout on an ordinary 2D-UV mesh, which cast no shadow, cast one now;
5. what does the change give in the ray-traced lane.

A sixth, for the item `ray-types-have-no-visibility-mask`: is an object that casts no shadow seen by the shadow and occlusion rays?

## Setup

- Two binaries side by side, "before" and "after" (the heads above). One instance at a time, window-less
  (`Headless swap-chain`, 1280×720), its own configuration and cache folders, `--disable-audio`,
  `--disable-settings-autosave`. The validation layer is loaded in every run but the timings (question 5).
- An animation is frozen by a pause; one pause = one picture and, for the shadows, `dumpRenderTarget()` of the sun's cascade 0,
  the point light's -Y face and the spot's map, the object shown then hidden: its silhouette is the texels that differ.
  The pauses are sorted by what they show; "follows" means that the picture and the map sort them the same way.
- Shaders: the generated GLSL of nine launches a side (`sprite`, `light-and-shadow-debug`, `particles`, `game-logic`, `water-world`,
  `liminal`, `terrain` without its forest, `default`, `reflexion-debug`), compared program by program.
- Question 4: a quad mesh (four vertices, 2D UVs) with the flipbook `pinup` as an alpha-tested albedo (threshold 0.5), added by
  `addMesh()` to `light-and-shadow-debug`.
- Question 5: `game-logic`, the protocol of
  [`2026-12-24-rtx-3070-ti-animated-sprite-one-traced-quad`](2026-12-24-rtx-3070-ti-animated-sprite-one-traced-quad.md), three
  alternated launches a side, validation layer OFF.

## Results

**Every run: exit 0, 0 `VUID-`, no `Unable to compile shader`.**

1. **Shaders.** `particles`, `default`, `reflexion-debug`: every program identical. The sprite programs (`sprite` 16 of 39,
   `light-and-shadow-debug` 18 of 188, `game-logic` 1 of 333) differ in one way only: the attribute `vec3` becomes `vec2`, and the
   coordinate `vec3(va2DTexCoord0, pcMatrices.frameIndex)`. The animated water (`water-world` 30 of 178, `liminal` 30 of 190,
   `terrain` 30 of 115) differs by the order of declarations and by the name of the same 2D coordinate.
2. **Sprite shadows**, 14 pauses a side: on each side, the picture, the cascade, the cubemap face and the spot map sort the
   pauses the same way (4 pictures seen before, 3 after). The two shapes seen by both binaries are identical texel for texel in the
   three maps. At the same frame, the whole picture differs by a mean of 0.153 / 255, the noise of one binary alone (0.153).
3. **Traced reflection** in a mirror ground (`RTREffect`), 12 pauses a side: the sprite and its reflection show the 5 pictures and
   sort the pauses the same way, on both binaries.
4. **Animated cutout on a 2D-UV mesh**:

   | | Before (3 pauses) | After (14 pauses) |
   |---|---|---|
   | sun, cascade 0 | 0 texel | 1 629 - 1 680 |
   | point light, -Y face | 0 texel | 14 212 - 14 691 |
   | spot | 0 texel | 630 - 641 |
   | follows the animation | - | yes, in the three maps (4 pictures) |

   Before, three times: `The vertex shader 'ShadowCastingVertexShader' needs 3D primary texture coordinates attributes version, but
   the geometry 'MediaLane/Quad' do not provide these.`, then `Unable to generate the shadow-casting program: the instance casts no
   shadow in this render target.`
5. **Timings**, GPU milliseconds, median (smallest - largest):

   | State | Zone | Before | After |
   |---|---|---|---|
   | sprite + light | `Frame` | 9.539 (9.451 - 9.601) | 4.835 (4.816 - 4.863) |
   |  | `RTREffect/trace` | 1.955 (1.940 - 1.971) | 0.252 (0.250 - 0.253) |
   |  | `RTGIEffect/trace` | 2.856 (2.840 - 2.960) | 0.429 (0.423 - 0.432) |
   |  | `IrradianceProbes` | 0.823 (0.821 - 0.829) | 0.305 (0.304 - 0.306) |
   | sprite only | `Frame` | 9.644 (9.616 - 9.740) | 4.906 (4.894 - 4.968) |
   |  | `RTREffect/trace` | 2.225 (2.216 - 2.265) | 0.272 (0.272 - 0.274) |
   |  | `RTGIEffect/trace` | 3.022 (3.022 - 3.091) | 0.515 (0.490 - 0.516) |
   |  | `IrradianceProbes` | 0.735 (0.734 - 0.746) | 0.305 (0.304 - 0.316) |
   | light only | `Frame` | 5.011 (4.963 - 5.033) | 4.856 (4.850 - 4.893) |
   |  | `RTREffect/trace` | 0.261 (0.251 - 0.262) | 0.252 (0.251 - 0.254) |
   |  | `RTGIEffect/trace` | 0.546 (0.451 - 0.555) | 0.424 (0.423 - 0.440) |
   |  | `IrradianceProbes` | 0.323 (0.323 - 0.328) | 0.305 (0.305 - 0.311) |
   | neither | `Frame` | 4.620 (4.564 - 4.690) | 4.611 (4.602 - 4.625) |
   |  | `RTREffect/trace` | 0.251 (0.247 - 0.255) | 0.250 (0.249 - 0.251) |
   |  | `RTGIEffect/trace` | 0.539 (0.440 - 0.546) | 0.420 (0.417 - 0.432) |
   |  | `IrradianceProbes` | 0.302 (0.302 - 0.304) | 0.327 (0.326 - 0.328) |
   | sprite + light again | `Frame` | 10.448 (10.427 - 11.152) | 4.996 (4.970 - 4.999) |
   |  | `RTREffect/trace` | 2.082 (2.052 - 2.635) | 0.255 (0.254 - 0.259) |
   |  | `RTGIEffect/trace` | 3.434 (3.381 - 3.585) | 0.471 (0.470 - 0.499) |
   |  | `IrradianceProbes` | 1.046 (1.041 - 1.048) | 0.311 (0.310 - 0.313) |

6. **An object without a shadow, under the rays** (after binary, the sprite of `light-and-shadow-debug`, its shadow-map shadow
   removed by `Visual.setShadowDistance(…, 0.01)`, shown against hidden, the sprite's rectangle left out). Ground pixels darker
   by more than 4 / 8 / 16 / 32 levels:

   | Traced effects running | Shown against hidden | Shown against shown (noise) |
   |---|---|---|
   | all | 6 794 / 3 741 / 1 483 / 218 | 354 / 110 / 21 / 1 |
   | without the contact shadows | 2 812 / 967 / 48 / 2 | 370 / 110 / 16 / 3 |
   | without them and the ambient occlusion | 231 / 76 / 11 / 0 | 73 / 18 / 3 / 0 |

## Observations

- The fire of `game-logic` cannot answer question 6: shown, it makes 174 186 pixels brighter by more than 16 levels, and none
  darker beyond the noise. A flame lights the ground it would darken, and that scene has no main directional light.
- A static volume texture (`Texture3D`) on a 2D-UV surface was not run: no resource of the testbed has one. By reading, it samples
  its slice w = 0 in every pass, as it did in the colour pass.
- **The timings repeat the instrument's** (2.057 to 0.255 ms, 2.892 to 0.440 ms, 9.66 to 4.91 ms): with the fire in view the
  traced reflections cost 7.8 times less, the indirect diffuse 6.7 times less, the frame is halved. With one quad, the fire costs
  the reflections nothing measurable (0.252 against 0.250 ms without it).
- A first pair of launches is not counted: another instance of the application appeared during it. It was replaced by a
  fourth pair; the three counted pairs saw no other instance, and no compiler ran when each one started and ended.
- `TLASBuild` reads 0.333 ms after against 0.257 ms before in the state "neither", and the same in the others: not explained,
  below 0.1 ms.
- The image runs (questions 1 to 4 and 6) shared the machine with builds; the timings did not.

## References

- [`docs/caution-points.md`](../caution-points.md), § *Every sub-geometry of a renderable is TRACED* and § *Saphir - 3D primary
  texture coordinates are the vertex stage's rule, in every pass*.
- Items `rt-sprite-trace-cost` (closed by this change) and `ray-types-have-no-visibility-mask`.
