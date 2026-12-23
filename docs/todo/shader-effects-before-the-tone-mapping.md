---
id: shader-effects-before-the-tone-mapping
title: Effects from a file — a second place, before the tone mapping
status: open
priority: unranked
scope: Graphics/PostProcessor, Graphics/ShaderEffectResource
opened: 2026-12-23
tags: [shaders, post-processing, saphir-v2]
---

# Effects from a file — a second place, before the tone mapping

## Why

An effect written in a file works on the final image, in display codes. Unreal lets a post-process material choose its place
(*Blendable Location*, before or after the tone mapping) and Unity its injection point: the engine stays below them there. A fog,
an outline that must bloom, or anything that adds light needs the scene's linear light, before the bloom and the exposure.

Owner decision, 2026-12-23: a separate item, not part of lot 3.

## What remains

- [ ] Decide with the owner: which places (before the temporal resolve, before the tone mapping), and the JSON key.
- [ ] Run such an effect in the indirect chain, on a high dynamic range target, in order with the `EffectSlot` effects.
- [ ] Before the temporal resolve, the depth and the normals have the jitter of the colour: no shimmer.

## References

[Topic 48](../subsystems/graphics/13-12-post-processing-effects/48-effects-written-in-a-file.md), `docs/post-processing-pipeline.md`.
