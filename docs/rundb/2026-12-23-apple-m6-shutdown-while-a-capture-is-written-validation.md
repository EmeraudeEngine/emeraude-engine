---
id: 2026-12-23-apple-m6-shutdown-while-a-capture-is-written-validation
title: A shutdown while a capture is being written, on macOS - reached without a debugger, the file finished first every time
date: 2026-12-23
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.2.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b02020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release (the launches); Release and Debug (the builds)
heads:
  projet-alpha: main@4898647c
  emeraude-engine: develop@396d7798
  emeraude-base: develop@02a97008
idle: unknown (not stated by the report)
supersedes: []
tags: [crash, shutdown, capture, lifetime, threadpool, peer]
---

# A shutdown while a capture is being written, on macOS

## Goal

`FrameCapture::finish()`, proven on Linux with a debugger (`2026-12-23-rtx-3070-ti-shutdown-while-a-capture-is-written.md`): does it hold on
macOS, and is the case reached there without one? Run by the macOS peer session, recorded from its report.

## Setup

- The testbed, `--window-less --disable-cef`, one instance at a time, the validation layer proven loaded at the 14 launches.
- `water-world`, a NEW EMPTY cache folder at each launch, a delay after `The application successfully started.`, `screenshot()`, then
  `Core.shutdown()` as soon as it answers, on the same connection. The system's own Metal cache is not emptied.
- The normal paths: `default`, a filled cache, the capture 5 s after the start.

## Results

**Builds**: Release and Debug, 0 error, 0 warning; `-Wdocumentation -Werror` on the two sources with both sets of options, 4 of 4. **The tools**:
clang-tidy 0 on the changed lines (2 TUs), cppcheck 0 (2 TUs), include-what-you-use 0.

**Every launch** (14): exit 0, 0 `VUID-`, no `[VMA]` assertion, no crash report, no `[Error]` but the missing audio input device.

| Delay before `screenshot()` | Launches | Its answer | `A capture is still being written: waiting for its files...` | Shutdown |
|---|---|---|---|---|
| 0 s | 3 | saved in 0.62 to 0.71 s | no | 0.80 to 0.86 s |
| 0.5 s | 1 | saved in 0.55 s | no | 0.48 s |
| 1 s | 1 | saved in 0.17 s | no | 0.38 s |
| 1.5 / 2 / 2.5 / 3 / 4 s | 7 | `did not complete in time` after 5.01 s (read on the first one) | yes, 7 of 7 | 0.18 to 0.21 s |

The 12 PNG files are there, decoded whole. The normal paths: a screenshot saved in 0.16 s, the exit in 0.09 s; `temporalCapture(24)` answers in
0.47 s, the exit in 0.08 s, 24 PNG and the JSON (24 frames listed).

## Observations

- **A recipe without a debugger, on this machine**: an empty cache folder, the capture 1.5 to 4 s after the start (7 of 7). Up to 1 s the write
  ended in time. The same recipe does not reach the case on Linux (RTX 3070 Ti, same heads, 2 or 3 s, on 32, 4 and 2 threads: 4 screenshots
  of 4 saved in time, exit 0, 0 `VUID-`).
- The code of BEFORE was not run with this recipe on that machine: the crash itself was not shown on macOS.
- Not known: which path of `finish()` served (a running write waited for, or one written on the spot): the log does not say.
- Not run: a temporal capture still being written at the shutdown, a write that fails, Debug launches, a window, CEF, ThreadSanitizer.

## References

- `docs/caution-points.md` § *a shutdown while a capture is being written crashed*,
  `docs/subsystems/graphics/10-9b-frame-capture-screenshot-and-temporal-capture.md`.
