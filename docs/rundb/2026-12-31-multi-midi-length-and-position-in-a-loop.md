---
id: 2026-12-31-multi-midi-length-and-position-in-a-loop
title: The length and the position of a looping MIDI song, after a seek, on macOS and Windows
date: 2026-12-31
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS (version not reported by the run)"
    driver: "driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357"
  - hardware: "Lenovo laptop, Intel Core i7-13850HX, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 (build not reported by the run)"
    driver: "driver 'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@8c64dd82
  projet-alpha.data: main@78388986
  emeraude-engine: develop@ee59deab
  emeraude-base: develop@1fd32bbb
idle: unknown
supersedes: []
tags: [audio, midi, streaming, loop]
---
# The length and the position of a looping MIDI song, after a seek, on macOS and Windows

## Goal
Do the two fixes of the live rendering (`TrackMixer::currentDuration()`, `MIDIStream::songPosition()`) hold there?

## Setup
Demo `default`, window-less, validation layer inserted, generated instruments, the real output device at -24 dB. Loop on,
`play("Kyrandia2/Ferry")`, `seek(8)` a second later, then `nowPlaying()` polled for 36 s. One launch on each machine.

## Results

| Seconds after the seek | macOS (771 polls) | Windows (897 polls) |
|---|---|---|
| length 12.8682 -> 13.3037 | 3.742 | 3.773 |
| first wrap | 5.403 | 5.383 |
| length 13.3037 -> 13.1383 | 16.881 | 16.908 |
| second wrap | 18.516 | 18.534 |
| third wrap | 31.656 | 31.671 |
| largest gap between position and clock, outside the wraps | 0.036 s, right after the seek | 0.041 s, right after the seek |
| positions above the length shown | 0 | 0 |

- Builds, Release and Debug: 0 error, 0 warning on both. Exit 0, 0 underrun line, 0 `VUID-`, 0 `[Error]`.
- ThreadSanitizer on macOS, `EmeraudeTrackMixerStress`: 0 report, 417 positions read on a streaming track.

## Observations
- The lengths are those of Linux to the digits shown. The jump of 0.17 s at the second change of length is gone.
- Not run: listening by ear, a SoundFont, another song.

## References
`docs/subsystems/audio/16-music-streaming.md`; the runs that found the two defects:
`2026-12-31-apple-m6-midi-rendered-while-it-plays-validation`,
`2026-12-31-rtx-3500-ada-midi-rendered-while-it-plays-validation`.
