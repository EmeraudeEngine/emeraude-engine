---
id: layered-parallax-curtains-where-a-thin-layer-covers
title: The parallax of the layers draws curtains where a thin layer covers another
status: in-progress
priority: high
scope: emeraude-engine (Graphics/Material/LayeredResource: the march of the stack)
opened: 2026-12-30
needs: [macos]
tags: [defect, materials, layered-material, parallax, terrain, macos]
---

# The parallax of the layers draws curtains where a thin layer covers another

## Why

A defect a user saw on every device WITHOUT mesh shader (macOS, an Intel integrated GPU), where the parallax of a
layered material draws the whole relief of the ground: where a grass thins out over a sand, the grass was smeared
down the slope into curtains (4 steps), into stacked slices (16 steps).

Corrected on 2026-12-31: in the march, a layer which covers in part is compared by its height averaged over the
depth of the relief (the owner's choice, "G : hauteur moyennée", after the mask alone, chosen the day before,
was measured to erase the crests of a layer laid in part over a wide area; mechanism, what isolated it, the
shares tried and the proof on Linux: graphics doc 63 § The parallax of the layers, "The shares of the march").

## What remains

The macOS run is done (2026-12-31, Apple M6, run `2026-12-31-apple-m6-layered-parallax-share-picture-and-cost`): no
curtain at 4 steps, no slice at 16, the crests of the rock slope kept, 0 `VUID-`. The defect is corrected where it was
seen. What keeps this file open is what the correction costs:

1. **The averaged read cost +0.66 ms on a rock slope at 4 steps on that device** (+0.26 ms at the shore), nearly as
   much as the whole parallax cost before. Since 2026-12-31 it is one read at a level of detail instead of an
   anisotropic one: the same picture against the geometry's on Linux, 2.5 to 3.3 ms less on an Intel integrated GPU
   there (doc 63 § The shares of the march, run `2026-12-31-multi-layered-parallax-share-read-at-a-level-of-detail`).
   Remains: the same table on the Apple M6 (the peer keeps the binary of before the share and its method) and under
   Windows, the picture and the cost.
2. The Windows run is done (run `2026-12-31-multi-layered-parallax-share-on-windows`): the picture is right on its
   Intel GPU and in the hand-over band of its RTX; the parallax costs 1.5 to 1.6 times what it cost the day before
   on a rock slope (Intel +4.98 → +7.88 ms at 4 steps, RTX +0.25 → +0.39 ms), with the anisotropic read.
3. Not looked at, to say in the doc when it is: the same border in MOTION, and on a device with mesh shader in the
   band its geometry hands over (4 to 2 pixels of depth), where the geometry and the parallax do not dig exactly
   one relief.

Then delete this file (its knowledge is in doc 63).

## References

- Graphics doc 63 § The parallax of the layers, § Proof, § Known gaps.
- Item `multi-layer-splat-material` (step 5).
