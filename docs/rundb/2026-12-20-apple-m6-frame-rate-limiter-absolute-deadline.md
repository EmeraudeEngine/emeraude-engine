---
id: 2026-12-20-apple-m6-frame-rate-limiter-absolute-deadline
title: The frame rate limiter on macOS — the relative deadline lost 15-19 % to coalesced sleeps; the absolute deadline holds the limit
date: 2026-12-20
kind: ab
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 (Metal 4)"
    os: "macOS 27.2.1"
    driver: "MoltenVK 1.4.2"
build: Release
heads:
  emeraude-engine: "develop@5eca619b05 (before, instrumented, fix ×3); develop@75366da619 (fix on the rebased heads); the fix uncommitted on top"
  emeraude-base: "develop@ebf2675afb (before, instrumented, fix ×3); develop@5de98f96bd (rebased heads)"
  projet-alpha: "main@ef2fd8b49e (before, instrumented, fix ×3); main@9120e454cf (rebased heads)"
idle: true
supersedes: []
tags: [frame-rate-limit, pacing, macos, moltenvk, timer-coalescing, time-constraint, window-less]
---

# The frame rate limiter on macOS — the relative deadline lost 15-19 % to coalesced sleeps; the absolute deadline holds the limit

## Goal

Item `frame-rate-limiter-misses-its-target-under-fifo`: why does `Core/Video/FrameRateLimit` land below its value on
macOS, and does the fix the owner chose (2026-12-20: an absolute deadline from an integer frame index, plus the
time-constraint policy on the render thread while a limit is set) hold it?

## Setup

- `--load-demo sky-lab --demo-options time-of-day=12 --window-less` (headless swap chain: no vertical-sync wait), the
  test-instance switches, ports 7780 / 17779, the wave audio driver, a scratch cache directory, one instance at a time,
  nothing else running (no build during the series).
- Settings copies differing by `Core/Video/FrameRateLimit` only (0, 30, 48, 60).
- Per launch: after "Scene 'sky-lab' loaded !", 15 s; then the frame rate from `Core.RendererService.getFrameDiagnostics()`
  `renderedFrame` over 8 s wall-clock windows (3 windows); `ps -M -p <pid>` for the threads' priorities; `Core.shutdown()`.
- Validation layer OFF for the timing runs (`--set-vk-layers=`); one run per build with it ON, loaded (`Insert instance
  layer "VK_LAYER_KHRONOS_validation"`), for the VUID count.
- Instrumented build (temporary, removed): `applyFrameRateLimit()` measured each `sleep_for()` against the time asked,
  traced every 240 sleeps.

## Results

Before (relative deadline), FPS per 8 s window:

| Limit | FPS | Frame time |
|---|---|---|
| 0 | 368.69 / 368.75 / 368.69 | 2.71 ms |
| 30 | 25.85 / 25.70 / 25.58 | 38.9 ms (target 33.3) |
| 48 | 39.53 / 38.95 / 39.07 | 25.5 ms (target 20.8) |
| 60 | 48.84 / 48.79 / 49.30 | 20.4 ms (target 16.7) |

Instrumented (relative deadline), per 240 sleeps:

| Limit | CPU work per frame | Sleep overshoot, mean | max | sleeps over 2 ms |
|---|---|---|---|---|
| 30 | 2.51-2.84 ms | 6.33-6.59 ms | 10.03 ms | 205-211 / 240 |
| 48 | 2.79-2.89 ms | 5.63-6.33 ms | 8.96 ms | 204-216 / 240 |
| 60 | 2.73-2.74 ms | 4.32-4.77 ms | 6.99 ms | 193-208 / 240 |

The frame time is the period plus the overshoot: the 1 ms spin cannot recover a sleep that already passed the deadline.

After (absolute deadline + time-constraint policy), three launches per limit, FPS per 8 s window:

| Limit | Launch 1 | Launch 2 | Launch 3 | Rebased heads |
|---|---|---|---|---|
| 30 | 29.95 / 29.98 / 29.93 | 29.95 / 30.05 / 29.98 | 29.94 / 30.05 / 30.07 | 29.97 / 30.07 / 29.96 |
| 48 | 48.07 / 48.05 / 48.10 | 48.02 / 47.99 / 47.92 | 48.12 / 47.98 / 47.94 | 47.96 / 48.05 / 47.95 |
| 60 | 60.01 / 60.00 / 59.99 | 60.00 / 60.01 / 60.07 | 59.97 / 59.98 / 59.93 | 60.02 / 60.01 / 60.03 |
| 0 | 368.24 / 368.05 / 368.19 | — | — | — |

- `ps -M`: with a limit, two threads at `97R` (the logics thread, and the render thread whose CPU time grows with the
  limit); without a limit, one (the logics thread).
- No `[THREAD] The rendering thread runs without the time-constraint policy` warning in any journal.
- Validated runs: limit 30 (first heads) 30.04 FPS, limit 60 (rebased heads) 59.98 FPS; layer loaded, 0 `ID:VUID-`.
- GPU line: "Graphics capable physical device selected: Apple M6 (Performance mode)", " - Driver version : MoltenVK 1.4.2".

## Observations

- No vertical sync is involved: the 2026-10-14 reading (a blocking present drifting against the vblank) is not needed
  for the macOS shortfall; it may still add to it on a FIFO window (not measured here: a window needs the display on).
- Same mechanism as the logics thread in October 2026 (`docs/caution-points.md` § *macOS coalesces every non-real-time
  timed wait*), same fix.
- The FPS were read as averages over 8 s; the per-frame regularity under the policy was not instrumented after the fix.

## References

- Item `docs/todo/frame-rate-limiter-misses-its-target-under-fifo.md`; graphics doc `07-7-frame-rate-limiter.md`.
- Earlier run on the same symptom: `2026-12-07-apple-m6-auto-exposure-dead-band-fix.md` (limit 48 → 40.7-41.3 FPS).
