---
id: gpu-frustum-culling
title: GPU frustum culling
status: open
priority: medium
scope: Graphics/Culling
opened: unknown
tags: [gpu-driven, compute, performance]
needs: [quiet-machine]
---

# GPU frustum culling

## Why

Part of the GPU-driven roadmap: move frustum culling to a compute shader so it scales with high
instance counts.

## What remains

- [ ] Compute-shader frustum culling feeding the indirect draw path.

## Origin

Inherited from the historical root `TODO.md`.
