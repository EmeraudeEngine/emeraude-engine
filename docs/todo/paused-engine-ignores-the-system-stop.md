---
id: paused-engine-ignores-the-system-stop
title: A paused engine ignores SIGTERM / SIGHUP and a shutdown sent over the remote console
status: open
priority: high
scope: src/Core.cpp, Core::run()
opened: 2026-12-22
tags: [core, shutdown, signals, pause]
needs: [linux]
---

# A paused engine ignores SIGTERM / SIGHUP and a shutdown sent over the remote console

## Why

Measured on Linux on 2026-12-22 (Release, engine paused with the Pause key, then asked to stop):

| Request | Result |
|---|---|
| SIGTERM or SIGHUP, window-less or windowed (X11), CEF on | still running 8 s later, no "The system requests the stop" |
| SIGTERM, CEF off | the same |
| `Core.shutdown()` over the remote console | still running 8 s later, no "Engine is about to stop" |
| the window's close button | exit 0 in 0.37 s (its notification calls `Core::stop()`) |

A session that ends while the engine is paused therefore ends in a SIGKILL, without any shutdown. The main loop takes
the pending signal and checks the stop deadline (`checkSystemStopDeadline()`) once per cycle, but the inner loop
(`while ( m_paused )`: `executeMainLoopCycle()` then `waitSystemEvents()`) does neither.

## What remains

- The owner decides the fix. Proposed: serve the pending signal and the deadline in the paused loop too, with a bounded
  wait (to check: a signal alone may not wake GLFW's wait).
- Find why the console's command is not executed during a pause.
- Prove the table above again, then the same on macOS; Windows' end of session during a pause was never measured.

## References

- `docs/caution-points.md` § *The system's stop*; the measurements:
  `docs/rundb/2026-12-22-rtx-3070-ti-termination-signal-during-startup.md` § Observations.
