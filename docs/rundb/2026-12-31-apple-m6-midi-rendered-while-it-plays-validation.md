---
id: 2026-12-31-apple-m6-midi-rendered-while-it-plays-validation
title: A MIDI song rendered while it plays, on macOS
date: 2026-12-31
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS (version not reported by the run)"
    driver: "driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357"
build: Release
heads:
  projet-alpha: main@8c64dd82
  projet-alpha.data: main@78388986
  emeraude-engine: develop@344102a0
  emeraude-base: develop@207603fe
idle: unknown
supersedes: []
tags: [audio, midi, streaming]
---
# A MIDI song rendered while it plays, on macOS

## Goal
Does the live rendering (`Audio::MIDIStream`, base `WaveFactory::MIDIRenderer`) build and behave on macOS as on Linux?

## Setup
Apple clang 21.0.0, `-Werror -Wthread-safety`. Demo `default`, window-less, validation layer inserted, the sound to a
wave file (`ALSOFT_DRIVERS=wave`), `Core/RushMaker/EnableAudio` false, `Core/Audio/MusicSoundfont` empty (the generated
instruments). One launch, not a series.

## Results
- Builds: application Release and Debug, base Release, Debug, ASan + UBSan and TSan: 0 error, 0 warning.
- Base suite, Release: 3549 ran, 3544 passed, 5 skipped, 0 failed. `*WaveFactoryMIDISong*`: 46/46 in Release, Debug,
  ASan + UBSan and TSan, 0 report.
- Application: exit 0, 0 `VUID-`, 0 underrun line, one `[Error]` (no audio input device: the wave driver).

| Command | `nowPlaying()` |
|---|---|
| `play("Kyrandia2/Ferry")`, 3 s later | 2.98667s / 12.8682s |
| `loop("on")`, `seek(8)` | 8s / 12.8682s; 6 s later 0.669667s / 12.8682s |
| `pause()`, `seek(4)`, 0.5 s later | 4s |
| `play()`, 1 s later | 5.00267s |
| `play("FurElise")`, `seek(60)` | 60s / 155.491s; 3 s later 62.9333s |

- The wave file (20.5 s, 48 kHz): no run of exact zeros inside a song that simply plays. Silences: 63 ms at `seek(8)`,
  95 ms at `seek(60)`, 41 ms and 32 ms at two changes of track without a cross-fade.
- ThreadSanitizer, `EmeraudeTrackMixerStress`, `halt_on_error=1`: 0 report, 18 247 calls, 1800 reads by the logic thread,
  305 positions read on a streaming track.

## Observations
- The length shown stayed the estimate (12.8682 s) after the loop: `currentDuration()` read the resource, not the stream.
  Fixed after this run.
- In the file, 5.30 s from the `seek(8)` to the restart: a round of 13.30 s. It is right: the round of a seek and the next
  ones differ (13.30 s and 13.14 s measured on Linux), `docs/subsystems/audio/16-music-streaming.md`.
- Right after `previous()`, the title is the track still heard and the index the one requested, still loading (80 ms here).
- Not run: listening by ear, a SoundFont in the application, the Debug application.

## References
`docs/subsystems/audio/16-music-streaming.md`.
