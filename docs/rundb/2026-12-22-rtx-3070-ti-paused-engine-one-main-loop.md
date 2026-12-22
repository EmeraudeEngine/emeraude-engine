---
id: 2026-12-22-rtx-3070-ti-paused-engine-one-main-loop
title: A paused engine served by the main loop — stop in 0.3 to 0.7 s, commands in milliseconds, where nothing answered
date: 2026-12-22
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@9a1951fb + the working tree of the same lot
  emeraude-engine: develop@e9165cf7 (before), the same + the pause in the main loop, uncommitted (after)
  emeraude-base: develop@5eec24e
idle: false
supersedes: []
tags: [pause, core, shutdown, signals, console, cef]
---

# A paused engine served by the main loop

## Goal

`Core::run()` had a second loop for the pause, which waited for a window event without any limit and served neither a
signal, nor a stop's deadline, nor the console. The pause is now a state of the one main loop (owner decision). Does a
paused engine stop and answer, and does the pause itself still hold?

## Setup

- "Before" and "after": two trees of the same day, the engine's change apart. projet-alpha, `default` unless said, one
  instance per run on a private X server, window-less unless said, a new CEF cache, no sound device, other ports.
- Paused with the Pause key through the console (`Core.InputManagerService.keyPress(284, 0)`). The signal goes to the
  application alone. "Complete" = `The system requests the stop` (a signal), `Engine is about to stop`, `CefShutdown()`,
  `Log file closed properly`, no helper left.
- The machine was busy with analyses (load 15 to 25 on 32 threads), except for the CPU table.

## Results

**A request to a paused engine**, from the request to the end of the process:

| Request | Before | After |
|---|---|---|
| SIGTERM | running 8 s later | exit 0 in 0.66 s, complete |
| SIGHUP | running 8 s later | exit 0 in 0.61 s, complete |
| SIGINT | running 8 s later | exit 0 in 0.66 s, complete |
| `Core.shutdown()`, remote console | no answer (once, an answer after 1.72 s), running 8 s later | answered in 0.01 s, exit 0 in 0.43 s, complete |
| SIGTERM, with a window | running 8 s later | exit 0 in 0.31 s, complete |
| the window's close button | exit 0 in 0.37 s | exit 0 in 0.37 s, complete |
| without CEF | running 8 s later (SIGTERM) | exit 0 in 0.31 s (SIGHUP), 0.49 s (`Core.shutdown()`), complete |
| a console command | no answer in 8 s | 3 to 5 ms (as running) |
| the lost device, injected 6 s after the start | — | exit 98 by itself, journal closed |
| the lost display, injected | — | exit 96 by itself, journal closed |

An application that refuses the stop for good (a private test copy, Debug), SIGTERM: `The application did not acknowledge
the system stop within 3000 ms : the stop proceeds.`, exit 0 in 3.88 s paused, 3.92 s running.

**CPU**, one core = 100 %, `default` without a window, CEF on, the machine idle (load 1 to 2), three windows of 6 s each:

| | Whole process | Main thread |
|---|---|---|
| before, running | 115.2 % | 3.3 % |
| after, running | 115.5 % | 3.3 % |
| before, paused | 1.3, 1.3, 1.7 % | 0.0 % |
| after, paused | 3.5, 2.8, 2.5 % | 1.7, 0.7, 0.3 % |

**The MCP server, paused** (`tools/mcp-conformance.py`, every tool called): 2205 checks passed, 1 failed, the
screenshot (below); running: 2209, 0 failed.

**The pause still holds**: `lighten-marbles`, a timer that drops marbles, counted through the console:

| | Marbles |
|---|---|
| paused 4 s | 38 → 38, then 43 and 60 after the resume |
| the demo loaded DURING a pause, before the change | 73 marbles 0.3 s after the resume, 113 two seconds later |
| the same, after | 3 to 5, then about 8 per second, as without a pause |

The timers of a scene that became active during the pause used to run on, and their actions piled up until the resume.

**With a window**: resized during the pause, the window and its framebuffer change at once (1100 × 700), the swap chain
follows at the resume. `screenshot()` is refused after 5.001 s (`No frame was presented within 5000 ms`), the next command
takes 5 ms, and it works after the resume (0.077 s).

**Audio**, after: the music goes on during the pause (position 1.92 s, then 5.33 s and 7.34 s). Before, no command could
read it; the engine's code suspends nothing in either.

**Other builds, after**: Debug, SIGTERM 0.56 s, `Core.shutdown()` 0.51 s, a demo loaded during the pause then SIGTERM
0.67 s. Validation layer loaded, paused and resumed three times: 0 `VUID-`. Clang ASan, without CEF (with it the testbed
dies in `CefInitialize()`, known): 0 error; the four leaks (2.3 KB, libdbus and the NVIDIA driver) are the same without a
pause.

**The focus lifts the pause**, before and after alike (window manager, X11):

| Step | State |
|---|---|
| paused, another window activated | paused |
| the application's window activated again | running |
| paused, minimised then restored | running |

**The same signal twice**, paused or not:

| Signals | Exit | Shutdown |
|---|---|---|
| SIGTERM ×2, 0.1 s apart, CEF, before (running) and after (paused, running) | 0 | cut short: no `CefShutdown()`, journal not closed |
| SIGTERM ×2, 0.1 s apart, without CEF | −15 | cut short |
| SIGTERM ×2, 1 ms apart, CEF, paused | 0 | complete |
| SIGHUP ×2 or SIGINT ×2, 0.1 s apart, CEF | 0 | complete |

## Observations

- Before, a command could still be served by chance: the browser asking for a cycle of the main loop woke the pause's loop
  once (the 1.72 s above). The stop it asked was not carried out: that loop only ended with the pause.
- The second SIGTERM meets the previous handlers, back once the main loop has ended: Chromium's with CEF, the default action
  without. Not a regression.
- The only `[Error]` lines are those of any run on this machine: no audio input device, the Intel GPU without presentation.
- Not measured: macOS, and Windows, where the end of a session during a pause was never measured either.

## References

- `docs/subsystems/source-tree/02-main-components.md` § *The pause is a state of the main loop*,
  `docs/caution-points.md` § *The system's stop*, item `a-window-focus-gain-lifts-the-user-pause`,
  `2026-12-22-rtx-3070-ti-termination-signal-during-startup.md` (where the defect was found).
