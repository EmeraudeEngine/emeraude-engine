---
id: midi-renders-serialized-by-one-lock
title: MIDI renders with a SoundFont wait for one another
status: open
priority: unranked
scope: Audio/MusicResource
opened: 2026-12-30
tags: [audio, midi, loading]
---

# MIDI renders with a SoundFont wait for one another

## Why

`MusicResource.cpp` holds one global mutex (`s_tsfMutex`) over the whole rendering of a song: loading several MIDI songs
renders them one after the other. Since 2026-12-30 each rendering works on its own `tsf_copy()`: only that copy and its
`tsf_close()` touch what the instances share (a reference count without a lock).

## What remains

Narrow the lock to the copy and the close. The copy is made inside emeraude-base's `FileFormatMIDI`: either it takes the
lock through `ReadOptions`, or the caller hands it a copy. Prove it with ThreadSanitizer, two songs rendered at once.
