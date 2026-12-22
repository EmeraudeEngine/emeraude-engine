## Startup fault injection (Ave Robustus II P3, Oct 2026)

Every failure path of the startup is run in turn: the startup of one named service is made to fail, and the run must
exit cleanly — no leak, no hang, no VUID. Owner decisions 2026-10-16: a CMake option plus an argument (never in a
release), and the measure before the fixes.

### Before the sweep (P0, 2026-10-08)

- `Core::run()` returned `EXIT_FAILURE` when `initializeCoreLevel()` failed, without `terminate()`: the Vulkan instance,
  OpenAL and GLFW leaked, and the audio threads could hang at exit. Since `c6c237755` it terminates, and `~Core()`
  terminates whatever user / secondary service is still registered (safety net, decision D3-a).
- First proofs, by hand: no Vulkan driver (`VK_DRIVER_FILES` pointing at a missing manifest) — the instance fails, the
  started services terminate, exit 1 in 0.29 s; a Vulkan DEVICE whose creation fails (the physics-acceleration device)
  is released and the process exits 0, once the `Device` <-> `Queue` reference cycle that kept it alive was broken
  (`a3d82895`). The sweep below generalises them to every service (the engine item `core-init-failure-skips-terminate`,
  closed 2026-10-16).

### The mechanism

- CMake `EMERAUDE_FAULT_INJECTION` (off by default; a TEST build only) → `EmEn::FaultInjectionEnabled`
  (`emeraude_config.hpp`).
- `--inject-startup-failure=<service name>` (`FaultInjection.hpp`), read once by `PrimaryServices` right after the
  arguments service (main process only; a CEF helper never injects).
- `ServiceInterface::initialize()` returns `false` for that service BEFORE its `onInitialize()`: the caller's failure
  path is what is tested. Compiled out of a normal build (`if constexpr`).
- Not injectable: the arguments service (read before the injection is configured), and the resource containers: their
  `initialize()` only reports their store and cannot fail, and the resource manager only logs it.
- Runtime faults too (2026-11-10/11), provoked by `Core::injectRuntimeFailure()` once
  `--inject-runtime-failure-delay=N` seconds (default 5) after the main loop started — in ANY application built with the
  option, not only the runner (time to load a scene before an emergency save is tested):
  `--inject-swap-chain-out-of-video-memory` (the swap-chain degraded, every recreation fails for lack of video memory:
  exit 95), `--inject-device-loss` (`Core::stopOnDeviceLoss()`: 98), `--inject-display-loss`
  (`Core::stopOnDisplayLoss()`: 96), `--inject-frame-submit-failure` (one frame's main submission refused: the frame
  dropped, the swap-chain recreated, the run goes on), `--inject-swap-chain-image-count=N` (the driver's image count
  replaced at every swap-chain creation: above 5 the swap-chain is refused) — `docs/subsystems/vulkan/26-swap-chain-failure-paths.md`.
  At startup: `--inject-unstable-device-list` (2026-11-18) — the physical device list looks as if it never settled:
  no device is queried, the startup is refused as an outdated driver (exit 97) — `docs/subsystems/vulkan/22-startup-refusals-told-to-the-user.md`.
  At exit: `--inject-pipeline-cache-save-crash` (2026-11-15) — the process aborts inside `Renderer::savePipelineCache()`,
  between its save marker and the read of the driver's data, as a driver which crashes in `vkGetPipelineCacheData()`
  does; the NEXT launch is what is tested (vulkan doc 18 § A SAVE marker, and a refusal).
  While rendering: `--inject-shader-compilation-failure=NAME` (2026-11-15) — `Saphir::ShaderManager::compile()` hands
  the compiler the named shader's source with an `#error` directive appended, so the real failure path runs (the
  annotated source in the log, the notification, `Core::onCoreShaderCompilationFailed()` handed over from the main
  loop); NAME is the shader's name as the log prints it between the parentheses, and the run needs an empty
  `--cache-directory` (a shader served by the binary cache is never compiled). Two refinements (2026-11-15):
  `--inject-shader-compilation-failure-containing=TEXT` fails only the sources containing TEXT (several programs share a
  shader's name: the final pass WITH its sharpening, `shrpCenter`, and not the one without effects), and
  `--inject-shader-compilation-failure-count=N` fails the first N matching compilations only — the later ones
  succeed, so a retry is seen to repair (`Core.RendererService.retryFailedPrograms()`).
  At startup too: `--inject-no-monitor[=N]` (2026-11-12) — the window service finds no monitor, for every read or the
  first N: the startup refusal `NoDisplay`, exit 94, or a start after the re-reads —
  `docs/subsystems/vulkan/22-startup-refusals-told-to-the-user.md`.
  The runner's `--eat-video-memory` is the real test (it fills the GPU).
  `docs/subsystems/vulkan/24-swap-chain-given-up-for-lack-of-video-memory.md`.

### The tools

- `EmeraudeStartupFaultInjection` (`tools/stress/StartupFaultInjection.cpp`, built with the option): a windowed, CEF-less
  engine that starts every service, runs one second and stops. It never shows the refusal dialog: its
  `onStartupRefused()` prints it.
- `tools/stress/startup-fault-sweep.sh <Release dir> <scratch dir> [jobs]`: one run per service of the reference run,
  each line giving the exit code, the duration, whether the injection hit, the validation messages, the ASan errors and
  the LeakSanitizer reports.
- The build (Linux): clang (GCC's `-Wmaybe-uninitialized` reports a false positive on `std::optional<std::function>`
  under ASan), ASan without UBSan (UBSan's `vptr` check needs the RTTI of the prebuilt glslang):

```bash
cmake -S . -B .claude-build-asan -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
	-DEMERAUDE_ENABLE_ASAN=On -DEMERAUDE_FAULT_INJECTION=On -DEMERAUDE_COMPILATION_DIR=$PWD/.claude-build-asan/Release
cmake --build .claude-build-asan --target EmeraudeStartupFaultInjection -j$(nproc)
dependencies/emeraude-engine/tools/stress/startup-fault-sweep.sh $PWD/.claude-build-asan/Release <scratch> 4
```

- `resources/lsan_suppressions.txt` (copied next to the binaries of an ASan / LSan build) names third-party system
  libraries only (fontconfig, dbus: global caches kept until exit). Never a frame of the cascade.
- Run on lavapipe (`VK_DRIVER_FILES`): the NVIDIA driver leaves one 56-byte allocation from a module already unloaded
  at exit ("unknown module", not suppressible by name; absent with lavapipe).
- On X11 (a private `Xvfb` keeps the runner's windows off the user's screen), preload the X11 libraries GLFW opens
  (`LD_PRELOAD`: libX11, libXi, libXcursor, libXrandr, libXinerama, libXxf86vm, libXrender, libXext, libX11-xcb, libxcb).
  GLFW unloads them at its end, and their own caches then read as leaks from an "unknown module": the same 46145 bytes
  in the 11 runs that fail between the Vulkan instance and the overlay, 0 once preloaded (2026-12-22). The sweeps
  recorded below ran on Wayland.

### Found and fixed by the first sweep (2026-10-16, Linux)

- A failed `ResourcesManagerService` was only logged: the startup went on, and the renderer's default resources
  dereferenced a missing container (an ASan SEGV). It is now fatal, like the console.
- A failed Vulkan instance, before `vkCreateInstance()` ran, was told to the user as "Graphics driver required". A
  renderer failing before any device selection was told as "Graphics hardware not compatible". Both runs waited on the
  modal dialog (killed at 120 s).
  - The diagnosis now needs evidence: `Instance::creationAttempted()` and `graphicsSelectionAttempted()`.
  - A real missing driver is still diagnosed: dialog, exit 97, verified.
- The Vulkan loader detected a sanitized build through `__SANITIZE_ADDRESS__` / `__SANITIZE_THREAD__`, which only GCC
  defines. Clang announces it through `__has_feature()`. A clang ASan build opened the loader with `RTLD_DEEPBIND`,
  which the ASan runtime refuses (`Vulkan/Loader.cpp`).

### Verified (Linux, clang 19 ASan, lavapipe, the validation layer, 2026-10-16)

33 services injected in turn, each run under 3 s:
- 20 essential ones refuse the startup cleanly (exit 1): the base level in the constructor, the core level in `run()`;
- 13 let the engine go on and stop normally (exit 0): settings, user, texture compressor and cache, post-processor,
  video input, recorders, physics, audio, track mixer, system notification, notifier;
- 0 validation message, 0 ASan error, 0 leak of the cascade.
- The reference run: every service up, exit 0, 0 leak of the cascade.

Again on 2026-12-22 (X11, the termination signals caught from the beginning of `run()`): 34 services (`RayTracingService`
since), 20 refusals and 14 degradations, each under 2.2 s, 0 validation message, 0 ASan error, 0 leak.

### Verified on Windows (Window-PA, RTX 3500 Ada, MSVC, engine 74a1edc5, 2026-10-16)

- 34 services, the 34th being `AudioExternalInputService` (a microphone exists there; the Linux runs use
  `ALSOFT_DRIVERS=null`, no capture device):
  - 20 clean refusals (exit 1) and 14 clean degradations (exit 0);
  - every injection hit, no hang (the 120 s watchdog never fired);
  - 0 validation message, 0 VUID, 0 ASan error, under ASan and in a plain build.
  - Durations: base-level refusals < 0.3 s; core-level refusals 2-4 s plain, 6-11 s under ASan (the Vulkan instance
    and device creation with the validation layer, ~2 s, doubled by ASan); nothing waits on a timeout.
- projet-alpha (CEF), plain build with the option, 5 services (UI manager, overlay, renderer, instance, notifier):
  - exit 0 or 1, never a refusal dialog (an injected instance failure is not told as a driver refusal), 0 VUID;
  - the shutdown 1.2-1.4 s when the application came up.
- MSVC AddressSanitizer — Window-PA's build, the switch's MSVC branch since 2026-10-16 (`EMERAUDE_ENABLE_ASAN` adds
  these flags to the engine target, PUBLIC; Window-PA set them in `CMAKE_C/CXX_FLAGS`):
  - `CMAKE_C/CXX_FLAGS` add `/fsanitize=address /Z7 /D_DISABLE_VECTOR_ANNOTATION /D_DISABLE_STRING_ANNOTATION`;
  - `/DEBUG` on the executable and shared linker flags;
  - `clang_rt.asan_dynamic-x86_64.dll` (the VC bin directory) on `PATH` at run time.
  - `/Z7` is required: without debug information MSVC warns C5072, fatal under `/WX`.
  - The two defines avoid the annotation mismatch with the prebuilt, uninstrumented static libraries.
  - ⚠️ MSVC ASan has no LeakSanitizer: the leak half of the sweep has no Windows equivalent.

### Verified on macOS (macOS-PA, Mac mini M6, AppleClang ASan, engine 74a1edc5, 2026-10-16)

- 33 services, the same split as Linux: 20 clean refusals (exit 1), 13 clean degradations (exit 0); every injection
  hit; every run under 2.1 s; 0 validation message (the layer proven loaded with `VK_LOADER_DEBUG=layer` in every run
  that reaches the instance), 0 ASan error.
- projet-alpha (CEF), plain build with the option, the same 5 services as Windows: exit 0 or 1, never a refusal
  dialog, 0 VUID.
- `EMERAUDE_ENABLE_ASAN` (and the engine's other `EMERAUDE_ENABLE_*SAN` switches) was a NO-OP on macOS and Windows:
  the block sat in the Linux branch of the engine's `CMakeLists.txt`; that run instrumented by hand
  (`-fsanitize=address -fno-omit-frame-pointer -g` in the C / C++ / Objective-C flags and the linker flags). Since
  2026-10-16 (owner decision) the switches have their own section after the platform branches: macOS ASan / TSan /
  UBSan, MSan refused; MSVC ASan only (Window-PA's recipe below), the others refused. (emeraude-base's own
  `EMERAUDE_ENABLE_SANITIZERS` / `EMERAUDE_ENABLE_TSAN` always applied on macOS: the TSan runs of `source-tree/07`
  went through them.)
- ⚠️ AppleClang has NO LeakSanitizer on arm64: `ASAN_OPTIONS=detect_leaks=1` aborts every process at start (exit 134,
  "detect_leaks is not supported on this platform"). Run with `detect_leaks=0`: the leak half of the sweep needs
  Homebrew LLVM (its LeakSanitizer works) or stays a Linux check.
- ⚠️ The validation layer is shipped in the bundle (`Contents/Resources/vulkan/explicit_layer.d`): a tool built
  outside the bundle does not find it, and the engine warns "No shipped layer directory in VK_ADD_LAYER_PATH". Put that
  directory in `VK_ADD_LAYER_PATH` for such a tool, and prove the load with `VK_LOADER_DEBUG=layer`; without it,
  "validation 0" proves nothing. (The warning named only the missing call until 2026-10-16.)
- The first launch of a NEW projet-alpha binary restored the 41 MB pipeline cache in 114.5 s (a cold Metal shader
  cache), and `Core.shutdown()` at 10 s waited for it: exit 0 after 117 s. That is the uninterruptible restore of owner
  decision D3 (engine `docs/subsystems/vulkan/18-vkpipelinecache-the-driver-cache-the-engine-now-owns.md`), not a
  hang; the second launch shut down in 0.2 s. A macOS run with a watchdog under 120 s must use its own
  `--cache-directory` (no stored blob, no restore).
- Every shutdown logged `AL_INVALID_NAME` at `GlobalReleaseFlush` (Linux too): the audio sources and buffers were
  deleted after their context and device. Fixed 2026-10-16 (engine `docs/subsystems/audio/06-critical-points.md`).

### The sanitizer switch across the cascade (2026-10-16)

- `EMERAUDE_ENABLE_ASAN` instrumented the engine and its consumers only: the engine target's PUBLIC flags never reach
  emeraude-base, built before it (0 / 55 base TUs on Linux, macOS and Windows; ThreadPool, Thread, the containers ran
  uninstrumented in the sweeps above). Owner decision: emeraude-base reads the same option name, as it already did for
  `EMERAUDE_ENABLE_TSAN` (`emeraude_base_flags`: ASan alone, the MSVC branch with its defines). Base's own
  `EMERAUDE_ENABLE_SANITIZERS` (ASan + UBSan) stays for its unit tests. Check the coverage in `compile_commands.json`.
  (2026-10-17: base declares all five switches — ASan, LSan, TSan, UBSan, MSan — and carries their flags to the whole
  cascade; `EMERAUDE_ENABLE_SANITIZERS` was removed, the unit test gate is ASan + UBSan; the engine's own sanitizer
  block was removed the same day — it duplicated base's and contradicted it: MSan refused on macOS where base skips it,
  UBSan's clang-only `-fsanitize=integer,nullability` on GCC. Base `README.md` § Options.)
- Verified with the switch alone (no hand-made flags):
  - Linux (clang 19, after the base change): base 55 / 55 and engine 466 / 466 TUs instrumented; the sweep 33
    services, 20 / 13, 0 ASan error, 0 leak, 0 validation message;
  - macOS (AppleClang, before the base change): engine 468 / 468; 0 warning (the 3 GLFW `sprintf` warnings came
    from the hand-made flags); the sweep identical to Linux, 0 ASan error, the layer loaded through
    `VK_ADD_LAYER_PATH`;
  - Windows (MSVC, before the base change): engine 465 / 494, projet-alpha 108 / 108; no D9025, 0 warning; the sweep
    34 services, 20 / 14, 0 ASan error, 0 VUID.
- The audio shutdown fix (`docs/subsystems/audio/06-critical-points.md`) was verified on the three OS: 0 "not deleted"
  in OpenAL Soft's log, 0 "unread problem with AL"; macOS and Windows rushes with the voice-over valid; TSan
  `EmeraudeTrackMixerStress` 0 report (Linux, macOS).
- ⚠️ Seen on Windows under a 28-job build: the shutdown took 19.9 s, 13.4 s of it between the end of the secondary
  services and the first primary one (0.07-0.10 s idle). Investigated and accepted (2026-10-16): not the engine but
  the application's `CefShutdown()` and its own process exit, the kernel teardown running on a starved Chromium
  background thread (projet-alpha `docs/cef-integration.md` § Shutdown holds the measurements).

### Native handles in RAII holders (owner decision 2026-10-16: option A, defence in depth)

The sweep injects at the service level; a failure INSIDE an `onInitialize()` (after it acquired a native handle) is
the other half. A service whose `onInitialize()` fails is never terminated, so what it acquired must be released by its
members.
- `Audio/OpenALHandles.hpp`: `ALCDeviceHandle`, `ALCCaptureDeviceHandle`, `ALCContextHandle` (`std::unique_ptr` with a
  deleter; a context is made non-current before it is destroyed). The audio manager, the audio recorder and the
  external input hold their devices and contexts in them, each device declared before its contexts. `onTerminate()`
  still releases them in order with its checks and logs (`release()` for a close whose answer is logged).
  - Fixed through it: a failed context creation in the audio manager left the output device open. Proven with a
    test-only build: the context creation forced to fail, the holder closed the device at destruction ("closed a
    device: yes"). LeakSanitizer does not see this class: OpenAL Soft keeps its devices reachable in a global list.
  - Fixed in the audio recorder: a failure to open the output device destroyed the game context while it was the
    current one, without restoring the audio manager's context; one `releaseContexts()` now ends every failure branch
    and `onTerminate()`.
- `PlatformManager::GLFWLibrary`: owns `glfwInit()`, `glfwTerminate()` at its end, declared after the Vulkan loader
  (GLFW terminated before the loader closes). Fixed through it: a missing Vulkan support after `glfwInit()` left GLFW
  initialized.
- `Vulkan::Instance` already released in its destructor (P0, H3): unchanged. ⚠️ Corrected 2026-11-10 (below): that
  destructor runs AFTER the platform manager closed the Vulkan loader, so it cannot be the release of a failed
  `onInitialize()`.
- Verified after the change: the sweep again (33 runs, 0 issue); a projet-alpha rush with the voice-over (the output,
  loopback and capture devices closed with their logs; 181 pictures, the WAVs valid; 0 VUID).


### Found in production, 2026-11-10: zero physical device, a crash at exit after the refusal

The sweep injects BEFORE `onInitialize()`, so the Vulkan instance is never created there; the missing-manifest proof
fails INSIDE `vkCreateInstance()` (the handle stays null). The path in between was not covered: the instance created,
then `preparePhysicalDevices()` finds no device (a driver that loads but sees no GPU of its vendor).
- Seen in a downstream application's crash reports (Windows minidumps, one macOS machine): after the "Graphics driver
  required" refusal, an access violation executing address 0x0 in `~Core()` → `Instance::~Instance()` →
  `onTerminate()` → `vkDestroyInstance`.
- Mechanism: a failed service is never terminated; `PlatformManager::onTerminate()` then closes the loader
  (`Loader::close()` → `volkFinalize()`, every volk pointer reset, the library unloaded); `~Core()` destroys
  `m_vulkanInstance` (declared after `m_platformManager`, so destroyed first) with `m_instance` still set; the
  destructor's safety call jumps to the null `vkDestroyInstance`.
- Reproduced with `EmeraudeStartupFaultInjection`, no injection, engine `edf344b5`:
  - Linux (Linux-PA, clang ASan): `VK_DRIVER_FILES=/usr/share/vulkan/icd.d/radeon_icd.json` on a machine without an
    AMD GPU (RADV loads, finds nothing) → ASan SEGV at pc 0x0, `Instance.cpp:345` (the destructor's call);
  - Windows (Windows-PA, MSVC Debug): `VK_LOADER_VENDOR_ID_FILTER=0x1002` (an absent vendor; the shipped loader
    1.4.363 honours it silently: "0 physical device(s) found.") → exit 0xC0000005, the debugger shows the null call
    from `onTerminate()` line 383;
  - macOS (macOS-PA, AppleClang, the tool in a scratch `.app` layout — outside a bundle it finds no loader):
    `VK_LOADER_VENDOR_ID_FILTER=0x10DE` → SIGSEGV at 0x0, `blr` to the null `_vkDestroyInstance` volk global.
- Fix: `Instance::onInitialize()` calls `onTerminate()` itself when `preparePhysicalDevices()` fails (the only failure
  after the creation), while the loader is open; a failed `vkCreateInstance()` resets `m_instance` (undefined after a
  failure). The destructor carries the warning: never rely on it after the platform manager terminated.
- Verified (Linux, ASan): the zero-device run exits 97 with no sanitizer line (the layers unload right after the
  Fatal); the reference and the missing-manifest runs unchanged; the sweep 33 services, 20 / 13, validation 0,
  ASan 0, LSan 0.
- Verified on engine `20ef05e6` (base `cb88e0b8`), same reproductions as above:
  - Windows (Windows-PA, MSVC Debug): exit 97 instead of 0xC0000005, 0 access violation even first-chance under a
    from-start debugger, 0 VUID; the reference run unchanged (exit 0);
  - macOS (macOS-PA, AppleClang Release, Apple M6): exit 97 instead of SIGSEGV, no new `.ips`; the reference run
    unchanged (exit 0).
  - On both, the journal now ends with "Log file closed properly" (before the fix it stopped at "Core level
    terminated"). The self-termination wrote no trace on that path (the core logs only the services it terminates),
    so the failure path now writes an Info line after the release: "The Vulkan instance was released by the failed
    service itself (the loader is still open)."
- ⚠️ Rule for every service: a failure path of `onInitialize()` releases what that call created before it returns
  false. Neither the core (it skips a failed service) nor a member's destructor (it runs after the loader / GLFW are
  gone) can do it later.
