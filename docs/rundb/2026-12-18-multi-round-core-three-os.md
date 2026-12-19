---
id: 2026-12-18-multi-round-core-three-os
title: The round core on the three OS — builds, the physics bench and a replayed drive identical
date: 2026-12-18
kind: validation
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9, GCC 14.2.0"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
  - hardware: "Intel Core i7-13850HX (20 cores, 28 threads), 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 (26H2), MSVC"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (596.58), driver version 596.58, Vulkan 1.4.329."
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.2.1, AppleClang clang-2100.5.3.3"
    driver: "Graphics adapters (operating system): 1 | 'Apple M6' (vendor 0x106b, device 0x0, driver com.apple.AGXG18G 362.5.1)"
build: Release
heads:
  projet-alpha: main@479fbffd (Linux measured the tree before that commit, whose only code change is a comment)
  emeraude-engine: develop@15932235 (Linux measured the working tree that became this commit, the same code)
  emeraude-base: develop@00afde4 (documentation only since ef41910)
idle: false
supersedes: []
tags: [physics, solver, contacts, sphere, rolling, determinism, replay, digest, bench, cross-platform]
---

# The round core on the three OS — builds, the physics bench and a replayed drive identical

## Goal

The round core (a round side's separation followed by its core through the solver's sub-steps) was pushed on
2026-12-18: the engine 15932235 (`NarrowPhase::roundShape()`, the four core vectors of a solver point, the
`ContactSides` of `appendManifold()`). Do Windows (MSVC) and macOS (AppleClang) build it without a warning, and do they
compute the same physics as Linux (GCC), bit for bit — on the 58 stations of the physics bench, the 22 that hold a
ball or meet one included, and on a drive replayed on a relief? The Linux measurements of the change itself are in
run `2026-12-18-rtx-3070-ti-rolling-ball-round-core`.

## Setup

- Windows and macOS built the pushed heads in Release (no file added, no reconfigure; `EMERAUDE_PORTABLE_FLOATING_POINT`
  On, the testbed's default); Windows also built Debug. Windows: Ninja, `/W4 /WX`, detached worktrees, no local patch.
  macOS: Ninja, arm64, with the engine's macOS template-guard TU. No base code changed: no base suite this round.
- Replay: the reference of the previous validation, recorded on Linux on the internal-edge tree — the testbed's
  `city` (options `cells-per-side=32`, `seed=1`, `relief-amplitude=12`, `prop-strips=false`, `revenants=-1`, a 16 s
  drive): `replay-1797599720.json`, 27 162 bytes, sha256
  `d7d24efd8637536b9a9867cb0df2d4752482829d1691a6f839b1da55785dd7e9`, 983 digests from cycle 0. Copied again to each
  machine (sha256 checked on arrival), into the application's captures folder; ONE window-less instance
  `--load-demo city --demo-options replay=replay-1797599720.json`, no validation layer (`--set-vk-layers=`), the sound
  to a file, about 30 s after the scene is loaded, `Core.shutdown()`.
- Bench, each machine: ONE window-less instance `--load-demo collision-debug`, then the testbed's
  `tools/physics-bench.py --port 7780 --duration 90`: the 58 "Bench…" stations recorded on 5400 consecutive scene
  cycles. The run files were brought back and compared per station, per cycle, per field (position, orientation,
  linear and angular velocity, the grounded flag and its source, the sleep flag), exact.
- The Windows instances ran beside that machine's Debug build (the cores split): timings do not matter here, `idle`
  is not claimed.

## Results

**Builds**

| Machine | Result |
|---|---|
| Linux (GCC 14.2.0 Release, clang — the gate's `commit` profile) | exit 0, 0 error, 0 warning |
| macOS (AppleClang, Ninja, arm64) | `EXIT 0`, 151 / 151 steps, 0 `error:`, 0 `warning:` (`SoftStepSolver.cpp`, `NarrowPhase.cpp`, `Scene.physics.cpp` and `TemplateInstantiation.mac.mm` among them) |
| Windows (MSVC, Ninja, `/W4 /WX`) | Release `EXIT=0`, 0 error, 0 warning, 144 translation units; Debug `EXIT=0`, 0 / 0, 144 translation units; the engine library, the helper and the testbed linked with no local patch |

`roundShape()`'s switch over the model type with no `default:` (C4061 / C4062 at `/W4`), the designated initializers
of `ContactSides` and the conditional `meshA ? std::nullopt : bodyRound` pass under the three compilers.

**Replay** — the verdict line, on the three machines:

`Replay of 'replay-1797599720.json': the same physics digests on all 983 common cycles.`

| File | Written by | Bytes | sha256 | Digests |
|---|---|---|---|---|
| `replay-1797599720.json` | Linux, the reference (internal-edge tree) | 27 162 | `d7d24efd8637536b9a9867cb0df2d4752482829d1691a6f839b1da55785dd7e9` | 983 |
| `replay-1797627970.json` | Linux, the round core | 36 617 | `13f74eccaa669e4cdd674ccf763b07b5e9532007da4d560559c1644c2932550f` | 1447 |
| `replay-1797629960.json` | macOS | 44 930 | `cee3c939ca65efd1886199a80d16d5b2d7b71d001f320872b1cd64d7d628d309` | 1855 |
| `replay-1797630177.json` | Windows | 46 906 | `0ccf3840dc87c7a290361ee04d8a2edfdd626b9e20a9ab32520c8e6395c54858` | 1952 |

Recomputed from the four files, digest by digest:

| Pair | Common cycles | Differing |
|---|---|---|
| Reference vs each of the three replays | 983 | 0 |
| Linux vs macOS, Linux vs Windows | 1447 | 0 |
| macOS vs Windows | 1855 | 0 |

The 169 input entries are equal in the four files. The Linux file is byte-identical to the one the internal-edge tree
wrote (run `2026-12-18-multi-internal-edges-three-os`): the city holds no round body in contact.

**Bench** — 58 stations on each machine, none missing:

| Run file | Scene cycles | Bytes | sha256 |
|---|---|---|---|
| Linux | 60 to 5459 | 148 474 137 | `e80d1b785b230c4fdc8471915d6fd2edd09a43b1c1a70c5cfef3c6b17a5ea108` |
| macOS | 60 to 5459 | 148 474 158 | `f03c81851dac19230fb318eb239239df6e7b393e5608ada5b0010af215a455cd` |
| Windows | 250 to 5649 | 158 443 602 | `542f76885323844f06a064332ed949d68fd05d5256256967b0ca495a9ba066e1` |

| Pair | Common samples (station × cycle) | Stations differing |
|---|---|---|
| Linux vs macOS | 313 200 | 0 of 58 |
| Linux vs Windows | 302 180 | 0 of 58 |
| macOS vs Windows | 302 180 | 0 of 58 |

`BenchGroundRoll` as each machine reported it: macOS, cycle 60, y 0.49972406, speed 5.02737856 m/s; Windows, final
state y 0.499724001, velocity (−0.0372527391, −5.58793545e−07, −2.54376864e−05) m/s — rolling back from the wall, as
on Linux.

**Log**: one `[Error]` line in each launch on each machine, the expected one of a launch whose sound goes to a file
(`There is no audio input device on the system!`). The captures folders are back to their listing of before.

## Observations

- The core of a round side is computed from the model's world shape (`closestPointOnAxis()`, a capsule built from a
  frame) and enters the separation of every sub-step: those operations give the same bits under GCC x86-64, MSVC
  x86-64 and AppleClang arm64 on the 22 stations that hold a ball or meet one, over 5400 cycles each.
- The Windows bench starts at scene cycle 250 where the two others start at 60: the tool arms the recorder when it
  connects, and that instance loaded slower (the Debug build ran beside it). The comparison is made on the common
  cycles.
- The drive is the only relief of the GROUND here, and it holds no round body: a ball on the ground's relief is not
  proven on any OS (the bench's ground is flat — the testbed's item `physics-bench-station-on-a-relief`).
- No validation layer was loaded in these launches (physics only); the Linux run of the change with the layer gave
  0 `VUID-` (`2026-12-18-rtx-3070-ti-rolling-ball-round-core`). The engine was not run under a sanitizer. Not run on
  AMD hardware.

## References

- Commits: the engine f9e30810 (documentation) and 15932235 (the round core), emeraude-base 00afde4 (documentation),
  the testbed 479fbffd.
- `docs/subsystems/physics/22-round-core-separation.md`.
- Item `rolling-ball-rides-lower-with-its-spin`: closed by this run (its knowledge is in physics doc 22).
- Earlier runs: `2026-12-18-rtx-3070-ti-rolling-ball-round-core` (the change on Linux, before / after),
  `2026-12-18-multi-internal-edges-three-os` (the previous check on the three OS).
