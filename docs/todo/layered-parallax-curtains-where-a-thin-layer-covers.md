---
id: layered-parallax-curtains-where-a-thin-layer-covers
title: The parallax of the layers draws curtains where a thin layer covers another
status: open
priority: high
scope: emeraude-engine (Graphics/Material/LayeredResource: the march of the stack)
opened: 2026-12-30
needs: [intel-igpu]
tags: [defect, materials, layered-material, parallax, terrain, macos]
---

# The parallax of the layers draws curtains where a thin layer covers another

## Why

A defect a user sees on every device WITHOUT mesh shader (macOS, an Intel integrated GPU), where the parallax of a
layered material draws the whole relief of the ground (graphics doc 63 § The parallax of the layers).

Seen by the macOS peer on 2026-12-30 (Apple M6, MoltenVK 1.4.2; engine `cef/parallax-layers` at `0bd7122e`), on
the testbed's `terrain` (`forest=false,start-phase=25,day-duration=100000`), at a shore where the grass thins out
over the sand: body (794.29, ground, 1763.57), looking at (803.5, ground(803.5, 1762.8), 1762.8), bottom left of
the picture.

- 0 steps (`Core/Graphics/Texture/POMIterations` = 0): thin blades of grass on the sand, as before the parallax.
- 4 steps (the testbed's default): the grass is smeared down the slope into hanging curtains with a sharp upper
  edge.
- 16 steps: the same patches become stacked slices, a terrace pattern. More steps do not cure it.

Elsewhere at eye height (mud, rock slope) the same run shows a clean relief, the same shapes at 4 and 16 steps.

## What remains

1. Reproduce it on the Intel GPU of the Linux workstation (`Core/Video/VulkanDevice/ForceGPU`), same pose, and
   find the mechanism. NOT established. A lead, not verified: where a layer covers the one below in patches,
   `emCover()` cuts between the two heights over a short `BlendDepth`, and the two layers dig different depths
   (80 mm of grass against 110 mm of sand): the relief `emReliefBy()` marches has steps of centimetres there, and a
   march over a cliff draws its wall with one stretched texel column (the classic limit of parallax occlusion
   mapping on a discontinuous height field). The geometry path shows nothing of it: a vertex every few centimetres
   smooths the same relief.
2. Decide the fix with the owner (a design choice: the share the march mixes with, a slope limit on the mixed
   relief, a fade of the parallax where the cover is partial, …), with what Unreal Engine 5 and Unity HDRP do for
   a height-blended border under pixel displacement.
3. Look at the same pose WITH mesh shader, in the band the parallax takes between 4 and 1 pixel of depth: not
   looked at.

## ⚠️ Traps

- The known gap "a border between two layers does not follow the parallax" (doc 63) was written as a shift of a
  few centimetres. This is plainly visible at eye height: do not close it as that gap.
- The masks of the layers are computed ONCE before the march, at the pixel, not where the view meets the relief:
  a second lead, not verified either.

## References

- Graphics doc 63 § The parallax of the layers, § Known gaps.
- Item `multi-layer-splat-material` (step 5).
- The peer's pictures (0 / 4 / 16 steps side by side) are not in the repository: ask the session which ran it, or
  run the pose again.
