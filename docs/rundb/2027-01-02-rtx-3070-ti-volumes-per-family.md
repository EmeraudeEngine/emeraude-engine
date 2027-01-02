---
id: 2027-01-02-rtx-3070-ti-volumes-per-family
title: "The volumes of the effects and of the ambience, heard on recorded tones, before and after"
date: 2027-01-02
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA RTX 3070 Ti 8 GB + Intel UHD 770"
    os: "Debian 13, Linux 7.2.9"
    driver: "nvidia 620.70.10; sound: OpenAL Soft, its wave writer"
build: Release (one round under AddressSanitizer)
heads:
  projet-alpha: main@7e1c5fd3
  emeraude-engine: develop@8262cc43 + the change of this run (after); a build of 2026-12-31 and develop@29ce5c8e (before)
  emeraude-base: develop@67cebea5
  projet-alpha.data: main@78388986
idle: false (levels read in a file, nothing is read from a clock)
supersedes: []
tags: [audio, settings, console]
---

# The volumes of the effects and of the ambience, heard on recorded tones, before and after

## Goal

Does `Core/Audio/SFXVolume` change what is heard, does each volume change its own sounds alone, and is the level at the defaults the one of before?

## Setup

- The demo `default` of the downstream testbed, window-less, validation layer inserted, the mix written in a file by OpenAL Soft (`drivers = wave`), `Core/RushMaker/EnableAudio` false (a mix without holes), `MusicVolume` 1, `MasterVolume` 0.75.
- Three pure tones at once, a scratch `--add-data-directory`: 500 Hz as a world sound (`playSoundAt`, at the listener), 1250 Hz as the loop of the scene's ambience, 3000 Hz as a music. The amplitude of each one is read by projection on its frequency (Hann window, 0.9 s).
- One volume changed at a time by `Core.AudioManagerService.setVolume()`, on the playing sounds.

## Results

Amplitudes. Before the change (the build of 2026-12-31):

| `SFXVolume` in the settings | Effects | Ambience | Music |
|---|---|---|---|
| absent | 0.1060 | 0.1263 | 0.2121 |
| 0.5 | 0.1060 | 0.1263 | 0.2121 |

The defect again right before the change (29ce5c8e), a recorded explosion played five times: peak of the mix 0.5566 with `SFXVolume` 0, 0.5568 with 1. After the change, at the defaults: 0.5568.

After:

| Volumes | Effects | Ambience | Music |
|---|---|---|---|
| all at their defaults | 0.1060 | 0.1263 | 0.2121 |
| launched with `SFXVolume` 0.5 and `AmbienceVolume` 0.25 | 0.0530 | 0.0316 | 0.2121 |
| effects 0.5 | 0.0530 | 0.1263 | 0.2121 |
| effects 0 | 0.0000 | 0.1263 | 0.2121 |
| ambience 0.25 | 0.1060 | 0.0316 | 0.2121 |
| ambience 0 | 0.1060 | 0.0000 | 0.2121 |
| music 0.5 | 0.1060 | 0.1263 | 0.1060 |
| master 0.5 (from 0.75) | 0.0707 | 0.0842 | 0.1414 |
| master 1, ambience 0.5, the loop's own gain 0.5 | 0.1414 | 0.0421 | 0.2827 |
| the same, the loop's own gain back to 1 | 0.1414 | 0.0842 | 0.2827 |

Each one put back to 1 gives its first value again.

- A `SoundEmitter` (demo `basic-scenery`, a temporary command changing its family, removed since; the engine at 29ce5c8e + the same change): gain 1000, so held at its maximum, 0.1263; effects 0.5, 0.0632; ambience 0.25, unchanged; moved to the ambience, 0.0316; effects 0, unchanged; moved back to the effects, 0.0000; effects 1, 0.1263; gain 0.5, 0.0632; with effects 0.5, 0.0316; stopped and played again, 0.0316.
- The sound of being under water (demo `water-world`, listener 12 m under the sea, the ambience stopped), RMS over one whole period of its loop (6.77 s): ambience 1, 0.02299; 0.5, 0.01149; effects 0, unchanged; ambience 0, 0.00000.
- Refused, the volumes unchanged: a level of 1.5, of -0.1, `nan`, a missing level, an unknown volume.
- Two threads of volumes and sounds against a third one which starts, stops and changes the ambience: 57 455 calls in 20 s under AddressSanitizer, 0 report.
- `console-conformance.py` 7016 / 0, `mcp-conformance.py` 2606 / 0. 0 `VUID-`. One `[Error]` per recorded launch: the wave writer hides the input devices.

## Observations

- With `EnableAudio` true the mix has holes (test protocol, known): the absolute levels mean nothing there, the ratio of a tone to another one holds (effects 0.5: 0.497 of its first ratio to the music).
- `citadel` leaves the console without an answer for 12 s after its load with a warm cache (36 s under AddressSanitizer), the old program as the new one: item `cold-pipeline-cache-starves-the-console`, no relation with the sound.
- Not proven by a run: `Source::setMuteState()`, which nothing calls. macOS and Windows: not run.

## References

- `docs/subsystems/audio/17-the-volumes.md`.
