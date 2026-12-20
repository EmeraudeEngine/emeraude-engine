---
id: 2026-12-20-multi-frame-rate-limiter-windows-on-a-window
title: The frame rate limiter's absolute deadline on Windows, on a window — Intel FIFO 165 Hz and NVIDIA MAILBOX hold 30 and 60
date: 2026-12-20
kind: validation
machines:
  - hardware: "Laptop, Intel Core i7-13850HX 20 cores / 28 threads, 80 GB RAM, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB + Intel UHD Graphics (RaptorLake-S Mobile), internal panel 2560 x 1600 at 165 Hz driven by the Intel"
    os: "Windows 11 Pro 26H2, MSVC 19.44"
    driver: "Nvidia 32.0.15.9658; Intel 32.0.101.7088"
build: Release
heads:
  emeraude-engine: develop@acc5102a
  emeraude-base: develop@b76acf0
  projet-alpha: main@41676069
idle: true
supersedes: []
tags: [frame-rate-limit, pacing, windows, fifo, mailbox, intel, nvidia]
---

# The frame rate limiter's absolute deadline on Windows, on a window

## Goal

Item `frame-rate-limiter-misses-its-target-under-fifo`: the Windows half. Before the absolute deadline (engine
9b12b8ff, 2026-12-20) the Intel iGPU, FIFO only at 165 Hz, gave **22.0 FPS** for a limit of 30 on the bare menu
(1/30 s is 5.5 vertical blanks at 165 Hz, and a relative wait landed on ~7.5); NVIDIA MAILBOX on the same machine
gave 30.0. Does the limiter now hold 30 and 60 on a window, on both GPUs?

## Setup

- Release, WINDOWED (no `--window-less`: the present waits on the vertical sync), `--disable-settings-autosave`, a
  scratch journal and CEF cache, ports 7780 / 17779, sound to a wave file.
- A settings copy per case, differing from the owner's file by `Core/Video/FrameRateLimit` and
  `Core/Video/VulkanDevice/ForceGPU` only; `EnableVSync` stays true.
- Present modes from the log:
  - Intel: `Present mode selected: VK_PRESENT_MODE_FIFO_KHR [vsync + triple-buffer (only FIFO available)]` (offered:
    IMMEDIATE, FIFO), device `Intel(R) RaptorLake-S Mobile Graphics Controller (FORCED)`;
  - NVIDIA: `VK_PRESENT_MODE_MAILBOX_KHR [vsync + triple-buffer (optimal)]`, device
    `NVIDIA RTX 3500 Ada Generation Laptop GPU (FORCED)`.
- FPS = Δ `getFrameDiagnostics().renderedFrame` / Δt over three consecutive 8 s windows, from 15 s after the console
  answers (the bare menu) or after the scene's "loaded" line (`sky-lab time-of-day=12`). One launch per case.
- GPU line: `Graphics adapters (operating system): 3 | 'NVIDIA RTX 3500 Ada Generation Laptop GPU' (vendor 0x10de,
  device 0x27bb, driver Nvidia 32.0.15.9658) | 'Intel(R) UHD Graphics' (vendor 0x8086, device 0xa788, driver Intel
  32.0.101.7088) | 'Microsoft Basic Render Driver' …`.
- Measured by the Windows peer session; recorded here from its exact lines.

## Results

FPS, three windows:

| GPU / present mode | Limit | Bare menu | `sky-lab time-of-day=12` |
|---|---|---|---|
| Intel, FIFO 165 Hz | 30 | 29.96 / 29.99 / 29.96 (was 22.0) | 29.94 / 30.06 / 29.94 |
| Intel, FIFO 165 Hz | 60 | 59.99 / 60.05 / 59.81 | 45.11 / 45.61 / 44.92 — GPU-bound: limit 0 gives 45.61 / 45.46 / 45.31 |
| NVIDIA, MAILBOX | 30 | 29.97 / 29.98 / 29.99 (was 30.0) | 30.12 / 29.97 / 29.96 |
| NVIDIA, MAILBOX | 60 | 60.08 / 59.97 / 60.00 | 59.95 / 60.05 / 59.92 |

- Validation: two more launches with `VK_LAYER_KHRONOS_validation` (proven loaded: `Insert instance layer` with
  `VK_LOADER_DEBUG=layer`), `sky-lab` at 30 — Intel 29.97 / 29.93 / 29.97, NVIDIA 29.97 / 29.99 / 30.12 — 0 `VUID-`.
  The nine other launches: 0 `VUID-` (no layer).
- Every launch exited with 0; no capture written.

## Observations

- The Intel FIFO case that lost a quarter of its frames (22.0 for 30) now holds the limit: an absolute deadline does
  not add the vertical-sync wait to every frame.
- The one value below its limit (Intel, `sky-lab`, 60) is the GPU's own ceiling: the same scene unlimited runs at
  45.3-45.6 FPS.
- One launch per case: the spread inside a launch is within ±0.2 FPS of the limit.

## References

- Item `frame-rate-limiter-misses-its-target-under-fifo`; graphics doc `07-7-frame-rate-limiter.md`.
- Runs `2026-12-20-apple-m6-frame-rate-limiter-absolute-deadline` (the cause and the fix) and
  `2026-12-20-rtx-3070-ti-frame-rate-limiter-absolute-deadline` (Linux, window-less).
