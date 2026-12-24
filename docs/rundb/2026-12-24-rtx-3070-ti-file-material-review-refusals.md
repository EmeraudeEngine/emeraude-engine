---
id: 2026-12-24-rtx-3070-ti-file-material-review-refusals
title: Materials written in a file, part 3 - the refusals that came out of its review
date: 2026-12-24
kind: test-series
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@82c34272
  emeraude-engine: develop@3c860f77 + the working tree of the lot this run verifies (not committed when it ran)
  emeraude-base: develop@62d4f48
idle: false (no build, no gate and no other instance of this work during the series; other work shares the machine; the exposure is pinned)
supersedes: []
tags: [materials, saphir, cutout, ray-tracing, refusals, review]
---

# Materials written in a file, part 3 - the refusals that came out of its review

## Goal

A review of the uncommitted part 3 (four readers, four verifiers) found definitions the load accepted and should not have. After
the corrections: is each of them refused with its reason, do the definitions next to them still load, and is what was measured
before ([the first run](2026-12-24-rtx-3070-ti-file-material-cutout-time-ray-tracing.md)) unchanged?

## Setup

The bench, the launch line, the scene (`light-and-shadow-debug`), the pinned exposure and the way of reading a difference are the
first run's. One capture a launch for the text checks, three for the comparison. The definitions, added to the same data directory
(`cut` is the first run's `FileCut` without its block: the palm-leaves texture `Leaves`, a `Float` `Roughness`, `"Requires": ["UV"]`,
`"AlphaThreshold": 0.5`):

| Name | Definition | Expected |
|---|---|---|
| `BadCutTexName` | `cut` + a `Texture2D` parameter named `AlphaThreshold` | refused |
| `BadCutNullVariant` | `{"Parent": "FileCut", "AlphaThreshold": null}` | refused |
| `BadRTNoUV` | `"Requires": ["WorldPosition", "WorldNormal"]`, a `Texture2D` `Rock`, `"RayTracing": {"Albedo": "Rock"}` | refused |
| `BadRTOpacityNumber` | `cut` + `"RayTracing": {"Albedo": "Leaves", "Opacity": 0.2}` | refused |
| `BadRTOpacityParam` | `cut` + a `Float` `Fade` + `"RayTracing": {"Albedo": "Leaves", "Opacity": "Fade"}` | refused |
| `BadRTFactorHigh` | `cut` + `"RayTracing": {"Albedo": "Leaves", "Roughness": {"Parameter": "Leaves", "SourceChannel": 1, "Factor": 2.0}}` | refused |
| `OkWorldNoBlock` | `BadRTNoUV` without its block | loads |
| `OkOpacityNumber` | `cut` + `"RayTracing": {"Albedo": [0.2, 0.6, 0.2], "Opacity": 0.8}` | loads |
| `OkOpacityParam` | the same with `"Opacity": "Fade"` | loads |
| `OkFactorOne` | `BadRTFactorHigh` with `"Factor": 1.0` | loads |
| `OkEmissiveFactor` | a plain material + `"RayTracing": {"Albedo": "Albedo", "Emissive": {"Parameter": "Glow", "Factor": 5.0}}` | loads |

Launches: the six `Bad*` on the binary of BEFORE the three refusals the owner decided (the texture name and the null threshold
already corrected), lane without ray tracing; then, on the final binary: the six `Bad*` (lane without ray tracing), the five `Ok*`
(lane without ray tracing, then ray-traced lane with `mirror-ground=true`), the seventeen wrong definitions of the first run, and
the ray-traced comparison of the first run (`StdCut, StdRock, StdGlow` against `FileCut, FileRock, FileGlow`, mirror ground).

## Results

Every launch: exit 0, 0 `VUID-`, the validation layer proven loaded, the journal closed properly.

Before the three refusals — two refused, four loaded without a word:

```
[Error][MaterialShaderResource] The shader material 'P3/BadCutTexName' is refused: with the key 'AlphaThreshold', the engine declares the parameter of that name !
[Error][MaterialShaderResource] The 'AlphaThreshold' of the shader material 'P3/BadCutNullVariant' must be a number from 0 to 1 !
```

On the final binary — the six refused:

```
[Error][MaterialShaderResource] The shader material 'P3/BadCutTexName' is refused: with the key 'AlphaThreshold', the engine declares the parameter of that name !
[Error][MaterialShaderResource] The 'AlphaThreshold' of the shader material 'P3/BadCutNullVariant' must be a number from 0 to 1 !
[Error][MaterialShaderResource] The 'Albedo' of the 'RayTracing' of the shader material 'P3/BadRTNoUV' is refused: it names a texture, which a ray reads at the primary coordinates of the geometry: the material must require 'UV' !
[Error][MaterialShaderResource] The 'Opacity' of the 'RayTracing' of the shader material 'P3/BadRTOpacityNumber' is refused: a number or a 'Float' parameter cannot go with a texture as 'Albedo', whose alpha the rays cut by: name an opacity texture, or leave 'Opacity' out !
[Error][MaterialShaderResource] The 'Opacity' of the 'RayTracing' of the shader material 'P3/BadRTOpacityParam' is refused: a number or a 'Float' parameter cannot go with a texture as 'Albedo', whose alpha the rays cut by: name an opacity texture, or leave 'Opacity' out !
[Error][MaterialShaderResource] The 'Roughness' of the 'RayTracing' of the shader material 'P3/BadRTFactorHigh' is refused: the 'Factor' of a 'Roughness' or of a 'Metalness' goes from 0 to 1 !
```

| Check | Result |
|---|---|
| The five `Ok*`, lane without ray tracing | 0 `[Error]` line |
| The five `Ok*`, ray-traced lane | 0 `[Error]` line |
| The seventeen wrong definitions of the first run | 68 distinct `[Error]` lines, the same as before the corrections (addresses aside) |
| Rays, standard against file, 3 × 3 captures | 0.034 to 0.048 (one launch: 0.040 to 0.049), at most 0.13 % of the pixels beyond 4 |

## Observations

- The comparison of the rays is where the first run left it (0.037 to 0.048): the corrections only changed what a load refuses,
  one bound of the shader time and comments.
- The texture name and the null threshold have no "before" run here: their binary of before was rebuilt first. Their mechanism was
  read in the code (the GLSL declared `uAlphaThreshold` twice; a null `Json::Value` served as the "not found yet" mark).
- Not shown by any run: the bound of `Renderer::shaderTime()` (the last 122 microseconds of an hour), the instanced sprite and the
  hit shaders' read of texture coordinates a geometry may not have (read in the code; the last two are older than this lot).

## Not run

Windows, macOS, AMD.

## References

- Item `saphir-surface-materials` (§ Owner decisions, the review); items `lit-particles-pipeline` and
  `rt-hit-uv-read-without-texture-coordinates`.
- [Graphics 46](../subsystems/graphics/46-materials-written-in-a-file.md) § Verified, § Known gaps; the ledger row of the lot.
- [The first run](2026-12-24-rtx-3070-ti-file-material-cutout-time-ray-tracing.md).
