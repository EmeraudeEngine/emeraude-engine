---
id: 2026-12-22-rtx-3070-ti-termination-signal-during-startup
title: A termination signal during the start-up — lost or a run cut short before, a complete stop at the end of the load after
date: 2026-12-22
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357."
build: Release
heads:
  projet-alpha: main@0b9dc9f1
  emeraude-engine: develop@0c451248 (before), + the uncommitted change this run proves (after)
  emeraude-base: develop@5eec24e
idle: false
supersedes: []
tags: [signals, shutdown, startup, cef, pause]
---

# A termination signal during the start-up

## Goal

What becomes of a SIGTERM, SIGHUP or SIGINT received between `CefInitialize()` and the main loop, before and after
`Core::run()` catches the three signals from its beginning (`PlatformSpecific::TerminationSignalCatcher`, `reinstall()`
just before the main loop)?

## Setup

- Two trees of projet-alpha with the same CEF (156.0.31), data and settings: **before** = the heads above; **after** = the
  same with the change.
- One process per run, on a private `Xvfb`: `./projet-alpha --load-demo <scene> --window-less --disable-settings-autosave
  --enable-log=<scratch>`, test ports, a new `--cef-cache-directory` per run, no validation layer.
- The signal leaves as soon as a line is printed: `VulkanInstanceService … service up` (the core level is starting) or
  `Core level execution started` (the loops run, the application loads its scene next). It goes to the application
  alone, or to the application and all its descendants ("tree").
- "Complete stop" = the four lines `The system requests the stop`, `Main process terminated successfully`,
  `CefShutdown() took`, `Log file closed properly`. "Cut short" = none of them.
- 3 to 6 instances side by side, other work on the machine: the durations are orders of magnitude; the exit codes and
  the lines are the result.

## Results

| Scene, moment | Signal (application alone) | Before | After |
|---|---|---|---|
| `default`, Vulkan instance up | SIGTERM | exit 0 in 4.14 s, cut short | exit 0 in 4.60 s, complete |
| | SIGHUP | still running 8 s later | exit 0 in 4.70 s, complete |
| | SIGINT | still running 8 s later | exit 0 in 4.72 s, complete |
| `default`, core level started | SIGTERM | exit 0 in 0.78 s and 0.35 s, cut short | exit 0 in 1.12 s, complete |
| | SIGHUP | still running 8 s later (twice) | exit 0 in 1.52 s, complete |
| | SIGINT | still running 8 s later | exit 0 in 1.43 s, complete |
| `city`, core level started | SIGTERM | exit 0 in 7.71 s, cut short | exit 0 in 10.10 s, complete |
| | SIGHUP | still running 40 s later | exit 0 in 7.01 s (sent 3 s later), complete |
| `default` without CEF | SIGHUP | exit −1 in 0.16 s (killed) | exit 0 in 0.45 s, the engine's stop, journal closed |

To the whole tree, after: `default`, three signals at two moments, 6 of 6 exit 0, complete, no helper left (1.39 to
1.49 s; 4.30 to 4.62 s). `city`, the signal 5 s into the load: SIGINT 4.48 s, SIGTERM 4.58 s, SIGHUP 4.60 s, the helpers
alive until 0.1 s before the end. One earlier `city` run took 17.61 s, 14 s of it on its first frame (cold pipeline
cache: item `cold-pipeline-cache-starves-the-console`).

How long the stop waits, after (SIGHUP at `Core level execution started`, all exit 0 and complete):

| Scene | Load ended after | Process ended after |
|---|---|---|
| `global-illumination` | 0.14 s | 0.50 s |
| `asset-loader` | 0.15 s | 0.76 s |
| `jungle-ruins` | 0.32 s | 1.32 s |
| `water-world` | 1.03 s | 5.14 s |
| `sponza` | 5.82 s | 6.57 s |
| `forest` | 5.82 s | 6.67 s |
| `world-lobby` | 3.94 s | 7.60 s |
| `citadel` | 7.69 s | 9.00 s |
| `terrain` | 20.36 s | 24.35 s |

The same signal twice, 0.1 s apart, during the start-up of `default`: before, the second one killed the process (SIGINT
exit −2, SIGHUP exit −1, 0.12 to 0.13 s); after, exit 0 in 2.76 to 2.80 s for the three signals. SIGQUIT keeps its default
action in both.

A start-up refused for the hardware (`--inject-unstable-device-list`, fault-injection build), after:

| When | Signal | Without CEF | With CEF |
|---|---|---|---|
| before the refusal | SIGHUP | exit 97 in 0.18 s, no dialog | exit 97 in 0.11 s, no dialog, `CefShutdown()` done |
| | SIGTERM, SIGINT | — | the same, 0.11 s each |
| while the dialog waits, to the application alone | SIGTERM | exit −15 in 0.01 s | running 8 s later; the dialog closed: exit 0, cut short |
| | SIGHUP, SIGINT | — | running 8 s later; the dialog closed: exit 97, complete |
| while the dialog waits, to the whole tree | SIGTERM | — | exit 0 in 0.03 s, cut short |
| | SIGHUP | — | exit 97 in 0.06 s, complete |

The log of the first case: `[Info][Core] The system requested the stop (SIGHUP) : the refused startup is only logged.`

Other builds, after: Debug, SIGHUP, exit 0 in 1.52 s, complete. Clang ASan without CEF (with it, projet-alpha dies in
`CefInitialize()`, known): SIGHUP, SIGTERM and the refused start-up stop the same way, 0 ASan error, the only leaks in
libdbus and the NVIDIA driver (56 bytes). The start-up fault sweep: 34 services, 20 refusals (exit 1), 14 degradations
(exit 0), the longest 2.12 s, 0 validation message, 0 ASan error, 0 leak (X11 libraries preloaded:
`docs/subsystems/source-tree/08-startup-fault-injection.md`).

The catcher alone (its source file compiled in a test program, GCC and clang): 52 checks, 0 failed. The first handler is
restored after several `reinstall()`, a library's handler is replaced then restored, a pending signal is kept, 20000
`reinstall()` under a hail of SIGHUP never meet the default action.

## Observations

- **A dialog that waits blocks the stop with CEF**: Chromium's handlers, back in place, need the main thread, which the
  dialog holds. Unchanged by this fix. The end of a session also reaches the dialog's own process, and the run ends.
- **Exit 0 did not prove a clean stop**: a SIGTERM taken by Chromium's handler also ends in 0, without any shutdown. Read
  the lines, not the code.
- A long load meets another Chromium rule: a helper ends itself when the browser's main thread has not answered it for
  15 s. With `--ipc-connection-timeout=5` on `city`: the storage and network helpers gone after 3.0 s, storage
  relaunched after 7.6 s, `Network service crashed or was terminated, restarting service.`, exit 0 all the same.
- **Found on the way: a paused engine takes no stop** (item `paused-engine-ignores-the-system-stop`). The engine paused
  with the Pause key 2 s after the load, the change in place; "running" = still there 8 s later, without
  `The system requests the stop` nor `Engine is about to stop`:

  | Request | Window-less | Windowed (X11) |
  |---|---|---|
  | SIGTERM | running | running |
  | SIGHUP | running | running |
  | SIGTERM, without CEF | running | running |
  | `Core.shutdown()` over the remote console | running | running |
  | the window's close button | — | exit 0 in 0.37 s |

- Not measured: macOS (its figures of before: SIGHUP and SIGINT lost, SIGTERM an abrupt exit 0, 3 of 3), Windows (no such
  signal; `reinstall()` is empty there).

## References

- `docs/caution-points.md` § *The system's stop*; `docs/subsystems/source-tree/09-shutdown-sequence.md`.
- `docs/rundb/2026-12-22-multi-termination-signal-sender.md` (the helpers' side).
