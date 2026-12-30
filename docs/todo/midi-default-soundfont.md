---
id: midi-default-soundfont
title: MIDI music: a default SoundFont
status: open
priority: unranked
scope: Audio/MusicResource
opened: 2026-12-30
tags: [audio, midi]
---

# MIDI music: a default SoundFont

## Why

`DefaultAudioMusicSoundfont` is empty: unless a user sets a bank, a MIDI song plays through the additive synthesizer, far
below any General MIDI bank. The renderer was corrected on 2026-12-30 (emeraude-base
`docs/subsystems/wavefactory/04-technical-details.md`), so the bank is now what decides the quality.

## What remains

Owner decisions: which bank (license, size: the ones at hand go from a few MB to 148 MB), shipped by the engine or by the
application, and what happens when it is missing (today: a message, then the additive synthesizer).

## References

`docs/subsystems/audio/10-soundfontresource.md`, `13-musicresource-midi-soundfont-integration.md`.
