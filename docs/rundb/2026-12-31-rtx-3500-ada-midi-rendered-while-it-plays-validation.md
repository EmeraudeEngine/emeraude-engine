---
id: 2026-12-31-rtx-3500-ada-midi-rendered-while-it-plays-validation
title: A MIDI song rendered while it plays, on Windows
date: 2026-12-31
kind: validation
machines:
  - hardware: "Lenovo laptop, Intel Core i7-13850HX, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 (build not reported by the run)"
    driver: "driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@8c64dd82
  projet-alpha.data: main@78388986
  emeraude-engine: develop@344102a0, with a local patch of SkeletonDescriptionResource.cpp (it did not build under MSVC)
  emeraude-base: develop@207603fe
idle: unknown
supersedes: []
tags: [audio, midi, streaming]
---
# A MIDI song rendered while it plays, on Windows

## Goal
Does the live rendering (`Audio::MIDIStream`, base `WaveFactory::MIDIRenderer`) build and behave on Windows as on Linux?

## Setup
MSVC. Demo `default`, window-less, validation layer inserted, the sound to a wave file, `Core/RushMaker/EnableAudio`
false, `Core/Audio/MusicSoundfont` empty (the generated instruments). Two more launches polled the position through the
loop point, one of them on the real device at -24 dB. The patch of the engine concerns the ragdolls, not the sound.

## Results
- Builds, Release and Debug: 0 error, 0 warning.
- Base suite: 3546 ran, 3540 passed, 6 skipped, 0 failed, in Release and under MSVC ASan (0 report).
  `*WaveFactoryMIDISong*`: 46/46 in both.
- Application: exit 0, 0 `VUID-`, 0 underrun line, one `[Error]` (no audio input device).

| Command | `nowPlaying()` |
|---|---|
| `play("Kyrandia2/Ferry")`, 3 s later | 2.96533s / 12.8682s |
| `loop("on")`, `seek(8)` | 8s / 12.8682s; 6 s later 0.637667s / 12.8682s |
| `pause()`, `seek(4)`, 0.5 s later | 4s / 12.8682s |
| `play()`, 1 s later | 4.992s |
| `play("FurElise")`, `seek(60)` | 60s / 155.491s; 3 s later 62.8693s |

- The wave file: no run of zeros inside a playing song. Silences at a seek while playing: 73 and 148 ms, 63 and 116 ms in
  a second launch.
- The position polled in a loop: `Kyrandia2/Ferry`, announced 12.8682 s, wraps at 13.22 s, then at 13.11 s; `FurElise`,
  announced 155.491 s, wraps at 155.85 s.

## Observations
- The length shown stayed the estimate, and two rounds of a loop differ in length, which made the position wrong after a
  wrap. Reproduced on Linux after a `seek(8)`: a jump of 0.17 s. Both fixed after this run.
- Not run: listening by ear, a SoundFont in the application, an Intel GPU.

## References
`docs/subsystems/audio/16-music-streaming.md`; the same day on macOS:
`2026-12-31-apple-m6-midi-rendered-while-it-plays-validation`.
