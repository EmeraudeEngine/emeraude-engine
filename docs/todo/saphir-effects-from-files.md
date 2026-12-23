---
id: saphir-effects-from-files
title: Saphir — post-process effects from a GLSL file with live parameters
status: blocked
priority: unranked
scope: Saphir/Generator/PostProcessing, Graphics
opened: 2026-12-23
blocked-by: [saphir-shader-source-files]
tags: [shaders, post-processing, saphir-v2]
---

# Saphir — post-process effects from a GLSL file with live parameters

## Why

A direct effect needs a C++ class today; Unreal has post-process materials and Unity the Fullscreen Shader Graph.
Lot 3 of [`docs/saphir-v2-proposal.md`](../saphir-v2-proposal.md), § 5.

## What remains

- [ ] Settle the JSON syntax of the effect file with the owner.
- [ ] A generic `DirectPostProcessEffect` that loads a file defining `effect()`.
- [ ] A parameter binding for the pass: a changed value never compiles a shader (today's effects write GLSL literals).
- [ ] The source hash (`ShaderSource::Content::hash`) in `PostProcessing::computeProgramCacheKey()`.
- [ ] An edited file shows without a relaunch: the new version (`ShaderSource::revision()`) compiled away from the render
      thread, the running program kept until it compiles.
- [ ] Two files defining the same function name do not collide in the shared `main()`.
- [ ] Decide with the owner whether depth and normals are bound; the pass binds the colour only.
- [ ] Verify on Linux, Windows and macOS (MoltenVK), 0 `VUID-`.

**Done when** projet-alpha's `BitmapMonochromeEffect`, rewritten as a file, gives the same image.

## ⚠️ Traps

- The program key identifies an effect by its `cacheIdentity()`: a file reloaded on the same object keeps its key.
- Multi-pass effects stay in C++ (`IndirectPostProcessEffect`): out of scope.
