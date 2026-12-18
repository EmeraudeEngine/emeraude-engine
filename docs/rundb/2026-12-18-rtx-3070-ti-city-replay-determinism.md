---
id: 2026-12-18-rtx-3070-ti-city-replay-determinism
title: The replay testbed on one machine — a recorded drive replayed bit for bit, a one-ulp input found at its cycle
date: 2026-12-18
kind: validation
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "'GA102 [GeForce RTX 3070 Ti]' (vendor 0x10de, device 0x2207, driver nvidia 620.70.10)"
build: Release
heads:
  projet-alpha: main@c64cf98a + the uncommitted replay testbed (city options record / replay, Stage replay options, Act unload actions)
  emeraude-engine: develop@aa6e8ef6 + the uncommitted PhysicsDigest, Replay, Vehicle::stepInputs, the pending camera cut
  emeraude-base: develop@4c00d7a
idle: false
supersedes: []
tags: [physics, determinism, replay, digest, vehicle, city]
---

# The replay testbed on one machine — a recorded drive replayed bit for bit, a one-ulp input found at its cycle

## Goal

Before asking the other OS: does a recorded drive replay to the same per-cycle physics digests on the machine that
recorded it, does the comparison see the smallest change, and does moving the input script into the physics step leave
the physics bench unchanged?

## Setup

- GCC Release, `EMERAUDE_PORTABLE_FLOATING_POINT` On (the testbed's default), `--window-less`, no validation layer, the
  sound to a file (`ALSOFT_DRIVERS=wave`), test ports 7780 / 17779, settings neither read back nor written.
- Record: the downstream testbed's `city` with `--demo-options record=true` (defaults: `cells-per-side=32`, `seed=1`,
  `relief-amplitude=12`, `prop-strips=false`, `revenants=-1`). Keys injected through the console
  (`Core.InputManagerService.keyDown/keyUp`): W 4 s, Shift+W 2 s, D 1.5 s, A 1.2 s, release W, S 2.5 s, then 4 s idle,
  `Core.shutdown()`. Replay: `--demo-options replay=<file>` alone, 22 s idle, `Core.shutdown()`.
- `idle: false`: other sessions may have shared the machine. The result is a bit comparison, independent of the load.

## Results

| Series | What | Verdict line |
|---|---|---|
| A (player seated on the act's first logic cycle) | record, 1044 cycles, 129 input changes; 2 replays | `the same physics digests on all 1044 common cycles` ×2 |
| A, one ulp | the file's steering at cycle 490 moved from `0.0049054576` (bits 1000390134) to the next float `0.00490545807` | `the physics DIVERGES from scene cycle 490 (1044 common cycles)` |
| B (same seating) | record seated at scene cycle 2; 3 replays seated at 1, 2, 2 | the replay seated at 1: `DIVERGES from scene cycle 1` (cycle 1 is the ONLY differing one); the two others identical on 1045 cycles |
| C (player seated before the scene runs) | record, 1047 cycles, 128 input changes, seated at scene cycle 0; 4 replays, each seated at scene cycle 0 | `the same physics digests on all 1047 common cycles` ×4 |
| E (`cells-per-side=24`, `seed=3`) | record; 2 replays given `replay=<file>` alone (the city rebuilt from the file's options: `City planned: 24 × 24 tiles, 192 road tiles, 14 blocks`) | `the same physics digests on all 1043 common cycles` ×2 |

- Series C: the digest changes on 986 of the 1047 cycles (987 distinct values): the car drives the whole time. No validation layer in these runs (a physics measurement): no VUID count.
- Physics bench after moving the script into `Vehicle::stepInputs()` (`collision-debug`, `physics-bench.py --duration
  90`) against the same day's reference: 53 of 53 stations, 5400 common cycles, 0 differing sample.
- Refusals (each launch: `The built-in scene 'city' is not loaded : …`): `seed=3,replay=<file>` (`give 'replay=<file>'
  alone`), `replay=../replay.json` and `replay=/etc/hostname` (`is not a file name of the captures folder`), a missing
  file, a truncated file (`is not a JSON object`), version 99, a digest with a `z`, entries out of order, options naming
  another replay.

## Observations

- The comparison is exact to the ulp and to the cycle: a one-ulp steering change shows at the cycle it is applied.
- Series B is the trap the testbed exists to catch: the scene ticks before its consumer's logic starts, so a starting
  state set on the consumer's first logic cycle lands on scene cycle 1 or 2. Fixed by seating the player before the
  scene runs (series C). Recorded in `docs/subsystems/scenes/28-physics-digest-and-replay.md`.
- Seating before the scene runs first lost the camera cut to the vehicle's view (the AV console had no primary output
  yet); the cut is now pending until the scene's first `enable()` (series C, E: no `[Error]` from it).

## References

- `docs/subsystems/scenes/28-physics-digest-and-replay.md`, `docs/subsystems/physics/19-wheeled-vehicle.md`.
- Item `vehicle-rest-pose-differs-between-arm64-and-x86-64` (the three-OS replay is its next step).
- Run `2026-12-17-multi-correctly-rounded-trig-port-validation` (the bench bit-identical on three OS).
