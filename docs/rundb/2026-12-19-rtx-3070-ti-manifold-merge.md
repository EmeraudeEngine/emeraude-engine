---
id: 2026-12-19-rtx-3070-ti-manifold-merge
title: The contacts of a body with a surface merged per direction — the physics bench before / after, the solver's rows, a replayed drive
date: 2026-12-19
kind: measurement
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9, GCC 14.2.0"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@479fbffd + the working tree (`CollisionDebug.cpp`: `BenchBoxEdge` rolled 40°)
  emeraude-engine: develop@15932235 + the working tree (the merge, uncommitted)
  emeraude-base: develop@00afde4c + the working tree (the merge, uncommitted)
idle: false
supersedes: []
tags: [physics, contacts, manifold, merge, solver, box, bench, replay, digest]
---

# The contacts of a body with a surface merged per direction — the physics bench before / after, the solver's rows, a replayed drive

## Goal

Item `per-triangle-manifolds-not-reduced-per-pair`: each ground or mesh triangle a body overlapped gave the solver its
own manifold. Does merging the manifolds of one (body, surface) pair within 5° into one manifold of 4 points (owner
decisions of 2026-12-18 and 2026-12-19) fix a box dropped flat, and what else moves?

## Setup

- Release builds of the working trees (heads above), Ninja, GCC 14.2.0, `EMERAUDE_PORTABLE_FLOATING_POINT` On.
- Bench: ONE window-less instance `--load-demo collision-debug --disable-settings-autosave --enable-log=<scratch>
  --enable-remote-console=7780 --enable-mcp=17779 --set-vk-layers= --cef-cache-directory=<scratch>`, the sound to a
  wave file, then `tools/physics-bench.py --port 7780 --duration 90`: the 58 stations over 5400 consecutive scene
  cycles. Before = the round-core tree, the run file of
  [`2026-12-18-multi-round-core-three-os.md`](2026-12-18-multi-round-core-three-os.md) (macOS's, identical to Linux's
  on every cycle). The table was computed per station from the run files (rest height, lateral drift from the first
  recorded sample, largest tilt, sleep cycle).
- Four successive versions of the after tree were benched (one launch each; Linux reproduces to the bit from one
  launch to the next): merge alone ("merge1"), with the box's face regenerated ("merge2"), with the face met before
  the one-sided rule ("merge3"), with `BenchBoxEdge` rolled 40° ("merge4"); then the final tree after the static
  analysis fixes ("final"): compared with merge4 by `tools/physics-bench.py --compare`, 58 stations × 5400 cycles,
  0 differing sample.
- The solver's rows: a temporary probe in `Scene::physicsStep()` (removed before the gate) printed every 30th step of
  collision-debug's first 690 the manifolds and points the merge received and gave, and the solver's totals.
- `city`: options `cells-per-side=32,seed=1,relief-amplitude=12,prop-strips=false,revenants=-1,record=true`, a 16 s
  drive injected through the console (W, Shift, D, A, S), no validation layer; then the recorded file replayed
  (`replay=<file>`), 30 s.
- Validation: collision-debug 12 s with `--set-vk-layers=VK_LAYER_KHRONOS_validation` and `VK_LOADER_DEBUG=layer`.
- The machine ran builds of the same session between the runs, and the gate during the final bench; timings are not
  measured here (a bench records bits, not durations).

## Results

### The bench, before → after (the final tree; merge4 identical to it on every cycle)

| Station | y before | y after | drift before (m) | drift after (m) | largest tilt before (°) | after (°) | end tilt after (°) | asleep before | after |
|---|---|---|---|---|---|---|---|---|---|
| `BenchBallFull` | 6.98117 | 6.96510 | 0.0000 | 0.0000 | 0.000 | 0.000 | 0.000 | — | — |
| `BenchBallHalf` | 0.49995 | 0.49973 | 0.0000 | 0.0000 | 0.000 | 0.000 | 0.000 | 275 | 275 |
| `BenchBoxEdge` | 0.49997 | 0.49971 | 0.5013 | 0.4785 | 45.000 | 40.000 | 0.000 | 169 | 137 |
| `BenchBoxFlat` | 0.49998 | 0.49971 | 0.0307 | 0.0137 | 0.980 | 0.151 | 0.000 | 108 | 105 |
| `BenchBulletAtBox` | 0.49972 | 0.49972 | 0.1523 | 0.1668 | 178.913 | 178.655 | 168.703 | 192 | 187 |
| `BenchBulletPairA` | 0.49986 | 0.49972 | 0.1044 | 0.1044 | 69.355 | 69.413 | 57.681 | 191 | 191 |
| `BenchBulletPairB` | 0.49986 | 0.49972 | 0.1015 | 0.1044 | 92.956 | 93.482 | 93.482 | 191 | 191 |
| `BenchBulletTurnedBox` | 0.21519 | 0.10322 | 4.0380 | 4.1016 | 0.420 | 0.420 | 0.130 | — | — |
| `BenchBuriedBall` | 0.49995 | 0.49973 | 0.0000 | 0.0000 | 0.000 | 0.000 | 0.000 | 60 | 60 |
| `BenchBuriedBox` | 0.49998 | 0.49971 | 0.0000 | 0.0000 | 0.000 | 0.000 | 0.000 | 60 | 60 |
| `BenchCarFlipped` | 0.25000 | 0.24956 | 0.0000 | 0.0000 | 180.000 | 180.000 | 180.000 | 67 | 66 |
| `BenchFastBall` | 0.49995 | 0.49973 | 0.0000 | 0.0000 | 0.000 | 0.000 | 0.000 | 810 | 810 |
| `BenchFastBox` | 0.49999 | 0.49972 | 0.0023 | 0.0067 | 0.063 | 0.180 | 0.000 | 386 | 385 |
| `BenchGrooveBallA` | 0.49973 | 0.49973 | 9.5795 | 9.5697 | 126.025 | 126.027 | 105.452 | 1453 | 1453 |
| `BenchGrooveBallC` | 0.49986 | 0.49973 | 0.0000 | 0.0000 | 0.000 | 0.000 | 0.000 | 823 | 823 |
| `BenchGroundRoll` | 0.49972 | 0.49972 | 182.4585 | 182.4518 | 179.959 | 179.993 | 116.320 | — | — |
| `BenchGroundSlide` | 0.49997 | 0.49971 | 15.6426 | 15.6431 | 0.003 | 0.004 | 0.000 | 372 | 372 |
| `BenchHitBox` | 0.49997 | 0.49971 | 0.1671 | 0.1670 | 0.006 | 0.029 | 0.001 | 103 | 103 |
| `BenchMeshBall` | 0.49972 | 0.49975 | 33.0829 | 51.9702 | 179.982 | 179.998 | 99.921 | 4511 | — |
| `BenchMeshBullet` | 0.49986 | 0.49972 | 82.7218 | 82.7206 | 179.964 | 179.862 | 127.562 | 713 | 713 |
| `BenchMeshSlider` | 0.99998 | 0.99971 | 0.1140 | 0.1138 | 0.002 | 0.010 | 0.000 | 105 | 105 |
| `BenchMeshUpBall` | 3.49986 | 3.49973 | 0.0000 | 0.0000 | 0.000 | 0.000 | 0.000 | 136 | 136 |
| `BenchMeshUpBallTwo` | 0.49972 | 0.49972 | 16.3968 | 33.3272 | 179.904 | 179.850 | 164.379 | 4702 | — |
| `BenchPostBox` | 0.99960 | 0.99978 | 0.9898 | 0.9897 | 0.038 | 0.165 | 0.007 | 108 | 117 |
| `BenchPushedBox` | 0.49997 | 0.49971 | 9.1880 | 10.0093 | 2.867 | 1.487 | 0.000 | 814 | 863 |
| `BenchRidgeBall` | 0.49972 | 0.49972 | 28.7113 | 28.7506 | 179.989 | 179.989 | 70.653 | — | — |
| `BenchRidgeSlowBall` | 0.49986 | 0.49973 | 29.2820 | 29.2820 | 179.988 | 179.943 | 6.878 | 659 | 659 |
| `BenchSlopeBall` | 0.49972 | 0.49972 | 8.4225 | 8.4224 | 179.614 | 179.614 | 97.484 | 494 | 494 |
| `BenchSlopeBox` | 0.49996 | 0.49972 | 4.0273 | 3.9442 | 177.932 | 177.834 | 90.000 | 203 | 186 |
| `BenchStackA` | 0.49990 | 0.49857 | 0.0000 | 0.0000 | 0.003 | 0.001 | 0.001 | 60 | 60 |
| `BenchStackB` | 1.49785 | 1.49655 | 0.0000 | 0.0000 | 0.005 | 0.001 | 0.001 | 60 | 60 |
| `BenchStackC` | 2.49629 | 2.49498 | 0.0000 | 0.0000 | 0.005 | 0.003 | 0.003 | 60 | 60 |
| `BenchStackD` | 3.49525 | 3.49395 | 0.0000 | 0.0000 | 0.003 | 0.005 | 0.005 | 60 | 60 |
| `BenchStackE` | 4.49470 | 4.49340 | 0.0000 | 0.0000 | 0.003 | 0.007 | 0.007 | 60 | 60 |
| `BenchTipCube` | 0.99999 | 0.99972 | 1.8909 | 1.8473 | 95.721 | 91.598 | 90.000 | 293 | 266 |
| `BenchWalkMeshRamp` | 0.01000 | 0.01000 | 89.8790 | 89.8140 | 0.000 | 0.000 | 0.000 | — | — |
| `BenchWalkPush` | 0.01000 | 0.01000 | 38.6993 | 38.6993 | 0.000 | 0.000 | 0.000 | — | — |
| `DynTopCube` | 0.99999 | 0.99972 | 1.9070 | 1.8460 | 95.893 | 91.549 | 90.000 | 298 | 266 |

- `BenchBoxEdge`: before rolled 45°, after 40° (the station changed with this run, owner 2026-12-19).
- 20 stations identical to the bit: `BenchBoxSlider`, `BenchBulletBall`, `BenchBulletBox`, `BenchCarIdle`,
  `BenchCarLowGrip`, `BenchCarStraight`, `BenchCarTurn`, `BenchGrooveBallB`, `BenchPlatform`, `BenchPlatformBox`,
  `BenchSpinner`, `BenchStandSlope`, `BenchTipBase`, `BenchWalkFlat`, `BenchWalkMeshStairs`, `BenchWalkOnBox`,
  `BenchWalkPlatform`, `BenchWalkRamp`, `BenchWalkStairs`, `BenchWalkSteep`.
- `BenchMeshBall` / `BenchMeshUpBallTwo`: before, 812 and 860 distinct values of z (2.8 m and 3.9 m off the lane);
  after, ONE value of z (30.0000) over the 5400 cycles each, still rolling at x 87.0 / 88.3 at the end.

### The intermediate versions

| Version | `BenchBoxFlat` largest tilt, drift, asleep | `BenchBoxEdge` (45° until merge4) | Other |
|---|---|---|---|
| merge1 (merge alone) | 0.326°, 1.83 cm | rests TILTED 0.25°, y 0.49766, jittering | `BenchPushedBox` 0.19°, `BenchCarFlipped` 0.074° |
| merge2 (+ the face regenerated) | 0.151°, 1.36 cm, 105 | balanced on its edge, y 0.71517, 45°, asleep at 102 | `BenchPushedBox` 1.421°, `BenchCarFlipped` 0.002° |
| merge3 (+ the face before the one-sided rule) | 0.151°, 1.37 cm, 105 | the same | — |
| merge4 (+ the station at 40°) | 0.151°, 1.37 cm, 105 | falls onto its +X face, flat, asleep at 137 | — |

- merge1: a probe showed the side contacts of the neighbour triangles, turned upward by the cone rule with a depth
  ≈ 0, taken by the reduction's area rule in place of real corners.
- merge2: at `BenchBoxFlat`'s second step one triangle (holding a corner on its cell's diagonal) gave no contact: the
  merged manifold held 3 corners and a crossing at d 0.0968 instead of the corner. merge3: the 8 triangles, the 4
  corners at every step (step 2: d 0.1004, 0.0967, 0.0989, 0.0982).
- At `BenchBoxFlat`'s impact step the merged manifold is the 4 corners at the same 10.9094 cm (probe); the box leaves
  that step tilted 0.145° with ω 0.41 rad/s.

### The solver's rows (collision-debug, from the load; the merge3 tree)

| Step | Surface manifolds / points received | Given | Solver total (manifolds / points) |
|---|---|---|---|
| 30 | 97 / 269 | 16 / 37 | 26 / 68 |
| 90 | 166 / 525 | 21 / 54 | 28 / 69 |
| 180 | 35 / 89 | 12 / 21 | 18 / 33 |
| 300 | 21 / 57 | 7 / 13 | 11 / 21 |
| 600 | 14 / 32 | 6 / 9 | 9 / 16 |
| 690 | 11 / 27 | 5 / 8 | 7 / 13 |

### The replay and the validation layer

- `Replay written: replay-1797636457.json (151 input changes over cycles 0 to 1162, 1162 digests from cycle 0).`
  30 023 bytes, sha256 `aca531afffcd33afffb03cc5cd91ac404fcbd97a9a82defc54e877b0c7c957a2`.
- `Replay of 'replay-1797636457.json': the same physics digests on all 1162 common cycles.`
- collision-debug with the layer: `Insert instance layer "VK_LAYER_KHRONOS_validation"` once in each stream, 0
  `VUID-`, 0 `UNASSIGNED-`; one `[Error]` line, the audio-input one of the wave-file mode.

## Observations

- The rest depth of every body on the ground became one value, 0.28 mm (y 0.49972 for a 0.5 m half height): the
  soft contact's rest depth with one row set, the same as a box on a box. Before, 0.02 to 0.05 mm, several parallel
  rows sharing the weight. The stacks sit 1.3 mm lower.
- Rolling resistance now counts once per merged contact: the two mesh balls roll on and keep their lane.
- A box rolled exactly 45° and dropped on a grid line keeps an exact equilibrium once its contacts are exact.
- The residual tilt of `BenchBoxFlat` arises in the solve, not in the contacts (not investigated).

## References

- Item `per-triangle-manifolds-not-reduced-per-pair` (engine `docs/todo/`); engine
  `docs/subsystems/physics/23-manifold-merge.md`; base `docs/subsystems/source-tree/34-math-space3d-manifold-merge.md`.
- Before: [`2026-12-18-multi-round-core-three-os.md`](2026-12-18-multi-round-core-three-os.md);
  [`2026-12-18-rtx-3070-ti-internal-edges-bench-before-after.md`](2026-12-18-rtx-3070-ti-internal-edges-bench-before-after.md).
