---
id: taa-thin-lines-on-the-sand
title: Temporal anti-aliasing - thin pale lines on the sand, one per position of the waterline
status: open
priority: high
scope: src/Graphics/Effects/Resolve/TAA.cpp
opened: 2027-01-02
tags: [taa, water, ocean, ghosting, defect]
---

# Temporal anti-aliasing - thin pale lines on the sand, one per position of the waterline

## Why
On the shore of the testbed's `terrain` at 12 frames per second, a wave which draws back leaves lines one pixel wide on the sand, pale or dark, each along a former position of the waterline. Some widen into a
small pale patch. Seen on an RTX 3070 Ti and on an Apple M6; fewer at 60 (14 pictures of 60 against 43 at 12, rough counts on macOS).

## What remains
- Find what writes them. Not told yet: whether a picture WITHOUT the temporal anti-aliasing holds one such line at the waterline of the moment, which the history would then keep, or whether the resolve makes them.
- Ruled out (2027-01-02): tagging as water every pixel whose 3x3 shows some (the light a neighbour of the water borrows from it) changed nothing, 133 lines then 139.

## How to see it
`forest=false,clouds=false,start-phase=25,day-duration=100000`, free flight at (794.29, 204.00, 1763.57) looking at (803.54, 201.92, 1762.83), exposure f/8, 0.008 s, ISO 100, `Core/Video/FrameRateLimit` = 12. The bottom
of the picture, left of the foam, when a wave leaves.

## References
- The temporal anti-aliasing doc, § The WATER is known by what it is; the runs `2027-01-02-rtx-3070-ti-taa-depth-by-degrees` and `2027-01-02-apple-m6-histogram-metering-and-wet-sand`.
