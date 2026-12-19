---
id: metallic-car-paint-shows-black-grainy-patches-on-the-screen-space-lane
title: A metallic car paint shows black grainy patches by day on a machine without the ray-traced lane
status: open
priority: high
scope: Graphics/Effects/Lighting (the ScreenSpace lane's reflections), the metallic / clear-coat path
opened: 2026-11-28
tags: [rendering, reflections, ssr, metal, clearcoat, macos]
needs: [linux]
---

# A metallic car paint shows black grainy patches by day on a machine without the ray-traced lane

## Why

Seen on macOS (Apple M6, MoltenVK: no ray-traced lane, the ScreenSpace lane only), engine e3cd8386 then 34733b99,
2026-11-28: in a downstream testbed's `city` demo by DAY (its real-time clock, 14:31), the car's paint shows black
grainy patches on the lower body side and the rear quarter. **Owner's verdict on the capture (2026-11-28): a
defect** — it is meant to be a metallic car paint and does not read as one with those black zones.

Pose of the capture (the spawn pose, no motion, 30 s after the load): body at (29.75, -0.348775, -6.5), looking at
(22.277252, -2.037768, -12.248264); 0 `VUID-`.

A Linux day capture of the same demo and engine (RTX 3070 Ti, the RayTracing lane) showed no such patch.

## What remains

- Reproduce on Linux with `LightingLane = ScreenSpace` (a launch decision) at the pose above, by day: if the patches
  appear, the machine is not the cause, the lane is.
- Bisect live on the running instance (`PostProcess.disable(Reflections)`, then the other lighting concepts) to name
  the concept that carries the patches.
- Candidate, NOT a finding: a metallic paint takes almost all its light from reflection, and a screen-space
  reflection ray that leaves the screen has no sample (`ssr-off-screen-reflections-black`: black indoors). The
  lower body side reflects the ground and what is behind the camera. "Grainy" would then be the per-pixel ray
  jitter choosing between a hit and a miss.
- If the candidate holds, this item closes with that one; else it keeps its own cause.

## ⚠️ Traps

- The RayTracing lane has its own, different defect on this kind of paint (`rtr-metallic-paint-blotches`): do not
  compare the two lanes' pictures as "one is the reference".
- The demo's light follows the real-time clock: by night the same pose shows another picture. Note the hour.

## References

- `docs/todo/ssr-off-screen-reflections-black.md`, `docs/todo/rtr-metallic-paint-blotches.md`.
