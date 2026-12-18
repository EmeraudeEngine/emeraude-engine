---
id: 2026-12-18-multi-city-replay-three-os
title: One drive recorded on Linux replayed on Windows and macOS — the same physics digests on every cycle
date: 2026-12-18
kind: validation
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "'GA102 [GeForce RTX 3070 Ti]' (vendor 0x10de, device 0x2207, driver nvidia 620.70.10)"
  - hardware: "Intel Core i7-13850HX (20 cores, 28 threads), 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (596.58), driver version 596.58, Vulkan 1.4.329."
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.2.1"
    driver: "Graphics adapters (operating system): 1 | 'Apple M6' (vendor 0x106b, device 0x0, driver com.apple.AGXG18G 362.5.1)"
build: Release
heads:
  projet-alpha: main@863c4289
  emeraude-engine: develop@659baefb
  emeraude-base: develop@b0da5ee
idle: false
supersedes: []
tags: [physics, determinism, replay, digest, vehicle, city, cross-platform]
---

# One drive recorded on Linux replayed on Windows and macOS — the same physics digests on every cycle

## Goal

The owner's target (2026-12-17): the same physics world, bit for bit, on the three OS. One replay file recorded on
Linux x86-64 (GCC): does Windows x86-64 (MSVC) and macOS arm64 (AppleClang) compute the same per-cycle physics digests
from its inputs, and if not, from which scene cycle?

## Setup

- The three machines built the heads above in Release with `EMERAUDE_PORTABLE_FLOATING_POINT` On (the downstream
  testbed's default: no FMA contraction, correctly rounded float trigonometry). Linux recorded and replayed from the
  working tree that was committed as these heads right after, with no source change in between; the two others pulled
  them.
- ⚠️ The Windows build carried ONE local annotation to link: `Graphics::FrameCapture` exported (`LNK2019` on its
  static `firstFreeStem()`, called by the testbed, without it — fixed in the engine the same day,
  `docs/windows-export-api.md` § 7). No physics code involved.
- Reference: the downstream testbed's `city` launched with `--demo-options record=true` (`cells-per-side=32`, `seed=1`,
  `relief-amplitude=12`, `prop-strips=false`, `revenants=-1`), a drive of 16 s through injected keys (accelerator,
  boost, both turns, brake), written at the demo's unload: `replay-1797557075.json`, 25 614 bytes, sha256
  `a5b4877cdb7962f99c117f6d3936943ab38d0d25570d11d234fde6b93a678319`, 129 input changes, 983 digests from cycle 0.
- Each machine: the file copied into the application's captures folder (same sha256 checked on arrival), then ONE
  window-less instance `--load-demo city --demo-options replay=replay-1797557075.json` (the city is rebuilt from the
  file's options, the file's inputs drive the car, the player is at the wheel before the scene's first cycle), no
  validation layer, the sound to a file, about 30 s, then `Core.shutdown()`. A replay writes its own file (its
  digests): the three were brought back and compared here.
- Timings do not matter here (a digest is per cycle): `idle` is not claimed.

## Results

The verdict line, on the three machines:

`Replay of 'replay-1797557075.json': the same physics digests on all 983 common cycles.`

The files:

| Machine | File written by the run | Cycles | sha256 |
|---|---|---|---|
| Linux (the reference, recorded) | `replay-1797557075.json` | 983 | `a5b4877cdb7962f99c117f6d3936943ab38d0d25570d11d234fde6b93a678319` |
| Linux (replay) | `replay-1797557107.json` | 1448 | `3e8c65b710b8303f1dfb666f858bf1a24a65600d9bc04b901473c74b7a5a9fbd` |
| Windows (replay) | `replay-1797558379.json` | 1949 | `2fc116ac4bcd3190761ed8424409d394d873934af7be2e688a95d102f3482d2d` |
| macOS (replay) | `replay-1797557585.json` | 1847 | `24ab77714d8fe468dc8954b61e252ca32dc3ca82677390eda3b545761f6b73d5` |

Compared two by two, over their common cycles (a replay runs on after the reference's last input):

| Pair | Common cycles | Differing cycles |
|---|---|---|
| Linux reference / Linux replay | 983 | 0 |
| Linux reference / Windows | 983 | 0 |
| Linux reference / macOS | 983 | 0 |
| Linux replay / Windows | 1448 | 0 |
| Linux replay / macOS | 1448 | 0 |
| Windows / macOS | 1847 | 0 |

The digest of cycle 982 is `f2b7bde3a7ea90be` in the four files, of cycle 1447 `1aa704838d5a7099` in the three
replays, of cycle 1846 `82305f05317deac9` on Windows and macOS. The 129 input entries of each replay equal the
reference's.

The peers' lines (paths scrubbed):

- Windows: `Replay written: <captures>\replay-1797558379.json (129 input changes over cycles 0 to 1949, 1949 digests
  from cycle 0).` — the build, after the annotation: EXIT 0, 0 error, 0 warning (MSVC 14.44, `/W4 /WX`); one `[Error]`
  line, expected (`There is no audio input device on the system!`).
- macOS: `Replay written: <captures>/replay-1797557585.json (129 input changes over cycles 0 to 1847, 1847 digests
  from cycle 0).` — the build: EXIT 0, 721 of 721 steps, 0 error, 0 warning; the same single `[Error]` line;
  `The process is declared active to the system (no App Nap, latency critical).`

## Observations

- Every body of the scene — the car driven for 16 s on a relief, then coasting to rest, the characters, the static
  world — has the same bits on GCC / glibc, MSVC / UCRT and AppleClang / Apple's libm on arm64, for up to 1847
  cycles (31 s). The gap of 16 mm in the same car's rest pose between arm64 and x86-64 (2026-11-22) cannot exist
  with the option: FMA contraction and the three C libraries' float trigonometry were what made the machines part
  (`docs/physics-system.md` § The same bits on every OS).
- The replay is the cross-OS instrument: one file, one verdict line, the first differing cycle. It replaces a pose
  read once asleep.
- A consumer's new call into the engine across the shared-library boundary did not link on Windows while Linux and
  macOS were green (`docs/todo/detect-missing-lean-exports-on-linux.md`): the Windows run is what found it.
- Not covered: AMD hardware and Mesa (untested), a Debug build, a scene with soft bodies or particles.

## References

- `docs/subsystems/scenes/28-physics-digest-and-replay.md`, `docs/physics-system.md` § The same bits on every OS.
- The run on one machine: `2026-12-18-rtx-3070-ti-city-replay-determinism`. The physics bench on the three OS:
  `2026-12-17-multi-correctly-rounded-trig-port-validation`, `2026-12-17-multi-libm-float-trig-cross-os-drift`.
- The item this closes: `vehicle-rest-pose-differs-between-arm64-and-x86-64` (opened 2026-11-22).
