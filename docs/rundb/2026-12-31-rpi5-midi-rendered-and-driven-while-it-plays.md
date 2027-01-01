---
id: 2026-12-31-rpi5-midi-rendered-and-driven-while-it-plays
title: A MIDI song rendered, then driven, while it plays, on a slow machine
date: 2026-12-31
kind: measurement
machines:
  - hardware: "Raspberry Pi 5 Model B, 4x Cortex-A76 at 2.4 GHz (arm64), 8 GB"
    os: "Debian 13, Linux arm64"
    driver: "'llvmpipe (LLVM 19.1.7, 128 bits)' (CPU device), Mesa 26.2.8-1~bpo13+0~rpt1, Vulkan 1.4.354"
build: Release
heads:
  projet-alpha: main@98cba0e8
  projet-alpha.data: main@cb62a76
  emeraude-engine: develop@68748ef5
  emeraude-base: develop@aa9602ce
idle: true
supersedes: []
tags: [audio, midi, streaming, latency, arm64]
---
# A MIDI song rendered, then driven, while it plays, on a slow machine

## Goal
Does a slow processor render a MIDI song in time, with the margin of a normal playback (1.7 s) and the one of a driven song
(0.22 s)? How long does a song take to start?

## Setup
- The sound alone: a program over `WaveFactory::MIDIRenderer` (generated instruments, 48 kHz, blocks of 1024 frames, 512 driven), 20 s
  of 12 songs, the heaviest of the 439 of the testbed's `Musics` store among them (picked on an x86_64 machine, 40 s of each). Three
  processes side by side, one for each mode. The load is the time of the rendering over the length of the sound.
- The application: `--window-less`, `--disable-cef`, no validation layer, the sound to a file (OpenAL Soft's wave writer),
  `Core/RushMaker/EnableAudio` false. Without a scene, then with `default` drawn by the processor (the engine refuses the VideoCore
  VII: no `descriptorIndexing`). `Kyrandia2/Ferry` and `LandsOfLore/Lands21`: 15 s normal, 15 s driven, 15 s with the speed changed
  between 150 and 70 % every 2.5 s.
- 59 to 71 degrees Celsius, `throttled=0x0` before and after each part.

## Results
Load of one core, and the longest block of samples against its own length:

| Song | Normal | Driven, 100 % | Driven, 400 % | Worst block, 400 % | Estimate at the load |
|---|---|---|---|---|---|
| `Tyrian/Zanacs` | 20.5 % | 20.5 % | 64.5 % | 82 % | 2.9 s |
| `Dune2Sc55/Dune1623` | 7.3 % | 7.3 % | 16.6 % | 41 % | 0.7 s |
| `Dune/Water` | 6.6 % | 6.6 % | 22.1 % | 35 % | 1.5 s |
| `Dune2Mt32/Dune1421` | 6.6 % | 6.5 % | 23.7 % | 34 % | 1.2 s |
| `LandsOfLore/Lands21` | 5.2 % | 5.1 % | 20.9 % | 38 % | 2.0 s |
| `LandsOfLore/Lands32` | 4.8 % | 4.8 % | 10.0 % | 19 % | 0.3 s |
| `Kyrandia2/Saving Kyrandia` | 4.5 % | 4.5 % | 6.2 % | 30 % | 0.8 s |
| `FurElise` | 3.8 % | 3.8 % | 10.0 % | 28 % | 1.5 s |
| `Doom/038` | 3.8 % | 3.8 % | 22.4 % | 31 % | 4.7 s |
| `Dune2Mt32/Dune02` | 2.9 % | 2.9 % | 9.7 % | 24 % | 2.1 s |
| `Doom/001` | 2.5 % | 2.5 % | 7.8 % | 13 % | 0.7 s |
| `Kyrandia2/Ferry` | 2.0 % | 2.0 % | 3.1 % | 7 % | 0.06 s |

No gap in the 36 renderings; the margin never went under 209 of 218 ms.

| The application | No scene | `default` drawn by the processor |
|---|---|---|
| Processor, without music | 32 % of a core | 335 % of the 4 cores' 400 % |
| Underrun lines, 90 s of music | 0 | 0 |
| `Ferry` heard after the command | 1.1 s | 3.5 s |
| `Lands21` heard after the command | 3.2 s | 2.4 s |
| Exit | 0 | 0 |

The two sound files hold no silence over 5 ms inside a song: only before the first, at a change of song, and at the end.

## Observations
- The rendering is not the limit of a slow machine: the wait before a song is. The song's level is estimated over its whole
  length at the load, up to 4.7 s here; the times "heard" are read every second, the scene's loads run beside.
- The base suite on this machine: 3570 ran, 3566 passed, 4 skipped.
- `[Error]` lines: no audio input device (the wave writer) and, with `default`, characters without their legs: the data of this machine
  were older than the code (no `Skeletons` store).
- Not run: a real audio device, listening by ear, a SoundFont, the validation layer, the 427 other songs on this machine.

## References
`docs/subsystems/audio/16-music-streaming.md`; `2026-12-31-rtx-3070-ti-midi-song-driven-while-it-plays`.
