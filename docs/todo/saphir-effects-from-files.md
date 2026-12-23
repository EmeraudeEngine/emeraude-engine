---
id: saphir-effects-from-files
title: Saphir — post-process effects from a GLSL file with live parameters
status: in-progress
priority: unranked
scope: Saphir/Generator/PostProcessing, Graphics
opened: 2026-12-23
tags: [shaders, post-processing, saphir-v2]
---

# Saphir — post-process effects from a GLSL file with live parameters

## Why

A direct effect needs a C++ class today; Unreal has post-process materials and Unity the Fullscreen Shader Graph.
Lot 3 of [`docs/saphir-v2-proposal.md`](../saphir-v2-proposal.md), § 5.

Built and documented: [topic 47](../subsystems/graphics/13-12-post-processing-effects/47-direct-effects-live-values-and-passes.md)
(live values, passes) and [topic 48](../subsystems/graphics/13-12-post-processing-effects/48-effects-written-in-a-file.md)
(effects from a file).

## Owner decisions (2026-12-23)

One full-screen pass per file effect, never merged; parameters in a JSON resource; the depth and the normals on request, at the
final point; the names `ShaderEffectResource` and `ShaderEffect`; two families under `DirectPostProcessEffect`; the C++ effects'
values live too; an effect that re-reads the image starts a pass, one that reads its neighbours only stays merged.

## What remains

- [ ] Windows and macOS (MoltenVK): topic 48, 0 `VUID-`; the GPU cost of its pass on macOS.

**Done when** the three OS draw projet-alpha's 1-bit style from its file.
