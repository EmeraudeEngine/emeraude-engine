---
id: 2026-12-19-i7-13850hx-journal-loss-on-terminate-process
title: How much of the journal a sudden death loses on Windows (TerminateProcess)
date: 2026-12-19
kind: measurement
machines:
  - hardware: "Lenovo laptop, Intel Core i7-13850HX (20 cores, 28 threads), 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB (no GPU work)"
    os: "Windows 11 (26H2)"
    driver: "not used (no device created)"
build: Release (MSVC)
heads:
  projet-alpha: main@254c26e
  emeraude-engine: develop@8a151025
  emeraude-base: develop@93d6577
idle: true
supersedes: []
tags: [tracer, journal, crash, windows, terminate-process, peer]
---

# How much of the journal a sudden death loses on Windows (TerminateProcess)

## Goal

Item `crash-silent-death-at-sessionopened-on-windows-476d7f`, its ⚠️ "Not measured on Windows": can the last journal
line of a Windows report that died without a trace be trusted to bound the dying step? Linux had answered 1 line lost in
45 `SIGKILL`s. Run by the Windows peer session, recorded here by the owning session from its exact lines.

## Setup

- A harness (no engine change), compiled with the flags of projet-alpha's Windows boot and linked to the engine's DLL:
  `Tracer::getInstance().enableLogger(<journal>)`, then N numbered lines `Tracer::trace(Severity::Info, "JLoss",
  "jloss-line <i> end")`, then `TerminateProcess(GetCurrentProcess(), 7)` on itself (stdout and stderr to NUL).
- A script counts the lines the file holds, checks they are an in-order prefix 1..k, and counts the cut entries (an
  entry header written without its message).
- N = 10 000, 50 runs at each pace between two lines: 0 (a burst), 10 µs, 73 µs (≈ the startup trace rate measured on
  Linux: 14 636 lines in ~1 073 ms). The machine idle (no build, no instance).

## Results

```
N=10000 pace=0us runs=50: lost min 338, median 716.5, max 2843, mean 800.6; runs losing 0: 0; anomalies 0
N=10000 pace=10us runs=50: lost min 0, median 0.0, max 3, mean 0.1; runs losing 0: 48; anomalies 0
N=10000 pace=73us runs=50: lost min 0, median 0.0, max 10, mean 0.2; runs losing 0: 49; anomalies 0
```

- The burst's distribution (lines lost, pace 0): 338, 433, 441, 445, 447, 463, 501, 504, 527, 545, 556, 557, 572, 576,
  623, 625, 629, 665, 672, 682, 694, 696, 698, 705, 711, 722, 727, 771, 773, 775, 780, 794, 811, 832, 869, 879, 909,
  939, 969, 982, 986, 988, 1023, 1026, 1031, 1077, 1376, 1417, 1425, 2843.
- The non-zero runs at a pace:
  - 73 µs: `run  20: exit 7, held 9990/10000, lost 10, in order, cut entries 0, last 9990`;
  - 10 µs: `run  39: exit 7, held 9999/10000, lost 1, in order, cut entries 0, last 9999` and
    `run  44: exit 7, held 9997/10000, lost 3, in order, cut entries 0, last 9997`.
- Cut entries: 47 of the 50 burst runs end on one cut entry; none at 10 or 73 µs. Every run: exit 7, the lines held
  are an in-order prefix.

## Observations

- At a startup-like rate Windows loses what Linux lost: 0 lines in 49 runs of 50, at most 10 lines once. The last
  journal line of such a report bounds the dying step to within a few lines.
- Only a burst traced right before the death loses hundreds of lines: the backlog the writer thread had not written
  yet. Every batch ends in a flush, and a `TerminateProcess` keeps what was already written.
- No engine change needed.

## References

- Item `crash-silent-death-at-sessionopened-on-windows-476d7f` (§ the journal's tail); engine `src/Tracer.cpp`.
