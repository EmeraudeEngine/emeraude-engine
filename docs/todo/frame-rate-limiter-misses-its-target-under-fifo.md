---
id: frame-rate-limiter-misses-its-target-under-fifo
title: FrameRateLimit misses its target under FIFO (macOS 26, Windows Intel 22 for 30): the software limiter is relative to the frame start
status: in-progress
priority: high
scope: Graphics/Renderer (applyFrameRateLimit)
opened: 2026-10-14
tags: [renderer, pacing, macos, windows, defect]
needs: [linux]
---

# FrameRateLimit misses its target under FIFO (macOS 26, Windows Intel 22 for 30): the software limiter is relative to the frame start

## Why

macOS peer (M6, MoltenVK FIFO only, 60 Hz display), engine 7e34e37d, bare menu, `Core/Video/FrameRateLimit = 30` on a
settings copy: **25-26 FPS**, frame times 33-42 ms (average 38.6-39.7 ms), with and without the validation layer. The
no-scene pacing stands down under the limiter (ecc9a246), so this is the limiter alone. Linux (RTX 3070 Ti, FIFO,
60 Hz, same setting): 30-31 FPS. Windows peer, Intel iGPU (FIFO only, 165 Hz panel), bare menu, `FrameRateLimit = 30`:
**22.0 FPS — the same before the 2026-10-13 pacing (900846fe)**, so pre-existing: 1/30 s is 5.5 vblanks at 165 Hz and
a relative wait lands on ~7.5 (NVIDIA MAILBOX on the same machine: 30.0).

Reading (peer, not instrumented): `Renderer::applyFrameRateLimit()` sleeps until `m_frameStartTime + m_frameDuration`,
a deadline RELATIVE to each frame's start (taken in `beginFrame()`), not an absolute one advancing by the period. With
a blocking present the start drifts against the vertical sync, and a fraction of frames wait a third vblank (50 ms):
a mix of 33 and 50 ms frames averages ~39 ms. Why Linux lands on 30 and macOS does not is not established (present
timing of MoltenVK vs the NVIDIA driver).

2026-12-07, macOS peer (M6, MoltenVK 1.4.2), engine 49936db3, Release, `sky-lab` **window-less** (the headless swap
chain: no present waits on a vertical sync), `FrameRateLimit = 48`: **40.7-41.3 FPS** over four launches (frame rate
from `renderedFrame` over 8 s; uncapped ~370 FPS). Linux on the same protocol (RTX 3070 Ti, window-less): 48.0 at 48,
390 at 390. So the macOS shortfall does not need a blocking present: the relative deadline plus the sleep's own
overshoot on macOS may be enough (not instrumented). Run `2026-12-07-apple-m6-auto-exposure-dead-band-fix.md`.

2026-12-20, macOS (M6, window-less, `sky-lab`): the cause is measured and fixed. The sleep of the RELATIVE deadline
overshot by 4.3-6.6 ms (macOS coalesces the waits of a non-real-time thread); limit 30 / 48 / 60 gave 25.7 / 39.2 /
48.9 FPS. Owner decision: an absolute deadline from an integer frame index (a late frame does not wait, a debt over 4
periods re-anchors), plus the time-constraint policy on the render thread while a limit is set — the logics thread's
rule. Result: 30.0 / 48.0 / 60.0 over three launches, 0 VUID. Graphics doc `07-7-frame-rate-limiter.md`, run
`docs/rundb/2026-12-20-apple-m6-frame-rate-limiter-absolute-deadline.md`.

## What remains

- **Windows**: done 2026-12-20 on a window — Intel FIFO 165 Hz 29.94-30.06 at 30 (was 22.0) and 59.81-60.05 at 60 on
  the bare menu; NVIDIA MAILBOX 29.96-30.12 / 59.92-60.08; `sky-lab` at 60 on the Intel stops at its GPU ceiling (45.6
  unlimited); 0 VUID (run `2026-12-20-multi-frame-rate-limiter-windows-on-a-window`).
- **Linux**: window-less, measured 2026-12-20 with the absolute deadline: 29.94-30.07 / 47.91-47.96 / 59.87-60.06 at
  30 / 48 / 60 (RTX 3070 Ti, 0 VUID; run `2026-12-20-rtx-3070-ti-frame-rate-limiter-absolute-deadline`). Left: FIFO
  and MAILBOX on a window (30 / 60).
- **macOS on a window** (FIFO, 60 Hz display, the bare menu at 30): needs the display on, not measured window-less.
- The item closes when those three hold the limit.

## References

- engine `docs/caution-points.md` § "without a scene, the Continuous loop rendered uncapped" (the two 2026-10-14
  regressions and their rule).
