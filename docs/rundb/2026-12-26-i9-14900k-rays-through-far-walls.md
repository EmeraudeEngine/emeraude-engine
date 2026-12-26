---
id: 2026-12-26-i9-14900k-rays-through-far-walls
title: Rays cast by Scene::castRay() at a box wall far from the origin, before and after the direct ray
date: 2026-12-26
kind: ab
machines:
  - hardware: "Desktop, Intel Core i9-14900K, 128 GB RAM, NVIDIA RTX 3070 Ti 8 GB"
    os: "Debian 13, kernel 7.2.9"
    driver: "'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@d9fcc0d6 + a probe never committed
  projet-alpha.data: main@d4ec38c
  emeraude-engine: develop@d843b17a
  emeraude-base: develop@d47426b (before), develop@bff6350 (after; its ShapeCast.hpp, measured just before the commit)
idle: false (a count, not a duration)
supersedes: []
tags: [ab, ray-cast, physics, precision]
---

# Rays cast by Scene::castRay() at a box wall far from the origin, before and after the direct ray

## Goal
How many rays go through a wall that the scene holds as a box, far from the origin, with the base's `castRay()` that advances step by step and with
the one that solves the box directly?

## Setup
- Demo `terrain`, headless. A temporary probe in the application: two static entities with a `BoxCollisionModel` of 40 x 40 x 1 m, upright, turned by 0.7 rad
  around the vertical, at (600, 700, 400) and (2000, 900, 2200); the player's laser fired once casts 20 000 rays at each.
- A ray: aimed at a point drawn on the face, from 4 to 25 m before it, 0.3 to 20 degrees from the face, `maxDistance` 200 m. Met = an entity, less than 0.5 m
  from the point aimed at. The same draws in the two builds, which differ by `ShapeCast.hpp` alone.

## Results
Rays that went through the wall:

| Distance to the origin | Angle to the wall | Before | After |
|---|---|---|---|
| 1005 m | under 1 degree | 128 of 709 | 0 |
| 1005 m | 1 to 5 degrees | 173 of 4056 | 0 |
| 1005 m | more | 11 of 15235 | 0 |
| 3106 m | under 1 degree | 253 of 709 | 0 |
| 3106 m | 1 to 5 degrees | 181 of 4056 | 0 |
| 3106 m | more | 231 of 15235 | 0 |

The point farthest from the plane of the wall: 16.9 mm at 1005 m and 24.7 mm at 3106 m before, 0.08 mm and 0.29 mm after.

## Observations
- The points of before were also off the wall by centimetres: an impact placed with `RayHit::point` floated or sank by as much.
- Not measured here: a triangle (met by a segment-triangle test since 2026-11-22), a wall aligned with the axes (the base's own count: none missed).

## References
- Scenes doc 27; emeraude-base `docs/caution-points.md`, "a ray went through a box or a triangle it met", and its source-tree doc 18.
