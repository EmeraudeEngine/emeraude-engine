---
id: 2026-12-22-multi-termination-signal-sender
title: Who sent this signal? What Linux and macOS tell a handler, by delivery condition, and when the parent's signal is lost
date: 2026-12-22
kind: measurement
machines:
  - hardware: "Intel Core i9-14900K (24 cores, 32 threads), 128 GB, NVIDIA GeForce RTX 3070 Ti 8 GB"
    os: "Debian 13, Linux 7.2.9+deb13-amd64"
    driver: "nvidia 620.70.10 (no GPU involved)"
  - hardware: "Mac mini (Mac18,5), Apple M6 12 cores, 16 GB unified memory, GPU Apple M6 12-core (Metal 4)"
    os: "macOS 27.2.1 (26B131), Darwin 27.2.0 arm64"
    driver: "MoltenVK 1.4.2 (no GPU involved)"
build: Release
heads:
  emeraude-engine: develop@31e3e0f9 (+ the change this run proves, copied word for word into the test programs)
idle: true
supersedes: []
tags: [signals, shutdown, child-process, macos, linux]
---

# Who sent this signal? What Linux and macOS tell a handler, and when the parent's signal is lost

## Goal

`PlatformSpecific::acceptTerminationFromParentOnly()` lets a child process obey SIGTERM / SIGHUP / SIGINT from its parent
only, by comparing `siginfo_t::si_pid` with the parent's identifier. Is `si_pid` right in every delivery condition, and
can the parent's own signal be ignored or lost?

## Setup

Standalone C / C++ programs (`-O2`, no engine), every process created by the test itself:

- **Sender**: a child records `si_pid`; the parent or an unrelated process sends SIGTERM or SIGHUP; the signal is
  delivered at once, or was blocked then unblocked, or was sent while the child was stopped (SIGSTOP, then SIGCONT).
  100 repetitions per line.
- **Loss**: the engine's handler, word for word, in a child that sleeps, computes, or computes with seven threads. "Lost" =
  the child is still there 300 ms after its parent's SIGTERM.
- **Merge** (Linux): the unrelated process sends at an instant T read on a shared clock, the parent at T + D, both
  spinning; 120 repetitions per delay.
- **Kernel and namespace** (Linux): Ctrl+C on a pseudo-terminal, its closing, a sender outside the child's PID namespace.
- **PID 1** (Linux): the child is the first process of its own PID namespace, as in Chromium's sandbox (`unshare()`, then
  `fork()`), its parent stays outside; then a process it forks into a nested namespace, like the zygote's renderers.

## Results

`si_pid` in the handler:

| Delivery | Linux, parent / stranger | macOS, parent / stranger |
|---|---|---|
| at once | right, 200 / 200 each | right, 200 / 200 each |
| blocked, then unblocked | right, 200 / 200 each | **0**, 200 / 200 each |
| sent while the child was stopped | right, 200 / 200 each | **0**, 200 / 200 each |

| Sent by the system | Linux | macOS (3 runs each) |
|---|---|---|
| Ctrl+C | `si_code` 128 (SI_KERNEL), `si_pid` 0 | `si_code` 0, `si_pid` = the terminal's process |
| terminal closed | `si_code` 128 (SI_KERNEL), `si_pid` 0 | `si_code` 0, `si_pid` = the session leader |
| a process outside the PID namespace | `si_code` 0 (SI_USER), `si_pid` 0 | no such thing |

The parent's SIGTERM lost, macOS, the first version (obey only when `si_pid` is the parent):

| Child | parent alone, or a stranger well before | sent while the child was stopped | stranger and parent at the same instant |
|---|---|---|---|
| sleeping | 0 | all | 119 / 200, then 300 / 500 |
| computing, 1 thread | 0 | all | 0 / 200 |
| computing, 7 threads | 0 | all | 120 / 200, then 326 / 500 |
| total | 0 / 3200 | **1600 / 1600** | |

The adopted version (an unknown sender, 0, is obeyed on macOS only), 200 repetitions per case, macOS:

| Child | parent alone | stranger, then parent | same instant | child stopped, parent, continued |
|---|---|---|---|---|
| sleeping | 0 | 0 | 127 | **0** |
| computing, 1 thread | 0 | 0 | 0 | **0** |
| computing, 7 threads | 0 | 0 | 118 | **0** |

On Linux, 40 repetitions per case: 0 lost in the twelve cases. With a controlled delay, out of 120:

| Parent's SIGTERM after the stranger's | 0 µs | 1 µs | 3 µs | 10 µs | 30 µs | 100 µs |
|---|---|---|---|---|---|---|
| child sleeping | 2 | 78 | 120 | 118 | 117 | 1 |
| child computing | 0 | 87 | 4 | 1 | 1 | 1 |

The parent's signal to a child that is PID 1 of its namespace, Linux, SIGTERM and SIGHUP:

| Handler | Ends |
|---|---|
| Chromium's own (`_exit(128 + signal)`) | exit code 143 / 129, 1 ms |
| the first version (`signal(SIG_DFL)`, then `raise()`) | **never** (killed by the test after 1 s) |
| the adopted version (`_exit(128 + signal)` when the process is PID 1) | exit code 143 / 129, 1 ms; the same in the nested namespace |

The function's own checks (every signal, both senders, stopped, blocked, a process forked after the call, SIGKILL, a
control without the call): 41 / 41 with GCC and with clang on Linux, 38 / 38 with Apple clang 21.0.0 on macOS, 3 runs out
of 3, no compiler diagnostic. (macOS ran the text without the PID 1 case, which does not exist there.)

## Observations

- macOS keeps the sender only while the signal is delivered on the spot. A signal that waits loses it, whoever sent it:
  a filter that ignores an unknown sender ignores the parent too.
- On Linux `si_pid` 0 never is the parent of the same PID namespace: it stays ignored there.
- The kernel drops a signal at its default action when it is for PID 1 of a namespace, a `raise()` included. A handler
  that puts the default action back and raises the signal again ends nothing there.
- Two identical pending signals are one signal (POSIX): the second one brings neither a second call nor its sender. No
  handler can tell; only a SIGKILL after a delay makes the end certain. Chromium does it 2 s after it releases a helper
  (`base::EnsureProcessTerminated()`, and its zygote for the processes it forked).
- The filter does not slow a real helper down: `docs/caution-points.md` § *The system's stop*.

## References

- `docs/caution-points.md` § *The system's stop: termination signals and the Windows end of session*.
- `src/PlatformSpecific/Helpers.hpp`, `acceptTerminationFromParentOnly()`.
