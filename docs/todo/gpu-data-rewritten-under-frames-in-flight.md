---
id: gpu-data-rewritten-under-frames-in-flight
title: Bindless slots and the overlay surfaces still rewritten in place while submitted frames read them
status: open
priority: high
scope: Graphics (BindlessTextureManager, Renderer grab pass, overlay surface images)
opened: 2026-11-04
tags: [vulkan, descriptors, frames-in-flight]
---

# Bindless slots and the overlay surfaces still rewritten in place while submitted frames read them

## Why

A frame SUBMITTED but not yet executed reads the GPU data as it is when the GPU runs it, not as it was when the frame
was recorded. `UPDATE_AFTER_BIND` does not freeze a submitted frame's descriptors. The IBL slots were the measured
case: one shared group, rewritten each frame, gave two frames of a day sun over a night IBL on AMD RADV (4 frames in
flight, GPU-bound). They now have one group per frame in flight (engine 4a29d706, graphics doc 06-6 § Reserved Slots;
the former item `bindless-ibl-slots-rewritten-while-in-flight`), and so do the material uniform blocks (2026-11-11,
graphics doc 05-5 § Per-frame regions; AMD round 7's "glossy lift", graphics doc 13-12 § 43, was its likely visible
case — not re-measured on AMD yet). The same class remains elsewhere:

- **The animated textures' 2D views**: `BindlessTextureManager::syncTextureSet()` → `writeAnimatedTexture2D()`
  rewrites the slot every frame with the current frame's view. A pending frame shows a later animation frame.
- **`clearTextureSet()`** (scene disable / switch): parks the leaving scene's slots and every IBL group on the defaults
  while frames of that scene may still be pending. It also returns early, WITHOUT resetting the IBL groups, when the
  set has no 2D or cube entry.
- **The grab pass**: `Renderer::refreshGrabPass()` rewrites `GrabPassSlot` / `GrabPassDepthSlot` when it is recreated.

- **Overlay surface images** (2026-11-11): a region re-upload (`ImageTransferOperation::transferRegion()`) rewrites the
  ACTIVE image in place, on a rotated graphics queue, while frames in flight on the renderer's queue may still sample
  it; it waits for the previous WRITES of the image (vulkan doc 25), not for those reads. Synchronization Validation
  reported nothing on Linux (a downstream application's web views, `light-and-shadow-debug`): read why first (the
  frame fence of the slot? the layer's tracking?) before calling it a defect.

## Reading of 2026-12-15 (consolidation campaign, lot B; not measured)

- **The rule.** The bindless bindings carry `UPDATE_AFTER_BIND | PARTIALLY_BOUND` (`BindlessTextureManager.cpp`, the
  layout creation). `UPDATE_AFTER_BIND` only covers updates between the bind and the SUBMISSION;
  `UPDATE_UNUSED_WHILE_PENDING` (not set here) would only allow updating descriptors a pending command buffer does NOT
  use. Rewriting a slot that a submitted frame reads is outside both, so the GPU can read either value. Core
  validation's pending-update check (`VUID-vkUpdateDescriptorSets-None-03047`) exempts `UPDATE_AFTER_BIND` bindings,
  which is why the layer stays silent.
- **Animated textures**: `syncTextureSet()` → `writeAnimatedTexture2D()` rewrites ONE slot per animated texture at every
  frame (`imageViewForFrame(frameIndexAt(sceneTimeMS))`), so a pending frame can sample a later animation frame. The
  texture is already a 2D array with one view per frame. Two models: one slot per frame in flight (the IBL model;
  `MaxFramesInFlight` = 5, the material would read its slot from its per-frame region, graphics doc 05-5 § Per-frame
  regions), or a `sampler2DArray` slot written once plus the animation layer in the per-frame material block (no
  descriptor written per frame; Saphir change).
- **The grab pass**: `Renderer::refreshGrabPass()` retires the old images (alive in the deferred destructor) but
  rewrites `GrabPassSlot` / `GrabPassDepthSlot` to the new ones, so a pending frame samples an image it did not blit.
  It runs at a resize and at every `recreateSceneTarget()`, which the per-frame "settle the chain" decision can call
  in the middle of a run. The IBL model fits: 2 × `MaxFramesInFlight` 2D slots below `FirstDynamicSlot` (16), each
  frame writing its own pair, the readers adding a frame base like `iblSlotBase`.
- **`clearTextureSet()`**: the slots are allocated PER SCENE from `FirstDynamicSlot` (`Scenes::BindlessTextureSet`),
  so two scenes share indices and the next scene's `syncTextureSet()` overwrites them anyway. The parking exists for
  destruction, which `Scenes::Manager::deleteScene()` already drains. Its early return (no 2D nor cube entry) skips
  the IBL reset, which is harmless: each frame rewrites its own group at its next sync.
- **Overlay surfaces**: not read yet.

## What remains

- For each case, read how it is buffered and say which frames can read it. Measure the visible ones with
  `temporalCapture(N, triggerFrame, command)` on AMD (a GPU-bound device with frames in flight; the RTX shows none).
- The fix per case is the owner's decision. The IBL's per-frame copy is one model; others are a deferred write once
  the frames that used the old value have completed, or a slot that is never reused while in flight.

## References

- Graphics doc 06-6 § Reserved Slots (the per-frame IBL groups and the in-flight rule), graphics doc 13-12 § 43,
  `docs/caution-points.md` (the corrected UPDATE_AFTER_BIND notes).
