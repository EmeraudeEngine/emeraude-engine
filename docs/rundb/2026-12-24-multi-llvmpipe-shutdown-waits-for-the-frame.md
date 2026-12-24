---
id: 2026-12-24-multi-llvmpipe-shutdown-waits-for-the-frame
title: On llvmpipe a shutdown waits for the frame in progress, up to 36 s; the ray-query fault is still in Mesa 26
date: 2026-12-24
kind: test-series
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "llvmpipe (LLVM 19.1.7, 256 bits), Mesa 26.2.8 and 26.3.3 (built from source); the NVIDIA driver"
build: Release (with -g1)
heads:
  projet-alpha: main@82c34272
  emeraude-engine: develop@3c860f77
  emeraude-base: develop@62d4f48
idle: false (one to four instances at a time; another instance ran beside the last seconds of the RTX and of two llvmpipe runs)
supersedes: []
tags: [llvmpipe, vulkan, ray-tracing, shutdown, crash]
---

# On llvmpipe a shutdown waits for the frame in progress

## Goal

`2026-12-24-multi-llvmpipe-acceleration-structure-sort.md` noted that `animation-debug` on Mesa 26.3.3 "did not answer the shutdown in
2 runs of 3 (killed)". Hang or slow frame, engine or driver?

## Setup

`--window-less --disable-cef`, caches and a settings copy of their own, `LP_NATIVE_VECTOR_WIDTH=256`, `LP_NUM_THREADS` 8 (6 for the four
variants), `LightingLane` `Auto`. `Core.shutdown()` after 25 to 55 s, then a wait of up to 420 s (30 s in the earlier run). gdb stacks
and the CPU time of every thread while waiting. The GPU profiler on and the validation layer off in the 8.7 s run, the variants, the screen-space
and the RTX runs; the layer on in the others, 0 `VUID-`.

## Results

`animation-debug`, seconds from `Core.shutdown()` to the end of the process, exit 0 every time:

| Device | Runs | Seconds |
|---|---|---|
| Mesa 26.3.3, ray-traced lane, 2 to 4 instances | 5 | 6.9, 7.0, 8.7, 17.6, 22.9 |
| Mesa 26.3.3, ray-traced lane, 4 instances | 4 | 3.7, 12.4, 29.5, 36.1 |
| Mesa 26.3.3, variants: all effects / no indirect diffuse nor reflections / no ambient occlusion nor contact shadows | 3 | 23.0 / 5.7 / 1.6 |
| Mesa 26.2.8, ray-traced lane | 1 | 4.9 |
| Mesa 26.3.3, screen-space lane | 1 | 0.5 |
| NVIDIA GeForce RTX 3070 Ti, ray-traced lane | 1 | 0.5 |

- The wait is one frame: `logicsTask : 35993.8 ms` for the 36.1 s, `22679.3 ms` for the 22.9 s. The `llvmpipe-N` threads are busy meanwhile.
- The rendering thread: `Renderer::renderFrame()` > `SwapChain::present()` > `Queue::submit()` > `vk_queue_submit()` >
  `vk_queue_submit_move_binary_waits_to_temps()` > `lvp_pipe_sync_wait()`, no timeout.
- The main thread: `Stage::unloadActiveAct()`, in the exclusive access of `Scenes::Manager::disableActiveScene()`.
- The RTX 3070 Ti: the longest `Frame` of each 4 s stayed at 16 to 19 ms over the first 36 s, one at 42.5 ms: no growth.

SIGSEGV, before or during the shutdown:

| Scene | Device | Dead |
|---|---|---|
| `sponza` | Mesa 26.3.3 | 2 of 2 |
| `sponza` | Mesa 26.2.8 | 1 of 1 |
| `animation-debug` | Mesa 26.3.3 | 2 of 15 (the variant without the irradiance probes once, every effect on once) |

`sponza` under gdb: `vpgatherqd %xmm9,0x0(,%ymm7,1),%xmm6` in the thread `llvmpipe-4`.

## Observations

- Not a hang: 15 shutdowns of 15 ended by themselves. The earlier script killed the process 30 s after the request.
- The driver's `vkQueueSubmit()` waits until the batch signalling a binary semaphore was executed (Mesa, `vk_queue.c`, the threaded
  submission; the same code in 26.2.8 and 26.3.3). A hardware driver returns at once.
- The earlier line "`sponza`: clean exit on 26.3.3" was one run: the fault of 2026-11-16 is still there.
- `getStatus()` answered an average frame time of `5.99376e+10 ms`: `Statistics::RealTime::stop()` without its `start()` on the first
  frame (emeraude-base `docs/caution-points.md`, § `Statistics::CPUTime`).
- NOT explained: why some ray-traced frames take ten times longer than others. NOT captured: where `animation-debug` died.

## References

- `docs/caution-points.md` § *The software device (llvmpipe, Mesa 25.0.7) gives a ray-query hit the identity of another instance*.
- `2026-12-24-multi-llvmpipe-acceleration-structure-sort.md`.
