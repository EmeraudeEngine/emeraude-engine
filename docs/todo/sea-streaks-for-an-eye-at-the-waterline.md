---
id: sea-streaks-for-an-eye-at-the-waterline
title: Vertical streaks at the bottom of the picture for an eye a few centimetres above a sea
status: in-progress
priority: high
scope: Graphics/Material (the grab-pass transmission of a water surface), Graphics/Renderable/OceanResource
opened: 2026-12-29
tags: [water, ocean, defect, refraction]
---

# Vertical streaks at the bottom of the picture for an eye a few centimetres above a sea

## Why

With the eye about 5 cm above the level of a sea whose material declares its water, the lower third of the picture
shows vertical streaks: what is seen of the seabed through the nearest water is drawn out in upright bands instead of
a picture of the bed. The owner, 2026-12-29: "oui les stries sont un défaut, il faudra règler."

Seen on Linux (RTX 3070 Ti, window-less 1280 × 720, validation layer on, 0 VUID) in two demos of the testbed:

- its 16 km relief demo, a calm sea (a 6 m/s wind over a fetch of 16 km): the streaks are clean and
  cover the lower third;
- its archipelago demo (the open sea, a fetch of 100 km): the same at the same height, less clean, the waves blur it.

So it is not new with the calm sea: the calm sea makes it easier to see.

## What is known (2026-12-31)

Reproduced on Linux (RTX 3070 Ti, window-less 1280 × 720, validation layer on, 0 VUID, the exposure pinned f/8,
0.008 s, ISO 100) in the testbed's 16 km relief demo (its forest off, the sun frozen), the eye over 2.67 m of water at
(-579.56, -155.29), looking at the shore 30 m away, 5.7° upward:

| Eye above the level | The streaks start at row (of 720) | Row where the displaced read leaves the screen, computed |
|---|---|---|
| +0.05 m | the eye is under a wave there: the view from under the level, another path | 519 |
| +0.25 m | 608 | 610 |
| +1.00 m | 674 to 680 | 674 |
| +1.70 m | 690 | 690 |

So the defect is not one of the waterline: it is there at the height of a standing eye, only smaller (the last
30 rows). The measured row is where the mean vertical gradient of the picture falls under its horizontal one; the
computed row is where `gpScreenUV + gpOffset` passes 0.999 for a flat surface, an index of 1.33 and the ray of 0.5 m
the testbed gives its sea (`setWaterVolume(water, 0.5F)`). They agree within a few rows: **the cause is the clamp of
the displaced read** in `StandardResource`'s grab-pass transmission
(`clamp(gpScreenUV + gpOffset, vec2(0.001), vec2(0.999))`, three sites: with dispersion, without, the low quality
tier). Below that row every pixel of a column reads the bottom row of the grab pass.

It is a limit of every refraction read in screen space: what the refracted ray reaches is under the lower edge of the
picture, and the picture does not hold it. The same holds at the three other edges, and for any transmitting surface
near an edge (a glass pane): the sea only makes it large.

## What is done (2026-12-31)

Owner: **"Déplacement borné"** (asked with a fade to the water's colour and a refracted ray in the ray-traced lane
as the other ways). The displaced read is bounded by a share of the room up to the edge of the picture
(`grabPassBoundedOffset()`, `StandardResource::GrabPassEdgeShare` 0.5; saphir doc 14 § The displaced read stays in the
picture). On Linux the streaks are gone at +0.25 m, +1 m and +1.7 m in the two demos, a glass away from the edges is
not changed (run `2026-12-31-rtx-3070-ti-grab-pass-read-bounded-at-the-edge`). macOS and
Windows (runs `2027-01-01-apple-m6-grab-pass-read-bounded-at-the-edge`,
`2027-01-01-rtx-3500-ada-grab-pass-read-bounded-at-the-edge`): the streaks gone too, and bright marks found against the
left and right edges; each axis is bounded alone since (run `2027-01-01-rtx-3070-ti-grab-pass-read-bounded-on-each-axis`): gone on
Linux, on macOS and on Windows (runs `2027-01-01-apple-m6-grab-pass-read-bounded-on-each-axis`,
`2027-01-01-rtx-3500-ada-grab-pass-read-bounded-on-each-axis`).

## What remains

1. The owner's verdict on the share, by the pictures (0.5 against 0.75, shown 2026-12-31).

## ⚠️ Traps

- The view from UNDER the level is another path (the water volume effect and the waterline of the item
  `underwater-view`): this defect is seen from the air, just above the surface.
- The item `underwater-view` records a DITHER on the edges of the water surface seen at grazing closeness: another
  symptom, cause not investigated either; check whether one cause gives both before closing either.

## References

- Unreal Engine 5 (Single Layer Water) and Unity HDRP (Water System) refract the scene colour in screen space too and
  fall back when the displaced read leaves the screen or lands on something in front of the surface (their public
  documentation; not read again for this item). A camera at the waterline is a known hard case there as well, which
  they cover with a dedicated waterline / meniscus pass.
- `docs/subsystems/graphics/59-the-water-and-what-stands-before-it.md`, `docs/todo/underwater-view.md`.
