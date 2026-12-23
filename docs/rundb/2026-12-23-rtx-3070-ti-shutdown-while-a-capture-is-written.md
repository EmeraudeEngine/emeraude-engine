---
id: 2026-12-23-rtx-3070-ti-shutdown-while-a-capture-is-written
title: A shutdown while a capture is being written - a crash every time before, the files finished first after
date: 2026-12-23
kind: ab
machines:
  - hardware: "Intel i9-14900K 24 cores / 32 threads, 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB (+ Intel UHD 770, not selected)"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "Graphics device: 'NVIDIA GeForce RTX 3070 Ti' (Discrete GPU device, vendor 0x10de, device 0x2207), driver 'NVIDIA' (620.70.10), driver version 620.70.10, Vulkan 1.4.357. The ThreadSanitizer launch: the software device, llvmpipe (LLVM 19.1.7, 256 bits)."
build: Release; one launch in Debug, one in Debug with ThreadSanitizer
heads:
  projet-alpha: main@1c5ea7b0
  emeraude-engine: develop@b228d57c (before), the same + this change, uncommitted (after)
  emeraude-base: develop@02a97008
idle: false (up to five instances of the series at a time, the analysis of the lot beside them)
supersedes: []
tags: [crash, shutdown, capture, lifetime, threadpool]
---

# A shutdown while a capture is being written

## Goal

The crash found on Windows the same day (`2026-12-23-rtx-3500-ada-movie-frames-and-default-movie-validation.md`): is its mechanism the one
read in the code, and does `FrameCapture::finish()` end it, with every file written?

## Setup

- The testbed, `--window-less --disable-cef`, each launch with its own configuration and cache folders, the validation layer proven loaded
  (`Insert instance layer "VK_LAYER_KHRONOS_validation"`; not on the ThreadSanitizer launch).
- `default`, 1 s, a capture, then `Core.shutdown()` as soon as the capture has answered.
- **The write held**: gdb, the other threads running meanwhile, longer than the capture's timeout (5 s for a screenshot, 14 s for 8 frames):

  ```
  break <where>
  commands
  silent
  call (int)sleep(9)
  continue
  end
  ```

  `<where>` = `EmEn::Graphics::FrameCapture::writeFiles` (the job runs), or the pool's `Task::invokeSmall< … onFrameSlotRetired … >` (the job
  has left the queue and has not started: a stop still discards it). 17 s for the series of 8.
- **Without the debugger**: `water-world` on an empty cache folder, all the threads, then 4 and 2 (`taskset`), on the code of before.

## Results

| The write is held | Capture | Before | After |
|---|---|---|---|
| at its first line | screenshot | SIGSEGV, 2 of 2 | exit 0, 2 of 2, the PNG written |
| before its start | screenshot | SIGSEGV, 1 of 1 | exit 0, 3 of 3, the PNG written |
| at its first line | `temporalCapture(8)` | SIGSEGV, 1 of 1, no file | exit 0, 1 of 1, 8 PNG and the JSON (8 frames listed) |

- Before, every time: `[VMA] Assertion failed: m_pMetadata->IsEmpty() && "Some allocations were not freed before destruction of this memory
  block!"`, `VUID-vkDestroyDevice-device-05137`, `[VMA] Assertion failed: allocator && allocation && ppData`, then the signal in
  `VmaDeviceMemoryBlock::Map()` ← `Vulkan::Buffer::mapMemory()` ← `FrameCapture::writeFiles()` ← `ThreadPool::worker()`.
- After, every time: `A capture is still being written: waiting for its files...`, 0 `VUID-`, no `[Error]` but the missing microphone.
- Held before its start, the write is done by the shutdown itself: `writeFiles()` ← `FrameCapture::finish()` ← `Renderer::onTerminate()` ←
  `Core::terminate()` (backtrace of one of the three launches).
- Nothing held, after: a screenshot then the shutdown, Release, Debug and ThreadSanitizer: exit 0, 0 report; a series of 24: its files written.
- Without the debugger, before: 6 launches of 6 exit cleanly, the write had ended.

All the PNG files were decoded whole.

## Observations

- An absence of crash proves nothing here: the write takes a fraction of a second on this machine.
- ThreadSanitizer saw the normal path only: the write had ended when the shutdown came.
- Not provoked: a write that FAILS during the shutdown (the error is then logged by `finish()`).
- macOS and Windows were not run with this change.

## References

- `docs/caution-points.md` § *a shutdown while a capture is being written crashed*,
  `docs/subsystems/graphics/10-9b-frame-capture-screenshot-and-temporal-capture.md`, `docs/subsystems/source-tree/09-shutdown-sequence.md`.
