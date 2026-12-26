---
id: long-gpu-passes-stretch-once-after-launch
title: Once per launch, some ten seconds into the first heavy load, every long GPU pass takes up to fifteen times its time
status: open
priority: unranked
scope: Vulkan, Graphics (found on NVIDIA, Linux)
opened: 2026-12-26
needs: [nvidia, quiet-machine]
tags: [gpu, frame-pacing, driver, measurement]
---

# Once per launch, some ten seconds into the first heavy load, every long GPU pass takes up to fifteen times its time

## Why

8 to 13 s after the GPU gets its first heavy load, the frame gets longer for 0.7 to 4 s, then comes back. Seen in every run watched long
enough on an RTX 3070 Ti, driver 620.70.10, Release, 1280 × 720, window-less, by polling `Core.RendererService.getGPUTimings()`:

| Scene | Frame | What grows |
|---|---|---|
| `forest`, engine 150469d0, no fire | 16.5 → 27.6 ms for 0.7 s | clouds 0.9 → 7.3, `RTGIEffect/trace` 1.9 → 5.8 |
| `physics-debug`, one explosion held still | 7.6 → 68 ms for 1.5 s | the volumes' march 4.7 → 65, always in the same steps: 65, 54, 43, 12, 4.7 |
| the same, the march replaced by a constant loop of sines | 22 → 291 ms for 3 s | that loop 19 → 288, 235, 192, 88, 19 |

It is a visible hitch, and it ruins a GPU figure taken in the first twenty seconds of the load.

**It counts from the LOAD, not from the launch, and it comes once** (2026-12-26, five explosions held still, 5 to 7 ms of march):

| Idle before the load | Load, after the launch | The stretch, after the load |
|---|---|---|
| 0 s | 22.0 s | 9.2 to 10.7 s, worst 93 ms |
| 5 s | 27.0 s | 9.7 to 13.6 s, worst 88 ms |
| 20 s | 41.6 s | 10.1 to 11.5 s, worst 92 ms |
| 45 s | 66.6 s | 8.0 to 9.5 s, worst 92 ms |
| 2 s, then the same load twice more, 15 s of rest between | 24.0, 64.2, 104.3 s | first 12.9 to 16.4 s, worst 87 ms; second and third: none in 25 s |

## What is known

- **Not the work of the pass**: the constant loop reads no buffer and no texture. Short passes (denoiser, tone mapping) hardly move.
- **Not another submission of the engine**: counted at the three `vkQueueSubmit()` calls, nothing but the frame's own.
- **Not** CEF (`--disable-cef`), the shadow maps, the frame-rate limit (60 or none), the PCIe bus (12 MB/s), a clock: 1950 MHz and 9501 MHz
  throughout.
- The driver counts the video memory as busy at 100 % during it, in the name of the application's own process, and the power goes DOWN
  (318 → 259 W).
- **Not the power limit nor the temperature**: 275 W just before for 320 W allowed, 64 °C, no slowdown reason reported during it
  (`nvidia-smi`, every 100 ms).
- The journal says nothing at that moment.
- Perhaps the same cause (2026-12-26, `terrain` at 460 m, ray-traced lane, 12 launches): one launch in six stays at 63 to 65 images/s from
  40 to 60 s after the start instead of 70 to 72, at the same clocks, for 267 W instead of 277 to 287. Compare several launches per side,
  never one against one.

## What remains

1. Another Vulkan program with one long pass, on the same machine: does it get it too? If so, it is the driver's or the system's.
2. The same on Windows (an RTX) and after a reboot: the machine had been up for ten days.
3. What the driver does once, that late, under load: a second compilation of the heavy shaders in the background would fit (once, only the
   long passes, no other work of ours). Not proven: try with the driver's shader threads and its disk cache off.
4. If only the engine gets it: bisect what it creates (the RT structures, the profiler's queries, the number of queues: 16 graphics queues are
   created and one is used).

## References

- The measurement rule it imposes meanwhile: load the GPU for 20 s with what is to be measured, THEN measure. Waiting on an idle scene
  only postpones it.
