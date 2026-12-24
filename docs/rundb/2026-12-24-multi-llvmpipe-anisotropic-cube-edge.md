---
id: 2026-12-24-multi-llvmpipe-anisotropic-cube-edge
title: The line llvmpipe draws along the edges of a cubemap comes from its anisotropic filter
date: 2026-12-24
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "llvmpipe (LLVM 19.1.7, 128 bits) and (LLVM 19.1.7, 256 bits): Mesa 25.0.7-2+deb13u1, 26.2.8 and 26.3.3 (the last two built from source); the NVIDIA driver"
  - hardware: "Raspberry Pi 5 Model B Rev 1.1, 4 x Cortex-A76 (arm64), 8 GB"
    os: "Debian 13 arm64"
    driver: "llvmpipe (LLVM 19.1.7, 128 bits), Mesa 26.2.8-1~bpo13+0~rpt1"
build: Release
heads:
  projet-alpha: main@82c34272 (Raspberry Pi: 1c5ea7b)
  emeraude-engine: develop@29010799 (Raspberry Pi: b228d57c + the ray-tracing guard of llvmpipe)
  emeraude-base: develop@f6567fb (Raspberry Pi: 02a9700)
idle: false (up to five instances at a time; pictures at a pinned exposure, no duration measured)
supersedes: []
tags: [llvmpipe, vulkan, cubemap, anisotropy]
---

# The line on the edges of the sky, on llvmpipe

## Goal

A picture of `default` taken on a Raspberry Pi 5 showed a thin white vertical line on the sky, and a bright dot at the same distance on the
other side. The source image, its conversion into a cube by the engine, or the driver?

## Setup

`default`, `--window-less --disable-cef`, 1280 x 720, the validation layer on, caches and a settings copy of their own, `LightingLane` =
`ScreenSpace`, `AnisotropyLevels` = 8 unless said otherwise. Then, through the console:

```
Core.SceneManagerService.setBackground(Backrooms, 1)
Core.SceneManagerService.Camera.setExposure(Head, Eyes, 8.0, 0.008, 12800)
Core.SceneManagerService.Act.lookAt(-10, 11.655, -10)      (second view: a corner of the cube)
```

The driver chosen by `VK_DRIVER_FILES`, its width by `LP_NATIVE_VECTOR_WIDTH`. `Backrooms` is a panorama of 8000 x 4000 the engine converts into
six faces. The field of view is 85 degrees: the edges of the front face fall at 640 - 392.9 = 247.1 and 640 + 392.9 = 1032.9.

## Results

Row 300, mean of the three channels, over 255. Columns 245 to 249 (left edge) and 1031 to 1035 (right edge):

| Device | Setting | 245 to 249 | 1031 to 1035 |
|---|---|---|---|
| NVIDIA GeForce RTX 3070 Ti | - | 65 65 67 67 67 | 73 74 76 77 77 |
| Mesa 26.2.8, 256 bits | - | 65 **59 156** 61 65 | 74 **55** 77 75 75 |
| Mesa 26.2.8, 256 bits | mip filter `nearest` | 65 **59 156** 60 65 | 74 **55** 77 75 75 |
| Mesa 26.2.8, 256 bits | `AnisotropyLevels` = 1 | 65 65 67 65 65 | 73 73 75 75 75 |
| Mesa 25.0.7, 256 bits | - | **60 161 156 60** 65 | 69 **138 149** 71 75 |
| Mesa 26.3.3, 128 and 256 bits | - | 65 **59 156** 61 65 | 74 **55** 77 75 75 |
| Mesa 26.3.3 + the patch, 128 and 256 bits | - | 65 65 67 65 65 | 73 73 75 75 75 |

The second view, pixels further than 20 from the RTX 3070 Ti, and the largest difference:

| Mesa 26.3.3 | 256 bits | 128 bits |
|---|---|---|
| as it is | 2067, max 237 | 2019, max 237 |
| with the patch | 1862, max 112 | 1853, max 112 |

The rest is the outline of the lamps, the line of the horizon and a part of the floor (below). The row of bright dots near the corner is gone with
the patch. 0 `VUID-` in every run, exit 0.

The Raspberry Pi 5 (automatic exposure, one picture): 126 at column 247 between 65 and 64, 68 at column 1032 between 72 and 76.

A calculation from the panorama alone, two samples a third of the wrong difference apart, gives the wrong columns of the front face row by row
(rows 264 to 355): column 247, mean error 8.4 and correlation 0.998; column 1032, 3.7 and 0.998.

## Observations

- **Cause**: `lp_build_sample_aniso()` takes `ddx` / `ddy` of the coordinates already projected on a face. Two pixels of a 2 x 2 block on two
  faces give a difference close to 1, a whole face. `lp_build_cube_lookup()` warns against exactly that for the level of detail, and computes
  derivatives for each face: the patch gives them to the sampling too.
- 26.2.8 and 26.3.3: the pixels of the side faces (246, 1033) are almost right, the driver spaces their samples vertically, inside one face.
- 25.0.7 takes the number of samples from the same wrong difference (read in its source): up to 8 of them, and both sides of the edge are wrong.
- The step of 2 to 3 levels the RTX shows across an edge is in the panorama: one level of 255 in the file, enlarged by the exposure.
- NOT explained: in the second view the floor has a vertical step at column 515 on llvmpipe, 112 then 125 on row 660 (RTX 3070 Ti: 111 then
  110), with and without the patch, at 128 and 256 bits. In the first view the floor differs by 3 at most at 256 bits.
- `main` of Mesa has the same lines on 2026-12-24 (read, not run). Not reported upstream.
- NOT verified: the patch on arm64, Mesa's own tests with it, explicit gradients (it changes them too), AMD, Intel and Apple devices.
- ⚠️ Two instances writing their captures in the same folder in the same second: one picture replaced another, twice in this series, once
  between two sessions. Each instance then got a captures folder of its own: `bwrap --dev-bind / / --bind <scratch>/shots <captures folder>`
  before the command line.

## The patch (Mesa 26.3.3, MIT licence)

```diff
--- a/src/gallium/auxiliary/gallivm/lp_bld_sample.c
+++ b/src/gallium/auxiliary/gallivm/lp_bld_sample.c
@@ -635,6 +635,9 @@
 
    aniso_values->rate = rate;
    aniso_values->direction = direction;
+   aniso_values->has_derivs = derivs != NULL;
+   if (derivs)
+      aniso_values->derivs = *derivs;
    return rho_min2;
 }
 
--- a/src/gallium/auxiliary/gallivm/lp_bld_sample.h
+++ b/src/gallium/auxiliary/gallivm/lp_bld_sample.h
@@ -570,6 +570,9 @@
 struct lp_aniso_values {
    LLVMValueRef rate;
    LLVMValueRef direction; /* true: X, false: Y */
+   /* Derivatives of the (projected) coordinates, per element. */
+   bool has_derivs;
+   struct lp_derivatives derivs;
 };
 
 
--- a/src/gallium/auxiliary/gallivm/lp_bld_sample_soa.c
+++ b/src/gallium/auxiliary/gallivm/lp_bld_sample_soa.c
@@ -2250,6 +2250,15 @@
    LLVMValueRef dvdx = lp_build_ddx(coord_bld, coords[1]);
    LLVMValueRef dvdy = lp_build_ddy(coord_bld, coords[1]);
 
+   /* The pixels of a quad may lie on different faces of a cube: the difference of their projected
+    * coordinates means nothing then (see lp_build_cube_lookup()). */
+   if (aniso_values->has_derivs) {
+      dudx = aniso_values->derivs.ddx[0];
+      dudy = aniso_values->derivs.ddy[0];
+      dvdx = aniso_values->derivs.ddx[1];
+      dvdy = aniso_values->derivs.ddy[1];
+   }
+
    LLVMValueRef dudk = lp_build_select(coord_bld, sample_along_x, dudx, dudy);
    LLVMValueRef dvdk = lp_build_select(coord_bld, sample_along_x, dvdx, dvdy);
 
```

## References

- `docs/caution-points.md` § *The software device (llvmpipe) draws a line along the edges of a cubemap read with anisotropic filtering*.
- Mesa, `src/gallium/auxiliary/gallivm/lp_bld_sample_soa.c` and `lp_bld_sample.c`.
