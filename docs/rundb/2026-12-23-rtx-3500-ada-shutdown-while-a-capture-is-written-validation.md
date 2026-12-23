---
id: 2026-12-23-rtx-3500-ada-shutdown-while-a-capture-is-written-validation
title: A shutdown while a capture is being written, on Windows - where the crash was found, four stops of four are clean
date: 2026-12-23
kind: validation
machines:
  - hardware: "Lenovo laptop, i7-13850HX 20 cores / 28 threads, 80 GB, NVIDIA RTX 3500 Ada Laptop 12 GB (+ Intel UHD, not selected)"
    os: "Windows 11 (26H2)"
    driver: "Graphics device: 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (Discrete GPU device, vendor 0x10de, device 0x27bb), driver 'NVIDIA' (597.34), driver version 597.34, Vulkan 1.4.329."
build: Release (the launches); Release and Debug (the builds)
heads:
  projet-alpha: main@4898647c
  emeraude-engine: develop@396d7798
  emeraude-base: develop@02a97008
idle: false (the gate ran beside the launches)
supersedes: []
tags: [crash, shutdown, capture, lifetime, threadpool, peer]
---

# A shutdown while a capture is being written, on Windows

## Goal

The crash was found on this machine (`2026-12-23-rtx-3500-ada-movie-frames-and-default-movie-validation.md`: 3 launches of 4). Does
`FrameCapture::finish()` end it there? Run by the Windows peer session, recorded from its report.

## Setup

- The testbed, `--window-less --disable-cef`, the validation layer proven loaded at the six launches
  (`Insert instance layer "VK_LAYER_KHRONOS_validation"`).
- `water-world`, a NEW EMPTY cache folder at each launch, `screenshot()` 3 s after the scene is active, `Core.shutdown()` about 0.1 s after its
  answer: nearly the sequence that crashed.
- The normal paths: `default`, a screenshot or `temporalCapture(24)`, then the shutdown.

## Results

**Builds**: Release and Debug, 0 error, 0 warning. **The tools**: clang-tidy 0 on the changed lines (2 TUs), cppcheck 0 (2 TUs).

| Launches | Answer of the capture | `A capture is still being written: waiting for its files...` | Exit | Shutdown | Files |
|---|---|---|---|---|---|
| `water-world`, 4 | `did not complete in time`, 4 of 4 | 4 of 4 | 0, 4 of 4 | 1.90 to 2.72 s | the PNG whole, 4 of 4 |
| `default`, a screenshot | saved | no | 0 | 0.58 s | |
| `default`, `temporalCapture(24)` | saved | no | 0 | 0.70 s | 24 PNG and the JSON (24 frames) |

0 `VUID-`, no `[VMA]` assertion, no `[Error]` but the missing audio input device, at every launch.

## Observations

- The log does not say which path of `finish()` served: a running write waited for, or one written on the spot.
- Not run: Debug launches, a temporal capture still being written at the shutdown, a write that fails, a window, CEF, the Intel GPU, an idle
  machine.

## References

- `docs/caution-points.md` § *a shutdown while a capture is being written crashed*,
  `docs/subsystems/graphics/10-9b-frame-capture-screenshot-and-temporal-capture.md`.
