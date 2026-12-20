---
id: tracer-truncates-a-journal-another-process-writes
title: The tracer truncates a journal that another process is still writing when it cannot rotate it
status: in-progress
priority: high
scope: Tracer
opened: 2026-10-22
tags: [tracer, logging, crash-report, windows, defect]
---

# The tracer truncates a journal that another process is still writing when it cannot rotate it

## Why

`Tracer::enableLogger()` (`src/Tracer.cpp`; the rename is now `Tracer::rotateLogFile()`, which it calls per journal
slot) renames the existing journal to `<name>.previous.<ext>` before
opening a new one. When the rename fails it only warns ("Unable to keep the previous log file as '…' (…), it will be
overwritten.") and `TracerLogger` opens the same path, truncating it. On Windows the rename fails precisely when
another process of the same application is still writing that journal (a sharing violation): the second process
destroys the head of the running instance's journal, whose later lines are then appended after the second process's
own.

Measured 2026-10-22 on Windows (a downstream application, two instances that did not share a single-instance lock —
an elevated instance and a normal one, or two versions): `journal-main.log` of the running instance went from 54 KB
to 27 KB, its head lost. The downstream crash reports carry these journals: of 115 reports of one cause, 80 held "the
journal of another run" — this truncation is a likely source. Linux/macOS rename an open file without error, so the
running instance keeps writing into the renamed `.previous` file and a crash report of the new run reads the wrong one
there too, more quietly.

## Fixed (2026-12-19, Windows peer; owner decisions the same day)

- A lock held by the writer, on the three OS: `Base::IO::FileLock` (new in emeraude-base, `flock` / `LockFileEx`,
  base `docs/subsystems/source-tree/35-io-file-lock.md`) on the empty file beside the journal,
  `Tracer::lockFilepath()` = `journal-main.log.lock`, taken BEFORE the rotation and released after the footer.
- A counter suffix when the name is held (UE5's `Project_2.log`): `Tracer::slotLogFilepath()`, `journal-main_2.log` up
  to `_8` (`Tracer::MaxLogFileSlots`); a journal that cannot be renamed is never truncated, the next name is tried;
  `Tracer::logFilepath()` gives the name written. `docs/tracer-system.md` § Log File.
- Measured on Windows (RTX 3500 Ada, Release, five launches given the same `--enable-log`): before, the second
  instance replaced the running one's 21 993 lines with its own; after, the running journal stays whole (its header,
  then its footer), the second writes `journal_2.log` and says so in it; a later run takes `journal.log` again and keeps
  the previous one as `journal.previous.log` (same SHA-256); a run killed by `taskkill /F` leaves no lock (the next run
  takes `journal.log`, the killed run's journal kept whole, without its footer).
- Measured on Linux the same day (RTX 3070 Ti, GCC 14 Release, window-less, the same five launches): A alone writes
  `journal.log` beside a 0-byte `journal.log.lock`; B started beside it writes `journal_2.log` (and says so in it),
  while A's head stays byte-identical and A ends with its own footer, one header; C after A keeps A's journal as
  `journal.previous.log` (same SHA-256); D killed by `SIGKILL` leaves no lock: E takes `journal.log` and keeps D's
  journal, without its footer, as `journal.previous.log` (same SHA-256). Every run: 0 VUID, the one usual `[Error]`
  (no audio input device), exit 0 for A, B, C, E.
- Measured on macOS the same day (Apple M6, Release, window-less, the same five launches): every expectation met, the
  base's `IOFileLock.*` 10/10; one unrelated stall of B's shutdown in its pipeline-cache restore, not reproduced
  (run `docs/rundb/2026-12-19-apple-m6-tracer-journal-lock-five-launches.md`).

## What remains

- The downstream crash reporter: `journal-*.log` already collects the slots; to read THIS run's journal it takes
  `Tracer::logFilepath()` (a downstream application change, agreed in the same delivery: the trap below).
- Then close this item (its knowledge is in `docs/tracer-system.md` and base source-tree § 35).

## ⚠️ Traps

- The downstream crash reporter collects the journals by name (its own documentation): a new
  naming must be agreed with it in the same delivery.

## References

- A downstream application item (the measurement, the reports).
- A plan of the downstream application (wave W0: the instrument).
