---
id: 2026-12-24-rtx-3070-ti-file-material-blending
title: Materials written in a file, part 4 - a blended surface against the standard material, its shadow, its refusals
date: 2026-12-24
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@82c34272
  emeraude-engine: develop@a0511f63 + the working tree of the lot this run verifies (not committed when it ran)
  emeraude-base: develop@f6567fb
idle: false (no build, no gate and no other instance of this work during the series; other work shares the machine; the exposure is pinned)
supersedes: []
tags: [materials, saphir, blending, shadows, ray-tracing, refusals]
---

# Materials written in a file, part 4 - a blended surface

## Goal

Does a blended file material (`"BlendingMode": "Normal"`) give the image of the `StandardResource` glass it rewrites, in both
lighting lanes? Does its shadow follow the 0.5 rule, are the wrong definitions refused, and is part 3 unchanged?

## Setup

The bench, the launch line (window-less 1280x720, validation layer, own configuration, cache and ports), the scene
(`light-and-shadow-debug`), the pinned exposure and the way of reading a difference are those of
[the part 3 run](2026-12-24-rtx-3070-ti-file-material-cutout-time-ray-tracing.md). One crate a launch for a comparison, at the
same place; captures with all lights (`s`, three a launch), then the sun, the bulb and the spot alone (two each). A figure is
the mean absolute difference per channel, out of 255, over every pair of captures.

| Name | Definition |
|---|---|
| `StdGlass6`, `StdGlass3` | `StandardResource`: albedo (0.2, 0.5, 0.9), roughness 0.3, metalness 0, `Opacity` 0.6 / 0.3, automatic reflection |
| `FileGlass6` | a file whose `surface()` writes `uAlbedo`, `uRoughness`, `s.opacity = uOpacity`; the same values, `"BlendingMode": "Normal"` |
| `FileGlass3` | `{"Parent": "FileGlass6", "Parameters": {"Opacity": 0.3}}` |
| `FileGlass6RT` | `FileGlass6` + `"RayTracing": {"Albedo": "Albedo", "Roughness": "Roughness", "Opacity": "Opacity"}` |
| `FileGlassAdd`, `FileGlassNone` | variants of `FileGlass6` with `"BlendingMode": "Add"` / `"None"` |
| `FileFresnel` | `"Requires": ["WorldNormal", "ViewDirection"]`, the opacity from the view angle, `"BlendingMode": "Normal"` |
| `FileLeavesBlend`, `FileLeavesBlendRT` | the palm-leaves texture, its alpha as the opacity, `"BlendingMode": "Normal"`; the second with a `RayTracing` block |
| `FileOpaqueBlend` | a variant that gives `"BlendingMode": "Normal"` to an opaque parent |
| `BadBlendScreen`, `BadBlendMul`, `BadBlendType`, `BadBlendNull` | `"BlendingMode"`: `"Screen"`, `"Multiply"`, `1`, `null` (the last in a variant) |
| `BadBlendCut`, `BadBlendVariantCut` | a `BlendingMode` beside an `AlphaThreshold`; a variant that gives a threshold to a blended parent |

Then the six launches of the part 3 series (its 6 + 17 refusals, its five definitions that must load in both lanes, its
ray-traced comparison).

## Results

Every one of the 18 launches: exit 0, 0 `VUID-`, the validation layer proven loaded, the journal closed properly. No `[Error]`
line outside the two refusal series.

Glass at 0.6, standard against file:

| Lane | Lights | One launch | Standard / file | Pixels beyond 4 | Largest |
|---|---|---|---|---|---|
| without ray tracing | all | 0.009 to 0.035 | 0.007 to 0.035 | 0.00 % | 16 |
| without ray tracing | sun | 0.019 to 0.030 | 0.008 to 0.035 | 0.00 % | 21 |
| without ray tracing | bulb | 0.001 to 0.002 | 0.000 to 0.002 | 0.00 % | 2 |
| without ray tracing | spot | 0.007 | 0.005 to 0.008 | 0.00 % | 9 |
| ray-traced, `FileGlass6RT` | all | 0.062 to 0.096 | 0.030 to 0.097 | 0.01 % | 42 |
| ray-traced, `FileGlass6RT` | sun | 0.060 to 0.083 | 0.072 to 0.088 | 0.04 % | 30 |
| ray-traced, `FileGlass6RT` | bulb | 0.004 to 0.005 | 0.003 to 0.004 | 0.00 % | 4 |
| ray-traced, `FileGlass6RT` | spot | 0.039 to 0.056 | 0.036 to 0.049 | 0.05 % | 32 |
| ray-traced, `FileGlass6` (no block) | all | 0.062 to 0.095 | 0.372 to 0.396 | 0.93 % | 44 |
| ray-traced, `FileGlass6` (no block) | sun | 0.071 to 0.083 | 0.467 to 0.478 | 3.26 % | 37 |
| ray-traced, `FileGlass6` (no block) | bulb | 0.004 | 0.071 to 0.072 | 0.00 % | 4 |
| ray-traced, `FileGlass6` (no block) | spot | 0.056 | 0.308 to 0.310 | 0.55 % | 32 |

Glass at 0.3, lane without ray tracing (the standard one casts a full shadow, the file one none, as decided):

| Lights | One launch | Standard / file | Pixels beyond 4 | Largest |
|---|---|---|---|---|
| all | 0.010 to 0.035 | 3.213 to 3.227 | 9.53 % | 190 |
| sun | 0.006 to 0.008 | 2.078 | 6.07 % | 192 |
| bulb | 0.001 | 0.134 to 0.135 | 0.00 % | 5 |
| spot | 0.006 to 0.008 | 3.064 to 3.065 | 7.20 % | 154 |

By eye, on the captures: `FileGlassAdd` adds its light over what is behind it; `FileGlassNone` is the opaque crate;
`FileFresnel` is drawn, casts no shadow and warns once at its load; `FileLeavesBlend` casts the cut shadow of its leaves;
`FileLeavesBlendRT` is drawn in the ray-traced lane.

The six wrong definitions, one reason line each:

```
The 'BlendingMode' of the shader material 'P3/BadBlendScreen' must be 'None', 'Normal' or 'Add' !
The 'BlendingMode' of the shader material 'P3/BadBlendType' must be 'None', 'Normal' or 'Add' !
The shader material 'P3/BadBlendCut' is refused: a blended surface ('BlendingMode') cannot be a cutout ('AlphaThreshold') too !
The shader material 'P3/BadBlendVariantCut' is refused: a blended surface ('BlendingMode') cannot be a cutout ('AlphaThreshold') too !
The 'BlendingMode' of the shader material 'P3/BadBlendNull' must be 'None', 'Normal' or 'Add' !
The 'BlendingMode' of the shader material 'P3/BadBlendMul' must be 'None', 'Normal' or 'Add' !
```

Part 3 series on the same binary: its six and its seventeen refusals (24 and 68 `[Error]` lines, as before), its five
definitions load with 0 `[Error]` in both lanes.

## Observations

- A blended file material without a `RayTracing` block is not the standard glass for the rays: they see the default surface.
  The load warns about the opacity only.
- Before this series, on a binary that accepted `"Multiply"`: the picture burnt (mean 42 to 148 out of 255); as an unlit filter
  it then needed two corrections of the scene's sort and brightened the ray-traced lane. Not delivered: item
  `file-material-multiply-filter`, which holds those figures.
- Two sessions took screenshots in the shared captures folder in the same second during an earlier series of this work: one
  capture of the other session held this bench's picture. No capture of this run file is concerned (every one was copied and
  compared by hash before its deletion).

## References

- Item `docs/todo/saphir-surface-materials.md`, part 4; items `file-material-multiply-filter`, `translucent-surfaces-write-depth`.
- [Graphics topic 46](../subsystems/graphics/46-materials-written-in-a-file.md) § A blended surface, § Verified.
- Not run: Windows, macOS, AMD; a standard / file comparison of a blended foliage; two blended surfaces crossing.
