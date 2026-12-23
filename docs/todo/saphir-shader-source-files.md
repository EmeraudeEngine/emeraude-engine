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

Lot 2 of [`docs/saphir-v2-proposal.md`](../saphir-v2-proposal.md). Written on 2026-12-23, verified on Linux, Windows and macOS; how it works:
[`docs/subsystems/saphir/28-shader-sources-as-files.md`](../subsystems/saphir/28-shader-sources-as-files.md).

## What remains

- [ ] Verify on Windows the fix of the file locked during a reading (`ShaderSource::WatchedFile::isUnread`): saved, held
      without sharing for 2.5 s, released without another write; the version must be taken after the release.

The replacement of a running program after an edit belongs to the first user of a source:
[`saphir-effects-from-files`](saphir-effects-from-files.md).
