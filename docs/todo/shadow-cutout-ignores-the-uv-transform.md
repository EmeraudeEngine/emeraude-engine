---
id: shadow-cutout-ignores-the-uv-transform
title: The shadow of a cutout reads its alpha without the UV transform of the picture
status: open
priority: high
scope: Graphics/Material/StandardResource
opened: 2026-12-28
tags: [materials, shadows, cutout, shader-generation, latent]
---

# The shadow of a cutout reads its alpha without the UV transform of the picture

## Why

The colour pass of a standard material reads every texture at its TRANSFORMED coordinates
(`StandardResource::transformedTexCoords()`: the component's scale, offset and rotation, the second coordinate set,
the parallax coordinates). The shadow pass of a cutout does not: `StandardResource::generateShadowAlphaTestCode()`
reads the alpha source at the raw primary coordinates,

```
texture(<sampler>, sv2DTexCoord0).<channel>
```

so a cutout whose alpha picture is repeated, shifted, turned, or read on the second set casts a shadow whose holes do
not sit where the picture's are. (The imposter branch of the same function has its own coordinates and is not
concerned.)

- Found by READING on 2026-12-28 (the study of the common description level), read again in the code; NOT reproduced
  by a run.
- Latent in the store: of the 16 definitions whose alpha comes from a texture, one writes a transform, the identity.
- Reachable by an imported asset (a texture transform, or a second coordinate set, on a masked base colour) and by any
  definition which writes `UVW` on a cutout.

## What remains

1. Reproduce: a cutout (`AlphaThreshold` on the albedo) with `"UVW": [4, 4, 1]`, on a quad under a directional light;
   the holes of the shadow against the holes of the picture.
2. The shadow pass reads the alpha source through the same coordinates as the colour pass: the block is already
   declared there (the threshold), the transform tables are in it. What the shadow program must then provide of the
   vertex stage (the second coordinate set) is to check: its key and its vertex code.
3. Proof: the picture of step 1 before and after, 0 `VUID-`, and a cutout without a transform unchanged to the bit of
   its closest pair.

## References

- `src/Graphics/Material/StandardResource.cpp` (`generateShadowAlphaTestCode()`, `transformedTexCoords()`,
  `alphaSourceTextureComponent()`), `src/Saphir/Generator/ShadowCasting.cpp`.
