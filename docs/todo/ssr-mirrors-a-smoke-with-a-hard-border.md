---
id: ssr-mirrors-a-smoke-with-a-hard-border
title: The screen-space reflections mirror a smoke of sprites as paint on the wall behind it, with a hard border
status: open
priority: high
scope: Graphics/Effects/Lighting/SSR
opened: 2026-12-27
tags: [reflections, particles, smoke]
---

# The screen-space reflections mirror a smoke of sprites as paint on the wall behind it, with a hard border

## Why

`city` at noon, a missile fired from the street, screen-space lane: a bright patch lies on the road under the smoke, its border cut in steps of two pixels (run `2026-12-27-rtx-3070-ti-smoke-in-full-sun`). It goes with
`PostProcess.disable(Reflections)`; the ray-traced lane has none.

`SSR` finds where a ray meets the depth buffer, the wall BEHIND the smoke, then reads the colour of the picture there: the smoke. So the smoke is mirrored where the wall would be, and the mirror stops where the rays stop meeting the wall.

## What remains

The owner chooses. The green of the reactive mask says how much of a pixel the sprites cover (graphics doc 57):

- the confidence of a hit is lowered by that share, and the probe of the environment takes its place: no patch, no smoke in the mirror. Proposed;
- or it stays mirrored and its border is made soft.

The ray-traced lane shows no smoke of sprites on that road either.

## References

`src/Graphics/Effects/Lighting/SSR.cpp` (the resolve pass, `confidence`). Graphics docs 57 and 13-12 § 11.
