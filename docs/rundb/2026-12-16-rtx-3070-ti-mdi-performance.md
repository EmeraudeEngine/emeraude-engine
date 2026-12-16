---
id: 2026-12-16-rtx-3070-ti-mdi-performance
title: What multi-draw indirect saves on the unlit opaque list — CPU and GPU, 1000 to 10000 objects
date: 2026-12-16
kind: ab
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9"
    driver: "Graphics adapters (operating system): 2 | 'GA102 [GeForce RTX 3070 Ti]' (vendor 0x10de, device 0x2207, driver nvidia 620.70.10)"
build: Release
heads:
  projet-alpha: main@6e6cec07
  emeraude-engine: develop@ff2f69e1
  emeraude-base: develop@e2597dc
idle: true
supersedes: []
tags: [mdi, multi-draw-indirect, performance, cpu, render-thread, ab]
---

# What multi-draw indirect saves on the unlit opaque list — CPU and GPU, 1000 to 10000 objects

## Goal

The rebuilt multi-draw indirect (engine `40e5777e`, graphics doc 26-17) was proven correct on three OS, but its gain was
never measured. Question: with MDI on, does the frame cost less CPU on the rendering thread, less GPU, or more frames?

The engine head `ff2f69e1` differs from `40e5777e` by documentation only: the binary is the one built at `40e5777e`
(`cmake --build` answered `ninja: no work to do.`).

## Setup

- `balls-of-steel --demo-options balls=<N>,lighting=false`: every ball goes to the unlit opaque list, the one MDI batches.
- A settings copy of the user's file. Changes:
  - `Core/Graphics/MDI/Enabled` false / true;
  - `Core/Graphics/GPUProfiler/Enabled` true on both sides;
  - `Core/Video/EnableVSync` false and `Core/Video/FrameRateLimit` 0;
  - for the control series, `Core/Graphics/PostProcessing/LightingLane` `ScreenSpace`. Otherwise `Auto`, which
    resolves to the ray-traced lane on this card.
- Launch:
  - `--window-less` (1280×720), `--disable-settings-autosave`, own `--enable-log`;
  - ports 7780 / 17779;
  - **no validation layer** (`--set-vk-layers=`, performance);
  - sound into OpenAL Soft's wave writer;
  - under `systemd-run --user --scope -p MemoryMax=8G -p MemorySwapMax=0`.
- Per launch:
  1. 60 s after "successfully loaded";
  2. `targetActiveScene()`, `Act.setPosition(0, 126, 128)`, `Act.lookAt(0, 0, 0)`. This pose is inside the scene
     boundary; read back as (0, 126, 127.75);
  3. 5 s, then `getGPUTimings(reset)`;
  4. a 10 s wall-clock window, read at both ends: `renderedFrame` (`getFrameDiagnostics()`), and each thread's
     on-CPU time (`/proc/<pid>/task/<tid>/schedstat`, ns);
  5. after the window: `getGPUTimings()` averages, `getMDIStats()`.
- The threads are unnamed. `Core::run()` starts the logic thread, then the rendering thread: the two busiest threads
  have consecutive TIDs, the lower one is logic.
- One instance at a time, in the order off, on, off, on, off, on per ball count (3 pairs; the ScreenSpace control:
  2 pairs). The machine was otherwise idle: load average 0.8 to 2.8 during the series (the instance itself included).

## Results

Each cell lists the launches in order. "Render CPU" is the rendering thread's on-CPU time divided by the frames of
the window.

| Balls | MDI | Draws (indirect) | FPS | Render CPU ms / frame | GPU ScenePass ms | GPU frame ms |
|---|---|---|---|---|---|---|
| 1000 | off | — | 541.5, 540.8, 538.4 | 0.606, 0.603, 0.599 | 0.193, 0.195, 0.194 | 1.816, 1.820, 1.827 |
| 1000 | on | 638, 580, 614 in 1 call | 542.0, 540.9, 541.1 | 0.627, 0.599, 0.614 | 0.192, 0.188, 0.190 | 1.819, 1.818, 1.821 |
| 5000 | off | — | 313.1, 312.4, 317.9 | 3.194, 3.198, 3.145 | 0.433, 0.435, 0.434 | 2.165, 2.170, 2.172 |
| 5000 | on | 4443, 4459, 4457 in 1 call | 312.2, 309.6, 310.3 | 3.195, 3.222, 3.222 | 0.409, 0.412, 0.410 | 2.147, 2.156, 2.139 |
| 10000 | off | — | 111.9, 111.7, 111.0 | 8.933, 8.954, 9.009 | 0.974, 1.021, 1.008 | 3.357, 3.435, 3.429 |
| 10000 | on | 9958, 9957, 9962 in 1 call | 110.8, 113.5, 111.6 | 9.021, 8.812, 8.962 | 0.933, 0.873, 0.931 | 3.345, 2.857, 3.356 |
| 10000, ScreenSpace | off | — | 187.9, 186.4 | 5.322, 5.366 | 0.776, 0.771 | 2.498, 2.456 |
| 10000, ScreenSpace | on | 9939, 9956 in 1 call | 188.0, 186.0 | 5.319, 5.374 | 0.722, 0.723 | 2.435, 2.443 |

In every launch:
- individual draws: 2 with MDI on;
- the rendering thread ran 1000 ms per second (1000 balls: about 330);
- the logic thread ran 955 to 964 ms per second from 5000 balls on (1000 balls: 457 to 501);
- 0 `VUID-` (no layer loaded: nothing to count), exit 0;
- one `[Error]`, the wave writer's (no audio input device).

## Observations

- **No CPU gain.** The rendering thread costs the same with MDI on and off at every count, and on both lanes:
  - `Auto`, 10000: 8.97 against 8.93 ms per frame;
  - `ScreenSpace`, 10000: 5.34 against 5.35.

  At 10000 balls, that thread is saturated (one core) and sets the frame rate, which MDI does not change either. The
  per-object draw recording that MDI removes is a small part of what the rendering thread spends per object. Part of
  that cost is the ray-traced lane: `ScreenSpace` takes 3.6 ms per frame off it at 10000 objects. The rest is not
  attributed: this machine forbids `perf` (`perf_event_paranoid` 3).
- **A small GPU gain**, which grows with the object count. On the ScenePass:
  - 1000 balls: −2 %;
  - 5000 balls: −5.5 %;
  - 10000 balls: −9 % (1.00 → 0.91 ms), and −6.6 % on `ScreenSpace` (0.773 → 0.722 ms).

  It is invisible in the frame rate here, because the frame is CPU-bound from 5000 balls on.
- **The logic thread is saturated from 5000 resting balls on.** That is unrelated to MDI and not investigated here.
  Engine item `physics-body-pinned-on-the-boundary-never-sleeps` describes balls that never sleep on this demo.
- What it means for MDI: extending it to the lit lists would not, by itself, relieve the CPU. The per-object work
  outside the draw call dominates. To measure next: where the rendering thread spends its 5 to 9 ms with a profiler.

## References

- Graphics doc 26-17 (multi-draw indirect).
- Earlier runs: `2026-12-16-rtx-3070-ti-mdi-regular-programs` (correctness), `2026-12-16-multi-mdi-regular-programs-validation`
  (macOS and Windows).
- Items: `lit-lists-drawn-per-batch-without-mdi`, `indirect-draw-batching`,
  `physics-body-pinned-on-the-boundary-never-sleeps`.
