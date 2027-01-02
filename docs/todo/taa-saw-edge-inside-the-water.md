---
id: taa-saw-edge-inside-the-water
title: Temporal anti-aliasing - a saw edge inside the water, beside the foam, at a low frame rate
status: open
priority: high
scope: src/Graphics/Effects/Resolve/TAA.cpp
opened: 2027-01-01
tags: [taa, water, ocean, ghosting, defect]
---

# Temporal anti-aliasing - a saw edge inside the water, beside the foam, at a low frame rate

## Why
On the shore of `terrain` at 12 frames per second, a zone of half-faded foam ends in a saw edge (up to 80 pixels long, teeth of about 10) or in a comb of 3 to 4 pixels.
On both sides of the change which made the water known (2027-01-01): 2 bursts of 10 on macOS before and after, 3 then 5 on Windows with another swell. Gone with the
temporal anti-aliasing off. None reported at 60.

Seen with it on Linux at 12 (2027-01-02): dotted lines one pixel wide, on the sand a wave has just left and inside the foam, parallel to the waterline. Same family or not: not told.

## What remains
- Find which test keeps the faded foam on one side of the edge and rejects it on the other (`DebugView`, the same pose). Not searched: the depth range of the 3x3 and the
  large-change test are the two candidates, a hypothesis.

## References
- The temporal anti-aliasing doc, § The WATER is known by what it is; the runs of 2027-01-01 (`rtx-3500-ada`, `apple-m6`, `rtx-3070-ti`).
