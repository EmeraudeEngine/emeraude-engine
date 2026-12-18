---
id: 2026-12-18-rtx-3070-ti-internal-edges-bench-before-after
title: The internal edges of the ground and of a mesh — the physics bench before / after, the candidate rules measured, a replayed drive on a relief
date: 2026-12-18
kind: ab
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9, GCC 14.2.0"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@98250cec + the uncommitted change this run validates (five stations added to `collision-debug`, their names in `tools/physics-bench.py`)
  emeraude-engine: develop@6fb0810f + the uncommitted change this run validates (the internal-edge rule at every site that meets a triangle of the ground or of a mesh)
  emeraude-base: develop@b0da5ee + the uncommitted change this run validates (`Contacts/InternalEdge.hpp`, `Contacts/InternalEdgeFilter.hpp`, the neighbour queries of the triangle mesh and of the grid)
idle: false
supersedes: []
tags: [physics, contacts, internal-edges, ghost-contacts, ground, triangle-mesh, bench, ab, replay, determinism]
---

# The internal edges of the ground and of a mesh — the physics bench before / after, the candidate rules measured, a replayed drive on a relief

## Goal

A body meets the ground and a static mesh one triangle at a time; the triangle ahead of it answers at its near edge
with a normal leaning back against the motion (engine items `ground-kicks-fast-rolling-ball` and
`mesh-convex-edge-contact-normal`). Three questions:

1. Which rule removes those ghost contacts — the cone of the neighbours alone, or with a contact dropped, and dropped
   how?
2. Does the rule kept change anything that was right, on the 53 stations the bench already had?
3. Does the physics stay reproducible to the bit, on the bench and on a replayed drive?

The machine was not idle (other sessions were working on it). Nothing here is a duration: every number is a position,
a velocity or a cycle of a simulation that is identical from one launch to the next.

## Setup

- Release builds (GCC 14.2.0, `EMERAUDE_PORTABLE_FLOATING_POINT` on, the downstream testbed's default). Every launch:
  window-less, no validation layer unless said, the sound sent to a file (`ALSOFT_DRIVERS=wave`), the settings neither
  read back nor written (`--disable-settings-autosave`), a remote console on its own port.
- **Bench**: `--load-demo collision-debug`, then `tools/physics-bench.py --port 7780 --duration 90 --out <file>`:
  58 stations (the 53 of the previous run plus `BenchGroundRoll`, `BenchGroundSlide`, `BenchPostBox`, `BenchRidgeBall`,
  `BenchRidgeSlowBall`), scene cycles 60 to 5459, EVERY cycle recorded (5400 × 58 = 313 200 samples); two runs are
  compared sample by sample: position, upward and backward vectors, linear and angular velocities, sleep flag.
- The trees benched (the testbed's five stations in every one of them):

  | Run | Engine | sha256 of the run file |
  |---|---|---|
  | before | the sources of develop@6fb0810f: nothing on the ground, the mesh's previous correction | `6e52d52f…0a43` |
  | [A] cone only | the cone rule at every site; every contact kept | `e3bac2d2…aac1` |
  | [B] drop every unsupported | [A], and a manifold whose normal the surface does not carry is dropped | `497750e3…3dad` |
  | [C] drop beside a face | [A], and such a manifold is dropped when a triangle beside carries the body by its face (no state kept) | `ec2fa6de…2875` |
  | [D] two passes, every shape | the cone rule, then the two-pass filter for every body | `f8e66d96…ea9d` |
  | [E] two passes, round bodies | [D] for a sphere, a point and a capsule; [A] for a box — through the temporary switch | `1f38daf6…1f77` |
  | final | [E] as the code to commit, the temporary switch removed | `16049dba…6c22` |
  | final, second build | the same after the static-analysis fixes (no logic change intended) | `708d24f0…62bf` |

  [A], [B] and [C] were three modes of ONE binary (a temporary environment switch read by the narrow phase, removed
  before the final build).
- **A replayed drive on a relief**: `--load-demo city --demo-options record=true` then `replay=<file>` (the replay
  testbed of `docs/subsystems/scenes/28-physics-digest-and-replay.md`), options `cells-per-side=32`, `seed=1`,
  `relief-amplitude=12`, `prop-strips=false`, `revenants=-1`; a 16 s drive through injected keys. The recording and the
  last replay with `--set-vk-layers=VK_LAYER_KHRONOS_validation`, the layer proven loaded (`VK_LOADER_DEBUG=layer`).
- **Balls on a relief**: `--load-demo balls-of-steel --demo-options balls=64,ground=diamond-square`, the 64 balls
  recorded on 3600 consecutive cycles from scene cycle 22 (`recordNodePhysics()`), the validation layer loaded.

## Results

### Before / after (final), by cycle

```
stations 58 58 only in A [] only in B []
common samples 313200 stations differing 36 first ('BenchBoxEdge', 63, ['worldPosition', 'worldUpward', 'worldBackward', 'linearVelocity', 'angularVelocity'])
```

22 stations identical on their 5400 cycles: `BenchBallFull`, `BenchBallHalf`, `BenchBoxSlider`, `BenchBulletBall`,
`BenchBulletBox`, `BenchBuriedBall`, `BenchBuriedBox`, `BenchCarIdle`, `BenchCarLowGrip`, `BenchFastBall`,
`BenchFastBox`, `BenchGrooveBallB`, `BenchMeshSlider`, `BenchMeshUpBall`, `BenchPlatform`, `BenchPlatformBox`,
`BenchSpinner`, `BenchStandSlope`, `BenchTipBase`, `BenchWalkOnBox`, `BenchWalkPlatform`, `BenchWalkStairs`.

The 36 that differ (cycles are scene cycles; a height is the centre's):

| Station | Before | After |
|---|---|---|
| `BenchGroundRoll` (a 0.5 m ball rolling at 5 m/s on the flat ground, z −20.3, no angular drag) | 4.62 m/s at cycle 60, 1.53 m/s at cycle 2270; 50 cycles with an upward jump above 0.2 m/s (vertical velocity −0.58 to +0.60 m/s); z −29.2 at cycle 2270, −36.59 at the end; ends at x 4.90, never at the wall, awake | 5.0224 to 5.0227 m/s; height 0.49612 to 0.49615; z −20.3000 → −20.2936; reaches the +X wall at cycle 2264 (x 99.52), asleep at 2311 at (99.4982, 0.4997, −20.2935) |
| `BenchGroundSlide` (a 1 m box sliding flat from 8 m/s, combined friction 0.1414) | stops at cycle 157 at x −84.39 (5.6 m); z −16.3 → −20.93 (lateral velocity −2.54 m/s at cycle 60); height up to 0.536; upward vector down to 0.9979 (3.7°) | stops at cycle 346 at x −66.9424 (23.06 m; theory 23.07 m, cycle 346); deceleration 1.387 m/s²; z −16.2996 to −16.2991; height 0.49997 to 0.50000; upward vector 1.000000; asleep at 372 |
| `BenchRidgeBall` (a ball at 9 m/s up a 5° mesh slope, over its ridge) | vertical velocity +1.13 and +1.07 m/s in one cycle at cycles 103 and 104; 6.6 m/s at the ridge; lateral velocity about 0.48 m/s, 41.98 m of lateral excursion | −0.0102 m/s per cycle on the way up; at the ridge (cycle 106, x −72.09) velocity (−7.9135, +0.6105); cycles 107 to 122 in free flight (−0.1635 m/s per cycle on the vertical); apex 3.1213 at cycle 110; lands at cycle 123 at x −74.33; z −3.3000 until cycle 1162, −3.2918 at the end |
| `BenchRidgeSlowBall` (the same at 2.515 m/s along a row of vertices, z −1) | lateral velocity up to 0.316 m/s, 10.45 m of lateral excursion; asleep at 5333 | passes the ridge vertex at 1.19 m/s (theory 1.20); vertical velocity +0.063 → −0.148 m/s over cycles 129 to 133, 0.049 m/s per cycle at most; ONE value of z (−1); asleep at 659 at x −99.4974 |
| `BenchMeshBullet` (after its bounce, a ball rolling back on the flat ground) | 36 samples with a vertical velocity above 0.5 m/s, the first at cycle 102 (x 23.98, +4.689 m/s); height up to 2.391; z 26 → 29.83; asleep at 655 | vertical velocity never above 0; height at most 0.4999; ONE value of z (26); ends at x −41.006, asleep at 713 |
| `BenchBulletTurnedBox` (a 0.2 m box in free flight after its bounces; reaches the ground at cycle 2970, x −62.157, with a downward 0.13 m/s) | cycles 2971–2972: forward 1.77 → 0.16 → 0.23 m/s, vertical −0.10 → +0.66 → +0.75 m/s, tumbling (upward vector down to 0.20); height 31.08 at the end | goes on flat (upward vector 1.0000) at 1.71 m/s; reaches its row's wall at cycle 5150 |
| `BenchGrooveBallC` (a ball without spin dropped at x 99.4, z 17: over a grid line) | second bounce (cycle 201): velocity (+0.955, +8.767, +0.955); ends at z 24.55; asleep at 943 | second bounce: (0, +8.767, 0); ONE value of x and of z on the 5400 cycles; asleep at 823 |
| `BenchGrooveBallA` | identical until cycle 526; asleep at 1258 | asleep at 1191 |
| `BenchHitBox` (a 1 m box hit by a ball at 80 m/s) | vertical velocity up to +0.46 m/s, height up to 0.5544; ends at x 43.4986 | height at most 0.50001; ends at x 43.8043 |
| `BenchBulletAtBox` (the ball that hit `BenchHitBox`, rolling behind it at 2.3 m/s) | cycle 62: forward 2.31 → 0.32 m/s, vertical −0.05 → +0.77 m/s; rolls back; asleep at 314 at x 41.92 | stops behind the box at x 42.80; asleep at 103, as the box |
| `BenchBulletPairA` / `B`, `BenchSlopeBall` | end at z 50.0259 / 50.0275 / −46.4585 | ONE value of z each (50, 50, −46.5) |
| `BenchPostBox` (a box at 2.9 m/s onto the facing edge of an 8-sided mesh post) | ends at (−75.7487, 0.9998, −10.0005); yaw rate up to 0.058 rad/s; asleep at 109 | ends at (−75.7496, 0.9996, −9.9995); yaw rate up to 0.009 rad/s; asleep at 108 |
| `BenchBoxFlat` (a 1 m box dropped flat from 5 m over a grid vertex) | upward vector down to 0.99971 (1.38°); z excursion 0.97 cm; rests at (−12.0077, −30.0097): 1.24 cm aside; asleep at 107 | upward vector down to 0.99985 (0.98°); z excursion 2.41 cm; rests at (−11.9766, −29.9801): 3.07 cm aside; asleep at 108 |
| `BenchBoxEdge` (the same dropped on an edge) | z excursion 3.71 cm; ends at (−3.4741, −29.9631); asleep at 186 | z excursion 0.63 cm; ends at (−3.4987, −29.9960); asleep at 169 |
| `BenchSlopeBox` | z excursion 6.58 cm; asleep at 203 | z excursion 6.59 cm; asleep at 203 |
| `BenchTipCube`, `DynTopCube` (cubes tipped off a base) | identical until cycle 211 | end 4.2 cm and 7.5 cm from where they did |
| `BenchPushedBox` (pushed by a walker), `BenchWalkPush` | the box hops by up to +0.505 m/s; ends at (68.4556, −86.8200) | +0.470 m/s; ends at (70.8988, −85.1825); the walker ends 0.15 m from where it did |
| `BenchStackA` to `E` | identical until cycle 2509, then hit by the `BenchGroundRoll` ball that left its lane | untouched (they end 0.2 to 0.8 mm from where they did) |
| `BenchMeshBall`, `BenchMeshUpBallTwo` | identical until cycles 2413 and 3376: the walker of `BenchWalkMeshRamp` walks into the first, which rolls into the second | the same chain, ending 4.36 m and 3.06 m from where they did; `BenchMeshUpBallTwo` vertical velocity up to 0.001 m/s instead of 0.96 |
| `BenchWalkFlat`, `BenchWalkRamp`, `BenchWalkSteep`, `BenchWalkMeshStairs` | — | at most 2.8 nm, 15 nm, 0.25 µm and 0.24 µm from the positions of before |
| `BenchWalkMeshRamp` | — | under 0.1 mm until cycle 2879, 1.75 cm at most after (it pushes `BenchMeshBall`) |
| `BenchCarStraight`, `BenchCarTurn` | identical until cycles 155 and 204 | stops 4.7 mm away; 8.2 cm away at the end, still driving |
| `BenchCarFlipped` (on its roof) | — | 1.8 µm at most, from the first recorded cycle |

### The candidate rules

Lateral excursion is the largest distance from the starting z; "sinks" is the lowest height of the centre.

| Station, measure | before | [A] cone only | [B] drop every unsupported | [C] drop beside a face | [D] two passes, every shape | final |
|---|---|---|---|---|---|---|
| `BenchGroundRoll`, lateral excursion | 16.27 m | 9.03 m | 6.5 mm | 6.5 mm | 6.5 mm | 6.5 mm |
| `BenchGroundRoll`, where it ends | x 4.90, awake | x 5.01, asleep at 5014 | the wall, asleep at 2311 | the same | the same | the same |
| `BenchGroundRoll`, largest vertical velocity change in one cycle before the wall | 0.686 m/s | 0.611 m/s | 0.001 m/s | 0.001 m/s | 0.001 m/s | 0.001 m/s |
| `BenchGroundSlide`, where it stops | x −84.39 | x −66.94 | x −66.94 | x −66.94 | x −66.94 | x −66.94 |
| `BenchRidgeBall`, lateral excursion | 41.98 m | 40.08 m | 1.09 cm | 1.09 cm | 0.82 cm | 0.82 cm |
| `BenchRidgeSlowBall`, lateral excursion | 10.45 m | 11.48 m | 0 | 0 | 0 | 0 |
| `BenchMeshBullet`, highest vertical velocity | 4.689 m/s | 1.045 m/s | 0 | 0 | 0 | 0 |
| `BenchMeshBullet`, lateral excursion | 3.83 m | 0.36 m | 0 | 0 | 0 | 0 |
| `BenchBulletTurnedBox`, height at the end | 31.08 (thrown up) | 0.2152 | 0.2152 | 0.2152 | 0.2152 | 0.2152 |
| `BenchBoxEdge`, lowest height of its centre | 0.5000 | 0.5000 | **−0.1372** (through the ground; never asleep) | 0.5000 | 0.5000 | 0.5000 |
| `BenchBoxFlat`, lateral excursion / rests aside by | 0.97 / 1.24 cm | 2.41 / 3.07 cm | 6.39 / 7.98 cm | 6.38 / 7.91 cm | 6.38 / 7.92 cm | 2.41 / 3.07 cm |
| `BenchSlopeBox`, lateral excursion | 6.58 cm | 6.59 cm | 25.07 cm | 25.07 cm | 25.07 cm | 6.59 cm |
| `BenchPostBox`, where it rests | (−75.7487, −10.0005) | (−75.7496, −9.9995) | (−75.7496, −9.9996) | (−75.7496, −9.9995) | (−75.7496, −9.9996) | (−75.7496, −9.9995) |

[E] against [D]: 49 stations identical to the bit; the 9 that differ are boxes or what a box touches (`BenchBoxEdge`,
`BenchBoxFlat`, `BenchSlopeBox`, `BenchPostBox`, `BenchTipCube`, `DynTopCube`, `BenchPushedBox`, `BenchWalkPush`,
`BenchCarFlipped`). [E] against [A]: 38 identical; the 20 that differ are round bodies — the 13 balls of the tables
above, the two capsule walkers on a mesh (`BenchWalkMeshRamp`, `BenchWalkMeshStairs`) — and the five stacks the
drifting ball hits in [A].

### Reproducibility

```
[E] against final:               common samples 313200 stations differing 0 first None
final against its second build:  common samples 313200 stations differing 0 first None
```

### A replayed drive on a relief

The file recorded on the tree of before (`replay-1797562859.json`, the reference of run
`2026-12-18-multi-overflow-and-character-velocity-three-os`, 985 digests), replayed on the final tree:

```
[Error][city] Replay of 'replay-1797562859.json': the physics DIVERGES from scene cycle 186 (985 common cycles).
```

A new file recorded on the final tree (`replay-1797599720.json`, sha256 `d7d24efd…d7e9`, 169 input changes, 983
digests from scene cycle 0), replayed on the final tree, then on its second build:

```
[Success][city] Replay of 'replay-1797599720.json': the same physics digests on all 983 common cycles.
[Success][city] Replay of 'replay-1797599720.json': the same physics digests on all 983 common cycles.
```

Recording and second replay: the validation layer loaded, 0 `VUID-`, 0 `UNASSIGNED-`. Every instance exited with 0.

### Balls on a relief

64 balls, 3600 cycles, 230 336 ball-cycles recorded (79 623 grounded), speeds up to 54.02 m/s. At the end: 64 of 64
asleep; 0 ball more than 3 cm under the ground (the lowest gap between a ball and the surface under it: −0.0000 m).
Mechanical-energy gains above 0.5 J/kg in one cycle: 34, every one beside another ball; 0 for a ball alone. 0 `VUID-`.

## Observations

- **The cone rule alone is not enough for a ball** ([A]): the contact of the triangle ahead keeps its point, up to
  14 cm ahead of the centre, and with the face normal there the solver reads the ball's spin as an approach speed. It
  is enough for the sliding box and for the small box landing on the ground.
- **Dropping every unsupported contact is unsafe** ([B]): a box on its edge along a grid line sinks through the
  ground — both triangles answer an axis of the box, neither is supported.
- **Dropping a contact costs a box its supports** ([B], [C], [D]): the lateral excursion of a box sliding down a slope
  is multiplied by 3.8, that of a box dropped flat by 6.6. Hence the final rule: the filter for round bodies, the cone
  rule for a box.
- **One result got worse**: `BenchBoxFlat` rests 3.07 cm aside instead of 1.24 cm (it tilts less: 0.98° against
  1.38°). A box still gets one manifold per triangle, none merged nor reduced: item
  `per-triangle-manifolds-not-reduced-per-pair`.
- **`BenchPostBox` does not discriminate**: before, the two facet contacts pinned the box as the true normal does now.
  The mesh's convex-edge fix is proven by the base's unit tests (8 fail on the code of before), not by this station.
- **Three differences are not the rule's**: the stacks (hit by the ball that left its lane in the run of before), the
  two balls at the end of the mesh ramp (pushed by a walker), the pushed box (its hop is the character's push: item
  `character-push-trips-the-pushed-box`).
- **A mechanical-energy census cannot see a ghost contact**: in the run of BEFORE, the largest gain of
  0.5 v² + 0.2 r² ω² + g y in one cycle is 0.001 J/kg for `BenchGroundRoll` (kicked 50 times) and 0 for
  `BenchMeshBullet` (whose vertical velocity jumps by +4.69 m/s): a ghost redirects and brakes, it adds nothing. The
  balls-on-a-relief run is therefore a sanity check only; no before / after exists on a ground with relief, the
  bench's ground being flat.
- A ball ROLLING at 5 m/s reads a vertical velocity of −0.0817 m/s (g × dt / 2) and a height of 0.4961 in the
  recorder, where the same ball stopped reads 0 and 0.4997: a height range and a jump count are the measures, never
  "vertical velocity 0". It is not this change's (in the run of before the ball reads up to 3.0 mm under 0.5 m at
  that spin, in the cycles where no ghost contact carries it): run `2026-12-18-rtx-3070-ti-rolling-ball-sink-vs-spin`.
- Not measured here: Windows and macOS (neither has compiled this code yet), any other engine on these scenes.

## References

- [`../subsystems/physics/21-internal-edges.md`](../subsystems/physics/21-internal-edges.md): the rule, the sites, the
  comparison with other engines, the traps. emeraude-base
  `docs/subsystems/source-tree/33-math-space3d-internal-edges.md`: the two mechanisms, their tests, the 22 mutations.
- Items: `ground-kicks-fast-rolling-ball` (fixed by this change; open until Windows and macOS have validated it),
  `mesh-convex-edge-contact-normal` (reduced to what a box still gets, blocked),
  `per-triangle-manifolds-not-reduced-per-pair`, `character-push-trips-the-pushed-box`.
- Earlier runs: `2026-12-18-multi-overflow-and-character-velocity-three-os` (the bench and the replay of the tree of
  before, on three OS), `2026-12-18-rtx-3070-ti-city-replay-determinism`.
