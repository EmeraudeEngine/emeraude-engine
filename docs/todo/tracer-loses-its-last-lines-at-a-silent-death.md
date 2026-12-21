---
id: tracer-loses-its-last-lines-at-a-silent-death
title: The asynchronous journal loses its last lines when the process dies
status: open
priority: high
scope: src/Tracer.cpp, src/TracerLogger.hpp
opened: 2026-12-20
tags: [tracer, journal, crash, diagnostics]
---

# The asynchronous journal loses its last lines when the process dies

## Why

`TracerLogger` writes the journal from its own thread: a trace is queued, and the worker writes and flushes it later
(the synchronous file is only the fallback when the worker cannot run). When the process dies without a clean stop
(an `exit()` from a library, a signal, a kill), the entries still queued are lost. The last lines of a journal are
exactly the ones a crash report needs.

The silent-death reports read this way on all three OS (items `crash-silent-death-at-sessionopened-on-windows-476d7f`,
`-linux-c91e92`; the macOS one, `8e38ac`, moved to the downstream application's repository on 2026-12-21, its owner). The ORDER of the lines that reached the file still holds; what came after them is
unknown. Raised by the macOS peer during the audit of `8e38ac` (2026-12-20). Owner decision 2026-12-20: an engine item,
high (a diagnostics defect).

Unreal Engine 5 flushes its log from its crash handler (`GLog->Flush()` / `FOutputDeviceRedirector::Panic()`). The
engine is below that today.

## What remains

- Decide the mechanism with the owner. The candidates combine:
  - drain the queue at `atexit` / `std::at_quick_exit`, and on the termination signals: the engine catches SIGTERM /
    SIGHUP / SIGINT only during `run()` (`PlatformSpecific::TerminationSignalCatcher`, `Core::m_terminationSignals`), so
    a death before `run()` (the silent deaths above die between the `Core` constructor and `run()`) is not covered;
  - write the milestone lines (`*** Core level created ***`, the entry into `run()`, `CoreStarted`) synchronously;
  - from a fatal signal handler, only async-signal-safe calls (`write()` on an already-open descriptor): a pre-formatted
    buffer, never the queue's mutex.
  A SIGKILL (or a jetsam kill on macOS) leaves nothing to drain in any design: only the synchronous milestones help
  there.
- Prove it: a fault-injection run that calls `exit()` / raises a signal right after a burst of traces, and the journal
  holds every line queued before the death (Linux, Windows, macOS).
- The cost: a synchronous milestone is a handful of lines per run; draining at exit must not lengthen a clean shutdown.

## References

- `docs/caution-points.md` (journal and tracer entries); item `tracer-truncates-a-journal-another-process-writes`.
- The silent-death items above.
