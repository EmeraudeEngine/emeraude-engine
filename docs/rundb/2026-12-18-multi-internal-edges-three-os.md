---
id: 2026-12-18-multi-internal-edges-three-os
title: The internal edges on the three OS — builds, the base suite, the physics bench and a replayed drive identical
date: 2026-12-18
kind: validation
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
  - hardware: "Intel Core i7-13850HX (20 cores, 28 threads), 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (596.58), driver version 596.58, Vulkan 1.4.329."
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.2.1"
    driver: "Graphics adapters (operating system): 1 | 'Apple M6' (vendor 0x106b, device 0x0, driver com.apple.AGXG18G 362.5.1)"
build: Release
heads:
  projet-alpha: main@418f05d6
  emeraude-engine: develop@e8ecbd54
  emeraude-base: develop@ef41910
idle: false
supersedes: []
tags: [physics, internal-edges, contacts, determinism, replay, digest, bench, cross-platform]
---

# The internal edges on the three OS — builds, the base suite, the physics bench and a replayed drive identical

## Goal

The internal-edge work was pushed on 2026-12-18: emeraude-base ef41910 (the cone rule, the two-pass filter, the
surroundings of a mesh and of a grid), the engine e8ecbd54 (the five sites that meet a triangle of the ground or of a
mesh), the downstream testbed 418f05d6 (five new bench stations). Do Windows (MSVC) and macOS (AppleClang) build it
without a warning and without a local patch, does the base suite pass there, and do they compute the same physics as
Linux (GCC), bit for bit — on the 58 stations of the physics bench and on a drive replayed on a relief?

## Setup

- The three machines built the heads above in Release (clean checkouts, reconfigured for the new files;
  `EMERAUDE_PORTABLE_FLOATING_POINT` On, the testbed's default). Windows also built Debug. Linux: GCC 14.2.0 and
  clang (the gate's two builds), GCC Debug (the gate's `feature` profile). Windows: MSVC, `/W4 /WX`, detached
  worktrees, no local patch. macOS: AppleClang clang-2100.5.3.3, arm64, with the engine's macOS template-guard TU.
- Base suite: the whole suite in Release on each machine, then
  `--gtest_filter=MathSpace3DInternalEdge.*:MathSpace3DTriangleMesh.*:VertexFactoryGrid.*` (the three suites the
  work touched).
- Replay: the reference was recorded on Linux on the internal-edge tree — the testbed's `city`,
  `--demo-options record=true`, options `cells-per-side=32`, `seed=1`, `relief-amplitude=12`, `prop-strips=false`,
  `revenants=-1`, a 16 s drive through injected keys: `replay-1797599720.json`, 27 162 bytes, sha256
  `d7d24efd8637536b9a9867cb0df2d4752482829d1691a6f839b1da55785dd7e9`, 169 input changes, 983 digests from cycle 0.
  Each machine: the file copied into the application's captures folder (sha256 checked on arrival), ONE window-less
  instance `--load-demo city --demo-options replay=replay-1797599720.json`, no validation layer (`--set-vk-layers=`),
  the sound to a file, about 30 s after the scene is loaded, `Core.shutdown()`.
- Bench, each machine: ONE window-less instance `--load-demo collision-debug`, then the testbed's
  `tools/physics-bench.py --port 7780 --duration 90`: the 58 "Bench…" stations recorded on 5400 consecutive scene
  cycles by the engine-side recorder. The run files were brought back and compared per station, per cycle, per field
  (position, orientation, linear and angular velocity, the grounded flag and its source, the sleep flag), exact.
- Linux ran the bench and the replay twice: on the working tree before the commit, and again on the pushed heads
  (the build of the heads had no work to do over the binary measured).
- Timings do not matter here (everything is per cycle): `idle` is not claimed.

## Results

**Builds**

| Machine | Result |
|---|---|
| Linux (GCC 14.2.0 Release and Debug, clang) | exit 0, 0 error, 0 warning |
| macOS (AppleClang, Ninja, arm64) | default target `EXIT 0`, 235 / 235 steps, 0 `error:`, 0 `warning:` (`NarrowPhase.cpp`, `Scene.physics.cpp` and `TemplateInstantiation.mac.mm` among them); `--target EmeraudeTemplateGuard EmeraudeBaseUnitTests` `EXIT 0`, 102 / 102 steps, 0 / 0 |
| Windows (MSVC, Ninja) | Release `EXIT=0`, 0 error, 0 warning, 228 translation units, the engine's template guard included; Debug (a fresh tree) `EXIT=0`, 0 / 0, 945 steps; the engine library, the helper and the testbed linked with no local patch |

The `InternalEdge::TriangleSurroundings` concept, the `InternalEdge::Filter` class template, the
`requires (capacity >= 6)` of `Grid::triangleFanAround()` and the designated initializers of the tolerances pass
under the three compilers (no C4661, C2027 or C2280 at `/W4 /WX`).

**Base suite** (Release)

| Machine | Ran | Passed | Failed | Skipped | The three touched suites |
|---|---|---|---|---|---|
| Linux | 2997 | 2993 | 0 | 4 | 78 / 78 (18 + 30 + 30) |
| macOS | 2995 | 2988 | 0 | 7 | 78 / 78 |
| Windows | 2992 | 2986 | 0 | 6 (and 6 disabled) | 78 / 78 |

The skips are each platform's usual ones: macOS — `BlobTrait.pathWithALoneSurrogate`, two `NetworkHappyEyeballs`
timings, three `NetworkHTTPSClientLive`, `VertexFactoryShapeGenerator.shapeComputationsStartNoThread`; Windows — two
`IOFileUtils` permission tests, three `NetworkHTTPSClientLive`, the same shape-generator test. Linux also ran the
suite under ASan + UBSan (2997 ran, 2993 passed, 0 failed, 4 skipped) and TSan (2994 ran, 2993 passed, 0 failed,
1 skipped): 0 sanitizer report.

**Replay** — the verdict line, on the three machines:

`Replay of 'replay-1797599720.json': the same physics digests on all 983 common cycles.`

| File | Written by | Bytes | sha256 | Digests |
|---|---|---|---|---|
| `replay-1797599720.json` | Linux, the reference | 27 162 | `d7d24efd8637536b9a9867cb0df2d4752482829d1691a6f839b1da55785dd7e9` | 983 |
| `replay-1797610189.json` | Linux, the working tree before the commit | 36 617 | `13f74eccaa669e4cdd674ccf763b07b5e9532007da4d560559c1644c2932550f` | 1447 |
| `replay-1797626372.json` | Linux, the pushed heads | 46 460 | `bb8eb1fc8c90880035de29c1f61bb19c75d0c343c7fa7a398dadb45b3b96df7b` | 1930 |
| `replay-1797614896.json` | macOS | 43 995 | `d19521f58895a6662707fb4d516d9f34442c885283f3ed3fd890a8dbebfe0214` | 1809 |
| `replay-1797615523.json` | Windows | 46 723 | `75de8cf75cb51d14a548face7c644e465762ef287998aabe4b204798f47a2b5d` | 1943 |

Recomputed from the five files, digest by digest:

| Pair | Common cycles | Differing |
|---|---|---|
| Reference vs each of the four replays | 983 | 0 |
| Linux (pushed heads) vs Windows | 1930 | 0 |
| Linux (pushed heads) vs macOS, macOS vs Windows | 1809 | 0 |
| Linux (working tree) vs each of the three others | 1447 | 0 |

The 169 input entries are equal in the five files.

**Bench** — 58 stations on each machine, none missing:

| Run file | Scene cycles | Bytes | sha256 |
|---|---|---|---|
| Linux, the pushed heads | 60 to 5459 | 148 500 240 | `c374e0f0a8a32ec2d65fd66b19e7e7f3bf8b4d59485ad26bf54d9597937a015b` |
| macOS | 60 to 5459 | 148 500 262 | `8a049bcbdbd5fe48a4502e8a838b32f2171eef168b2071ce5466d9dd18d818f9` |
| Windows | 143 to 5542 | 158 489 390 | `64561f93f17c6ce09ea3d3f2281f089f0e12d597f05fa42ae66a958f8f55cf85` |

| Pair | Common samples (station × cycle) | Stations differing |
|---|---|---|
| Linux vs macOS | 313 200 | 0 of 58 |
| Linux vs Windows | 308 386 | 0 of 58 |
| macOS vs Windows | 308 386 | 0 of 58 |
| Linux, the pushed heads vs the working tree before the commit | 313 200 | 0 of 58 |

**Log**: one `[Error]` line in each launch on each machine, the expected one of a launch whose sound goes to a file
(`There is no audio input device on the system!`). The three captures folders are back to their listing of before.

## Observations

- The cone rule and the two-pass filter decide which contact a body keeps — a comparison of floats, a choice of
  normal, an order of the kept contacts — and that decision is the same under GCC x86-64, MSVC x86-64 and
  AppleClang arm64 on the 58 stations (5400 cycles each) and on the drive over the relief: no station took another
  branch on another OS. The new headers call no function of the C library that is not correctly rounded.
- The drive is the only RELIEF of this validation: the bench's ground is flat (the testbed's item
  `physics-bench-station-on-a-relief`).
- The Windows bench starts at scene cycle 143 where the two others start at 60: the tool arms the recorder when it
  connects, and that instance was already past cycle 60. The comparison is made on the common cycles.
- The base suite counts differ by each OS's platform skips; the three suites of the work ran whole everywhere.
- No validation layer was loaded in these launches (physics only); the Linux run of the change with the layer gave
  0 `VUID-` (`2026-12-18-rtx-3070-ti-internal-edges-bench-before-after`). The engine was not run under a sanitizer.
  Not run on AMD hardware.

## References

- Commits: emeraude-base ef41910, engine e8ecbd54, the testbed 418f05d6.
- `docs/subsystems/physics/21-internal-edges.md`, `docs/subsystems/scenes/28-physics-digest-and-replay.md`;
  emeraude-base `docs/subsystems/source-tree/33-math-space3d-internal-edges.md`.
- Item `ground-kicks-fast-rolling-ball`: closed by this run (its knowledge is in physics doc 21).
- Earlier runs: `2026-12-18-rtx-3070-ti-internal-edges-bench-before-after` (the change on Linux, before / after),
  `2026-12-18-multi-overflow-and-character-velocity-three-os` (the previous check on the three OS).
