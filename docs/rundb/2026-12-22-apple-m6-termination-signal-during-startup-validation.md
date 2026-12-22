---
id: 2026-12-22-apple-m6-termination-signal-during-startup-validation
title: A termination signal during the start-up on macOS — 10 stops out of 10 complete, the refused start-up only logged
date: 2026-12-22
kind: validation
machines:
  - hardware: "Mac mini, Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.2.1"
    driver: "Graphics device: 'Apple M6' (Integrated GPU device, vendor 0x106b, device 0x1b02020a), driver 'MoltenVK' (1.4.2), driver version MoltenVK 1.4.2, Vulkan 1.3.357."
build: Release
heads:
  projet-alpha: main@9a1951fb
  emeraude-engine: develop@e9165cf7
  emeraude-base: develop@5eec24e
idle: true
supersedes: []
tags: [signals, shutdown, startup, cef, peer]
---

# A termination signal during the start-up, on macOS

## Goal

Does the fix proven on Linux (`2026-12-22-rtx-3070-ti-termination-signal-during-startup.md`) hold on macOS, whose figures
of before were: SIGHUP and SIGINT lost, SIGTERM an abrupt exit 0? Run by the macOS peer session, recorded from its report.

## Setup

- Release and Debug arm64 trees at the heads above: 0 error, 0 warning.
- One process per run, `--window-less`, a new CEF cache each time, test ports. The signal leaves 0.1 to 0.6 ms after the
  line `Core level execution started !`, to the application alone ("app") or to it and its four helpers of that moment
  ("tree": GPU, network, storage, MacNotificationProvider; the renderer does not exist yet).

## Results

Durations from the signal: "started" = `The application successfully started.`, "end" = the process gone.

| Run | Target | Exit | Started | End | `CefShutdown() took` |
|---|---|---|---|---|---|
| `default`, SIGTERM | app | 0 | 0.181 s | 0.717 s | 34.6695 ms |
| `default`, SIGTERM | tree | 0 | 0.147 s | 0.699 s | 23.4802 ms |
| `default`, SIGHUP | app | 0 | 0.145 s | 0.688 s | 27.4668 ms |
| `default`, SIGHUP | tree | 0 | 0.131 s | 0.687 s | 24.4831 ms |
| `default`, SIGINT | app | 0 | 0.144 s | 0.699 s | 26.2887 ms |
| `default`, SIGINT | tree | 0 | 0.147 s | 0.694 s | 19.2447 ms |
| `default`, SIGHUP, validation layer | app | 0 | 0.147 s | 0.705 s | 24.6348 ms |
| `city`, SIGHUP | app | 0 | 5.776 s | 7.822 s | 23.432 ms |
| `default`, SIGINT twice, 104 ms apart | app | 0 | 0.149 s | 0.692 s | 18.9346 ms |
| `default`, SIGHUP twice, 110 ms apart | app | 0 | 0.151 s | 0.691 s | 19.3735 ms |

- The ten runs print the four lines of a complete stop. No process nor application clone left 3 s later, 0
  `GPU process exited unexpectedly`; the four helpers outlive the signal until the stop.
- Validation run: `Insert instance layer "VK_LAYER_KHRONOS_validation"`, 0 `VUID-`.
- A start-up refused for the driver, SIGHUP 0.6 ms after `Vulkan layer search path`: exit 97 in 0.050 s, the refusal
  25.4 ms after the signal, `[Core][Info] The system requested the stop (SIGHUP) : the refused startup is only logged.`,
  `CefShutdown() took 19.1907 ms`, journal closed. No alert: deduced from the 50 ms, the screen was not looked at.
- Analysis of the touched files: clang-tidy 4 TUs, 0 on the changed lines; cppcheck 4 TUs, 0; include-what-you-use 2
  files, both as before the lot: `TerminationSignals.posix.cpp` + `<sys/signal.h>`; `Core.startup.cpp` + `<string_view>`,
  − `<ranges>` (the same request on the version of before).

## Observations

- 3 of the 10 stops log `[Error]` lines for resources still loading when the stop comes, without any effect on it:
  `The thread pool refused the manual creation of 'SpriteMaterialexplosion005' (stopping): it failed.`
- The launches are Release ones; Debug was built only.

## References

- `docs/caution-points.md` § *The system's stop*; `docs/subsystems/source-tree/09-shutdown-sequence.md`.
