---
id: sea-streaks-for-an-eye-at-the-waterline
title: Vertical streaks at the bottom of the picture for an eye a few centimetres above a sea
status: open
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

## What remains

1. Reproduce: free-fly, the eye at the sea level + 0.05 m over 2 to 4 m of water, looking back at the shore 20 to
   40 m away, a little upward. A capture at +0.05 m, +0.25 m, +1 m and +1.7 m tells from which height it is gone.
2. Diagnose. ⚠️ Nothing is proven. A hypothesis only: the transmission through the grab pass displaces the read by
   the refraction, and at that grazing closeness the displaced read leaves the screen at its lower edge, where the
   clamped edge texel is repeated along the column. The switches that would separate the causes: the transmission's
   thickness factor (`StandardResource::setWaterVolume()`, its second argument), the depth-based opacity, the shore
   foam, the caustics, the surface's per-pixel normal against a flat one.
3. Fix in the shader, prove on the two demos at the heights of step 1, on the three OS.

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
