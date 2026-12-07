---
id: 2026-12-07-rtx-3500-ada-auto-exposure-dead-band-fix
title: The auto-exposure dead band fix on Windows — the meter is the same at ~700 and 48 FPS, where the defect was found
date: 2026-12-07
kind: validation
machines:
  - hardware: "Lenovo laptop, Intel Core i7-13850HX (20 cores, 28 threads), 80 GB, NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 (26H2)"
    driver: "Nvidia 32.0.15.9658"
build: Release
heads:
  projet-alpha: main@24977b16
  emeraude-engine: develop@49936db3
  emeraude-base: develop@5bd2815
idle: true
supersedes: []
tags: [auto-exposure, tone-mapping, precision, metering, frame-rate, windows, msvc]
---

# The auto-exposure dead band fix on Windows

## Goal

The fix of engine 49936db3 (the adaptation history of `ToneMapping` in `R32G32_SFLOAT`) on the platform where the
defect was found (2026-10-25): the noon sky must meter the same capped and uncapped, from noon and from the night sky,
within 1 % (the Linux proof: run `2026-12-06-rtx-3070-ti-auto-exposure-dead-band-fix.md`). Run by the Windows peer
session on the protocol it was sent; recorded here from its report.

## Setup

- MSVC 14.44, Ninja: Release and Debug, 932/932 steps each, exit 0, 0 error, 0 `warning C`, 0 `LNK`. Built in detached
  worktrees at the heads above (the shared checkouts were left on their own branch, untouched).
- `--load-demo sky-lab --demo-options time-of-day=<12 | 22> --window-less`, the validation layer requested and proven
  loaded, the wave audio driver ("OpenAL Soft on Wave File Writer"), the testbed's test-instance switches, one instance
  at a time. Two settings copies differing by `Core/Video/FrameRateLimit` only (0 and 48); against the machine's own
  file, `Core/Video/VulkanDevice/ForceGPU` pinned to the NVIDIA GPU (284 keys compared).
- Per launch, after "successfully loaded" (3 to 4 s): 15 s; the frame rate from `renderedFrame` over 8 s; five readings
  of `metering.meteredLuminance` one second apart ("start"); a night start then
  `Core.SceneManagerService.CelestialClock.setTimeOfDay(SkyLabSun0, SkyLabSunClock, 0.5)`; 25 s; the frame rate again;
  ten readings ("noon"); `Core.shutdown()`.
- GPU line: "Graphics capable physical device selected: NVIDIA RTX 3500 Ada Generation Laptop GPU (FORCED)", driver
  "Nvidia 32.0.15.9658", loader instance version 1.4.363.

## Results

| Launch | Start | FPS (start / noon) | Meter at the start (nits) | Meter at noon, mean of ten (nits) |
|---|---|---|---|---|
| a | 12:00 | 748.0 / 718.4 | 5 355.332-5 355.367 | 5 355.528 (5 355.525-5 355.531) |
| b | 12:00, cap 48 | 47.4 / 47.3 | 5 355.760 | 5 355.760 (every reading) |
| c | 22:00 → 12:00 | 715.8 / 678.5 | 2.3786e-4 | 5 355.478 (5 355.413-5 355.510) |
| d | 22:00 → 12:00, cap 48 | 47.5 / 47.5 | 2.3788e-4 | 5 355.760 (every reading) |

The four noon means span 5 355.478 to 5 355.760 nits: **0.0053 %**. The clock's answer to the switch: `Celestial
clock 'SkyLabSunClock' moved to time of day 0.500000 (sun at 45.000000°).` Every launch: exit 0, the layer inserted
(`Insert instance layer "VK_LAYER_KHRONOS_validation"`), 0 `VUID-` (stdout, stderr, the journal), no `Recording
started`, one `[Error]` on stderr: `There is no audio input device on the system!` (the wave driver's mode). No
screenshot: the captures folder identical before and after.

## Observations

- **The meter no longer depends on the frame rate where the defect was found.** The absolute value is the RTX 3070
  Ti's (5 355.76 at 48 FPS on both: the same lighting lane).
- **A residue of the same mechanism, in float32**: uncapped (~700 FPS) the meter still creeps up 40 s after the load or
  the switch and sits 0.23 to 0.28 nits below the capped value (−4e-5 relative); Linux shows the same at ~720 FPS
  (5 355.13-5 355.25 against 5 355.76). Float32's spacing near ln L = 8.6 is 2^-20: at ~700 FPS the EMA's step rounds
  to nothing once the gap falls under ~1e-4 relative, about 0.0002 EV. Negligible; recorded.
- Not measured: a window, another scene, the Intel iGPU of this machine.

## References

- Run `2026-12-06-rtx-3070-ti-auto-exposure-dead-band-fix.md` (the Linux proof); run
  `2026-12-07-apple-m6-auto-exposure-dead-band-fix.md` (macOS).
- `docs/caution-points.md` § *Fixed: the auto-exposure's EMA history was a half float — the meter froze in a frame-rate band*.
