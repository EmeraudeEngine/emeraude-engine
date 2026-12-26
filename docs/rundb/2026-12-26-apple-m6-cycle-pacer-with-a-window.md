---
id: 2026-12-26-apple-m6-cycle-pacer-with-a-window
title: CyclePacer on Apple M6 with a window - the fast cores, the pace, a resize, a pause and a stop
date: 2026-12-26
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4), screen 3840x2160 at 60 Hz"
    os: "macOS 27.3.1 (26C91)"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b03020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357; system driver com.apple.AGXG18G 363.5.5"
build: Release
heads:
  projet-alpha: main@d9fcc0d6
  emeraude-engine: before = develop@a7e7ca1c; after = a7e7ca1c + the CyclePacer change, received as a patch
  emeraude-base: develop@bff6350
  projet-alpha.data: main@4972705
idle: true (nothing else running, the session unlocked during every launch)
supersedes: []
tags: [macos, scheduler, threads, logic-thread, time-constraint, qos, pace, window, validation]
---

# CyclePacer on Apple M6 with a window

## Goal

The run `2026-12-26-apple-m6-cycle-pacer` had no window. Whether the result is the same with one on the screen.

## Setup

- The builds of that run. No validation layer. The pace with the recorder of the start of each cycle (trial code, not committed), the rest without it.
- A window of 1280x752 points with its title bar, scale 2: a framebuffer of 2560x1440. Vertical sync on. The window read every 2 s: on the screen, no other window above
  it, the application in front, except at the first reading of most launches (not open yet) and at one reading of "before 1" (visible, not in front).

## Results

`balls-of-steel` with `balls=10000,lighting=false`, alternated, after one short launch not kept:

| Launch | Fast, range (median) | Instructions, G/s | Cycle, median / worst | Images/s |
|---|---|---|---|---|
| before 1 | 0-6 % (0) | 2.7 | 985 / 1023 ms | 60.0 |
| after 1 | 97 % (97) | 13.9 | 145 / 219 ms | 60.0 |
| before 2 | 0-23 % (0) | 2.7 | 937 / 993 ms | 60.0 |
| after 2 | 97 % (97) | 14.0 | 150 / 227 ms | 60.0 |

`city`, 30 s, 1799 gaps between two cycles, mean 16.6667 ms, after one short launch not kept:

| Launch | Standard deviation | Shortest | Longest | Images/s | Cycles/s |
|---|---|---|---|---|---|
| after 1 | 0.0061 ms | 16.645 ms | 16.688 ms | 23.7 | 60.03 |
| before 1 | 0.0033 ms | 16.654 ms | 16.679 ms | 23.7 | 59.97 |
| after 2 | 0.0060 ms | 16.647 ms | 16.685 ms | 23.6 | 60.00 |

`game-logic`, after, one launch: `Core.WindowService.resize(1000, 600)`, read back as 1000x600 with a framebuffer of 2000x1200; then 60.01 cycles/s, a pause of 10 s at 0.00,
then 58.64, 59.99, 59.97, 59.06, 59.06 second by second. `Core.shutdown()`: exit 0 in 0.38 s.

The nine launches: exit 0, 0 `[Error]`, `Log file closed properly`, no warning of the pacer.

## Observations

- The same result as without a window.
- The images per second of `balls-of-steel` are those of the screen (60 Hz): they say nothing of the 3.5 % seen without a window.
- `city` draws 24 images per second here, against 73 without a window, on both sides: the picture has four times the pixels.
- `city` was ready after 14 to 15 s with a window, on both sides, against 5 to 6 s without. Not looked into.
- Not run: moving the window.

## References

- Runs `2026-12-26-apple-m6-cycle-pacer`, `2026-12-26-apple-m6-logic-thread-policies`.
