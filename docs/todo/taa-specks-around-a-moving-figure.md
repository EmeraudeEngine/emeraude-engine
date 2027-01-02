---
id: taa-specks-around-a-moving-figure
title: Temporal anti-aliasing - dark specks on the far ground where a figure has just passed
status: open
priority: high
scope: src/Graphics/Effects/Resolve/TAA.cpp
opened: 2027-01-02
tags: [taa, ghosting, disocclusion, defect]
---

# Temporal anti-aliasing - dark specks on the far ground where a figure has just passed

## Why
Around a figure which moves in front of a far ground with thin lines, grains of 1 to 3 pixels stay on the ground it has just uncovered, in rows, dark or the colour of the figure.
Found on macOS (Apple M6) and reproduced on Linux (RTX 3070 Ti), in both lighting lanes. None in the pictures taken with the temporal anti-aliasing off; still there with the reflections off.

## How to see it
The testbed's `animation-debug`, `model=uneven-ground`, free fly at (3.6, 0.2, 2.6) looking at (3.6, 0.1, 0.0), exposure pinned at f/8, 0.008 s, ISO 100, no frame limit. One picture every 0.4 s for half a
minute: the specks are beside the figure which climbs the stairs, rows 180 to 240, when it crosses the far ground.

## What remains
- Find which test keeps the history on some pixels of the uncovered ground and rejects it on their neighbours (`DebugView`, the same pose). A hypothesis, not tested: at a grazing angle on a far ground
  the depth range of the 3x3 is wide enough to accept the figure's depth on some rows.
- Tell whether `taa-saw-edge-inside-the-water` is the same fault.

## References
- The temporal anti-aliasing doc (graphics docs, `13-12-post-processing-effects/06`); the run `2027-01-02-apple-m6-scenes-released-and-cascades-validation`.
