---
id: gltf-bench-hides-a-fallback-framing
title: The glTF conformance bench does not report a capture framed by the viewer's fallback
status: open
priority: unranked
scope: tools/gltf-conformance-bench
opened: 2026-09-14
tags: [gltf, measurement]
---

# The glTF conformance bench does not report a capture framed by the viewer's fallback

## Why

When the model viewer gets no extents in its 5 s, it frames on a default radius of 2 m and says so in the engine log alone (*"The imported content published no extents in time, using the fallback framing"*). `bench-report.json` says nothing:
a capture framed differently is read as the model's.

The case that revealed it, `TextureTransformTest` and its flat quads, is solved since 2026-12-27 (physics doc 11 § *A flat mesh*). A cold texture cache on a slow machine still leads there (item `model-viewer-always-times-out-waiting-for-the-model-extents`).

## What remains

- [ ] `bench.py` reads the journal of its instance after each opening and writes the fallback in the report of that model.

## References

- `tools/gltf-conformance-bench/README.md` § traps; `docs/subsystems/scenes-loaders/07-gltf-conformance-bench-results.md` § Traps.
