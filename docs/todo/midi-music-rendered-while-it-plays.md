---
id: midi-music-rendered-while-it-plays
title: MIDI music: render it while it plays
status: open
priority: unranked
scope: Audio/MusicResource
opened: 2026-12-30
tags: [audio, midi, memory]
---

# MIDI music: render it while it plays

## Why

A MIDI song is rendered whole before it plays, then kept in memory: about 11 MB per minute in 48 kHz stereo 16 bits. The
rendering runs at x150 to x425 real time with a SoundFont (2026-12-30, loaded machine): it could follow the playback, as
`16-music-streaming.md` does for the compressed formats, and a song would then start at once and could change live.

## What remains

A renderer that keeps its state between two calls (emeraude-base `FileFormatMIDI` renders in one go), fed to the music
stream. To settle with the owner: the normalization, which needs the peak of the whole song today.

## References

`docs/subsystems/audio/16-music-streaming.md`.
