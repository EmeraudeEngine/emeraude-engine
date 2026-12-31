---
id: 2026-12-31-rtx-3070-ti-terrain-masks-notifications
title: A terrain tells its observers each stroke and each replacement of its masks, with a revision
date: 2026-12-31
kind: validation
machines:
  - hardware: "Desktop, Intel Core i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@ecdf889c with the testbed's side of this lot (the forest which follows the brush), for the final launches; a detached tree at main@df027489 with the same change for the earlier ones
  emeraude-engine: develop@55d67eb3 with the engine's side of this lot (the notifications, the batch of strokes, the revisions), for the final launches; a detached tree at develop@a2d15a84 with the same change for the earlier ones
  emeraude-base: develop@a75349e5 for the final launches, develop@1fd32bbb for the earlier ones
  projet-alpha.data: main@7838898
idle: false
supersedes: []
tags: [validation, terrain, masks, brush, observer, threads]
---

# A terrain tells its observers each stroke and each replacement of its masks, with a revision

## Goal

`Renderable::TerrainResource` now tells its observers what was painted (`MasksPainted`) and when its masks were
given whole (`MasksReplaced`), each with the revision of the masks after the change. Is every stroke told once, and a
stroke which changes nothing not told? Does the batch of strokes land as one change? Do the revisions let an observer
which itself gives the terrain masks find a stroke painted between its composition and its `setMasks()`?

The observer is the forest of the testbed's `terrain` (its own counts and times: the testbed's run
`2026-12-31-rtx-3070-ti-terrain-forest-follows-the-brush`).

## Setup

- The testbed's `terrain`, options `start-phase=25,day-duration=100000`; window-less (1280 × 720), the ray-traced
  lane, the validation layer loaded (`--set-vk-layers=VK_LAYER_KHRONOS_validation`), folders of its own for the
  settings, the caches and the journal, console on another port.
- The scenario, by the console (`Core.SceneManagerService.paintGroundMask`, `getGroundLevel`, the testbed's
  `Stage.saveGroundMasks` / `Stage.loadGroundMasks`): a path of the mask 3 through a wood (90 m, radius 3 m), erased
  (radius 6 m), painted again, painted once more over itself; the mask 0 painted in a meadow (radius 30 m), a set
  saved, the mask 0 erased (radius 45 m); the set loaded three times; one second after the third load a path of the
  mask 3, then 24 dabs 0.2 s apart; the masks read back on the ground at each place.
- The revisions: two launches of a build with a temporary probe, never committed. With `FOREST_PROBE=<n>` in the
  environment, the observer paints a dab of the mask 3 itself (radius 3 m, at X = 300 m + 10 m per dab, Z = 300 m)
  between the composition of the masks it gives and its `setMasks()`, n times in all; a set is saved, then loaded.
  The mask 3 is read at X = 300, 310, 320 and 330 m before and 14 s after the load.
- The machine was in use (a desktop, other sessions): the times are an order of magnitude.

## Results

Every launch: exit 0, 0 `VUID-`, 0 `UNASSIGNED-`, 0 `[Error]` line, the journal closed properly.

| What was done | What the observer was told |
|---|---|
| The path painted (567 points changed) | one `MasksPainted` |
| The path erased (567 points) | one |
| The path painted again | one |
| The path painted once more over itself (0 point changed) | nothing |
| The mask 0 painted (2 711 points), then erased (3 593 points) | one each |
| A set loaded, three times | one `MasksReplaced` each |
| A path, then 24 dabs, after the third load | one `MasksPainted` each, 25 in all |
| The observer's own batches (a dab under each tree which appears: 17, then 10) and its own `setMasks()` | told too, recognised by the observer as its own |

The masks read back on the ground: 1 at nine places of the path, 0.999 at the 24 dabs.

The probe, the mask 3 at X = 300, 310, 320, 330 m:

| Probe | Before the load | 14 s after | The observer's lines |
|---|---|---|---|
| 1 dab | 0.8, 0.902, 0, 0 | 1, 0.902, 0, 0 | "the ground given its masks with the floor of the forest 2 time(s) in 587.43 ms" |
| 3 dabs | 0.8, 0.902, 0, 0 | 1, 1, 1, 0 | "… 3 time(s) in 925.418 ms", then a second line "every cell planted again in 3372.65 ms … 1 time(s) in 348.416 ms" |

Without the probe every load says "1 time(s)" (373 to 394 ms).

## Observations

- One dab between the composition and `setMasks()`: found by its revision, the masks composed a second time, the
  dab on the ground. Three dabs in a row: the three compositions the observer allows itself in one logic cycle are
  used, and the next cycle finds the last dab by its revision and writes the ground again. No dab is lost.
- From the console this window is not reachable: a console stroke runs under the exclusive access of the active
  scene (`Scenes::Manager::withExclusiveActiveScene()`) and waits for the logic cycle in which the observer
  composes. In the launch without the probe, the path sent one second after the third load was executed 2.6 s
  later, after the observer's line. The revisions answer for a painter which does not take that access (the
  resource's `paintMasks()` called from another thread).
- Linux only. macOS and Windows: not run.

## References

- Graphics doc `docs/subsystems/graphics/64-heightfield-masks.md` § What the observers are told.
- Item `docs/todo/multi-layer-splat-material.md` (the owner's three answers of 2026-12-31 for what is planted).
- Earlier runs: `2026-12-31-rtx-3070-ti-finer-heightfield-masks`, `2026-12-31-rtx-3070-ti-ground-mask-brush`.
