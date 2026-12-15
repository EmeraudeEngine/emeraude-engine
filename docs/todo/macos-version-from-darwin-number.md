---
id: macos-version-from-darwin-number
title: SystemInfo reports the wrong macOS version (derived from the Darwin number)
status: open
priority: high
scope: src/PlatformSpecific/SystemInfo.mac.cpp (SystemInfo::fetchOSInformation)
opened: 2026-12-14
tags: [macos, platform, defect]
---

# SystemInfo reports the wrong macOS version (derived from the Darwin number)

## Why

`SystemInfo::fetchOSInformation()` reads `KERN_OSRELEASE` (the Darwin kernel version) and computes the macOS version
from it: `major - 4` (Mac OS X), `major - 9` (macOS 11 to 15), `major + 1` from Darwin 25. Apple does not keep a fixed
offset between the two numbers:

| Darwin (`uname -r`) | macOS (`sw_vers`) | Reported | Measured |
|---|---|---|---|
| 25.6 | 26.6 | 26.6 (correct) | 2026-10-05 |
| 27.2.0 | 27.2.1 | **28.2** (wrong) | 2026-12-14, Apple M6 |

The Darwin minor is not the macOS minor either, and the patch number is dropped. Every log header, crash report and
diagnostic that prints the OS name is wrong on the current macOS. Reported by a downstream session on 2026-12-13,
checked against the machine on 2026-12-14.

## What remains

- Read the product version directly: `sysctlbyname("kern.osproductversion", …)` (available since macOS 10.13.4;
  answers e.g. `27.2.1`), keep `KERN_OSRELEASE` for `systemVersion` (the kernel). No offset table.
- Replace the `sscanf()` (the file's own FIXME) while there: `std::from_chars` on the bounded buffer.
- Proof: the macOS peer's log line shows the `sw_vers` product version on the current macOS.

## ⚠️ Traps

- Apple has answered a compatibility version to processes linked against an older SDK before (`10.16` instead of
  `11` under `SYSTEM_VERSION_COMPAT`); whether the year-numbered versions do the same is UNVERIFIED. Check the value on
  the peer with the engine's real build, and say what was seen in the comment.

## References

- `src/PlatformSpecific/SystemInfo.mac.cpp`, `SystemInfo::fetchOSInformation()` (the 2026-10-05 NOTE about Darwin 25).
