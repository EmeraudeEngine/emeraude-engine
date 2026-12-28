---
id: mip-chain-treats-the-height-in-a-data-alpha-as-an-opacity
title: The mip chain treats the height stored in a data texture's alpha as an opacity
status: open
priority: high
scope: Graphics/MipChain, Graphics/TextureCompressor, Graphics/TextureResource
opened: 2026-12-28
tags: [textures, texture-packing, mips, latent]
---

# The mip chain treats the height stored in a data texture's alpha as an opacity

## Why

A packed data texture holds the occlusion in R, the roughness in G, the metalness in B and the HEIGHT in A
(`docs/subsystems/graphics/39-material-texture-packing.md`, `TexturePacker.cpp`, the `Data` group). The mip chain decides what
an alpha means from the block format, never from the texture:

- `TextureCompressor.cpp`: `Treatment::alpha = (format == BlockFormat::BC7)`;
- `Texture2D.cpp`, the path that is not compressed: `Treatment::alpha = !isNormalMap()`.

With that treatment, `MipChain::build()` does two things to an alpha:

1. `dilateHoles()` rewrites the RGB of every texel whose alpha is 0 (below the cutoff for a binary mask) with the colour of
   its neighbours, the base level included. With a height in A: where the height is 0, the occlusion, the roughness and the
   metalness of the texel are replaced.
2. `AlphaCoverage::isBinaryMask()` then rescales the alpha of every level to hold a coverage. With a height that looks binary
   (a tiling of flat slabs and deep joints), the height of the mips is rescaled.

**Latent, found by reading the code on 2026-12-28 (engine `develop` 672706f6), not reproduced at runtime.** No material of
the store triggers it today: a data texture is packed from two maps at least, and the only material packed with a height
(`Grounds/Sand002`: occlusion, roughness, height) has no texel at 0 (minimum 1). `Grounds/Grass001-height` has 269 texels at 0
of 1024² and `Rocks/Rocks020-height` one, but those materials have a height alone, so nothing is packed. A layered material
(`multi-layer-splat-material`) carries a height in the alpha of every layer's data texture: it makes the defect live.

## What remains

- **Reproduce**: a material with an occlusion (or a roughness) map and a height map that reaches 0; compare R, G and B of the
  packed texture's base level with the sources at those texels (they must be equal).
- **The fix is the owner's choice** (which statement tells the chain what the alpha is):
  - the texture's usage (`TextureResource::Usage`, beside `sRGB`, `normalMap`, `fullResolution`);
  - the pack group (`TexturePacker`, the `Data` group says "not an opacity");
  - the role of the component that reads the alpha.
- ⚠️ The key of the `TextureCache` hashes the pixels, the size, the channel count, the mip count, the format and the sRGB flag
  (`TextureCache.cpp`), NOT the treatment: once the treatment follows the usage, the key (or the cache version) must tell it,
  or an entry compressed under the old treatment is served.
- The baked textures (`tools/texture-bake`, the `GPUTextures/` prefix) go through the same composition and the same chain:
  check them, and re-bake what was baked with a height at 0.

## References

- `src/Graphics/MipChain.cpp` (`build()`, `dilateHoles()`), `MipChain.hpp` (`Treatment`).
- `src/Graphics/TextureCompressor.cpp` (`compress()`), `src/Graphics/TextureResource/Texture2D.cpp` (`createFromPixelData()`).
- `docs/todo/multi-layer-splat-material.md` § Read in the code (2026-12-28).
