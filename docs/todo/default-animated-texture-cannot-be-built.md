---
id: default-animated-texture-cannot-be-built
title: The default animated texture cannot be built - its RGB frames are refused by the mip chain
status: open
priority: high
scope: Graphics/MovieResource (load()), Graphics/TextureResource/AnimatedTexture2D, Graphics/MipChain
opened: 2026-12-23
tags: [textures, loading, fallback]
---

# The default animated texture cannot be built

## Why

`MovieResource::load()`, the default movie, makes frames of three channels (`ChannelMode::RGB`), the colours in Debug and the
noise in Release alike. `AnimatedTexture2D` hands the frames as they are to the two upload paths, and both take RGBA or one
channel only: `TextureCompressor::compress()`, then `MipChain::build()`. So the default resource, the one that must replace a
missing or broken animated texture, always fails:

    [Error][TextureCompressorService] Invalid pixmap: must be valid RGBA8 or one-channel (grey-scale) data.
    [Error][MipChain] Invalid pixmap: must be valid RGBA8 or one-channel (grey-scale) data.
    [Error][AbstractTextureResource] Unable to load texture resource (AnimatedTexture2DResource) 'Default' !

The material and the sprite that asked for it fail in turn: nothing is drawn, instead of the default pattern. Seen on
2026-12-23, each time a movie was refused (item `movie-refused-while-its-images-are-released`), in Debug.

The other defaults are converted: `ImageResource` and `CubemapResource` pass their pixmaps to
`TextureResource::Abstract::validatePixmap()`, which makes RGBA of three channels.

## What remains

- The default movie: `ChannelMode::RGBA`, as the default of `CubemapMovieResource` already is.
- The other frames a movie OWNS take the same path and are not converted either: those an application gives (`load(frames)`) and
  the WAD flats. Three channels there: convert them with `validatePixmap()`, or refuse them by name.
- Proof: a material that asks for a movie that does not exist draws the default frames, 0 `[Error]` from the texture, 0 `VUID-`.

## References

- `src/Graphics/MovieResource.cpp`, `src/Graphics/TextureResource/AnimatedTexture2D.cpp` (`createTexture()`),
  `src/Graphics/TextureResource/Abstract.cpp` (`validatePixmap()`).
