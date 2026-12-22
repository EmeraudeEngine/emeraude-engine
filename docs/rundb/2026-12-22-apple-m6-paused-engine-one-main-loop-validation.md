---
id: 2026-12-22-apple-m6-paused-engine-one-main-loop-validation
title: A paused engine served by the main loop, on macOS — every stop in 0.15 to 0.17 s, a pause at 6 to 8 % of a core
date: 2026-12-22
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.2.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b02020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@cb890fab
  emeraude-engine: develop@e5114bb4
  emeraude-base: develop@02a9700
idle: false
supersedes: []
tags: [pause, core, shutdown, signals, console, cef, peer]
---

# A paused engine served by the main loop, on macOS

## Goal

Does the pause as a state of the one main loop, proven on Linux (`2026-12-22-rtx-3070-ti-paused-engine-one-main-loop.md`),
hold on macOS? Run by the macOS peer session, recorded from its report.

## Setup

- Release and Debug arm64 trees at the heads above: 0 error, 0 warning.
- `default`, `--window-less` unless said, a new CEF cache per launch, the audio written to a file, test ports. A duration
  goes from the request to the end of the process. The screen was locked during the whole run.

## Results

**Stops**, Release:

| Request | State | Exit | Duration | `CefShutdown() took` |
|---|---|---|---|---|
| `Core.shutdown()` | paused | 0 | 0.153 s | 21.893 ms |
| `Core.shutdown()` | paused | 0 | 0.158 s | 20.1187 ms |
| SIGTERM | paused | 0 | 0.171 s | 25.9428 ms |
| SIGHUP | paused | 0 | 0.158 s | 22.3813 ms |
| SIGINT | paused | 0 | 0.168 s | 18.8635 ms |
| `Core.shutdown()`, after 3 pauses, validation layer | running | 0 | 0.147 s | 22.6401 ms |
| `Core.shutdown()` | running | 0 | 0.163 s | 23.5747 ms |
| `Core.shutdown()`, with a window | running | 0 | 0.179 s | 21.5439 ms |

- Each one prints `Engine is about to stop`, `CefShutdown() took`, `Log file closed properly`, and leaves no process; a
  signal, `The system requests the stop (SIGTERM) : the application has 3000 ms to acknowledge it.`
- Debug: paused 0.655 and 0.658 s, running 0.480 and 0.479 s, exit 0. ⚠️ A fifth launch, the first of a freshly linked
  binary, was killed 20 s after its stop: last line `Waiting for the pipeline cache restore to finish (the driver cannot
  be interrupted)...`. The main loop had ended; not proven that it would have ended by itself.

**A console command** (`getStatus()`, 12 calls per launch): running 0.9 to 12.4 ms (medians 5.0 to 8.3), paused 0.7 to
12.3 ms (medians 5.4 to 8.7).

**CPU**, one core = 100 %, 6 s windows, load 2.4 to 2.6, the application's process alone:

| | Whole process | Main thread |
|---|---|---|
| running | 97.4 % | 2.71 % |
| paused | 5.8, 8.3, 6.0 % | 1.83, 3.57, 2.26 % |
| resumed | 97.1 % | 2.54 % |

**Validation layer**, inserted, three pauses and resumes: 0 `VUID-`.

**With a window**: minimised (`Core.WindowService.iconify()`), still paused; restored (`getBackOnDesktop()`), the pause is
LIFTED, as on Linux at these heads. Another application in front then back: not tested, the application cannot come to the
front under the lock.

**The analysis of the lot**: clang-tidy 2 TUs, 0 on the changed lines; cppcheck 2 TUs, 0; include-what-you-use 0, without
any request of macOS's own.

## Observations

- The only `[Error]`: `There is no audio input device on the system!`.
- Not tested: the focus coming back between applications, a lost device, the MCP server and the dialogs in a pause, the
  window's close button in a pause.

## References

- `docs/subsystems/source-tree/02-main-components.md` § *The pause is a state of the main loop*.
