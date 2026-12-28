---
id: fire-particles-show-blocky-red-squares-at-their-edge
title: A bright fire is surrounded by blocky red-orange square fragments
status: open
priority: high
scope: not located — candidates: the particles' sprite material (flipbook texture, its compression), the HDR path around a saturated source (bloom, the overflow census, the temporal resolve), the traced effects at half resolution
opened: 2026-11-16
tags: [defect, rendering, measured]
---

# A bright fire is surrounded by blocky red-orange square fragments

## Why

The testbed's `game-logic`, a night scene: the fire at the foot of the white statue is a saturated white-yellow core,
and its edge is lined with small axis-aligned SQUARES of red and orange, a few pixels wide each, instead of a soft
falloff. Seen on two machines on 2026-11-16, 20 s after the start, window-less:

- Linux (RTX 3070 Ti, Release, ray-traced lane, the validation layer loaded, 0 VUID): three captures of three builds
  of that day — before and after the day's changes — show the same squares.
- macOS (Apple M6, MoltenVK, screen-space lane): "its edges show blocky orange-red square fragments in both images,
  more visible in the first" (the peer's reading, round 14).
- Windows (RTX 3500 Ada) described "red particles" around the fire without calling them blocks.

The owner ranked it a defect. Nothing was measured beyond the pictures: which pass produces the squares is unknown.

## What remains

- **Two of the causes are gone (2026-12-28, graphics doc 13-12 § 06 and 57):** the thin red outlines around the flame were the flames of
  the previous frames, kept by the temporal anti-aliasing (`game-logic fire=sprite`: 38.9 % of the flame's box past 8 / 255, now 4.5 %); the
  large pale squares, seen on 2026-12-27 and 28 only, were the opacity floor of 0.002. What is left is the flame itself, in hard red blocks,
  with the anti-aliasing off as well: the lead below stands, the resolve is out of it.
- **Lead (2026-12-24, by reading, NOT measured): the source picture and its dynamic range, not a pass.** The
  testbed's `fire001` is 60 frames of 64 × 64 texels on a 16-colour palette (`file` on its frames: "4-bit
  colormap"), drawn `Add` at `EmissiveStrength` 5000 on a quad several metres high: one texel covers many pixels.
  The unlit path writes `texel × 5000` nits, so a dark red palette entry (128, 0, 0) is still ~1 080 nits in its red
  channel (~230 nits of luminance), far above a night exposure. The default tone mapper is Narkowicz's ACES fit,
  per channel, without the colour matrices (`Effects/Camera/ToneMapping.cpp`): a pure red stays a saturated red at
  any luminance, it never desaturates toward white. The bilinear ramp between an edge texel and its transparent
  neighbour then saturates over most of its width, and the texel's footprint reads as a hard square of red or
  orange. It fits what was seen: axis-aligned squares of a few sizes, on both lanes and three systems. Check first:
  the squares' size against one texel of the 64 × 64 frame at the capture's distance; the same pose with the
  emissive strength lowered until the edge sits under the shoulder (the squares must become a soft ramp); the
  `Reinhard` operator against `ACESFilmic`.
- Locate the pass: disable the post-process effects one at a time on the live scene
  (`Core.SceneManagerService.PostProcess.*`: `getStatus`, `disable`, `select`) and capture the fire each time; then the
  particles alone (their material, their flipbook texture's format) — a RenderDoc capture of the particles' draw and of
  the first pass that shows the squares.
- The squares are axis-aligned and of a few sizes: compare their size with a texel of the flipbook at that distance,
  with a block of its compressed format, and with a pixel of a half-resolution effect.
- Proof when fixed: the same capture, a soft edge, on Linux and one peer.

## ⚠️ Traps

- `game-logic` moves: the fire's shape differs at every capture, and the squares with it. Compare several captures.
- A capture's fire is found by its colour (red above 200, blue under 140 in the 8-bit picture), not by a fixed
  position: the camera view shifts between launches.

## References

- Graphics doc 13-12 § *The overflow census* (what FP16 does to the scene radiance around a saturated source).
