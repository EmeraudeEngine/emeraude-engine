---
id: 2026-12-24-multi-quit-with-network-exchanges-validation
title: Quitting with network exchanges in flight, and the corrected SSGI horizon search, on macOS and Windows
date: 2026-12-24
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory"
    os: "macOS 27.3.1 (26C91), Xcode 27.3, Apple clang 21.0.0"
    driver: "MoltenVK 1.4.2 (Vulkan 1.3.357)"
  - hardware: "Intel i7-13850HX, 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11, MSVC"
    driver: "'NVIDIA' (621.47), driver version 621.47, Vulkan 1.4.357"
build: Release
heads:
  projet-alpha: main@179472d3
  emeraude-engine: develop@d0fb9727
  emeraude-base: develop@4dd1a6b
idle: true
supersedes: []
tags: [shutdown, network, threadpool, cancel, ssgi]
---

# Quitting with network exchanges in flight, on macOS and Windows

## Goal

Do the two other systems end the network exchanges as Linux does
([the Linux run](2026-12-24-rtx-3070-ti-quit-with-network-exchanges.md))? On Windows, does the corrected SSGI horizon search
([its run](2026-12-24-multi-ssgi-horizon-search-corrected.md)) hold too?

## Setup

`default`, window-less, no CEF, a local HTTPS server (`/sleep/N` answers after N s, `/trickle/N` sends for N s), the exchanges
started from the console, `Core.shutdown()` 1.5 s later; the time runs to the end of the process. The validation layer was not
loaded in these runs. SSGI on Windows: screen-space lane, temporal anti-aliasing off, exposure pinned, an instant camera turn,
validation layer loaded.

## Results

| In flight at the quit | Linux, same script | macOS | Windows |
|---|---|---|---|
| nothing | 0.23 s | 0.17 s | 0.60 s |
| 1 API call answered after 20 s | 2.23 s | 2.19 s | 2.55 s |
| the same, cancelled before the quit | 0.22 s | 0.17 s | 0.32 s |
| 1 download of 25 s | 0.23 s | 0.16 s | 0.27 s |
| 40 downloads of 25 s, 1 API call of 1 s behind them | 1.23 s | 1.17 s | 1.34 s |

Every run: exit code 0, 0 `[Error]`, no `.part` left; the short call of the last row was answered.

| Tests | macOS | Windows |
|---|---|---|
| Build | 0 error, 0 warning | 0 error, 0 warning |
| Base suite | 3071/3071 ran, 0 failed, 5 skipped | 3068/3068 ran, 0 failed, 6 skipped |
| A stop ends a connect nobody answers | 417 ms | 411 ms (I/O completion ports) |
| Sanitizer | ThreadSanitizer on the touched suites, 3 runs, 0 report | not run (no tree) |

SSGI on Windows, corner after the turn: step -1.5 / -1.5 at once, the same once settled (the three pictures are identical to
the byte); floor above its settled level +0.0 / +0.0; floor 145.3 to 146.4 (Linux 149.7 to 150.7). 0 `VUID-`, 0 `[Error]`.

## Observations

- The history defect is gone on Windows: nothing is left of the previous view. The static step of 1.5 level and the 4 levels
  below Linux were not explained; `default` does not have the same sky on every system.
- The script takes its first picture at least 0.2 s after the turn: a shorter trail would escape it.

## References

- `docs/subsystems/source-tree/09-shutdown-sequence.md`; graphics doc 13-12 § 18.
