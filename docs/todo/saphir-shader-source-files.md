---
id: saphir-shader-source-files
title: Saphir — GLSL sources as files, with includes, caching and hot reload
status: in-progress
priority: unranked
scope: Saphir, Resources
opened: 2026-12-23
tags: [shaders, saphir-v2]
needs: [windows]
---

# Saphir — GLSL sources as files, with includes, caching and hot reload

Lot 2 of [`docs/saphir-v2-proposal.md`](../saphir-v2-proposal.md). Written and verified on Linux on 2026-12-23; how it works:
[`docs/subsystems/saphir/28-shader-sources-as-files.md`](../subsystems/saphir/28-shader-sources-as-files.md).

## What remains

- [ ] Verify on Windows, then on macOS (MoltenVK): the base suite (`SourceIncludeResolver.*`), a demo with its effects twice
      (the second launch serves the raw sources from the binary cache), 0 `VUID-`.

The replacement of a running program after an edit belongs to the first user of a source:
[`saphir-effects-from-files`](saphir-effects-from-files.md).
