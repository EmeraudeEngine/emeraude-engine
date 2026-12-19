---
id: 2026-12-20-uhd-raptor-lake-resize-storm-windows-build
title: The Windows build of the Intel resize-hang report (2026-10-14), read from the OS's update history
date: 2026-12-20
kind: validation
machines:
  - hardware: "Laptop, Intel Core i7-13850HX (20 cores, 28 threads), 80 GB, Intel UHD Graphics (Raptor Lake-S mobile) + NVIDIA RTX 3500 Ada Generation Laptop GPU 12 GB"
    os: "Windows 11 Pro 26H2, build 26300 (revision 26300.10251 on 2026-12-19)"
    driver: "n/a (no run: the OS's own update history was read)"
build: n/a
heads: {}
idle: true
supersedes: []
tags: [intel, windows, resize, hang, os-version, correction, peer]
---

# The Windows build of the Intel resize-hang report (2026-10-14), read from the OS's update history

## Goal

Run `2026-12-19-uhd-raptor-lake-resize-storm-report-heads` says the Windows build of the report's day "was never
recorded", and lists a changed Windows among the possible explanations of the gap between the report and the replay.
This file adds what the OS's own history says about that build. Read by the Windows peer session, recorded here by the
owning session from its report.

## Setup

- The engine journal does not record the OS version, and no journal from October survives on the machine.
- Read instead: Windows' own installation and update history (no command line recorded in the report).

## Results

Exact lines of the peer's report:
- "26H2 build 26300 installed 2026-10-09, so the BASE build was the same;"
- "KB5121794 installed on 2026-10-14 itself, then KB5135565, KB5137299 (2026-12-09) and KB5143579 (2026-12-11)."
- "Today's revision is 26300.10251; that of 2026-10-14 is unknown."

## Observations

- The earlier run stays true as written (the build of the report was not recorded), but "Windows changed" now means
  cumulative updates on the same base build, not another build. KB5121794 was installed on the report's day itself;
  whether before or after the hang is unknown.
- It does not change the conclusion: the hang is not reproducible on the report's heads, and a new hang on Intel
  during a resize is a new finding.

## References

- Run `2026-12-19-uhd-raptor-lake-resize-storm-report-heads` (the replay, unchanged).
- Vulkan doc 12, § History — the Intel iGPU hard hang of a resize storm.
