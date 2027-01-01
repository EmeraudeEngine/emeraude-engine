---
id: 2027-01-01-multi-midi-level-kept-on-disk-validation
title: The level of a MIDI song kept on disk, on macOS, Windows and a Raspberry Pi
date: 2027-01-01
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357"
  - hardware: "Lenovo laptop, Intel Core i7-13850HX, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 Pro 10.0.26300"
    driver: "'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357"
  - hardware: "Raspberry Pi 5 Model B, 4x Cortex-A76 at 2.4 GHz (arm64), 8 GB"
    os: "Debian 13, Linux arm64"
    driver: "'llvmpipe' (Mesa 26.2.8-1~bpo13+0~rpt1 (LLVM 19.1.7)), driver version 26.2.8, Vulkan 1.4.354"
build: Release
heads:
  projet-alpha: main@81bb6fc2
  projet-alpha.data: main@7838898
  emeraude-engine: develop@a14d5438
  emeraude-base: develop@a40b00bf
idle: true                   # macOS load 1.5 to 2.0; Windows CPU 1.8 to 7.0 %; Raspberry Pi load 0.8 to 2.5, 57 to 62 °C, throttled=0x0
supersedes: []
tags: [audio, midi, loading, cache, arm64]
---
# The level of a MIDI song kept on disk, on macOS, Windows and a Raspberry Pi

## Goal
Do `MIDILevelCache` (engine) and `MIDIRenderer::SoundVersion` (base) build and behave on the three other platforms as on Linux x86-64
(run `2027-01-01-i9-14900k-midi-level-kept-on-disk`)?

## Setup
- The lot: the commits "The sound of the MIDI renderer has a version" (base) and "The level of a MIDI song is kept on disk" (engine).
- The protocol and the script of the Linux run: no scene, `--window-less`, `--disable-cef`, the validation layer inserted, OpenAL Soft's wave
  writer, a cache directory of its own, three pairs of launches (empty, then kept), then the refusals.
- Windows: one launch without a song opened each series, so that the other caches of the engine were ready.

## Results
Builds, 0 error and 0 warning: Release and Debug on macOS and Windows (`/W4 /WX`), Release on the Raspberry Pi (GCC 14.2.0).

| Base suite, Release | Ran | Passed | Skipped | Failed |
|---|---|---|---|---|
| macOS | 3570 | 3565 | 5 | 0 |
| Windows | 3567 | 3561 | 6 | 0 |
| Raspberry Pi 5 | 3571 | 3567 | 4 | 0 |

`theSoundVersionFollowsTheSound` passes on the three: the peaks of Linux x86-64 hold within 0.5 %.

From `play()` to a position above 0, in seconds, the three pairs:

| Song | macOS, empty | kept | Windows, empty | kept | Raspberry Pi 5, empty | kept |
|---|---|---|---|---|---|---|
| `Doom/038` | 1.12, 1.13, 1.11 | 0.09, 0.06, 0.06 | 3.61, 3.43, 3.59 | 0.05, 0.05, 0.04 | 4.92, 5.26, 5.28 | 0.08, 0.08, 0.08 |
| `Tyrian/Zanacs` | 0.83, 0.84, 0.85 | 0.05, 0.08, 0.04 | 1.47, 1.34, 1.34 | 0.05, 0.05, 0.03 | 3.04, 3.11, 3.14 | 0.04, 0.05, 0.04 |
| `Doom/001` | 0.26, 0.24, 0.25 | 0.09, 0.07, 0.10 | 0.39, 0.38, 0.39 | 0.06, 0.08, 0.05 | 0.86, 1.01, 1.00 | 0.11, 0.11, 0.10 |
| `Kyrandia2/Ferry` | 0.07, 0.08, 0.09 | 0.05, 0.05, 0.06 | 0.08, 0.08, 0.07 | 0.04, 0.05, 0.03 | 0.11, 0.13, 0.14 | 0.04, 0.05, 0.04 |

The refusals, the same on the three:
- kept entries not rewritten; an entry cut to 17 bytes, a gain that is not a number, the bytes of another song: estimated again and written
  with the same bytes as before;
- a stamp of another version: the directory emptied, the stamp written;
- a file in the place of the directory: the songs play, `Doom/038` after 1.09 s, 3.26 s and 4.95 s;
- `FluidR3`: entries of its own.

Windows, a cache directory whose name holds spaces and accents: entries in the right place, read again, 0.04 to 0.07 s.

Every launch of the three: exit 0, 0 `VUID-`, 0 underrun line.

## Observations
- A file in the place of the directory gives an `[Error]` of the base beside the warning: `IO::createDirectory(), unable to create the
  path` (17 on macOS, 20 on Linux, 183 on Windows). The log of the Linux run holds it too; its file says "one warning" and forgot it.
- With `FluidR3` and its level kept, the first song of a launch still waits 0.28 s (macOS), 0.42 s (Windows), 0.87 s (Raspberry Pi):
  the load of the SoundFont, supposed, not isolated.
- NOT run: a real audio device, listening by ear, a Debug instance, the sanitizers on these machines.

## References
Audio doc 16 § The level of a MIDI song is kept on disk; `2026-12-31-rpi5-midi-rendered-and-driven-while-it-plays` (4.7 s for `Doom/038`).
