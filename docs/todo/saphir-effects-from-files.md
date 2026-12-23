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

## Owner decisions (2026-12-23)

- **One full-screen pass per file effect**, never merged into the final pass's shader: no name collision, a broken file
  removes only itself, the effect reads the result of the ones before it, neighbours included. Working images are made only
  when such an effect is active.
- **Parameters in a JSON resource**, like the materials: `Source`, `Parameters` (`Type`, `Value`, `Min`, `Max`). The engine
  generates the declaration (`Brightness` is read as `uBrightness`); several JSON files may share one GLSL file.
- **Depth and normals on request** (`Requires`), at the final point of the frame; the possible shimmer (both keep the
  temporal anti-aliasing's jitter) is documented. A second point before the tone mapping, Unreal's blendable location, is
  another item.
- **Names**: `ShaderEffectResource` (the file and its defaults, shared) and `ShaderEffect` (on a camera, its own values);
  store `ShaderEffects`.

- **Two families under `DirectPostProcessEffect`**, which stays what a camera or a stack lists: `MergedPostProcessEffect` (the
  C++ effects merged into the final pass, with their generation methods) and `ShaderEffect`.
- **The C++ effects get live parameters in this lot too**: their values are literals of the generated GLSL and
  `cacheIdentity()` does not change with a setter, so a value set once the program exists has no effect.

- **An effect that re-reads the image starts a pass** and reads the result of the ones before it. Those that read neighbours
  only stay merged.

Done and documented in graphics doc 13-12 § 47: `MergedPostProcessEffect`, its live values, the passes and their working
images, which the file effects use too.

## What remains

- [ ] `ShaderEffectResource`, `ShaderEffect`, their pass (`PostProcessor::prepareDirectPostProcessEffects()`).
- [ ] Live parameters: a changed value never compiles a shader.
- [ ] `Requires`: depth and normals, produced only when asked for.
- [ ] An edited file shows without a relaunch: the new version (`ShaderSource::revision()`) compiled away from the render
      thread, the running program kept until it compiles.
- [ ] The item of the second point, before the tone mapping.
- [ ] Verify on Linux, Windows and macOS (MoltenVK), 0 `VUID-`; the GPU cost of one pass measured.

**Done when** projet-alpha's `BitmapMonochromeEffect`, rewritten as a file, gives the same image.

## ⚠️ Traps

- A program is identified by the hash of its source (`ShaderSource::Content::hash`), never by its object.
- Multi-pass effects stay in C++ (`IndirectPostProcessEffect`): out of scope.
