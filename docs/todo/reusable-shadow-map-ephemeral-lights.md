---
id: reusable-shadow-map-ephemeral-lights
title: Reusable shadow map for ephemeral lights
status: parked
priority: low
scope: Graphics/ShadowMap
opened: unknown
tags: [shadow-map, memory]
---

# Reusable shadow map for ephemeral lights

**Parked by the owner, 2026-12-27**: an idea, not a defect and not urgent; set aside so that the board shows the work in progress. Taken up on their word.

## Why

A short-lived light (a muzzle flash, a spell, a projectile) allocating its own shadow map is a
waste: they never coexist in large numbers.

## What remains

- [ ] A pool of reusable shadow maps handed to ephemeral lights for their lifetime.

## References

- Related in spirit to the `SharedUniformBuffer` pooling item for short-lived entities.

## Origin

Inherited from the historical root `TODO.md`.
