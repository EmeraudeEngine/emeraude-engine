---
id: 2026-12-06-rtx-3070-ti-auto-exposure-dead-band-fix
title: The auto-exposure dead band fixed — the meter converges to the same value at 48 and 720 FPS, from noon and from night
date: 2026-12-06
kind: ab
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (GA102)"
    os: "Debian 13, Linux 7.2.9"
    driver: "NVIDIA 620.70.10"
build: Release
heads:
  projet-alpha: main@0de12edf
  emeraude-engine: develop@3e4f38b2 (+ the fix, uncommitted when measured)
  emeraude-base: develop@5bd2815
idle: true
supersedes: []
tags: [auto-exposure, tone-mapping, precision, metering, frame-rate]
---

# The auto-exposure dead band fixed

## Goal

Prove the fix of the item `auto-exposure-fp16-dead-band`: the two 1×1 adaptation targets of `ToneMapping` (the EMA's
history of the adapted ln-luminance, red, and the rejection flag, green) go from `R16G16B16A16_SFLOAT` to
`R32G32_SFLOAT`. In a half float a step smaller than half the spacing (2^-8 near ln L = 8.4) rounded to nothing, so
the meter froze inside a band that widened with the frame rate. The item's acceptance: the run capped at 48 FPS and
the uncapped run converge to the same meter, within 1 %, from two different starting skies.

## Setup

- The testbed's Release build on the heads above with the fix in the working tree, built 0 error, 0 warning.
  Window-less (the headless swap chain, 1280 × 720), the validation layer LOADED in every launch
  (`VK_LOADER_DEBUG=layer`), the wave audio driver, a 24 GB memory cap.
- Two settings copies of the development file of run `2026-12-03-rtx-3070-ti-photometric-chain.md`, differing by
  `Core/Video/FrameRateLimit` only: 0 (uncapped, MAILBOX) and 48.
- `--load-demo sky-lab --demo-options time-of-day=<12 | 22>` (its clock frozen: `time-scale` 0). 15 s after "The
  scene 'sky-lab' successfully loaded": the frame rate from `renderedFrame` over 8 s, then five readings of
  `Core.RendererService.getFrameDiagnostics()` `metering.meteredLuminance` (the adapted value, read back by the CPU)
  one second apart ("start"). A night start then moves the clock to noon,
  `Core.SceneManagerService.CelestialClock.setTimeOfDay(SkyLabSun0, SkyLabSunClock, 0.5)`; every launch waits 25 s,
  measures the frame rate again and reads the meter ten times one second apart ("noon"). `Core.shutdown()`.
- Eight launches alternated: noon uncapped, noon capped, night → noon uncapped, night → noon capped, twice. Two more
  after the lot's final edits (a range-for and the include list, no behaviour change), on the rebuilt binary: night →
  noon capped, then uncapped. No screenshot: the captures folder is unchanged.

## Results

Every launch: exit 0, the layer loaded, 0 `VUID-`, no `Recording started`, one `[Error]` (no audio input device in
the wave driver's mode), GPU line "GeForce RTX 3070 Ti". The clock's answer to the switch: `Celestial clock
'SkyLabSunClock' moved to time of day 0.500000 (sun at 45.000000 …`.

| Launch | Start | FPS (start / noon) | Meter at the start (nits) | Meter at noon, mean of ten (min-max) |
|---|---|---|---|---|
| a1 | 12:00 | 695 / 715 | 5 355.23 | 5 355.25 (5 355.25-5 355.25) |
| b1 | 12:00 | 48 / 48 | 5 355.76 | 5 355.76 (5 355.76-5 355.76) |
| c1 | 22:00 → 12:00 | 728 / 722 | 2.379e-4 | 5 355.16 (5 355.16-5 355.17) |
| d1 | 22:00 → 12:00 | 48 / 48 | 2.379e-4 | 5 355.76 (5 355.76-5 355.76) |
| a2 | 12:00 | 704 / 711 | 5 355.15 | 5 355.16 (5 355.15-5 355.16) |
| b2 | 12:00 | 48 / 48 | 5 355.76 | 5 355.76 (5 355.76-5 355.76) |
| c2 | 22:00 → 12:00 | 725 / 721 | 2.379e-4 | 5 355.13 (5 355.11-5 355.13) |
| d2 | 22:00 → 12:00 | 48 / 48 | 2.379e-4 | 5 355.76 (5 355.76-5 355.76) |
| e1 (rebuilt) | 22:00 → 12:00 | 48 / 48 | 2.379e-4 | 5 355.76 (5 355.76-5 355.76) |
| f1 (rebuilt) | 22:00 → 12:00 | 720 / 716 | 2.379e-4 | 5 355.22 (5 355.21-5 355.23) |

The ten noon means span 5 355.13 to 5 355.76 nits: **0.012 %**, whatever the frame rate (48 or ~720 FPS) and the
start (the noon sky at once, or a climb of 16.8 in ln from the night sky, about 7 decades).

## Observations

- **The frame rate no longer moves the meter.** Before the fix, on the same scene, settings file and machine (run
  `2026-12-03-rtx-3070-ti-photometric-chain-window-1080p.md`): 2 163.9 / 2 321.6 nits window-less uncapped, 2 981.0
  capped at 390 FPS, 3 051.6 / 3 075.6 on a window, to the digit on repeated launches. These values sat 0.81 to
  1.31 EV below the converged 5 355: each launch froze where its climb from the start transient first stepped under
  half a half-float spacing. The noon sky was therefore metered 0.8 to 1.3 EV too dark and exposed that much too
  bright. The "before" was not re-run on this protocol (the night start is new); the 2026-12-03 figures come from the
  same settings file and scene.
- The capped runs read the same bits every time (5 355.75537): at 48 FPS the residual noise of the measurement moves
  the float32 history by less than its own spacing. Uncapped, the meter wanders by 0.1 nit over ten seconds (the
  ray-traced lane's noise). Neither is a dead band of consequence: float32's spacing near ln L = 8.6 is 2^-20.
- The night sky meters 2.379e-4 nits, as on 2026-12-03 (2.379e-4): it snaps to its measurement at the first frame
  and does not move.
- The measurement chain (the extract and the reductions) stays `RGBA16F`: its rounding is per frame and never summed.
- VRAM: unchanged. An `R32G32_SFLOAT` texel is 8 B like an `R16G16B16A16_SFLOAT` one; the readback slot stays 8 B.
- Not measured: macOS (MoltenVK) and Windows, AMD; another scene; a window.

## References

- Item `auto-exposure-fp16-dead-band` (closed by this fix).
- The defect found on Windows on 2026-10-25 (recorded in the item); runs
  `2026-12-03-rtx-3070-ti-photometric-chain.md` and `2026-12-03-rtx-3070-ti-photometric-chain-window-1080p.md` (the
  defect measured).
- `docs/caution-points.md` § *Fixed: the auto-exposure's EMA history was a half float — the meter froze in a frame-rate band*.
