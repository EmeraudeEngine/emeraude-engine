---
id: moved-object-leaves-a-ghost-in-the-temporal-histories
title: An object put back elsewhere, or moving fast, leaves a ghost at its old place
status: open
priority: high
scope: emeraude-engine (Graphics: the temporal histories — anti-aliasing, indirect diffuse, shadows; Scenes: a node moved in one cycle)
opened: 2026-12-30
tags: [defect, graphics, temporal, taa, motion-vectors, ghosting]
---

# An object put back elsewhere, or moving fast, leaves a ghost at its old place

## Why

A wrong picture a user sees: where an object was, something of it stays for a while. Two peers reported it on
2026-12-30, from two demos of the testbed, on two OS, without looking for it.

- **macOS** (Apple M6, MoltenVK 1.4.2, the screen-space lane, window-less; engine `8ad709f8`), the testbed's
  `physics-joint-debug`: an object the scene has just put back elsewhere leaves a pale silhouette at its OLD place,
  with its shadow or its bounce of colour.
  - `scene=doors`, a picture 10 s after the load: two pale discs on the ground where balls lay, one with its
    shadow; thin blue arcs beside a door a ball has just passed; upright streaks inside the frame of a door which
    swings fast.
  - `scene=chains`, at 16 s: the box which went back on the stack.
  The scene puts them back with `Node::setLocalCoordinates()`, in one cycle, by several metres: nothing tells the
  renderer that it is a jump.
- **Windows** (RTX 3500 Ada, driver 621.47, window-less; engine `0bd7122e` with a local build fix), the testbed's
  `constraint-debug link=camera`: behind a moving object the uncovered ground shows a blocky, brick-like trail.
  Still there with the motion blur off; NOT seen with the temporal anti-aliasing off as well.
- **Linux** (RTX 3070 Ti): not seen in six pictures of `physics-joint-debug scene=doors`, one a second; none is
  known to fall in the first frames after a jump, so this proves nothing.

## What remains

1. Reproduce without luck: one object moved by a known distance at a known frame (a console command on a node),
   `temporalCapture(N)` from that frame, at a pinned exposure; count the pixels of the old place against the steady
   picture, frame by frame.
2. Attribute it, one history at a time (`PostProcess.disable(...)`): the temporal anti-aliasing, the indirect
   diffuse (item `path-ghost-in-indirect-diffuse-history`: its history never reads the reactive mask), the
   denoised shadows. The pale disc WITH its shadow points at more than one of them. NOT done.
3. The two symptoms may be two defects: a JUMP (the motion vector of the frame of the jump is several metres long,
   or the previous transform is the one of before the jump) and a FAST motion (the uncovered ground behind the
   object). Separate them before any fix.
4. Then the design, an owner decision: what a jump tells the renderer (a node "teleported" flag which cuts its
   motion vector and marks its old and new footprints reactive, as a path does when its point count changes —
   graphics doc 35), and what the uncovered ground rejects. Unreal Engine 5 and Unity HDRP both reset their
   histories on a camera cut; what each does for ONE object which jumps was not checked, and is to be read in their
   public documentation before the design.

## ⚠️ Traps

- The first frames after the jump are what matters: a picture a second cannot prove the absence.
- A reduced contact sheet hides thin trails (item `taa-lines-under-the-horizon`): read the captures at full size.
- A frame rate changes the picture of a trail (the swell on a shore: stripes at 12 frames per second, a comb at 60, the TAA doc § The WATER is known by what it is): note the frames per second.

## References

- Items `path-ghost-in-indirect-diffuse-history`, `taa-lines-under-the-horizon`,
  `particles-and-translucents-report-no-motion`.
- The peers' pictures are not in the repository.
