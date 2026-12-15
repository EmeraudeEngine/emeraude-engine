---
id: macos-system-name-derived-from-the-darwin-release
title: macOS — the system name is guessed from the Darwin release and is wrong on macOS 27
status: open
priority: high
scope: src/PlatformSpecific/SystemInfo.mac.cpp
opened: 2026-12-12
tags: [macos, platform, logging]
---

# macOS — the system name is guessed from the Darwin release and is wrong on macOS 27

## Why

A defect: the journal states a wrong OS version. On a Mac mini (Apple M6) running macOS 27.2.1, the start-up report
prints:

```
 - System name : Apple macOS 28.2
```

while `sw_vers` gives `ProductVersion 27.2.1` and `sysctl kern.osrelease` gives `27.2.0` (observed 2026-12-12, during
a peer validation of the MCP token and discovery file, Release build).

`SystemInfo::fetchOSInformation()` reads only `KERN_OSRELEASE` (the Darwin release) and maps it to a marketing version
by a fixed offset: `major + 1` for Darwin ≥ 25 (`src/PlatformSpecific/SystemInfo.mac.cpp:439`), `major - 9` for
Darwin 20–24 (`:445`). The `+ 1` comes from one measurement (Darwin 25.6 = macOS 26.6, 2026-10-05); on this machine
Darwin 27.2 is macOS 27.2.1, so the offset no longer holds. Any fixed mapping will break again: the marketing number
is not a function of the Darwin number.

## What remains

- Read the real product version instead of guessing it: `sysctlbyname("kern.osproductversion", …)` (macOS 10.13.4 and
  later; on this machine it answers `27.2.1`), keep `KERN_OSRELEASE` for `systemVersion` (the Darwin release), and
  drop the offset table. The fallback when the call fails (older systems) is the owner's choice: the current table,
  or "Apple macOS (Darwin <release>)".
- Remove the `sscanf()` flagged by the `FIXME` in the same function while it is open.
- Prove it on the macOS peer: the `System name` line equals `sw_vers -productVersion`.

## ⚠️ Traps

- `sw_vers` and `kern.osproductversion` can report a compatibility version (10.16) to a binary built against an old SDK
  when `SYSTEM_VERSION_COMPAT=1` is set; check that the deployment target in use does not trigger it.

## References

- `src/PlatformSpecific/SystemInfo.mac.cpp` `SystemInfo::fetchOSInformation()`.
