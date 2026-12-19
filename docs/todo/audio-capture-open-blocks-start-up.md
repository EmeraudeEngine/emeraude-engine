---
id: audio-capture-open-blocks-start-up
title: Opening the audio capture device at start-up blocked the start for 404 s on macOS — and every launch opens the microphone
status: open
priority: high
scope: Audio/ExternalInput
opened: 2026-12-01
tags: [audio, macos, start-up, privacy, defect]
needs: [macos]
---

# Opening the audio capture device at start-up blocked the start for 404 s on macOS — and every launch opens the microphone

## Why

Reported by the macOS peer on 2026-12-01 (Apple M6, macOS 27.2.1, engine `2a5fa47c`, Release, a window-less test
instance of `sponza`): the scene loaded after 408 s, and 404.6 s of it were spent inside
`Audio::ExternalInput::onInitialize()`. The capture devices are listed (`Default: Unknown USB Audio Device`), then
nothing is traced until `The input audio device 'Unknown USB Audio Device' selected !` 404.6 s later. Between those
two lines the function only writes the device list into the settings and calls `alcCaptureOpenDevice()`: the wait is
in that call (OpenAL Soft → CoreAudio). **Cause (owner, 2026-12-01): macOS's microphone permission dialog** — the
owner saw it and granted the access; `alcCaptureOpenDevice()` waited for the answer, and the whole start-up with it
(the TCC log the peer read showed no request for the process: it is not a reliable witness).

Two problems in one:

- **A start-up that can block for minutes** on a device the scene does not use: the capture is opened at
  initialization, whatever the application needs.
- **Every launch opens the user's microphone**, test instances included (on Linux, a test instance whose audio goes
  to OpenAL Soft's wave writer reports "no audio input device"; on macOS it opened the user's USB microphone).

## What remains

1. (Cause established, see Why.) The access now granted, the next launches on that machine should not wait: check it
   once (the time between the two trace lines).
2. The owner decides the contract — options: open the capture device only when something needs it (a recording with
   voice-over, a microphone component); open it off the start-up path (asynchronously, with a timeout traced);
   a setting that disables the capture (and test instances that pass it).
3. Whatever the choice, a test instance must not open the owner's microphone.

## ⚠️ Traps

- 404 s was the time a human took to answer the dialog, not a cost of the device: any first launch on a new macOS
  machine (or after the permission is reset) blocks the same way, for as long as nobody answers.
- The RushMaker voice-over needs the capture: a lazy opening must still be ready when a recording starts (ask the
  owner what latency is acceptable there).

## References

- `src/Audio/ExternalInput.cpp` — `ExternalInput::onInitialize()`, `alcCaptureOpenDevice()`.
- The peer's report (macOS-PA, 2026-12-01, round 1 of the memory families verification).
