---
id: 2026-12-15-rtx-3070-ti-device-lock-wait-rushmaker
title: Render-thread time blocked on the device-wide queue lock, with and without a RushMaker recording
date: 2026-12-15
kind: measurement
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (GA102)"
    os: "Debian 13, Linux 7.2.9"
    driver: "NVIDIA 620.70.10"
build: Release
heads:
  projet-alpha: main@2ca52523
  emeraude-engine: develop@a01c4b9f (plus a temporary, uncommitted timing probe in Vulkan/Queue.cpp and Core.cpp, removed after the run)
  emeraude-base: develop@e2597dc
idle: true
supersedes: []
tags: [vulkan, threading, lock, queue, rushmaker, video, stall]
---

# Render-thread time blocked on the device-wide queue lock, with and without a RushMaker recording

## Goal
Measure the first step of the item `queue-waitidle-holds-the-device-lock`: how long the rendering thread waits for
`Device::lockAccess()` (one `std::mutex` for the whole device) in `Queue::submit()` while another thread holds it for a
whole `vkQueueWaitIdle()`, without and with a RushMaker recording (hardware H.265 path).

## Setup
- projet-alpha Release (GCC), demo `doom-loader`, no demo options.
- Launch: `--window-less --disable-settings-autosave --enable-log=<scratch> --enable-remote-console=7780
  --enable-mcp=17779 --set-vk-layers=` (no validation layer: a timing run), on a settings copy with
  `Core/RushMaker/EnableAudio` and `EnableVoiceOver` false, OpenAL on its wave writer (`ALSOFT_DRIVERS=wave`).
- Timeline: loaded after 3 s, 15 s settle, 40 s baseline, `Core.toggleRecording()`, 40 s recording,
  `Core.toggleRecording()`, 20 s, `Core.shutdown()`.
- The probe (temporary, never committed): `steady_clock` around each `m_device.lockAccess()` in the five `Queue`
  sites (the three `submit()` overloads, `present()`, `waitIdle()`), plus the time spent inside `vkQueueWaitIdle()`
  with the lock held. Each wait is filed under the rendering thread (marked at the top of `Core::renderingTask()`) or
  "other"; totals, maximum and the count above 1 ms are traced every 1200 rendering-thread lock acquisitions.
- Recording: `1280x720 @ 30 FPS [Hardware H.265 / Medium]`, "Vulkan Video H.265 encode extensions detected and
  enabled (hardware RushMaker path)".
- Load average when each run started: 1.66 (run 2) and 2.07 (run 3), nothing else building.

## Results
Phase "baseline" = from the load to the first toggle (about 58 s, loading included); "recording" = the 40 s between
the toggles. Times in microseconds.

| Run | Phase | Render thread: lock acquisitions | Render thread: total wait | > 1 ms | Max wait |
|---|---|---|---|---|---|
| 2 | baseline | 73 200 | 3 463 | 0 | 141 |
| 2 | recording | 55 200 | 2 327 058 | 471 | 5 670 |
| 3 | baseline | 75 600 | 3 568 | 0 | 12 |
| 3 | recording | 54 000 | 2 865 837 | 536 | 5 565 |

The other side, during the recording (threads other than the renderer, `Queue::waitIdle()`):

| Run | `waitIdle()` calls | Total time held inside `vkQueueWaitIdle()` | > 1 ms | Max |
|---|---|---|---|---|
| 2 | 3 600 | 4 127 066 | 2 821 | 6 463 |
| 3 | 3 552 | 4 300 737 | 2 847 | 6 584 |

- 3 600 waits in 40 s = 90 per second = three per recorded frame at 30 FPS (the frame converter and the H.265
  encoder, `docs/todo/queue-waitidle-holds-the-device-lock.md` § Why).
- Recording: the rendering thread spent 2.3 s and 2.9 s of 40 s (5.8 % and 7.2 %) waiting for the device lock, in
  471 and 536 waits above 1 ms, up to 5.7 ms each. Baseline: 3.5 ms in about 58 s, at most 0.14 ms.
- The uncapped window-less frame rate did not drop: about 420 to 435 frame submissions per second over the
  baseline phase (loading included), about 450 to 460 during the recording (18 404 and 18 004 in 40 s). The cost is a latency spike on the frames that hit a held lock, not
  a lower average.
- 0 `VUID-` (no layer loaded: not a validation run). One `[Error]` per run: "There is no audio input device on the
  system!", the expected line of the wave-writer mode.

## Observations
- The lock is held by the waiting thread, not by the GPU: each `vkQueueWaitIdle()` keeps every other thread from
  submitting on ANY queue for up to 6.6 ms. A frame at 60 Hz has 16.7 ms.
- Not measured: `Queue::present()` (a window-less run never presents, its images are engine-owned), so neither a
  present blocked behind a wait nor a FIFO present blocking others while it holds the lock; nor a windowed run at the
  display's rate, where a 5.7 ms stall may or may not miss a vertical blank. The IBL bake and the ocean / sky bakes
  wait the same way but once per source change, not per frame.
- Run 1 of the series produced no probe line (its report was triggered by `present()`, which a window-less run never
  calls) and is not counted.
- Untested on AMD, macOS and Windows.

## References
- `docs/todo/queue-waitidle-holds-the-device-lock.md`.
- `src/Vulkan/Queue.cpp` (`Queue::submit()`, `Queue::waitIdle()`), `src/Vulkan/Device.hpp` (`Device::lockAccess()`),
  `src/Graphics/VideoFrameConverter.cpp`, `src/Vulkan/VideoEncoderH265.cpp`.
