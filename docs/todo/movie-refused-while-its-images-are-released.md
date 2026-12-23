---
id: movie-refused-while-its-images-are-released
title: An animated texture disappears at random at a scene change - its frames are checked while their pixels are being released
status: open
priority: high
scope: Graphics/MovieResource (onDependenciesLoaded(), checkFramesAreUniform())
opened: 2026-12-23
tags: [tsan, concurrency, loading, textures, memory]
---

# An animated texture disappears at random at a scene change

## Why

`MovieResource::checkFramesAreUniform()` compares the size and the channels of every frame's pixmap at the end of the movie's
load. A frame of a store movie SHOWS a store image, and that image may still be there from the scene before, its pixels already
marked releasable by the texture that uploaded them. The release pass (`ResourceTrait::releaseLocalDataIfIdle()` →
`ImageResource::onReleaseLocalData()`, 5 s of grace) then empties the pixmaps one by one, on another pool worker, while the
movie compares them. The check holds no lease. What follows:

- a data race on the pixmap (ThreadSanitizer: `onReleaseLocalData()` against `checkFramesAreUniform()`);
- a refusal, when some frames are emptied and others are not:
  `Unable to load the movie 'explosion002': frame 9 is 0x0 with 3 channel(s) but frame 0 is 128x128 with 4 !`. The animated
  texture then fails, so do its material and its sprite: no explosion, no fire in that scene. The replacement fails too: item
  `default-animated-texture-cannot-be-built`.

When every frame is already released the check passes (all 0 x 0), and the texture reloads them: only a pass in progress
refuses.

Measured on 2026-12-23 (Linux, the testbed under ThreadSanitizer, the software device: everything is slow, the window wide): of
12 launches with three or four scene changes, 7 lost 2 to 5 movies (`explosion002` to `explosion005`, `fire001`).
In Release on a real GPU (RTX 3070 Ti), six launches of seven scene changes each, 4.9 to 6.4 s apart: none lost. A slower or
busier machine is the one that meets it.

## What remains

- Take the leases before the check: `MovieResource::leaseFrameImages()` already does it for the upload
  (`AnimatedTexture2D::createTexture()`), and reloads what was released. Held until the end of `onDependenciesLoaded()`.
- `CubemapMovieResource` compares nothing at the end of its load: not concerned (read on 2026-12-23).
- The size an image keeps after its release (`ImageResource::width()`, `height()`) is no way out: the pass writes it at that
  moment (`extractMetadata()`), under a mutex this reader does not take; the channels are not kept.
- Proof: the same launches under ThreadSanitizer, 0 report and 0 refused movie; the scene changes in Release.

## References

- `docs/subsystems/resources/03-resources-specific-rules.md` § CPU Copies (the leases),
  `docs/subsystems/resources/11-cpu-copy-release.md`; `movie-frames-stay-resident` (another subject: the frames' residency).
- `docs/rundb/2026-12-23-rtx-3070-ti-mesh-layers-read-once-published.md` (Observations).
