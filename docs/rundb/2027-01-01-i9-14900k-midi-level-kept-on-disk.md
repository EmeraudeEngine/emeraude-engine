---
id: 2027-01-01-i9-14900k-midi-level-kept-on-disk
title: The wait before a MIDI song, its level kept on disk
date: 2027-01-01
kind: ab
machines:
  - hardware: "Intel i9-14900K, 32 threads, 128 GB, GPU NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "NVIDIA 620.70.10"
build: Release
heads:                       # the parents: the lot measured was not committed yet, it adds this file
  projet-alpha: main@81bb6fc2
  projet-alpha.data: main@7838898
  emeraude-engine: develop@d95a5fb8
  emeraude-base: develop@913009a7
idle: true                   # load 1.0 to 1.4 of 32 threads
supersedes: []
tags: [audio, midi, loading, cache]
---
# The wait before a MIDI song, its level kept on disk

## Goal
What `MIDILevelCache` removes from the wait between `play()` and the first sound, and what it does of an entry it must refuse.

## Setup
- The testbed without a scene, `--window-less`, `--disable-cef`, the validation layer asked for, cross-fade off, OpenAL Soft's wave writer, a
  cache directory of its own. Songs played one after the other.
- The time: from the sending of `play()` to the first `nowPlaying()` that names the song with a position above 0, asked every
  20 ms. The track mixer's own start is inside.
- Empty: `midi-levels` removed before the launch. Kept: the next launch, on the same directory. Three pairs.

## Results
| Song | Length | Empty | Kept |
|---|---|---|---|
| `Doom/038` | 284.0 s | 2.90, 2.88, 2.90 s | 0.05, 0.04, 0.05 s |
| `Tyrian/Zanacs` | 60.8 s | 1.08, 1.08, 1.07 s | 0.04, 0.04, 0.04 s |
| `Doom/001` | 97.8 s | 0.34, 0.36, 0.36 s | 0.07, 0.06, 0.09 s |
| `Kyrandia2/Ferry` | 12.9 s | 0.07, 0.06, 0.06 s | 0.01, 0.04, 0.04 s |

The same song asked again in the launch that estimated it: 0.06 s (`Doom/038`).

| Case provoked | What was seen |
|---|---|
| kept entries read again | not rewritten (same bytes, same modification time) |
| an entry cut to 17 bytes; a gain that is not a number; the bytes of another song | estimated again, written again with the same bytes as before |
| a stamp of another version, a foreign file beside it | the directory emptied, the stamp written, the song estimated |
| a file in the place of the directory | one warning at the start, the songs play, `Doom/038` 2.89 s |
| `FluidR3` instead of the generated instruments | entries of their own (62.6 s for `Tyrian/Zanacs`, 60.8 s generated): 0.43 s, then 0.02 s; the former entries unused |

14 launches, exit 0 each (the three pairs above, then eight for the cases), 0 `VUID-`, 0 underrun line.

## Observations
- The first song of a launch with a SoundFont waits for the SoundFont itself: 0.25 s with its level kept.
- A first series ran beside two builds (load 40 to 50): 16 s before `Doom/038`, then 0.06 s. Its times are not kept; a
  busy machine is where the wait was the longest.
- NOT run: macOS, Windows, the Raspberry Pi (4.7 s for `Doom/038` there, run
  `2026-12-31-rpi5-midi-rendered-and-driven-while-it-plays`), a real audio device.

## References
- Audio doc 16 § The level of a MIDI song is kept on disk.
