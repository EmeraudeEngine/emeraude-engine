---
id: straight-steps-on-the-dry-wet-edge
title: The edge between the dry and the wet sand is cut in straight oblique steps
status: open
priority: high
scope: src/Graphics (the wetness which follows the waves), src/Scenes/SeaLight.hpp
opened: 2027-01-02
tags: [wetness, ocean, layered-material, defect]
---

# The edge between the dry and the wet sand is cut in straight oblique steps

## Why
On the shore of the testbed's `terrain`, where the water has just withdrawn, the pale dry streaks of the sand are cut by sharp, straight, oblique edges, like steps. Seen on Windows (RTX 3500 Ada) in 3 to 7 pictures
of 60 at 12 frames per second, before and after the correction of the sand behind a wave. Not looked for on Linux nor on macOS.

## What remains
- Reproduce it (pose below), with the temporal anti-aliasing off first: the history or the wetness itself?
- Find what the straight edges follow. Nothing was looked into: the triangles of the sea's mesh and the cells of what remembers the wetness are two things to rule out, not a conclusion.

## How to see it
`forest=false,clouds=false,start-phase=25,day-duration=100000`, free flight at (794.29, 204.00, 1763.57) looking at (803.54, 201.92, 1762.83), exposure f/8, 0.008 s, ISO 100, `Core/Video/FrameRateLimit` = 12.

## References
- Graphics doc 63, § The wetness which follows the waves; the run `2027-01-02-rtx-3500-ada-histogram-metering-and-wet-sand`.
