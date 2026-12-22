## A startup refused for the GPU or its driver: diagnosed, retried, told to the user (Oct 2026)

Found in user crash reports of a downstream application (2026-10-15): of 12 reports, 11 were SILENT startup refusals on
5 machines — the window never showed, the process exited with code 1, and only a log said "VK_INCOMPLETE",
"VK_ERROR_FEATURE_NOT_PRESENT" or "Incompatible driver". Owner decisions 2026-10-15: the user is told that the hardware
is not compatible, or to update an outdated driver; the engine shows a native dialog in English by default and the
application may replace it; the message links the GPU vendor's driver page.

### Enumerations: `VK_INCOMPLETE` is a success (`Vulkan::enumerate()`, `src/Vulkan/Utility.hpp`)

The two-call enumeration of the specification: count, size, fill; again while the answer is `VK_INCOMPLETE` (the list
grew between the calls — a hybrid laptop whose discrete GPU appears late), 8 attempts at most, the last answer kept;
only a negative `VkResult` fails. Every two-call enumeration of the engine uses it (physical devices, layers,
extensions, tool properties, surface formats, present modes, present rectangles, video session memory requirements).
⚠️ Measured: a Windows AMD laptop answered `VK_INCOMPLETE` to the COUNT query itself — its count is used.
The swap-chain image query keeps `VK_SUCCESS` only: its count is the swap-chain's own, a partial list would miss images.
`preparePhysicalDevices()` logs "N physical device(s) found" and warns on a retry.

⚠️ **A list that never settles is refused, not used (2026-11-18).** When every attempt still answers `VK_INCOMPLETE`,
a driver answers inconsistently (the count announces N devices, the fill writes fewer, at every attempt). Querying a
device of that list made the Vulkan loader ABORT the process (a fast-fail inside the loader, impossible to catch) at
every launch: 12 crash reports of a downstream application on 3 hybrid Windows laptops (UHD 620 + R7 M460, Vega 8 +
GTX 1650, Vega 10 + NVIDIA), all with a 2020 AMD driver (27.20.10xx); no report of a working machine ever showed the
"changed during its enumeration" trace with a final `VK_INCOMPLETE`. `preparePhysicalDevices()` now traces "The
physical device list never settled", queries no device, raises `Instance::physicalDeviceListUnstable()` and fails; the
startup is refused as an outdated driver (below). A list that settles after retries is still used, with the warning.

### Which devices may be used (`Vulkan::Instance`)

- `minimumDeviceAPIVersion()`: the application's target (`23-the-application-targets-a-vulkan-version.md`; 1.3 by
  default, at most 1.2 on macOS, whose shaders target 1.2 / SPIR-V 1.5). A device below it, or without timeline
  semaphores at its effective version (`VK_KHR_timeline_semaphore` below 1.2), is refused at the selection (graphics and
  compute) with one line: device, decoded driver version, the reported and the required versions (or what is missing),
  "update the graphics driver". Measured: a GTX 1050 Ti on an outdated driver (Vulkan 1.2) used to reach
  `vkCreateDevice()` and die with `VK_ERROR_FEATURE_NOT_PRESENT`.
- The REQUIRED device features (`requireVK10/11/12/13` in `createGraphicsDevice()`) are checked BEFORE
  `vkCreateDevice()`: the missing ones are named and the device is not created (`vkCreateDevice()` names none).
- `getGraphicsDevice()` = the selection, then `createGraphicsDevice()` on the selected device, then on every other
  compatible device from the best: one device that cannot be created no longer ends the startup.
- Every refusal is recorded: `Instance::deviceRefusals()` (device, driver, API version, reason
  `BelowRequiredAPIVersion` / `MissingFeatures` / `CreationFailed`); `Instance::creationResult()` keeps the answer of
  `vkCreateInstance()`.
- One unconditional line names the device used: `Graphics device: '<name>' (<type>, vendor 0x…, device 0x…), driver
  '<driverName>' (<driverInfo>), driver version <decoded>, Vulkan x.y.z.`

### The GPUs without Vulkan (`SystemInfo::fetchGPUInformation()`)

The operating system's adapter list, independent of Vulkan, logged at startup ("Graphics adapters (operating system):
N | …") and exposed by `SystemInfo::getGPUDeviceInformation()` (`GPUDevice`: names, ids, bus, driver name and
version, `software` for a framebuffer / Basic Render adapter). Linux: `/sys/class/drm/cardN/device` (vendor, device,
`uevent` DRIVER / PCI_SLOT_NAME, `/sys/module/<driver>/version`), the names from the system's `pci.ids` when present;
integrated vs discrete is a heuristic (an iGPU sits on the root PCI bus). Windows: DXGI `EnumAdapters1` (the UMD
version as the driver version, the LUID as the bus; the "Microsoft Basic Render Driver" is flagged `software`, never
counted as a GPU; integrated when the dedicated memory is <= 512 MiB, a stated heuristic; every call checks its
`HRESULT`, no COM exception). macOS: IOKit `IOAccelerator` only — NOT Metal, which would load the very drivers being
diagnosed (owner decision, 2026-10-15).

- Why it exists: when the instance cannot be created (`VK_ERROR_INCOMPATIBLE_DRIVER`) or the enumeration fails, the
  only other inventory, Vulkan's, is empty — the log could not tell "an old integrated GPU without a Vulkan driver" from
  "a capable GPU whose driver is missing or broken".
- Taken by the main process only: a child process (`Settings::isChildProcess()`, the CEF helpers) skips it (it logged
  three lines per launch).
- ⚠️ The Intel-Mac branch of the macOS implementation (the `IOPCIDevice` parent of the accelerator) has NEVER run: no
  such machine. Closed on that limit (owner, 2026-11-14).

### The refusal told to the user (`Core.startup.cpp`)

`Core::initializeCoreLevel()` records which service failed (`CoreLevelFailure`). For the Vulkan instance or the
graphics renderer WITHOUT a graphics device, `diagnoseStartupRefusal()` classifies (`Core::StartupRefusal::Cause`):

| Cause | When | Message (English) |
|---|---|---|
| `NoVulkanDriver` | `vkCreateInstance()` → `VK_ERROR_INCOMPATIBLE_DRIVER`, or no physical device | "needs a graphics driver supporting Vulkan 1.3, and none was found" + the OS-listed GPUs + one driver page per vendor + "an old integrated graphics chip is not compatible" |
| `OutdatedDriver` | a device refused below the minimum version, or without timeline semaphores | names the GPU, its driver version and Vulkan version (or what it lacks), "update the graphics driver" + the vendor's page |
| `OutdatedDriver` (unstable list) | the physical device list never settled (`physicalDeviceListUnstable()`, owner decision 2026-11-18: a driver problem is told as "update the driver") | no Vulkan device can be named: a `DeviceRefusal` with `Reason::UnstableDeviceList` names the GPUs the OS lists and their driver versions, "it lacks what this application requires (a stable list of graphics devices)", "update the graphics driver" + every vendor's page among them (the faulty driver is not known) |
| `IncompatibleHardware` | a device lacking a required feature, or no compatible device | names the GPU and the missing features, "not compatible", "updating an old driver may help" |
| `NoDisplay` | the WINDOW service failed because the system reports no monitor (`Window::noMonitorFound()`; 2026-11-11) | "needs a screen, and the system reports none" + "connect or switch on a monitor, or open the session on the computer itself" — exit code `Core::NoDisplayExitCode` (**94**), not 97 |
| `Other` | not classified as above | (no dialog: `EXIT_FAILURE` as before) |

Then `Core::onStartupRefused(refusal)` — the application may show its own message (wording, translations) and return
`true` (since 2026-10-22 the refusal carries the parts of the message for that: `requiredVersion`, `knownGPUs`,
`driverPages`, `supportedVersion`, `namedDevice` — a downstream application rebuilds it in 17 languages); otherwise a native `Dialog::Message` (error, unparented: the window may not exist yet). The process exits with
`Core::IncompatibleSystemExitCode` (97) — `NoDisplayExitCode` (94) for `NoDisplay`, where nothing is wrong with the
hardware — so a crash reporter can tell "incompatible system" from a crash. Driver pages:
NVIDIA `https://www.nvidia.com/drivers`, AMD `https://www.amd.com/en/support/download/drivers.html`, Intel
`https://www.intel.com/content/www/us/en/support/detect.html`.

⚠️ **Not told when a termination signal was caught during the start-up** (2026-12-22): the system already ends this run and
a dialog would hold it. Neither the hook nor the native dialog runs, the exit code is the same, the journal holds the
refusal (`Startup refused (…)`, then `… : the refused startup is only logged.`). An application that records the refusal
in its hook has no record of that run. Known gap: while the dialog waits, a SIGTERM sent to the process alone is not
served when CEF is embedded (Linux too, not only the macOS alert below): `docs/caution-points.md` § *The system's stop*.

### Verified (Linux, RTX 3070 Ti + Intel RPL-S + llvmpipe, validation layer, 2026-10-15)

- Normal startup unchanged: "3 physical device(s) found", the device line, 0 VUID.
- No Vulkan driver (`VK_DRIVER_FILES` pointing at nothing): the zenity error "Graphics driver required" naming
  "GA102 [GeForce RTX 3070 Ti], Raptor Lake-S GT1 [UHD Graphics 770]" with the NVIDIA and Intel pages; exit 97.
- Test-only builds (never committed): llvmpipe reported as 1.2 and the NVIDIA GPU without a required feature → both
  refused, started on the Intel iGPU, 0 VUID; every device reported as 1.2 → "Graphics driver too old" naming the GPU
  and its driver, NVIDIA page, exit 97; every device without a required feature → "Graphics hardware not compatible",
  exit 97.
- Windows (Window-PA, RTX 3500 Ada + Intel UHD, 2026-10-15): the inventory names both GPUs and flags the Basic Render
  Driver software; with no ICD the unparented MessageBox "Graphics driver required" names both GPUs with both driver
  pages (the software adapter left out), exit 97. ⚠️ A MessageBox shows URLs as text, not links.
- macOS (macOS-PA, Apple M6): the inventory names "Apple M6" (IOKit, driver com.apple.AGXG18G); MoltenVK reports Vulkan
  1.3, above the macOS minimum 1.2; with no ICD `vkCreateInstance()` answers `VK_ERROR_INCOMPATIBLE_DRIVER` and the
  NSAlert runs unparented and modal before the window exists (GLFW already made NSApp); once dismissed, a clean teardown
  to "Core level terminated" and exit code 97 (2026-10-15). ⚠️ A SIGTERM is not served while the modal alert is up.
- The "Graphics device:" line decodes the vendor driver versions: Windows NVIDIA "596.58", Windows Intel "101.7088"
  (Intel packing), Linux NVIDIA; Apple M6 through MoltenVK (2026-10-15).
- Possible improvement, not open work (owner informed): a Windows TaskDialog with hyperlinks would make the driver URLs
  clickable.
- Windows, the unstable list (RTX 3500 Ada + Intel UHD, driver 596.58 / 101.7088, Release, validation layer loaded,
  2026-12-19): `EmeraudeStartupFaultInjection --inject-unstable-device-list` traces "The physical device list never
  settled", queries no device and refuses the startup as "Graphics driver too old" naming both GPUs by their OS names
  and driver versions ("NVIDIA RTX 3500 Ada Generation Laptop GPU, Intel(R) UHD Graphics", 32.0.15.9658,
  32.0.101.7088), "Core level terminated", exit 97 in 1.4 s, 0 VUID. The reference run of the same build: "2 physical
  device(s) found", no retry warning, exit 0, 0 VUID. ⚠️ The injection forces the refusal without retrying: its trace
  reads "0 retries, last answer VK_SUCCESS", where a real case reads "8 retries, last answer VK_INCOMPLETE".
- ⚠️ Not verified: a real `VK_INCOMPLETE` machine (Windows AMD hybrid laptops), a real outdated driver, an Intel Mac.
- ⚠️ DXGI / IOKit names differ from Vulkan's ("Intel(R) UHD Graphics" vs "Intel(R) RaptorLake-S Mobile Graphics
  Controller"): match the two lists by the LUID / the vendor and device ids, never by name.

### What the production reports showed (a downstream application, engine 1.0.0, 2026-10-21)

The first 999 crash reports of a downstream application (its 8.0.2, engine 1.0.0, ≈438 machines, 93 % Windows) hold
the GPU startup failures this page and `23-the-application-targets-a-vulkan-version.md` were written against. Four of
their causes were closed on 2026-10-22 on the owner's word, the link with engine 1.0.1 (and its 1.1 target downstream)
verified in every journal and in the code; the downstream crash-report tool flags any later report of them as a
regression:

| Failure (engine 1.0.0) | Reports / ≈ machines | What the journals hold | Why 1.0.1 at a 1.1 target removes it |
|---|---:|---|---|
| `vkCreateDevice()` → `VK_ERROR_FEATURE_NOT_PRESENT` | 85 / 28 | NVIDIA on an outdated driver (Vulkan 1.2, no `maintenance4`) | device driven at its effective version, required features checked before `vkCreateDevice()`, next device tried |
| "Unable to find a suitable graphics device!" | 63 / 21 | every device refused for the 3D renderer's features (`descriptorIndexing` and the other bindless ones) | at 1.1 the overlay only is drawn: none of them is required |
| `vkCreateDevice()` → `VK_ERROR_OUT_OF_HOST_MEMORY` | 26 / 8 | **26/26** AMD Radeon (iGPUs, RX 550/560) without `maintenance4`, i.e. a driver below 1.3, given a Vulkan 1.3 feature chain | `DeviceRequirements::linkFeatureChain()` chains only the structures of the effective version |
| "OverlayManagerService service failed to execute!" | 38 / 7 | **38/38** AMD Radeon without `maintenance4`: every `vkCreateShaderModule()` → `VK_ERROR_INITIALIZATION_FAILED`, compute shaders included (overflow census, BRDF LUT), then the overlay's vertex shader — the only failure that was fatal | shaders compiled for the effective version: SPIR-V 1.3 at 1.1 (`ShaderManager::setTargetAPIVersion()`); the binary cache identity holds the version, so no SPIR-V 1.6 module of an older run is reused |

Still open there: the `VK_INCOMPLETE` share of "No physical device available !" (34 of 56 reports) is fixed, the rest
had no device at all (`NoVulkanDriver` since 1.0.1), and the old Intel UHD drivers failing a swap-chain recreation with
`VK_ERROR_OUT_OF_HOST_MEMORY` (the 0x0-extent minimise fix of 1.0.1 is the likely remedy, not proven by the journals).

⚠️ **A driver below Vulkan 1.3 does not say "version too old"**: given a 1.3 feature chain NVIDIA answers
`VK_ERROR_FEATURE_NOT_PRESENT` and AMD `VK_ERROR_OUT_OF_HOST_MEMORY`; given SPIR-V 1.6 AMD answers
`VK_ERROR_INITIALIZATION_FAILED` at `vkCreateShaderModule()`. A missing `maintenance4` (mandatory in 1.3) is the tell
in a log; the device's `apiVersion` is the test.

⚠️ **A refusal still traces the old `Fatal` lines**: with 1.0.1 a machine without any device logs "No physical device
available !" (`Instance.cpp`), one whose every device is refused "Unable to find a suitable graphics device!"
(`Renderer.cpp`), before the dialog and exit 97. A crash-report tool that classifies by the first `Fatal` files such a
refusal under the engine 1.0.0 failure: it must read the exit code 97 first. Since 1.1.0 a `vkCreateDevice()` or
swap-chain failure the engine recovers from (next device, retried recreation) is an Error, no longer a Fatal
(`docs/tracer-system.md` § Available Severity Levels).

### No monitor (owner decision 2026-11-11)

Production (a downstream application, 2026-11-02): one Windows machine, 3 reports at startup, the window service
failed with the Fatal "There is no monitor on the system !" (a remote session or a switched-off display, presumably).
An empty list may be transient (a display waking up, a dock or a KVM reconnecting, a driver resetting the display),
and a user who has a screen in front of them would be told there is none: `Window::onInitialize()` reads the list
again `NoMonitorRetryCount` (12) times, `NoMonitorRetryInterval` (250 ms) apart, GLFW's events pumped in between (they
update its list) — 3 s at most. Only then a told refusal: `Window::onInitialize()` traces an Error and records
`noMonitorFound()`, `diagnoseStartupRefusal()` classifies `CoreLevelFailure::Window` with it as `NoDisplay` ("No
display found"), the application's `onStartupRefused()` may tell it in its own words, else the native dialog; exit
code 94. ⚠️ An application with an exhaustive `switch` over `StartupRefusal::Cause` must add the case.

Proof (`--inject-no-monitor`: every read of the monitor list reported empty; `--inject-no-monitor=N`: the first N
reads only; a build with `EMERAUDE_FAULT_INJECTION`), Linux main, projet-alpha Debug on Xvfb: 2026-11-12, engine
branch `cef/startup-no-display`: every read empty → "reading the list again for 3000 ms", 12 new reads, one Fatal
"Startup refused (No display found): …", the zenity dialog "No display found", once closed a clean teardown,
**exit code 94**, 0 VUID; the first 5 reads empty → "A monitor appeared after 5 new read(s) of the list.", a normal
startup, exit 0, 0 VUID.
