## Helpers System

Platform-specific utility functions are centralized in `Helpers.hpp` with separate implementations per OS.

### Linux Helpers (`Helpers.linux.cpp`)

| Function | Purpose |
|----------|---------|
| `checkProgram(name)` | Checks if program exists via `which` |
| `hasZenity()` | Cached check for zenity availability |
| `hasKdialog()` | Cached check for kdialog availability |
| `isKdeDesktop()` | Checks `XDG_CURRENT_DESKTOP` for "KDE" |
| `escapeShellArg(arg)` | Escapes string for shell (single quotes) |
| `cleanLoaderEnvCommand(cmd)` | Prefixes a command with `env -u LD_LIBRARY_PATH -u LD_PRELOAD` so a spawned system tool (zenity/kdialog) runs with a pristine dynamic-loader environment |
| `executeCommand(cmd, exitCode)` | Runs `/bin/sh -c` (through `cleanLoaderEnvCommand`) with `runProcessCapturingOutput()` (never `popen()`: the child gets its standard streams only, caution-points § A child process inherits NOTHING), returns stdout |
| `executeCommandPumpingEvents(cmd, exitCode, pump)` | Same, but runs the child on a worker thread and calls `pump` on the caller's thread until it exits. **Every interactive dialog must use this one** — see § Linux below |
| `buildZenityFilters(filters)` | Builds `--file-filter=` arguments |
| `buildKdialogFilters(filters)` | Builds kdialog filter string |

**Tool Selection Logic** (used in all Linux dialogs):
```cpp
// Prefer kdialog on KDE, zenity otherwise
const bool useKdialog = hasKdialog() && (!hasZenity() || isKdeDesktop());
```

### Termination signals, Linux and macOS (`TerminationSignals.posix.cpp`)

Windows sends no POSIX termination signal to a GUI application: both exist there and do nothing (`Helpers.windows.cpp`).

| Name | Purpose |
|----------|---------|
| `TerminationSignalCatcher` | The APPLICATION's side (RAII, held by `Core::run()` from its beginning to the end of the main loop): SIGTERM / SIGHUP / SIGINT are recorded and become a clean stop, at the end of the load for one received during the start-up. `reinstall()`, just before the main loop, takes them back from a library that installed its own handlers meanwhile. `docs/caution-points.md` § *The system's stop* |
| `acceptTerminationFromParentOnly()` | A CHILD process's side: the same three signals end it only when its parent sent them, so a signal sent to the whole process tree does not take the helpers away in the middle of the application's stop. A CEF helper calls it in `CefApp::OnBeforeCommandLineProcessing()`. Same section |

### Windows Helpers (`Helpers.windows.cpp`)

| Function | Purpose |
|----------|---------|
| `convertUTF8ToWide(str)` | UTF-8 `std::string` → `std::wstring` |
| `convertWideToUTF8(wstr)` | `std::wstring` → UTF-8 `std::string` |
| `convertANSIToWide(str)` | ANSI `std::string` → `std::wstring` |
| `convertWideToANSI(wstr)` | `std::wstring` → ANSI `std::string` |
| `createExtensionFilter(...)` | Builds `COMDLG_FILTERSPEC` array |
| `getStringValueFromHKLM(...)` | Reads a `REG_SZ` value under HKLM. Returns `std::optional< std::wstring >`, `noexcept` — a failure is an empty optional plus the Windows error code on `std::cerr`, never a throw (the engine is built `/EHs- /EHc-`; it used to `throw std::runtime_error`, caught in `SystemInfo::fetchOSInformation()`, until 2026-09-08) |
| `createConsole(title)` | Creates debug console window |
| `attachToParentConsole()` | Attaches to parent console |

### macOS Helpers (`Helpers.mac.cpp`, `AppKitDefaults.mac.mm`, `ProcessActivity.mac.mm`, `MicrophoneAccess.mac.mm`)

No string helper here: Objective-C provides native string handling, and an NSString conversion is done inline with `stringWithUTF8String:`. An Objective-C++ helper (`.mm`) is compiled with ARC and typed into the explicit macOS list of `cmake/PrepareEngineSourceFiles.cmake`.

| Function | Purpose |
|----------|---------|
| `pinVulkanLoaderToBundledDriver()` | Sets `VK_DRIVER_FILES` to the bundle's `Contents/Resources/vulkan/icd.d/MoltenVK_icd.json` (unless already set, or absent), so the loader loads that driver only. Takes the resources directory (`FileSystem::resourcesDirectory()`). Called by `PlatformManager` before `glfwInit()`. See [18-macos-vulkan-driver-pinned-to-the-bundle.md](18-macos-vulkan-driver-pinned-to-the-bundle.md) |
| `disableWindowStateRestoration()` | Registers `ApplePersistenceIgnoreState = YES` in the volatile registration domain (`AppKitDefaults.mac.mm`), before `glfwInit()`: no "reopen the windows?" modal after a crash. `docs/caution-points.md` § *macOS: AppKit's window state restoration is off* |
| `wakeDisplays(timeout)` | Wakes the displays when EVERY online display sleeps, before `glfwInit()` (GLFW skips a sleeping display). `docs/caution-points.md` § *macOS: a sleeping display is woken to start* |
| `DisplaySleepInhibitor` (macOS, Windows) | RAII token: the display stays awake while held (`Window`, setting `Core/Video/Window/PreventDisplaySleep`). Same section |
| `ProcessActivity` | RAII token: the process is declared ACTIVE to macOS while held (`NSProcessInfo beginActivityWithOptions:reason:`, user initiated + latency critical, the system's idle sleep still allowed; `ProcessActivity.mac.mm`). Held by `PlatformManager` from `onInitialize()` (before `glfwInit()`) to `onTerminate()`, in EVERY run: without it App Nap demotes a process that shows no window 30 s after its launch. `docs/caution-points.md` § *macOS: App Nap demoted a window-less process after 30 s* |
| `requestMicrophoneAccess()` | Reads the microphone access (TCC: `[AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio]`) and answers `MicrophoneAccess::Granted` / `Requested` / `Denied`; an access never asked is requested ASYNCHRONOUSLY (`requestAccessForMediaType:completionHandler:`), never waited for (`MicrophoneAccess.mac.mm`). Called by `Audio::ExternalInput::openDevice()` before `alcCaptureOpenDevice()`, which otherwise blocks in CoreAudio until the user answers the dialog. Audio doc [12-externalinput.md](../audio/12-externalinput.md) § Opening |
| `setCurrentThreadTimeConstraint(period, computation)` | Puts the calling thread under the Mach time-constraint policy (the metronome of `CyclePacer`; the rendering thread when a frame limit is set). ⚠️ Only for a thread whose work always fits in its budget. `docs/caution-points.md` § *macOS coalesces every non-real-time timed wait* |
| `setCurrentThreadUserInteractive()` | Gives the calling thread the QoS class "user interactive" (the logic thread, through `CyclePacer`). Refused on a thread that left the QoS classes: permanent |

**The pace of a periodic thread (`CyclePacer.{hpp,cpp}`, every OS):** a local of the paced thread's loop (`Core::logicsTask()`), built with the
period; `waitUntil(deadline)` blocks until an absolute deadline and returns at once when it has passed. Linux and Windows: a plain `sleep_until`.
macOS: the paced thread is "user interactive" and a second thread, the metronome, sleeps under the time constraint and wakes it. The
destructor stops and joins the metronome. Why two threads: `docs/caution-points.md` § *macOS took the fast cores from the whole process when a
time-constraint thread overran its budget*.

---
