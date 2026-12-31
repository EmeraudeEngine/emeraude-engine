---
id: 2026-12-31-rtx-3070-ti-midi-song-driven-while-it-plays
title: A MIDI song driven while it plays, delay and position
date: 2026-12-31
kind: measurement
machines:
  - hardware: "Intel i9-14900K, 32 threads, 128 GB, GPU NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "not noted; the GPU does not take part in the sound"
build: Release
heads:                       # the parents: the lot measured was not committed yet, it adds this file
  projet-alpha: main@8c64dd82
  projet-alpha.data: main@78388986
  emeraude-engine: develop@cc55d477
  emeraude-base: develop@1fd32bbb
idle: false
supersedes: []
tags: [audio, midi, streaming, latency]
---
# A MIDI song driven while it plays, delay and position

## Goal
How long after a command a change is heard (`TrackMixer::playLive()`), whether the position follows a changing speed, and
whether the shorter margin holds on a busy machine.

## Setup
- The testbed, demo `default`, `--window-less`, validation layer inserted, generated instruments, `RushMaker/EnableAudio` false,
  OpenAL Soft's wave writer (`ALSOFT_DRIVERS=wave`): the mix goes to a file.
- Delay: a song of one organ note of 60 s, its family cut and brought back every 1.3 s without a fade. The size of the file when
  the command leaves, against the place where the level is halfway. In steps of 10 ms; the writer's own blocks and the command's
  way through the console are inside.
- Position: `Kyrandia2/Ferry` (12.87 s), `nowPlaying` read in a loop.
- Load: 1 min average 6 of 32 threads at the start. A second run on the same lot before its last corrections, `Doom/000`, a change
  of speed and of the drums every 2.5 s for 30 s, beside a gate and a build (load 15.9).

## Results
| Change | Delay |
|---|---|
| cut | 0.25, 0.26, 0.24 s |
| back | 0.22, 0.23, 0.23 s |

| Speed asked | Pace of the position |
|---|---|
| 100 % | 0.995 |
| 200 % | 2.003 |
| 50 % | 0.499 |
| 300 %, after a seek | 2.988 |
| 100 %, asked in a pause | 0.995 |

- The position goes back once, at the loop, from the length (12.87 s) to 0.07 s; it is never above the length, which stays 12.8682 s.
- 0 underrun line, 0 `VUID-`, exit 0 in both runs. One `[Error]`: no audio input device, expected with the wave writer.

## Observations
- At 300 % through a loop, the mean pace over 6 s is 1.91: the position waits at the end while the tail of the song rings.
- With the length following each round, as the first version did, it grew from 12.87 to 14.61 s in one round: a driven song
  keeps the length of the load.

## References
Audio doc 16 § A MIDI song the game drives. Runs `2026-12-31-multi-midi-length-and-position-in-a-loop` and the two
`…-midi-rendered-while-it-plays-validation`.
