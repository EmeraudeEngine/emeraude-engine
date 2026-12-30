---
id: shadow-blots-and-marks-on-low-tilted-tiles
title: Shadows - low tilted tiles cast blots with streaks, and a flat ground shows regular dark marks
status: open
priority: high
scope: unknown (the sun's shadow maps, the contact shadows or a denoised lighting term)
opened: 2026-12-30
tags: [shadows, artefact]
---

# Shadows - low tilted tiles cast blots with streaks, and a flat ground shows regular dark marks

## Why

A defect a user can see, reported by the macOS peer (Apple M6, MoltenVK) and seen again on Linux (RTX 3070 Ti,
1280x720 window-less, 0 `VUID-`) on the testbed's `animation-debug model=uneven-ground`, a ground of low tiles
tilted by a few degrees, some centimetres high:

1. on the tiles, the shadow a tile casts on the next one is a soft blot crossed by parallel streaks, not an edge,
   and the borders between two tiles are a jagged comb;
2. on the FLAT ground around them, where nothing casts a shadow, faint small dark marks of the same shape repeat at
   regular intervals, one or two per square of the ground's grid. Barely visible as rendered, clear with the
   contrast raised six times.

Unreal Engine 5 (virtual shadow maps) and Unity HDRP (cascades with PCSS) draw an edge there: below the reference.

## What remains

- Nothing was investigated. First: which term draws each of the two (`PostProcess.disable` / `select` live, the
  sun's shadow mode `classic` against the cascades, the contact shadows off, the ray-traced lane against the
  screen-space one), then whether the two share a cause.
- The marks of the flat ground repeat with the ground's grid: check them against the texel of the shadow map and
  against the ground's own texture before anything else.

## How to see it

`animation-debug model=uneven-ground`; `Act.freeFly(true)`, `Act.setPosition(3.6, 1.5, 1.6)`,
`Act.lookAt(3.6, 0.1, 0.0)` from above, `Act.setPosition(3.6, 0.2, 2.6)` for the low view.

## References

- Run `2026-12-30-apple-m6-layered-normal-maps-and-held-axis-validation` (the peer's observation).
