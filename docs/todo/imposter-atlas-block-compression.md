---
id: imposter-atlas-block-compression
title: Octahedral imposters — compress the atlases (BC7), 8 bytes per texel uncompressed today
status: open
priority: medium
scope: Graphics (ImposterAtlas), emeraude-base TextureCompressor
opened: 2026-09-21
tags: [vegetation, lod, imposter, memory]
---

# Octahedral imposters — compress the atlases

## Why

Per variant, 1024² × (albedo RGBA8 + normal and depth RGBA8 since 2026-12-25, 5 mips) ≈ 11 MB of VRAM uncompressed, 16 MB where the device
falls back to RGBA16F (graphics § 15e). The 8 GB VRAM ceiling is a design constraint; BC7 would divide it by four. ⚠️ The normal texture uses its four
channels: the length of the normal is the spread of the leaves and `w` is the depth, so BC5 (two channels) loses both.

## What remains

- Compress after the bake (the atlas is baked at load: the compression cost lands in the load hitch), or decide a GPU
  compressor.
- Check the coverage edge survives BC7 (premultiplied albedo), and the mip chain (emeraude-base `generateMip()` is the
  mip filter since the BC7 fix, caution-points § *The BC7 mip chain lost the mean*).
- Measure the VRAM before/after and the load time.

## References

- Graphics § 15e (`docs/subsystems/graphics/24-15e-octahedral-imposters-the-last-rung-of-a-tree.md`).
