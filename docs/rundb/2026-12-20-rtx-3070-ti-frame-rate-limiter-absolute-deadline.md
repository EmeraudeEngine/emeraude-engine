---
id: 2026-12-20-rtx-3070-ti-frame-rate-limiter-absolute-deadline
title: The frame rate limiter on its absolute deadline, Linux reference — 30 / 48 / 60 held window-less
date: 2026-12-20
kind: measurement
machines:
  - hardware: "Desktop, Intel Core i9-14900K 24 cores / 32 threads, 128 GB RAM, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13 (x86-64), GCC 14.2.0"
    driver: "nvidia 620.70.10"
build: Release
heads:
  emeraude-engine: "develop@75366da6 + the absolute-deadline lot (uncommitted: the macOS lane's patch and the overflow-free deadline)"
  emeraude-base: "develop@b76acf0"
  projet-alpha: "main@9120e454 + the gate's changes of the day (no runtime code)"
idle: true
supersedes: []
tags: [frame-rate-limit, pacing, linux, nvidia, window-less]
---

# The frame rate limiter on its absolute deadline, Linux reference

## Goal

Item `frame-rate-limiter-misses-its-target-under-fifo`. The engine now limits frames on an ABSOLUTE deadline from an
integer frame index (owner decision 2026-12-20, run `2026-12-20-apple-m6-frame-rate-limiter-absolute-deadline` for
macOS). This run checks that Linux still holds every limit, as it did with the relative deadline: 48.0 at 48,
window-less, on 2026-12-07 (item, § Why).

## Setup

- The protocol of the macOS run: `--load-demo sky-lab --demo-options time-of-day=12 --window-less` (the headless swap
  chain: no vertical-sync wait), `--disable-settings-autosave`, a scratch journal, ports 7780 / 17779, a scratch CEF
  cache, the wave audio driver; one instance at a time; nothing else running (no build, load average 0.5 at the start).
- Settings copies of the owner's file differing by `Core/Video/FrameRateLimit` only (0, 30, 48, 60).
- Per launch: after "Scene 'sky-lab' loaded", 15 s; then the frame rate from
  `Core.RendererService.getFrameDiagnostics()` `renderedFrame` over three 8 s wall-clock windows; `Core.shutdown()`.
- Validation layer OFF for the timing launches (`--set-vk-layers=`). One more launch at 60 with it ON, proven loaded
  (`Insert instance layer "VK_LAYER_KHRONOS_validation"` with `VK_LOADER_DEBUG=layer`), for the VUID count.
- The machine: 32 hardware threads (`nproc`).

## Results

FPS per 8 s window, one launch per limit:

| Limit | FPS | Frame time |
|---|---|---|
| 0 | 721.93 / 733.80 / 734.57 | 1.37 ms |
| 30 | 29.97 / 30.07 / 29.94 | 33.3 ms |
| 48 | 47.96 / 47.91 / 47.93 | 20.9 ms |
| 60 | 60.02 / 59.87 / 60.06 | 16.7 ms |
| 60, validation layer | 59.91 / 59.96 / 59.89 | 16.7 ms |

- Validation layer launch: 0 `VUID-`, 0 `UNASSIGNED-`.
- GPU line: `GA102 [GeForce RTX 3070 Ti]`, driver `nvidia 620.70.10`.
- The captures folder: unchanged (listed before and after).

## Observations

- Linux holds the limit within 0.2 % in every window, as before the change: the absolute deadline costs nothing where
  the sleep was already precise. The deadline keeps the AVERAGE on the limit; a window within ±0.1 FPS of it is one
  frame of rounding at the window's edges.
- Window-less only. FIFO and MAILBOX on a window (a presented frame waits for the vertical sync) remain to be measured
  on Linux, and the Windows Intel iGPU case (FIFO only, 165 Hz, 22.0 FPS at 30 before) is the next peer run.

## References

- Item `frame-rate-limiter-misses-its-target-under-fifo`; graphics doc `07-7-frame-rate-limiter.md`.
- Run `2026-12-20-apple-m6-frame-rate-limiter-absolute-deadline` (macOS, the cause and the fix).
