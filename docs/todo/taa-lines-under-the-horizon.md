---
id: taa-lines-under-the-horizon
title: Temporal anti-aliasing - a moving object leaves thin vertical lines on the ground under the horizon
status: open
priority: high
scope: src/Graphics/Effects/Resolve/TAA.cpp
opened: 2026-12-24
tags: [taa, motion-vectors, ghosting]
---

# Temporal anti-aliasing - a moving object leaves thin vertical lines on the ground under the horizon

## Why

A crate shaken sideways in front of a flat ground leaves vertical lines of its own colour, 1 to 2 px wide, where its edges passed.
Seen on Linux (RTX 3070 Ti) and Windows (RTX 3500 Ada), 1280x720, in the band y = 361 to 401 only, the horizon being at y = 360.
Unreal Engine 5 (TSR) and Unity (HDRP TAA) reject such a history: below the reference.

## Cause (by calculation, not yet by an experiment)

The motion marker keeps the mark of a moving object while the pixel is on an edge: `farthestLinear > nearestLinear * 1.05` over the
3x3 neighbourhood. On a flat ground seen at a grazing angle, the depth n rows under the horizon goes as 1 / n: the 3x3 range is
(n + 1) / (n - 1), above 1.05 for n < 41. The whole band of 40 rows is an "edge" without any edge, the mark never falls, and the
colour of the object is never rejected. That is the band measured. A comment of the shader already names it for the reactive mask.

## Seen again with a really moving object (2026-12-30)

A skinned character moving a white blade, then a dark arm, in front of a plain light-grey band under the horizon
(the testbed's `animation-debug model=uneven-ground` on Apple M6 / MoltenVK, then a scene with a hand that reaches
another on Linux, RTX 3070 Ti, 1280x720, 0 `VUID-`): thin dark lines one pixel wide stay on the band, each the
outline the blade or the arm had in a past frame, one per frame, fanned along the movement. So a really moving
object leaves them too (the control asked below), and in the colour of its EDGE, not of its body. NOT proven: that
the temporal anti-aliasing is the cause (no run with it off), nor that the band of the calculation above holds
here (the lines cover more than 40 rows in the pictures).

## What remains

- The run with the temporal anti-aliasing off on the 2026-12-30 scene, then the band measured against the calculation.

- Control: the same movement by a REALLY moving object. The calculation says it leaves the same lines, `displace()` being only what
  revealed it; if it does not, look at the previous position of `displace()`.
- An edge test that a plane does not pass (the second difference of the depth, or of its inverse, linear in screen space on a plane).
  The choice is the owner's.
- Prove it on `beams`, `relief` and a thin moving blade: the marker exists for them (2026-09-28), and its cost was measured.

## Traps

- Read the captures at full resolution: the lines vanish in a reduced contact sheet, and two sessions concluded "no trail".

## References

- [topic 46](../subsystems/graphics/46-materials-written-in-a-file.md) § *Verified*;
  [the Windows run](../rundb/2026-12-24-rtx-3500-ada-file-material-displace-validation.md).
