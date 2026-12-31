---
id: 2026-12-31-rtx-3500-ada-midi-song-driven-while-it-plays-validation
title: A MIDI song driven while it plays, on Windows
date: 2026-12-31
kind: validation
machines:
  - hardware: "Lenovo laptop, Intel Core i7-13850HX, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 Pro 10.0.26300"
    driver: "driver version 621.47, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@4ae6443d
  projet-alpha.data: main@78388986
  emeraude-engine: develop@e0e21e2c
  emeraude-base: develop@a75349e5
idle: true
supersedes: []
tags: [audio, midi, streaming]
---
# A MIDI song driven while it plays, on Windows

## Goal
Does `TrackMixer::playLive()` (base `WaveFactory::MIDILiveControls`) build and behave on Windows as on Linux?

## Setup
MSVC 19.44.35230, `/W4 /WX`. Demo `default`, window-less, validation layer inserted, the real audio device at -24 dB (`volume-adjust`).
Pace: the forward steps of the position over 3 s, `nowPlaying` read in a loop after a `seek(1)`, `Kyrandia2/Ferry`.

## Results
- Builds, Release and Debug: 0 error, 0 warning.
- Base suite, Release and MSVC ASan: 3566 ran, 3560 passed, 6 skipped, 0 failed in both, 0 sanitizer report.

| Speed asked | Pace of the position |
|---|---|
| 100 % | 0.9984 |
| 200 % | 1.9923 |
| 50 % | 0.4985 |

- No backward step; the length stays 12.8682 s.
- `liveSpeed` 150 / 70 % every 2.5 s for 30 s: 12 changes accepted, 0 underrun line.
- Refused with a sentence, the song goes on: a speed on a normal playback, 20 %, the moment "soon", the family "Flute", the
  channel 17, a level of 101 %.
- `next`, `next`, `previous`: title and index agree (11/32, 12/32, 11/32).
- Exit 0, 0 `VUID-`, 0 `[Error]`.

## Observations
- `status` does not name a channel put at 100 %: intended, it lists what is below its written level.
- `toInstrumentFamily()` was corrected in review before this build: `const auto *` over the iterator of a `std::array` does not
  compile with MSVC (`docs/caution-points.md`).
- Not run: the delay between a command and its sound, listening by ear, a Debug instance, another output device.

## References
`docs/subsystems/audio/16-music-streaming.md` § A MIDI song the game drives; `2026-12-31-rtx-3070-ti-midi-song-driven-while-it-plays`;
`2026-12-31-apple-m6-midi-song-driven-while-it-plays-validation`.
