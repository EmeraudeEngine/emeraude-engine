---
id: cloud-detail-noise-implicit-mip
title: The clouds' detail noise is sampled with an implicit mip level inside the march
status: open
priority: high
scope: Graphics/Effects/Atmosphere (VolumetricMedia)
opened: 2026-12-25
tags: [clouds, shaders, cross-platform]
---

# The clouds' detail noise is sampled with an implicit mip level inside the march

## Why

`erodedDensity()` (`src/Graphics/Effects/Atmosphere/VolumetricMedia.cpp`) reads the detail noise with `texture()`. The noise
has a full mip chain (`createDetailNoise()`: 32³ voxels, 6 levels), and the call sits inside the march, behind branches
that differ from one pixel to the next. GLSL leaves the implicit derivatives, hence the mip level, UNDEFINED in
non-uniform control flow: each GPU may choose its own.

Measured on 2026-12-25, `forest`, opening camera, noise frozen, exposure pinned, 1280 × 720, `texture()` against `textureLod()`:

- NVIDIA RTX 3070 Ti: level 0, a level from the pixel's footprint, and one from the footprint or the step all differ from the
  implicit one on 0.09 to 0.10 % of the sky and cloud pixels (more than 2 of 255). The cost is the same on that view.
- Apple M6: level 0 differs on 0.85 % of them. The ragged wisps and a vertical streak on the small far cloud become soft and
  continuous. ⚠️ Its mip levels were wrong at the time (`docs/caution-points.md` § *on macOS a blitted mip chain of
  a 3D image*): measure again, they are right since that day.

It is NOT why the clouds look smoother on the M6: level 0 changes nothing there.

## What remains

- [ ] Choose the explicit level: level 0 everywhere, or a level from the sample's footprint
      (distance × pixel angle, in noise voxels). Look at a far view in motion: level 0 may shimmer.
- [ ] Look for the same fault in the other marches: a `texture()` on a mipmapped image inside a loop or a branch.

## Known, and not this

The small far cloud shows a faint pattern of dots, about one pixel, on both machines and at every noise level: the march's static
dither. The clouds of engine 88be56df show as much of it (`docs/rundb/2026-12-25-multi-medium-volume-family-validation.md`).

## References

- Khronos, *The OpenGL Shading Language 4.60*, texture functions: implicit derivatives and non-uniform control flow.
- `march-dither-single-source`, `volumetric-cloud-entities` (a temporal accumulation of the pass).
