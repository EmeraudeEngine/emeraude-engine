---
id: 2026-12-17-rtx-3070-ti-balls-of-steel-rolling-resistance-sleep
title: balls-of-steel, 1000 balls with the rolling resistance and an angular drag of 0.01 — every ball asleep at 90 s
date: 2026-12-17
kind: measurement
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "NVIDIA 620.70.10 (log: 'GA102 [GeForce RTX 3070 Ti]', driver nvidia 620.70.10)"
build: Release
heads:
  projet-alpha: main@531c99a4 (+ the uncommitted contact refactor; Actor::Ball at rolling resistance 0.05 and angular drag 0.01)
  emeraude-engine: develop@b1c1f060 (+ the uncommitted contact refactor and rolling resistance)
  emeraude-base: develop@687e1b5
idle: false
supersedes: []
tags: [physics, rolling-resistance, angular-drag, sleep, census, balls-of-steel]
---

# balls-of-steel, 1000 balls with the rolling resistance and an angular drag of 0.01 — every ball asleep at 90 s

## Goal

The census of run `2026-12-16-rtx-3070-ti-world-box-walls-sleep` (the walls as solver contacts) left 8 balls awake at
90 s, rolling down the groove between a wall and a slope steeper than 45° (item
`ball-against-a-wall-keeps-spinning-and-never-sleeps`). With the rolling resistance in the solver and `Actor::Ball` at
rolling resistance 0.05 and angular drag 0.01 (owner decisions, 2026-12-17), how many balls are still awake?

## Setup

Same procedure as the earlier run's full census: `--load-demo balls-of-steel --demo-options balls=1000`,
`--disable-settings-autosave`, `--enable-log=<scratch>`, ports 7780 / 17779, `--window-less`, `--set-vk-layers=`, sound
into a wave file, a memory cap of 8 GB; after the load and a settle of 90 s (then 240 s, a second launch), every
`ACTOR_` root node read twice, 10 s apart, with `SceneManagerService.getNodePhysics()`; "at a wall" = within 1 m of
|X| or |Z| = 128. Worktree Release tree (0 error, 0 warning). Not idle (other sessions unknown). The ball spawns are
random per launch: the earlier run's balls are not the same balls.

## Results

| | settle | paused | paused at a wall | awake |
|---|---|---|---|---|
| 2026-12-16 (walls as contacts, angular drag 0.5, no rolling resistance) | 90 s | 992 | 303 | 8 |
| 2026-12-16 | 240 s | 1000 | 345 | 0 |
| **2026-12-17 (rolling resistance 0.05, angular drag 0.01)** | 90 s | **1000** | 337 | **0** |
| **2026-12-17** | 240 s | **1000** | 332 | **0** |

Each run: exit 0, one `[Error]` (no audio input device in the wave-file mode: expected). Captures folder unchanged.

## Observations

- No ball is left awake at 90 s: the groove balls of the earlier census roll off their slope with the light angular
  drag, or are held by the rolling resistance, and sleep (the same as `collision-debug`'s groove stations, run
  `2026-12-17-rtx-3070-ti-groove-balls-rolling-resistance-and-light-angular-drag`).
- A lighter angular drag did not leave balls rolling on the terrain: the rolling resistance stops them.

## References

- Run `2026-12-16-rtx-3070-ti-world-box-walls-sleep`; engine physics doc 20 § The rolling resistance; item
  `ball-against-a-wall-keeps-spinning-and-never-sleeps`.
