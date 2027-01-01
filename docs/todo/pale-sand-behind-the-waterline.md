---
id: pale-sand-behind-the-waterline
title: The sand a wave has just left is drawn paler than the wet sand around it
status: open
priority: high
scope: src/Graphics/Material/LayeredResource.cpp (the wetness and its sheet), the temporal anti-aliasing keeps what it draws
opened: 2027-01-01
tags: [layered-material, wetness, ocean, taa, defect]
---

# The sand a wave has just left is drawn paler than the wet sand around it

## Why
On the shore of `terrain` at 12 frames per second, without the temporal anti-aliasing, a pale band of sand 2 to 10 pixels wide follows the waterline where the water
draws back; the sand behind it is dark. With the anti-aliasing, one sliver stays per former position (3 to 4 bursts of 10 on Windows). None seen at 60.

## What remains
- Tell what the band is, without the anti-aliasing, at 12 and at 60: the wetness missing there, its sheet of water, or a wave read at another time than the surface drawn.
- Then correct the band at its source. The anti-aliasing only keeps it: same surface, same depth, no water on either side.

## References
- Graphics doc 63 (the sheet of water of the wetness); the run `2027-01-01-rtx-3500-ada-taa-water-identity-on-a-shore`.
