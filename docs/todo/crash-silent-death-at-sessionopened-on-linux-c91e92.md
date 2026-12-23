---
id: crash-silent-death-at-sessionopened-on-linux-c91e92
title: "Crash reports: Silent death at SessionOpened on linux"
status: open
priority: high
scope: src/Core.cpp, src/Vulkan
opened: 2026-10-21
tags: [crash, crash-report-auto, crash-silent-start]
needs: [crash-reports]
---

# Crash reports: Silent death at SessionOpened on linux

> Dropped by the downstream application's crash-report tool: a cause never seen before in the production crash reports.
> **Triage**: confirm it is a defect, give the file a better name, move it to the repository that owns the defect
> (an engine defect goes to `vendors/emeraude-engine/docs/todo/`, …) and rank it. The block between the
> `crash-reports` markers is rewritten at every run, wherever the item went (it is found by its signature line);
> write outside it. Deleting the item closes the cause: a new report of it is then flagged as a regression.

## Why

<!-- crash-reports:begin -->
| | |
|---|---|
| Machines | 15 — per version: 8.0.2 ×1, 8.0.3 ×3, 8.0.4 ×6, 8.0.5 ×5 |
| Reports | 16 (first 2026-10-15, last 2026-12-11) |
| Versions | 8.0.4 ×6, 8.0.5 ×6, 8.0.3 ×3, 8.0.2 ×1 |
| Platforms | linux ×16 |
| OS | Ubuntu 26.04.1 LTS ×4, Arch Linux ×2, Ubuntu 25.10 ×2, CachyOS ×1, Fedora Linux 44 (Workstation Edition) ×1, Fedora Linux 45 (Workstation Edition) ×1, … (5 more) |
| GPU (selected) | unknown ×16 |
| ANGLE backend | default ×14, vulkan ×2 |
| Died at milestone | SessionOpened ×16 |
| Single-instance lock | Acquired ×12, not recorded ×4 |

- **Cause (normalized):** `died at SessionOpened on linux`
- **Where:** no source location
- **Signature:** `c91e92f8acfe6106`

Last error before the death (else the last trace), by number of reports:

- ×3 `Application: Crash report question in 'english' (preferred language: 'en-US').`
- ×3 `CrashReporter: Requesting an upload URL for the crash report 'crash-report-<n>-<n>.zip' from 'https:<path>' (attempt <n>/<n>, ticket #<n>).`
- ×3 `CrashReporter: Session token '<path>' written.`
- ×2 `no journal`
- ×1 `Application: Crash report question in 'portuguese' (preferred language: 'pt-BR').`
- ×1 `Application: The user declined to send the crash report, it stays at '<path>'.`
- ×1 `NetAPIClientService: 'https:<path>' (ticket #<n>) answered HTTP <n> (<n> bytes).`
- ×1 `NetAPIClientService: 'https:<path>' (ticket #<n>) failed: Unreachable.`
- ×1 `VulkanInstanceService: Vulkan Video H.<n> encode extensions detected and enabled (hardware RushMaker path).`

Traces of the main journal (normalized, latest report; around the Fatal trace when there is one):

```
[Core][Success] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::initializeBaseLevel`) ResourcesManagerService service up !
[Core][Success] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::initializeBaseLevel`) UserService service up !
[Core][Success] (vendors/emeraude-engine/src/Core.cpp `EmEn::Core::initializeBaseLevel`) *** Core level created ***
[a line of the downstream application, redacted] (×5)
```

Archives:

- 16 archive(s), in the downstream application's crash-report mirror.
<!-- crash-reports:end -->

## Triage (2026-10-21)

- **Owner**: the engine.
- **Machines**: ≈2 (reports grouped by CPU + RAM + OS fingerprint on 2026-10-21; several reports per machine
  when every launch fails).
- **Reading**: Linux, dies before `CoreStarted` without a Fatal (one report ends on the Vulkan Video H.264 extensions).
- **Next step**: Low volume: read the two journals; wait for the minidumps (W0) if nothing stands out.
- **Plan**: `CrashReport Solucius`, wave W3 — a plan of the downstream application.

## 8.0.3 status (checked 2026-10-21)

**Not addressed.** Nothing in 8.0.3 points at it.

Checked against the changes between 8.0.2 and 8.0.3 in the four repositories (the application 1.1.1 → 1.1.2, engine 1.0.0 → 1.0.1, its kernel 1.3.1 → 1.3.2, its frontend `47cbe7cd9` → `c3ab7b390`); nothing relevant after 8.0.3. Proof only comes from the 8.0.3 reports (plan § 5).

## Journals read (2026-11-11, 4 of 6, 4 machines)

- Ubuntu 26.04 ×2, 24.04, Pop!_OS 24.04. Last engine line: an API client "Calling POST …" without an answer 2,
  "Primary services up !" 1, "*** Core level created ***" 1. **In all 4 the last line is the downstream application's
  own** (its crash reporter 3, its application 1). Adapters: amdgpu alone; i915 + nvidia (hybrid).

## What remains

- Read the journals of the archives counted above (in the downstream application's crash-report mirror).
- Find the defect, reproduce it, fix it where it lives.

## References

- The downstream application's crash-report documentation — what an archive holds, the flight recorder milestones.
- The downstream application's crash-report tool documentation — how this item was produced, how the cause is chosen.
