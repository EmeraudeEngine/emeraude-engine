---
id: 2026-12-07-apple-m6-auto-exposure-dead-band-fix
title: The auto-exposure dead band fix on macOS — the meter is the same at ~370 and ~41 FPS on MoltenVK
date: 2026-12-07
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 (Metal 4)"
    os: "macOS 27.2.1"
    driver: "MoltenVK 1.4.2"
build: Release
heads:
  projet-alpha: main@24977b16
  emeraude-engine: develop@49936db3
  emeraude-base: develop@5bd2815
idle: true
supersedes: []
tags: [auto-exposure, tone-mapping, precision, metering, frame-rate, macos, moltenvk, frame-rate-limit]
---

# The auto-exposure dead band fix on macOS

## Goal

The fix of engine 49936db3 (the adaptation history of `ToneMapping` in `R32G32_SFLOAT`, sampled linearly) on MoltenVK:
the noon sky must meter the same capped and uncapped, from noon and from the night sky, within 1 % (the Linux proof:
run `2026-12-06-rtx-3070-ti-auto-exposure-dead-band-fix.md`). Run by the macOS peer session on the protocol it was
sent; recorded here from its report.

## Setup

- Release arm64, Ninja: exit 0, 0 `error:`, 0 `warning:`. `clang -fsyntax-only -Wdocumentation -Werror` on
  `src/Graphics/Effects/Camera/ToneMapping.cpp` (its compile command replayed): exit 0, 0 warning.
- `--load-demo sky-lab --demo-options time-of-day=<12 | 22> --window-less`, the validation layer requested and proven
  loaded, the wave audio driver, the testbed's test-instance switches, one instance at a time. Two settings copies
  differing by `Core/Video/FrameRateLimit` only (0 and 48).
- Per launch, after "successfully loaded": 15 s; the frame rate from `renderedFrame` over 8 s; five readings of
  `metering.meteredLuminance` one second apart ("start"); a night start then
  `Core.SceneManagerService.CelestialClock.setTimeOfDay(SkyLabSun0, SkyLabSunClock, 0.5)`; 25 s; the frame rate again;
  ten readings ("noon"); `Core.shutdown()`.
- GPU line: "Graphics capable physical device selected: Apple M6 (Performance mode)", " - Driver version : MoltenVK
  1.4.2". Every launch logged "The process is declared active to the system" (no App Nap).

## Results

| Launch | Start | FPS (start / noon) | Meter at the start (nits, ×5) | Meter at noon (nits, ×10) |
|---|---|---|---|---|
| a | 12:00 | 369.64 / 369.66 | 5 313.79785 | 5 313.80273 |
| b | 12:00, cap 48 | 41.14 / 41.18 | 5 314.0918 | 5 314.0918 |
| c | 22:00 → 12:00 | 385.88 / 368.46 | 2.3786274e-4 | 5 313.74707 |
| d | 22:00 → 12:00, cap 48 | 40.70 / 41.32 | 2.37876578e-4 | 5 314.08643 |

Every reading of a series was the same value. The four noon means span 5 313.747 to 5 314.092 nits: **0.0065 %**.
The clock's answer to the switch: `Celestial clock 'SkyLabSunClock' moved to time of day 0.500000 (sun at 45.000000°).`
Every launch: exit 0, the layer inserted (`Insert instance layer "VK_LAYER_KHRONOS_validation"`), 0 `ID:VUID-`
(stdout, stderr, the journal), no `Recording started`, one `[Error]`: `There is no audio input device on the system!`
(the wave driver's mode). No screenshot: the captures folder identical before and after.

## Observations

- **The meter no longer depends on the frame rate on MoltenVK**: the RG32F 1×1 target, its linear sampler and the
  8 B readback behave as on Linux. The absolute value differs from the RTX 3070 Ti's 5 355 nits by 0.8 % (another
  lighting lane: no ray tracing on this GPU).
- `preExposure` was 2^-16 after a noon start and 2^-15 after the night start, for the same metered luminance: the
  pre-exposure's one-stop hysteresis (`Renderer::latchPreExposure()`), by design.
- **`FrameRateLimit = 48` delivered 40.7 to 41.3 FPS** window-less (the headless swap chain: no present waits on a
  vertical sync). Linux on the same protocol: 48.0. Added to the item `frame-rate-limiter-misses-its-target-under-fifo`.
- Not measured: a window, another scene.

## References

- Run `2026-12-06-rtx-3070-ti-auto-exposure-dead-band-fix.md` (the Linux proof); run
  `2026-12-07-rtx-3500-ada-auto-exposure-dead-band-fix.md` (Windows).
- `docs/caution-points.md` § *Fixed: the auto-exposure's EMA history was a half float — the meter froze in a frame-rate band*.
- Item `frame-rate-limiter-misses-its-target-under-fifo`.
