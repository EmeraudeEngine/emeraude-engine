---
id: soundfont-file-bytes-kept-in-memory
title: SoundfontResource keeps the bytes of the file for nothing
status: open
priority: unranked
scope: Audio/SoundfontResource
opened: 2026-12-30
tags: [audio, memory]
---

# SoundfontResource keeps the bytes of the file for nothing

## Why

`SoundfontResource::m_fileData` holds the whole SF2 file for the life of the resource, beside the samples TinySoundFont
converted from it: 148 MB for a large General MIDI bank. `tsf_load_memory()` copies what it needs: on 2026-12-30 the bytes
were overwritten then freed after the load, and the song rendered identically.

## What remains

Make it a local of the load, and make `memoryOccupied()` count the samples TinySoundFont holds.
