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

1. **The macOS run**, where it was seen (Apple M6): the testbed's `terrain`
   (`forest=false,start-phase=25,day-duration=100000`), body (794.29, ground, 1763.57) looking at (803.5,
   ground(803.5, 1762.8), 1762.8), bottom left of the picture, `Core/Graphics/Texture/POMIterations` 0, 4 and 16:
   no curtain, no slice; under the validation layer, 0 `VUID-`. And the rock slope of doc 63 § Proof (pose
   `rock`), 4 steps: crests where the rock lies in part over the grass, not a carpet of bumps. Then delete this
   file (its knowledge is in doc 63).
2. Not looked at, to say in the doc when it is: the same border in MOTION, and on a device with mesh shader in the
   band its geometry hands over (4 to 2 pixels of depth), where the geometry and the parallax do not dig exactly
   one relief.
3. The cost of the averaged read (one more height read per step and per layer which covers in part), Release, on
   the two peers: doc 63 § Known gaps.

## References

- Graphics doc 63 § The parallax of the layers, § Proof, § Known gaps.
- Item `multi-layer-splat-material` (step 5).
