---
id: 2026-12-15-rtx-3070-ti-device-lock-wait-own-fences
title: Render-thread time blocked on the device-wide queue lock during a RushMaker recording, after the one-shot callers moved to their own fences
date: 2026-12-15
kind: ab
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (GA102)"
    os: "Debian 13, Linux 7.2.9"
    driver: "NVIDIA 620.70.10"
build: Release
heads:
  projet-alpha: main@2ca52523
  emeraude-engine: develop@a01c4b9f (plus the uncommitted fix under test, and the same temporary timing probe as the run before, removed after the run)
  emeraude-base: develop@e2597dc
idle: false
supersedes: []
tags: [vulkan, threading, lock, queue, fence, rushmaker, video, stall]
---

# Render-thread time blocked on the device-wide queue lock during a RushMaker recording, after the one-shot callers moved to their own fences

## Goal
The "after" side of `2026-12-15-rtx-3070-ti-device-lock-wait-rushmaker` (the "before"): the same protocol on the tree
where `VideoFrameConverter`, `VideoEncoderH265`, `IBLBaker`, `XRayAnalyzer`, `OceanWaves` and `SkyAtmosphere` wait for
their own fence instead of `Queue::waitIdle()` (vulkan doc 27).

## Setup
Identical to the run before (same binary options, demo `doom-loader`, window-less, no validation layer, settings copy
with the RushMaker audio and voice-over off, OpenAL wave writer, 15 s settle, 40 s baseline, 40 s recording, 20 s,
shutdown), and the same probe. Two runs. The load average was 11.76 when the first run started (other work on the
machine, not a build of mine): `idle: false`.

## Results
Times in microseconds. Phase "baseline" = from the load to the first toggle (about 58 s, loading included); "recording" =
the 40 s between the toggles.

| Run | Phase | Render thread: lock acquisitions | Render thread: total wait | > 1 ms | Max wait |
|---|---|---|---|---|---|
| after 1 | baseline | 78 000 | 3 362 | 0 | 16 |
| after 1 | recording | 55 200 | 6 008 | 2 | 1 119 |
| after 2 | baseline | 76 800 | 3 068 | 0 | 29 |
| after 2 | recording | 56 400 | 6 821 | 4 | 1 087 |

- During the recording no `Queue::waitIdle()` ran at all (the probe's `waitIdleHold` line is absent from both recording
  phases). The other threads' submissions: 3 573 and 3 595, 13.8 ms and 9.3 ms of lock wait in total, longest 1.0 and
  1.1 ms.
- "Hardware encoding session finalized: 1201 frames written … (0 CFR filler frames, 0 captures skipped)" in both runs,
  as before the fix.
- During the load, 20 `Queue::waitIdle()` per run remain (held up to 0.88 ms and 0.50 ms): `Device::waitTransferQueuesIdle()`
  before the BLAS builds, outside this change (item `blas-build-waits-transfer-queues-under-device-lock`).
- 0 `VUID-` (no layer loaded: not a validation run). One `[Error]` per run: "There is no audio input device on the
  system!" (the wave-writer mode).

| | Before (2 runs) | After (2 runs) |
|---|---|---|
| Render thread, total wait during the 40 s recording | 2 327 058 and 2 865 837 | 6 008 and 6 821 |
| Waits above 1 ms | 471 and 536 | 2 and 4 |
| Longest wait | 5 670 and 5 565 | 1 119 and 1 087 |

## Observations
- The rendering thread's wait for the device lock during a recording fell about 400-fold; what remains is the
  submissions of the encoding thread themselves (`vkQueueSubmit()` takes up to about 1 ms on this driver).
- The machine was busier than during the "before" runs, which can only have lengthened the "after" waits.
- Not measured: `present()` and a windowed run at the display's rate (as before). Untested on AMD, macOS and Windows.

## References
- `docs/subsystems/vulkan/27-one-shot-submissions-wait-for-their-own-fence.md`.
- Run before: `2026-12-15-rtx-3070-ti-device-lock-wait-rushmaker.md`.
- Item closed: `queue-waitidle-holds-the-device-lock`; item opened: `blas-build-waits-transfer-queues-under-device-lock`.
