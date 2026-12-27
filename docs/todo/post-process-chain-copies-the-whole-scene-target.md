---
id: post-process-chain-copies-the-whole-scene-target
title: The post-process chain copies every attachment of the scene target — the scene is held twice in GPU memory
status: open
priority: high
scope: Graphics/PostProcessor, Graphics/PostProcessStack, Graphics/SceneRenderTarget
opened: 2026-12-01
tags: [gpu-memory, post-processing, g-buffer, owner-top-10]
---

# The post-process chain copies every attachment of the scene target — the scene is held twice in GPU memory

## Why

Seen while writing the frame path plan (`docs/schemas/frame-path.html`, stage "Hand the scene to the chain", image
"The chain's copy", open points); the copy is confirmed in the code on 2026-12-01, the sizes are COMPUTED from the
formats, not measured. GPU modesty is the target spec (an 8 GB card): this is one of the largest fixed costs of a
frame.

`PostProcessor::recordBlit()` copies the scene colour and every G-buffer attachment the stack asked for (depth,
normals, material properties, albedo, velocity, reactive — `m_grabPass->has…()`) from the internal scene target into
the chain's own images. The chain then samples only its copy. With the full G-buffer that is 33 bytes per pixel
(colour RGBA16F 8, normals RGBA16F 8, material properties 4, albedo 4, velocity RG16F 4, reactive 1, depth D32 4),
held TWICE, before any effect allocates its own images:

| Swap-chain extent | Copy alone |
|---|---|
| 1920 × 1080 | ≈ 65 MiB |
| 2560 × 1440 | ≈ 116 MiB |
| 3840 × 2160 | ≈ 261 MiB |
| 5120 × 2880 | ≈ 464 MiB |

Related limit (same plan): asking for ONE attachment forces the ones before it in the fixed order (colour, normals,
material properties, albedo, velocity), and the need is the union of every occupant FILED in the stack, enabled or
not.

The copy exists so that an effect can sample the scene while another pass writes it (plan, open points).

## What remains

1. Measure: the GPU memory report (`gpu-memory-*.json`) of a full-G-buffer scene at two extents, with and without the
   chain; confirm the computed sizes.
2. List, per attachment, who READS the copy and whether anything WRITES the source after the copy (the hazard the
   copy avoids). An attachment no later pass writes could be sampled in place (read-only layout) instead of copied.
3. The owner chooses the direction — options: sample in place what is never rewritten; copy only what an enabled
   occupant reads (not what is filed); alias the copy with transient memory the chain does not use at the same time.
4. Draw the result in the GPU memory budget plan (programme item `schemas-interactive-plans-programme`).

## ⚠️ Traps

- The copy is taken after the translucent pass, and the frame may be cut in two around the glass
  (`CutFrameAroundTranslucency`, stage "Chain, first half"): sampling in place must respect both cuts.
- Every reader of the copy is checked before a copy is removed (the lighting slots, the air / clouds / water effects,
  the temporal anti-aliasing, the camera optics, the final effects and the helpers all read it in the plan's data).

## References

- `src/Graphics/PostProcessor.cpp` — `PostProcessor::recordBlit()`.
- `docs/schemas/frame-path.html` — stage "Hand the scene to the chain", image "The chain's copy", open points.
- `docs/post-processing-pipeline.md`.
