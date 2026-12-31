---
id: 2026-12-31-apple-m6-midi-song-driven-while-it-plays-validation
title: A MIDI song driven while it plays, on macOS
date: 2026-12-31
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.3.1"
    driver: "not reported by the run; the GPU does not take part in the sound"
build: Release
heads:
  projet-alpha: main@4ae6443d
  projet-alpha.data: main@78388986
  emeraude-engine: develop@e0e21e2c
  emeraude-base: develop@a75349e5
idle: unknown
supersedes: []
tags: [audio, midi, streaming]
---
# A MIDI song driven while it plays, on macOS

## Goal
Does `TrackMixer::playLive()` (base `WaveFactory::MIDILiveControls`) build and behave on macOS as on Linux?

## Setup
Apple clang. Demo `default`, window-less, validation layer inserted, the real audio device at -24 dB (`volume-adjust`).
Pace: the forward steps of the position over 3 s, `nowPlaying` read in a loop after a `seek(1)`, `Kyrandia2/Ferry`.

## Results
- Builds, Release and Debug: 0 error, 0 warning.
- Base suite, Release: 3569 ran, 3564 passed, 5 skipped, 0 failed.

| Speed asked | Pace of the position |
|---|---|
| 100 % | 1.0023 |
| 200 % | 1.9990 |
| 50 % | 0.4978 |

- No backward step; the length stays 12.8682 s.
- `liveSpeed` 150 / 70 % every 2.5 s for 30 s: 12 changes accepted, 0 underrun line.
- Refused with a sentence, the song goes on: a speed on a normal playback, 20 %, the moment "soon", the family "Flute", the
  channel 17, a level of 101 %.
- `next`, `next`, `previous`: title and index agree (11/32, 12/32, 11/32).
- Exit 0, 0 `VUID-`, 0 `[Error]`.

## Observations
- `status` does not name a channel put at 100 %: intended, it lists what is below its written level.
- Not run: the delay between a command and its sound, listening by ear, the sanitizers.

## References
`docs/subsystems/audio/16-music-streaming.md` § A MIDI song the game drives; `2026-12-31-rtx-3070-ti-midi-song-driven-while-it-plays`;
`2026-12-31-rtx-3500-ada-midi-song-driven-while-it-plays-validation`.
