---
id: crash-joystick-connected-with-a-null-name-01dd63
title: "A game controller that vanishes while it is being connected crashes the trace of its name"
status: open
priority: high
scope: src/Input/Manager.cpp
opened: 2026-12-23
tags: [crash, crash-report-auto]
---

# A game controller that vanishes while it is being connected crashes the trace of its name

> Dropped by the downstream application's crash-report tool: a cause seen in its production crash reports.
> The block between the `crash-reports` markers is rewritten at every run of that tool (found by its signature line,
> names of the application redacted); write outside it. Deleting the item closes the cause: a new report of it from a
> newer version is then flagged as a regression.

## Why

<!-- crash-reports:begin -->
| | |
|---|---|
| Machines | 4 — per version: 8.0.4 ×1, 8.0.5 ×3 |
| Reports | 6 (first 2026-12-04, last 2026-12-18) |
| Versions | 8.0.5 ×5, 8.0.4 ×1 |
| Platforms | windows ×6 |
| OS | Windows 11 Pro ×4, Windows 11 Home ×2 |
| GPU (selected) | NVIDIA GeForce RTX 4060 Ti (driver 621.40) ×2, NVIDIA GeForce RTX 4070 Laptop GPU (driver 621.47) ×2, NVIDIA GeForce RTX 5060 (driver 621.14) ×1, NVIDIA GeForce RTX 5070 (driver 617.42) ×1 |
| ANGLE backend | d3d11 ×6 |
| Died at milestone | ApplicationStarted ×6 |
| Single-instance lock | Acquired ×6 |

- **Cause (normalized):** `EXCEPTION_ACCESS_VIOLATION_READ in the browser process: strlen < std::operator<<<std::char_traits<char> >(std::basic_ostream<char,std::char_traits<char> >&, char const*) < EmEn::Input::Manager::processJoystickEvent`
- **Where:** `src/appcrt/string/amd64/strlen.asm:76` — `strlen`
- **Signature:** `01dd63c4b20e4ab4`

Last error before the death (else the last trace), by number of reports:

- ×6 `browser process, then the run died at ApplicationStarted`

Traces of the main journal (normalized, latest report; around the Fatal trace when there is one):

```
[InputManagerService][Info] (vendors/emeraude-engine/src/Input/Manager.cpp `EmEn::Input::Manager::processJoystickEvent`) Game device #<n> disconnected!
[InputManagerService][Info] (vendors/emeraude-engine/src/Input/Manager.cpp `EmEn::Input::Manager::processJoystickEvent`) Joystick 'DualSense Edge Wireless Controller' (GUID:030000004c050000f20d000000000000) connected at slot #<n> !
[InputManagerService][Info] (vendors/emeraude-engine/src/Input/Manager.cpp `EmEn::Input::Manager::processJoystickEvent`) Game device #<n> disconnected!
[InputManagerService][Info] (vendors/emeraude-engine/src/Input/Manager.cpp `EmEn::Input::Manager::processJoystickEvent`) Joystick 'DualSense Edge Wireless Controller' (GUID:030000004c050000f20d000000000000) connected at slot #<n> !
[InputManagerService][Info] (vendors/emeraude-engine/src/Input/Manager.cpp `EmEn::Input::Manager::processJoystickEvent`) Game device #<n> disconnected!
[InputManagerService][Info] (vendors/emeraude-engine/src/Input/Manager.cpp `EmEn::Input::Manager::processJoystickEvent`) Joystick 'DualSense Edge Wireless Controller' (GUID:030000004c050000f20d000000000000) connected at slot #<n> !
[InputManagerService][Info] (vendors/emeraude-engine/src/Input/Manager.cpp `EmEn::Input::Manager::processJoystickEvent`) Game device #<n> disconnected! (×2)
```

Native stacks of the latest report (minidumps, crashing thread; `?` = guessed by stack scanning):

```
EXCEPTION_ACCESS_VIOLATION_READ in the browser process
 0   Emeraude.dll!strlen() [src/appcrt/string/amd64/strlen.asm:76]
 1   Emeraude.dll!std::operator<<<std::char_traits<char> >(std::basic_ostream<char,std::char_traits<char> >&, char const*) [__msvc_ostream.hpp:770]
 2   Emeraude.dll!EmEn::Input::Manager::processJoystickEvent(int, int) [vendors/emeraude-engine/src/Input/Manager.cpp:714]
 3   Emeraude.dll!deviceCallback(DIDEVICEINSTANCEW const*, void*) [vendors/emeraude-engine/dependencies/glfw/src/win32_joystick.c:485]
 4   dinput8.dll + 0x00000000000024c4
 5 ? USER32.dll + 0x0000000000017d73
 6 ? Emeraude.dll!_glfwDetectJoystickConnectionWin32() [vendors/emeraude-engine/dependencies/glfw/src/win32_joystick.c:541]
 7 ? Emeraude.dll!helperWindowProc(HWND__*, unsigned int, unsigned long long, long long) [vendors/emeraude-engine/dependencies/glfw/src/win32_init.c:326]
 8 ? USER32.dll + 0x00000000000152e5
 9 ? libcef.dll!base::win::WrappedWindowProc<&base::PowerMonitorDeviceSource::PowerMessageWindow::WndProcThunk>(HWND__*, unsigned int, unsigned long long, long long) [wrapped_window_proc.h:74]
10 ? USER32.dll + 0x00000000000154b8
11 ? USER32.dll + 0x00000000000150c1
```

Archives:

- 6 archive(s), in the downstream application's crash-report mirror.
<!-- crash-reports:end -->

## Triage (2026-12-23)

GLFW answers a null pointer for the name or the GUID of a device that is gone; `processJoystickEvent()` streamed it as a
`const char *` and `strlen()` read address zero. Fixed in the sources on 2026-12-23 (`printable()` in `Input/Manager.cpp`),
proven only by the reports of the release that ships it.

## References

- The downstream application's crash-report documentation — what an archive holds, how the cause is chosen.
