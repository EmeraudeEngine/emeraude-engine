---
id: 2026-12-17-rtx-3070-ti-physical-material-refactor-bench
title: The contact moved from the body to the physical material — physics-bench identical to the cycle (A/B)
date: 2026-12-17
kind: validation
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "NVIDIA 620.70.10 (log: 'GA102 [GeForce RTX 3070 Ti]', driver nvidia 620.70.10)"
build: Release
heads:
  projet-alpha: main@531c99a4 (+ the uncommitted call-site migration for the AFTER side)
  emeraude-engine: develop@b1c1f060 (+ the uncommitted refactor for the AFTER side)
  emeraude-base: develop@687e1b5
idle: true
supersedes: []
tags: [physics, contact, friction, restitution, physical-material, refactor, determinism, physics-bench, collision-debug]
---

# The contact moved from the body to the physical material — physics-bench identical to the cycle (A/B)

## Goal

Item `physical-material-carries-the-contact`: the owner's acceptance of the refactor (decision Q3-1, 2026-12-17) is that
it changes NOTHING while the materials declare no contact — every friction and restitution the testbed declared moved,
with its value, from `BodyPhysicalProperties` (bounciness / stickiness) to the entity's override or its own material,
and the static world keeps its former defaults. Does `physics-bench` stay identical to the cycle?

BEFORE = `BodyPhysicalProperties` carries bounciness / stickiness, averaged over the massive components (or the
massless shaping ones), mixed with the constants `GroundFriction` 1.0 / `GroundRestitution` 0. AFTER = the contact is
`AbstractEntity::contactProperties()` (override, else the first shaping component's material, else 0.5 / 0.5 / 0),
the ground's and the walls' `DefaultStaticWorldContact` (1.0 / 0 / 0), `ContactProperties::combine()` for every pair.

## Setup

- One launch per side, `--load-demo collision-debug`, `--disable-settings-autosave`, `--enable-log=<scratch>`,
  ports 7780 / 17779, `--window-less`, no validation layer (`--set-vk-layers=`: no rendering verification), sound into
  a wave file (`ALSOFT_DRIVERS=wave`), the cef cache in the scratchpad. One instance at a time.
- BEFORE = the shared Release tree at the heads above; AFTER = a worktree Release tree, same heads plus the change
  (built with 0 error, 0 warning).
- Sampling: projet-alpha `tools/physics-bench.py --port 7780 --out <run>.json` on the running instance (the engine
  records EVERY cycle of the window, `recordNodePhysics()`), then `physics-bench.py --compare <dir>`.

## Results

| | Stations | Common cycles | Stations with a differing sample | First divergent cycle |
|---|---|---|---|---|
| AFTER vs BEFORE | 52 / 52 | 1800 each | **0** | none |

Every quantity compared (world position, upward, backward, linear velocity, angular velocity, simulation paused):
`differingSamples` 0, `maxGap` 0.0, for every station — the 49 of the bench, the three groove stations, the cars included.

Each run's log holds exactly one `[Error]`: `[AudioExternalInputService] There is no audio input device on the system!`
(the wave-file mode has no input device: expected). The captures folder is unchanged (the bench writes none).

## Observations

- Bit identity is expected: `combine()` computes `sqrt(a × b)` and `max(a, b)` as the former code did, and the ground's
  former `sqrt(stickiness × 1.0)` is `combine()` with the ground's friction 1.0.
- The bench's per-station values are entity overrides now (its colour materials are shared by every station).
- Not covered by this bench: the demos whose bodies moved from the averaged `Weight` contact to an override (the
  walkers, the player, the drone, `city`'s car body and buildings): the migration kept their values, unmeasured here.

## References

- Item `docs/todo/physical-material-carries-the-contact.md`; `docs/subsystems/physics/20-physical-material-and-contact.md`.
- Earlier bench identity runs: `2026-12-16-rtx-3070-ti-world-box-walls-sleep`.
