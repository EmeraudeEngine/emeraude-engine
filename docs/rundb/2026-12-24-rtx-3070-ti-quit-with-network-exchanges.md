---
id: 2026-12-24-rtx-3070-ti-quit-with-network-exchanges
title: Quitting with network exchanges in flight, before and after each service ends its own
date: 2026-12-24
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "NVIDIA 620.70.10, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@82c34272 (before), main@13ac22cc (after)
  emeraude-engine: develop@953c96a2 + the SSGI change of e81e808c (before), develop@e81e808c + the change under test, uncommitted (after)
  emeraude-base: develop@f6567fb (before), the same + the change under test, uncommitted (after)
idle: false (before - one or two instances at a time; after - up to three, beside a sanitizer run)
supersedes: []
tags: [shutdown, network, threadpool, cancel]
---

# Quitting with network exchanges in flight

## Goal

`PrimaryServices::Impl::terminate()` waited for the whole thread pool before it terminated the network services. How long
does a quit take with exchanges in flight, and what does it become when each service ends its own (downloads interrupted
at once, API calls given 2 s, then interrupted)?

## Setup

`default`, window-less, no CEF, 32 pool workers, a settings copy whose `CABundleFile` is a scratch test CA, a cache
directory of its own. A local HTTPS server: `/sleep/N` answers after N s, `/trickle/N` sends 64 KiB a second for N s; it
logs each request received, answered or cut. The exchanges are started from the console, `Core.shutdown()` follows 1.5 s
later; the time runs from that command to the end of the process. "Unanswered" is a local listener whose accept queue is
full: the connect gets no answer.

## Results

| In flight at the quit | Before | After | The server, after |
|---|---|---|---|
| nothing | 0.35 s | 0.27 s | - |
| 1 API call answered after 20 s | 18.59 s | 2.36 s | not answered |
| the same, `cancel()`ed before the quit | 18.56 s | 0.25 s | not answered |
| 96 API calls of 8 s | 22.00 s | 2.35 s | 32 received, 0 after the quit request (before: 96, 64 of them AFTER it) |
| 1 download of 25 s | 22.81 s | 0.35 s | cut |
| 40 downloads of 25 s, 1 API call of 1 s queued behind them | not measured | 1.28 s | 32 downloads cut, the API call received after the quit request and answered |
| 1 API call to an unanswered connect | not measured | 2.30 s | - |
| 1 download from an unanswered connect | not measured | 0.30 s | - |

Every run: exit code 0. After: 0 `[Error]` line, 0 file left in the download cache directory, no `.part`.

`cancel()` while the application runs on: the ticket reads `Cancelled` 0.02 s later, the server sees the connection cut at
its next write (1.0 s later, one write a second).

The lines of a cut call: `1 API call(s) not finished 2000 ms after the shutdown: interrupted.` (warning), then
`'https://127.0.0.1:<port>/sleep/20' (ticket #1) interrupted.` (information).

## Observations

- Before, with nothing in flight, that pool wait took 4 to 41 microseconds (median 5.5) over 196 recorded runs: it only
  cost something when it hurt.
- The 40 downloads show why the order matters: the downloads end first, which frees the 32 workers for the API call that
  was queued behind them.
- Repeated on the final tree of the change (a parameter reordered, the tests reworked) on a busier machine: 2.52 s, 0.45 s
  (cancelled), 0.52 s (1 download), 1.56 s (40 downloads and 1 call) - the same behaviour, about 0.2 s more everywhere.
- A name resolution in flight is not covered here: nothing interrupts it (`docs/subsystems/source-tree/09-shutdown-sequence.md` § 4).

## References

- `docs/subsystems/source-tree/09-shutdown-sequence.md`, `docs/subsystems/net/03-web-api-client.md`.
- emeraude-base `docs/caution-points.md` § Happy Eyeballs (the stop of a connect in progress).
