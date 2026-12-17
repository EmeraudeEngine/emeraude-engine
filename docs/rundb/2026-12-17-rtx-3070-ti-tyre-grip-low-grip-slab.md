---
id: 2026-12-17-rtx-3070-ti-tyre-grip-low-grip-slab
title: The tyre grip of the surface — the older bench stations unchanged, a car on a 0.3-grip slab
date: 2026-12-17
kind: measurement
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "'GA102 [GeForce RTX 3070 Ti]' (vendor 0x10de, device 0x2207, driver nvidia 620.70.10)"
build: Release
heads:
  projet-alpha: main@b9ae37f4 + the uncommitted station BenchCarLowGrip and its bench entry
  emeraude-engine: develop@1d115dec + the uncommitted ContactProperties::tyreGrip
  emeraude-base: develop@687e1b58
idle: true
supersedes: []
tags: [physics, vehicle, tyre, contact, physical-material, bench, collision-debug]
---

# The tyre grip of the surface — the older bench stations unchanged, a car on a 0.3-grip slab

## Goal

The item `tyre-friction-ignores-the-road-surface` (owner decisions 2026-12-17: a separate `ContactProperties::tyreGrip`
scaling the tyre's curves, the aids following it, a bench station as the proof). Two questions: does a surface that
declares no grip change nothing, and does a low-grip surface give its car the grip it declares?

## Setup

- One launch of `collision-debug` (Release, `--window-less`, no validation layer — the bench measures physics, the
  test switch set, sound to a wave file), `tools/physics-bench.py --port 7780 --duration 90` (cycles 60 to 5460, every
  cycle recorded by the engine), compared with `--compare` to the last run of the committed physics (engine `3f762c77`,
  projet-alpha `4590e5e2`: the 0.01 angular drag run of the same day).
- New station `BenchCarLowGrip`: `BenchCarStraight`'s car and script (full throttle from cycle 60, full brake from
  cycle 300) on a 30 × 4 m one-sided static plane 5 cm above the ground (x −84 to −54, z 74) whose entity declares
  `{.friction = 1, .restitution = 0, .tyreGrip = 0.3}`.
- At the end, `getNodePhysics()` of both straight cars: each wheel's `contact` and `surfaceGrip`.
- Machine otherwise idle (load average 0.68 after the run).

## Results

- The 52 older stations: identical to the bit over 5400 common cycles (0 differing sample on every quantity).
- Wheels: `BenchCarLowGrip` [(contact, surfaceGrip)] = 4 × (True, 0.300000012); `BenchCarStraight` 4 × (True, 1).

| Station | v at cycle 300 | mean acceleration 60→300 | stop | braking | mean deceleration | rest |
|---|---|---|---|---|---|---|
| `BenchCarStraight` (ground, grip 1) | 17.547 m/s | 4.387 m/s² | cycle 456 (2.60 s) | 18.42 m | 6.749 m/s² (0.688 g) | (−25.84, 0.822, 77.939), yaw 0.05°, asleep from 480 |
| `BenchCarLowGrip` (slab, grip 0.3) | 5.508 m/s | 1.377 m/s² | cycle 413 (1.88 s) | 5.19 m | 2.925 m/s² (0.298 g) | (−65.141, 0.872, 73.973), yaw −0.17°, asleep from 457 |
| ratio | 0.314 | 0.314 | | 0.282 | 0.433 | |

- 0 VUID (no layer), one `[Error]` (no audio input device in the wave-file mode: expected), exit 0.

## Observations

- × 1 is exact in IEEE arithmetic: a surface that declares no grip leaves every vehicle bit-identical — the bench's car
  stations prove it on the ground; projet-alpha's city (TileWorld surfaces with no grip) was NOT re-run.
- The acceleration falls to 0.31 of the straight car's (first gear, wheelspin: grip-limited on both). The braking falls
  to 0.43 only: the straight car's braking (0.69 g) is limited by its brake torque, not by its grip; on the slab the
  deceleration, 0.298 g, is the curve's sliding μ (1.0 past a slip of 0.2) × 0.3.
- The car stays straight on a uniform low-grip surface (yaw −0.17°, 2.7 cm of lateral drift).

## References

- Engine `docs/subsystems/physics/20-physical-material-and-contact.md` § The tyre grip, `19-wheeled-vehicle.md`;
  item `tyre-friction-ignores-the-road-surface`; the reference run `2026-12-17-rtx-3070-ti-groove-balls-rolling-resistance-and-light-angular-drag`.
