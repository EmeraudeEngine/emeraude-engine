---
id: 2026-12-19-multi-audio-capture-opened-at-first-recording
title: The audio capture device opened at the first recording, never at start-up (macOS and Linux)
date: 2026-12-19
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4), a USB microphone"
    os: "macOS 27.2.1"
    driver: "MoltenVK (version not reported by the run)"
  - hardware: "Intel i9-14900K 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "'GA102 [GeForce RTX 3070 Ti]' (vendor 0x10de, device 0x2207, driver nvidia 620.70.10)"
build: Release
heads:
  emeraude-engine: "develop@8a1510251 + the lot (macOS); develop@01582642 + the lot (Linux)"
  emeraude-base: "develop@693a70d (Linux)"
  projet-alpha: "main@ef2fd8b4 (Linux)"
idle: true
supersedes: []
tags: [audio, capture, macos, linux, privacy, start-up]
---

# The audio capture device opened at the first recording, never at start-up (macOS and Linux)

## Goal

Prove the contract the owner chose on 2026-12-19 for item `audio-capture-open-blocks-start-up`: `Audio::ExternalInput`
lists the capture devices at initialization and opens the selected one at the first recording (`openDevice()`, called by
both `start()` overloads); on macOS the microphone access (TCC) is read first and never waited for.

## Setup

- Window-less test instances, validation layer loaded (`--set-vk-layers=VK_LAYER_KHRONOS_validation`, proven by
  `VK_LOADER_DEBUG=layer`), `--disable-settings-autosave`, a journal and a settings COPY of the user's in a scratch
  directory: `Core/Audio/Capture/Enable` true (the user's value), `Core/Audio/MasterVolume` and `MusicVolume` 0.
- macOS: the real CoreAudio driver (no wave writer), demo `collision-debug`; then the on-demand path with the user's OK
  (Ctrl+O, projet-alpha's recording key, through `Core.InputManagerService.keyPress(79, 2)`, twice); then a fault
  injection: the `requestMicrophoneAccess()` switch fed `MicrophoneAccess::Requested`, then `::Denied` (one temporary
  edit each, restored and compared with `cmp`, rebuilt).
- Linux: the real OpenAL Soft driver (PulseAudio / PipeWire), demo `collision-debug`, shut down by `Core.shutdown()`
  about 3 s after the scene loaded. The recording itself was NOT exercised on Linux: it opens the user's microphone,
  which needs the user's OK, and nobody was at the machine.

## Results

### macOS (Apple M6)

| Run | What the journal says | Timing | Exit |
|---|---|---|---|
| Start-up, no recording | `The input audio device 'Unknown USB Audio Device' will be opened at the first recording.`, `AudioExternalInputService service up !`; no `opened !` line, no `closed !` at the exit; 0 `[Error]` | `collision-debug` loaded about 1 s after the launch | 0 |
| Ctrl+O (access already granted to the bundle) | `The input audio device 'Unknown USB Audio Device' opened !` | the next console command answered 0.21 s later | — |
| Second Ctrl+O | `captures/test.wave`: RIFF/WAVE, PCM mono 48000 Hz 16-bit, 211972 data bytes (2.2 s); `closed !` at the exit | — | 0 |
| Injected `Requested` | `Microphone access requested: grant it, then start the recording again.`; not opened | the next command answered in 0.08 s | 0 |
| Injected `Denied` | `Microphone access is denied (System Settings > Privacy & Security > Microphone) !`; not opened | 0.07 s | 0 |

- `log show` of the TCC subsystem since the start-up run's launch: 0 microphone line for the process.
- 0 `VUID-` in every run. `test.wave` was proven the run's own (absent before, written during the run) and deleted;
  the captures folder is back to its listing.
- Builds (macOS): Release and Debug EXIT 0, 0 error, 0 warning. `gate.py commit` on the Mac: every step OK
  (`MicrophoneAccess.mac.mm` itself is not analysed by include-what-you-use there).

### Linux (RTX 3070 Ti)

- Journal: `The input audio device 'CA0132 Sound Core3D [...] Stéréo analogique' will be opened at the first recording.`,
  then `AudioExternalInputService service up !`; `The scene 'collision-debug' successfully loaded !`.
- 0 lines `input audio device … opened !` / `selected !` / `closed !` (the engine before the lot traced `selected !` at
  every start-up: the device was open).
- 0 `VUID-` (journal, stdout, stderr); 0 `[Error]` in the journal; `Insert instance layer "VK_LAYER_KHRONOS_validation"`
  present; exit 0. Captures folder: 328 files before and after.
- `gate.py commit` (Linux): builds GCC Release and clang 0 error / 0 warning, clang-tidy 0 on the changed lines
  (2 TUs), cppcheck 0 (2 TUs), include-what-you-use 1 file → 0 (`<algorithm>` and `<string_view>` kept with their
  pragma: the two standard libraries disagree, see the ledger row).

## Observations

- The real asynchronous request (an access never asked) was not exercised: the Mac's bundle was already granted, and
  resetting the user's TCC grant was not the session's to do. A first launch on a fresh Mac shows it.
- Windows compiles the `IS_MACOS` branch out; the lazy opening itself is not yet compiled or run there.
- The device name is written back to the settings only when the device was opened (at `onTerminate()`): a run that
  never records leaves the settings' name as it was read.

## References

- Engine `docs/subsystems/audio/12-externalinput.md` § Opening: at the first recording, never at start-up.
- Item `audio-capture-open-blocks-start-up` (closed by this lot).
