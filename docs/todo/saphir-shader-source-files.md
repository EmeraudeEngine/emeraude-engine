---
id: saphir-shader-source-files
title: Saphir — GLSL sources as files, with includes, caching and hot reload
status: blocked
priority: unranked
scope: Saphir, Resources
opened: 2026-12-23
blocked-by: [program-cache-key-codegen-inputs-audit]
tags: [shaders, saphir-v2]
---

# Saphir — GLSL sources as files, with includes, caching and hot reload

## Why

Supplied materials and effects (Unreal's material graph and post-process materials, Unity's Shader Graph) need GLSL that
lives in files. Today the raw GLSL sits in C++ strings, cannot use `#include`, and bypasses the SPIR-V cache.
Lot 2 of [`docs/saphir-v2-proposal.md`](../saphir-v2-proposal.md); the specification is its § 6, the decisions its § 1.

## What remains

- [ ] A shader source resource, in a data store of its own.
- [ ] The includer, for these sources only: paths through `Base::IO::confinedPath()`, each file included once, a cycle
      and an excessive depth refused. Generated GLSL keeps `ForbidIncluder`.
- [ ] `#line` directives, so an error names the author's file and line.
- [ ] The hash of the resolved source (includes expanded), exposed for the program keys of lots 3 and 4.
- [ ] The SPIR-V cache in `ShaderManager::getShaderModuleFromSourceCode()` (its `TODO`); measure the startup before and
      after, in Release.
- [ ] Hot reload: a setting, available in Release, off by default; compiled off the render thread, the running program
      kept until the new one compiles.
- [ ] Verify on Linux, Windows and macOS (MoltenVK), 0 `VUID-`.

**Done when** an error names the author's file and line, and an edited file shows without a relaunch.

## ⚠️ Traps

- The file is a trust boundary: bounded sizes, a refusal instead of a crash.
- Write the includer from the specification, never copied from a sample.
- `Renderer::rememberFailedProgram()` remembers a failure by key: without the source hash in the key, a corrected file
  would never be tried again.
