---
id: 2026-12-20-rtx-3070-ti-tie-order-lot-physics-unchanged
title: The tie-order lot leaves the physics unchanged — the bench by cycle and the city replay against the pushed heads
date: 2026-12-20
kind: ab
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "'GA102 [GeForce RTX 3070 Ti]' (vendor 0x10de, device 0x2207, driver nvidia 620.70.10)"
build: Release
heads:
  projet-alpha: "before: main@41676069; after: main@41676069 + the uncommitted lot of the day (the light ring option, the inverse trigonometry in a demo)"
  emeraude-engine: "before: develop@acc5102a; after: develop@acc5102a + the uncommitted tie-order lot (light order and link ordinal, scene modifiers, material components, Saphir structures)"
  emeraude-base: "before: develop@b76acf0; after: develop@b76acf0 + the uncommitted exponentials, logarithms and powers (v2 and v3)"
idle: false
supersedes: []
tags: [physics, determinism, replay, bench, tie-order]
---

# The tie-order lot leaves the physics unchanged — the bench by cycle and the city replay against the pushed heads

## Goal

The lot changes the order of the scene modifiers (`Scene::m_modifiers`, summed in `forEachModifiers()`), the order of
the lights and of the render candidates, the material and Saphir orders, and brings emeraude-base's exponentials,
logarithms and powers. Does any physics result move where the order was already total?

## Setup

- Two builds, the same options (GCC 14.2 Release, `EMERAUDE_PORTABLE_FLOATING_POINT` On, Ninja): "before" in a detached
  worktree of the three pushed heads, "after" the lane holding the lot.
- Bench: the testbed's `tools/physics-bench.py --launch <binary> --runs 1` for each (`collision-debug`, the engine-side
  recorder, 30 physics seconds from cycle 60), then `--compare` with "before" as run 1.
- Replay: the testbed's `city` with `replay=<file>`, `--window-less`, no validation layer, the sound to a file, 35 s
  after the scene is loaded, `Core.shutdown()`. References: `replay-1797636457.json` (2026-12-19, sha256
  `aca531afffcd33afffb03cc5cd91ac404fcbd97a9a82defc54e877b0c7c957a2`, run `2026-12-19-multi-manifold-merge-three-os`)
  and, by mistake first, `replay-1797562859.json` (2026-12-18, sha256
  `dcd82ed64125613f7a0d95ed7e922c267861bce906d96730f37fd8b51257e8d7`, superseded by the one above).
- The exhaustive harness of the exponentials ran on 24 other cores during the "after" replay of the 2026-12-19
  reference (idle: false; the physics is counted in cycles, not in time).

## Results

**Bench** — 58 stations, 1800 common cycles each, every quantity (world position, upward, backward, linear and angular
velocity, paused): 0 differing sample, no divergence.

**Replay** — the verdict lines:

- after, 2026-12-19 reference: `Replay of 'replay-1797636457.json': the same physics digests on all 1162 common cycles.`
- after, 2026-12-18 reference: `Replay of 'replay-1797562859.json': the physics DIVERGES from scene cycle 186 (985 common cycles).`
- before, 2026-12-18 reference: the same line, the same cycle 186.

The replay files the two builds wrote from the 2026-12-18 reference, digest by digest:

| Pair | Common cycles | Differing |
|---|---|---|
| 2026-12-18 reference vs before | 985 | 799 (first 186) |
| 2026-12-18 reference vs after | 985 | 799 (first 186) |
| before vs after | 2108 | 0 |

The 129 input entries are equal in the three files.

## Observations

- The lot moves nothing in the physics: the bench, the current reference drive and the two builds' own replays agree to
  the bit. No scene of the bench or of the drive carries a scene modifier, so the modifiers' new order itself is not
  exercised here (the only modifier of the testbed is `particles`' `spiralBlower`).
- The 2026-12-18 drive diverges at cycle 186 on the pushed heads too: it predates the manifold merge of 2026-12-19,
  which recorded the reference above. A replay is compared with the reference of its heads' physics; an older file
  diverging proves nothing about the change under test (the before / after pair does).

## References

- Item `results-that-depend-on-a-tie-order`; `subsystems/scenes/28-physics-digest-and-replay.md`; runs
  `2026-12-19-multi-manifold-merge-three-os`, `2026-12-20-rtx-3070-ti-material-and-saphir-order-pixel-ab`.
