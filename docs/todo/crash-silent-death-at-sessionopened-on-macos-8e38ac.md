---
id: crash-silent-death-at-sessionopened-on-macos-8e38ac
title: "Crash reports: Silent death at SessionOpened on macos"
status: open
priority: high
scope: unknown
opened: 2026-11-10
tags: [crash, crash-report-auto, crash-silent-start]
needs: [crash-reports]
---

# Crash reports: Silent death at SessionOpened on macos

> Dropped by the downstream application's crash-report tool: a cause never seen in its production crash reports.
> The block between the `crash-reports` markers is rewritten at every run of that tool (found by its signature line, names of the application redacted); write outside it.

## Why

<!-- crash-reports:begin -->
| | |
|---|---|
| Machines | 2 — per version: 8.0.3 ×1, 8.0.4 ×1 |
| Reports | 4 (first 2026-11-03, last 2026-11-17) |
| Versions | 8.0.3 ×3, 8.0.4 ×1 |
| Platforms | macos ×4 |
| OS | Apple macOS 26.6 ×3, Apple macOS 15.6 ×1 |
| GPU (selected) | unknown ×4 |
| ANGLE backend | metal ×4 |
| Died at milestone | SessionOpened ×4 |
| Single-instance lock | not recorded ×3, Acquired ×1 |

- **Cause (normalized):** `died at SessionOpened on macos`
- **Where:** no source location
- **Signature:** `8e38aca565b2976d`

Last error before the death (else the last trace), by number of reports:

- ×2 `Application: A global preference has been changed !`
- ×1 `Application: A request context preference has been changed !`
- ×1 `[a line of the downstream application, redacted]`

Traces of the main journal (normalized, latest report; around the Fatal trace when there is one):

```
[ResourcesManagerService][Success] (vendors/emeraude-engine/src/Resources/Manager.cpp `EmEn::Resources::Manager::onInitialize`) Geometry manager service up !
[ResourcesManagerService][Success] (vendors/emeraude-engine/src/Resources/Manager.cpp `EmEn::Resources::Manager::onInitialize`) Skeleton manager service up !
[Core][Success] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::initializeBaseLevel`) ResourcesManagerService service up !
[Core][Success] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::initializeBaseLevel`) UserService service up !
[Core][Success] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::initializeBaseLevel`) *** Core level created ***
[a line of the downstream application, redacted] (×3)
```

Archives:

- 4 archive(s), in the downstream application's crash-report mirror.
<!-- crash-reports:end -->

## Triage (2026-11-10)

- **Owner**: the engine, like its Windows and Linux siblings (`476d7f`, `c91e92`). 1 machine, 8.0.3.

## Journal read (2026-11-11, 1 of 1, 8.0.3)

- The last engine line is "*** Core level created ***" (after the full resource container list); **the last line is
  the downstream application's own**.

## What remains

- See the triage above; the journals stay in the downstream application's crash-report mirror.

## References

- The downstream application's crash-report documentation — what an archive holds, the flight recorder milestones.
- The downstream application's crash-report tool documentation — how this item was produced, how the cause is chosen.
