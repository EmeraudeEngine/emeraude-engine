---
id: saphir-displace-function
title: Saphir — vertex displacement from a supplied displace() function
status: blocked
priority: unranked
scope: Saphir, Graphics/Material
opened: 2026-12-23
blocked-by: [saphir-surface-materials]
tags: [shaders, materials, saphir-v2]
---

# Saphir — vertex displacement from a supplied displace() function

## Why

`surface()` cannot move a vertex; Unreal (World Position Offset) and Unity (Shader Graph's vertex stage) can.
Lot 5 of [`docs/saphir-v2-proposal.md`](../saphir-v2-proposal.md), § 4.3.

## What remains

- [ ] The contract of `displace()` (inputs, outputs, normals), decided by the owner.
- [ ] The function applied in the scene pass, the shadow pass and the previous-frame position, through
      `AbstractVertexStage::vertexPositionExpression()` and `previousVertexPositionExpression()`.
- [ ] A time value, current and previous, for the scene and shadow programs: `time` exists only in the post-process
      push constants, and the wind has its own.
- [ ] Verify on Linux, Windows and macOS (MoltenVK), 0 `VUID-`.

**Done when** there is no detached shadow and no ghosting under TAA.

## ⚠️ Traps

- Culling bounds and the ray-tracing geometry do not know the displacement: state the limit or a declared maximum.

## References

- `mesh-shader-displaced-surface`: displacement of a mesh-shader surface, a separate item.
