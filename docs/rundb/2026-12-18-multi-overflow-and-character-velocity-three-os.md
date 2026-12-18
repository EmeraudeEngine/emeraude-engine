---
id: 2026-12-18-multi-overflow-and-character-velocity-three-os
title: The physics octree's overflow and the character's mirrored velocity on the three OS — builds, replay and bench identical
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
  projet-alpha: main@98250cec
  emeraude-engine: develop@6fb0810f
  emeraude-base: develop@b0da5ee
idle: false
supersedes: []
tags: [physics, determinism, replay, digest, bench, character, octree, export, cross-platform]
---

# The physics octree's overflow and the character's mirrored velocity on the three OS — builds, replay and bench identical

## Goal

Three engine commits were pushed the same day: `Graphics::FrameCapture` exported (a4c8c299), the physics octree's
overflow and a kinematic character's mirrored velocity (6fb0810f). Do Windows (MSVC) and macOS (AppleClang) build them
without a warning and without a local patch, and do they compute the same physics as Linux (GCC), bit for bit — on a
replayed drive and on the physics bench, the characters' new velocity included?

## Setup

- The three machines built the heads above in Release (clean checkouts; `EMERAUDE_PORTABLE_FLOATING_POINT` On, the
  downstream testbed's default). Windows: detached worktrees, MSVC 19.44, `/W4 /WX`, NO local patch any more (the
  export it carried for the run of the morning is the committed one). macOS: AppleClang clang-2100.5.3.3, `-Werror`
  with `-Wdocumentation` and `-Wthread-safety`.
- The digest hashes a body's velocity and a character's is no longer zero: the reference of
  `2026-12-18-multi-city-replay-three-os` no longer compares (it diverges at scene cycle 0 on these heads — expected,
  `docs/subsystems/scenes/28-physics-digest-and-replay.md`). A NEW reference was recorded on Linux on these heads: the
  downstream testbed's `city`, `--demo-options record=true` (`cells-per-side=32`, `seed=1`, `relief-amplitude=12`,
  `prop-strips=false`, `revenants=-1`), the same 16 s drive through injected keys: `replay-1797562859.json`,
  25 657 bytes, sha256 `dcd82ed64125613f7a0d95ed7e922c267861bce906d96730f37fd8b51257e8d7`, 129 input changes over
  cycles 0 to 985, 985 digests from cycle 0.
- Replay, each machine: the file copied into the application's captures folder (sha256 checked on arrival), ONE
  window-less instance `--load-demo city --demo-options replay=replay-1797562859.json`, no validation layer
  (`--set-vk-layers=`), the sound to a file, about 30 s after the scene is loaded, `Core.shutdown()`.
- Bench, each machine: ONE window-less instance `--load-demo collision-debug`, then the testbed's
  `tools/physics-bench.py --port 7780 --duration 90`: the 53 "Bench…" stations recorded on 5400 consecutive scene
  cycles by the engine-side recorder. The run files were brought back and compared here per station, per cycle, per
  field (position, orientation, linear and angular velocity, sleep flag), exact.
- Timings do not matter here (everything is per cycle): `idle` is not claimed.

## Results

**Builds**

| Machine | Result |
|---|---|
| Linux (GCC 14.2 Release; clang with `-Wthread-safety` in the gate) | exit 0, 0 error, 0 warning |
| macOS (AppleClang, Ninja, arm64) | `EXIT 0`, 275 / 275 steps (268 compiles), 0 `error:`, 0 `warning:` |
| Windows (MSVC 19.44, Ninja) | `EXIT=0`, 0 error line, 0 warning line, 268 translation units; the engine library, the helper and the testbed linked with no local patch |

`std::views::values` over the overflow's `std::map`, its `EMEN_GUARDED_BY` member and the new Doxygen blocks are
accepted by the three compilers.

**Replay** — the verdict line, on the three machines:

`Replay of 'replay-1797562859.json': the same physics digests on all 985 common cycles.`

| File | Written by | Bytes | sha256 | Digests |
|---|---|---|---|---|
| `replay-1797562859.json` | Linux, the reference | 25 657 | `dcd82ed64125613f7a0d95ed7e922c267861bce906d96730f37fd8b51257e8d7` | 985 |
| `replay-1797562891.json` | Linux, the replay | 35 049 | `668098a2af161586732c7abf10a5e35605c41a90bbd9a140ce696588208733d7` | 1446 |
| `replay-1797563063.json` | macOS, the replay | 42 404 | `5f1a9b6f82e851ec97f0cf9480f20d86a774b660ec9938b81982380dc097279d` | 1807 |
| `replay-1797563344.json` | Windows, the replay | 45 032 | `7c1130f7484a3fe22eda2e56b9ce9ed726fbf5e542d42495f7cde9f6c211eabc` | 1936 |

Recomputed from the four files, digest by digest:

| Pair | Common cycles | Differing |
|---|---|---|
| Reference vs each of the three replays | 985 | 0 |
| Linux replay vs macOS replay | 1446 | 0 |
| Linux replay vs Windows replay | 1446 | 0 |
| macOS replay vs Windows replay | 1807 | 0 |

The 129 input entries are equal in the four files.

**Bench** — 53 stations on each machine, none missing:

| Run file | Scene cycles | Bytes | sha256 |
|---|---|---|---|
| Linux | 60 to 5459 | 135 588 362 | `8ba67b403c230eebb82513973432110901252c6fd78634459f4fc2b540d06da0` |
| macOS | 60 to 5459 | 135 588 382 | `e5cc3a19d5d1390c32a3efcdbc512f24ac38a6cd3a4c024757e9d6ab356926ac` |
| Windows | 146 to 5545 | 144 719 012 | `280c9748f4c72dbc09a0f9f86a5f0111e29f77a95f78a92910fc9fe9d67eefdd` |

| Pair | Common samples (station × cycle) | Differing | Stations differing |
|---|---|---|---|
| Linux vs macOS | 286 200 | 0 | 0 of 53 |
| Linux vs Windows | 281 642 | 0 | 0 of 53 |
| macOS vs Windows | 281 642 | 0 | 0 of 53 |

Two macOS launches of the bench equal each other on their 281 642 common samples. On Linux, the run of the working
tree before the commit (the one of `2026-12-18-rtx-3070-ti-physics-overflow-and-character-velocity`) equals the run of
the pushed heads on all 286 200 samples.

**Log**: one `[Error]` line on each machine in each launch, the expected one of a launch whose sound goes to a file
(`There is no audio input device on the system!`). The three captures folders are back to their listing of before.

## Observations

- The character's velocity is a NEW quantity computed from positions (`(reached − start) × 60`): its bits are the
  same on GCC x86-64, MSVC x86-64 and AppleClang arm64 on the 9 character stations of the bench (5400 cycles each)
  and in the city's revenants (inside the digests).
- The Windows bench starts at scene cycle 146 where the two others start at 60: the tool arms the recorder when it
  connects, and that instance was already past cycle 60. The comparison is made on the common cycles; nothing is
  lost but the first 86 cycles of that pair.
- The physics octree's overflow is EMPTY in both scenes (no body leaves the world box): these runs prove that the
  three compilers build it and that it changes nothing when unused. The scenario itself — a body teleported outside
  the box — was run on Linux only (`2026-12-18-rtx-3070-ti-physics-overflow-and-character-velocity`).
- No validation layer was loaded (physics only). Not run on AMD hardware.

## References

- Engine commits a4c8c299 (`FrameCapture` exported), 78897184 (the replay record of the morning), 6fb0810f (the
  overflow, the mirrored velocity).
- `docs/subsystems/physics/06-critical-ground-and-boundary-conventions.md` § An entity put entirely outside the world
  box, `docs/subsystems/physics/17-kinematic-character.md` § The node's velocity,
  `docs/subsystems/scenes/28-physics-digest-and-replay.md`, `docs/windows-export-api.md` § 7.
- Earlier runs: `2026-12-18-multi-city-replay-three-os` (the replay before the mirrored velocity),
  `2026-12-18-rtx-3070-ti-physics-overflow-and-character-velocity` (the two fixes on Linux).
