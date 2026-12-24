---
id: glsl-macro-expansion-is-not-bounded
title: A GLSL file whose macros double hangs the compilation
status: open
priority: high
scope: Saphir/ShaderManager
opened: 2026-12-24
tags: [shaders, robustness, saphir-v2]
---

# A GLSL file whose macros double hangs the compilation

## Why

`#define A1 A0 A0`, `#define A2 A1 A1`… thirty times: glslang expands 2^30 tokens. The compilation of the file (a material's
probe, an effect) then takes all the memory or never ends, and the engine waits for it at its exit. The limits of
`Base::SourceIncludeResolver` hold for the text, not for what the macros make of it. Found by a review (code read, not run), 2026-12-24.
It takes a hostile file, or a mistake; the file comes from the data store of the application.

Unreal and Unity compile in a separate process, which can be stopped.

## What remains

- [ ] The owner decides: a limit on the expansion counted before the compiler (`Base::SourceIncludeResolver` already lists the macros), a
      patch of glslang, or a compilation in a process that can be stopped.
- [ ] Reproduce under a memory cap (`systemd-run --user --scope -p MemoryMax=4G`), then prove the refusal with the file and the line.

## References

- [Graphics topic 46](../subsystems/graphics/46-materials-written-in-a-file.md), *Known gaps*; [saphir topic 28](../subsystems/saphir/28-shader-sources-as-files.md).
