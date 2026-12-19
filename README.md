# Emeraude Engine

![License](https://img.shields.io/badge/license-LGPLv3-blue.svg)
![Version](https://img.shields.io/badge/version-0.9.51%20beta-green.svg)
![Platform](https://img.shields.io/badge/platform-Linux%20%7C%20macOS%20%7C%20Windows-lightgrey.svg)
![Graphics](https://img.shields.io/badge/graphics-Vulkan%20only-red.svg)

A modern, cross-platform 3D **runtime** built with **Vulkan** and **C++20**: rendering, audio,
physics, resources and scene management in one library, driven by your own `EmEn::Core`
subclass.

The engine targets **production-grade real-time visual quality** — the runtime that ships on
every end-user machine, not an ecosystem. No editor suite, no blueprints, no marketplace: full
source access, LGPLv3, zero royalties.

## Where to read what

Each level of the cascade documents only what it owns:

```
ext-deps-generator  →  emeraude-base  →  emeraude-engine  →  your application
```

| Level | Documents |
|---|---|
| [`emeraude-base`](https://github.com/EmeraudeEngine/emeraude-base/blob/main/README.md) | The foundation library (`EmEn::Base`), the **toolchain requirements**, the **compile policy**, and **everything about external dependencies** (prebuilt archives, naming grammar, auto-download, overrides). |
| **`emeraude-engine`** (here) | The Vulkan runtime: systems, Vulkan SDK, engine submodules & options, the application lifecycle, runtime control and GPU debugging. |
| [`projet-nihil`](https://github.com/EmeraudeEngine/projet-nihil/blob/main/README.md) | A minimal, complete example application built on this engine — the newcomer's entry door. |

> [!IMPORTANT]
> **External dependencies are documented only in emeraude-base.** The engine does not configure
> them: `emeraude-base` owns every `Setup*.cmake` and resolves the prebuilt archives — including
> the C libraries only the engine links (OpenAL-Soft, reproc…). If a dependency fails to
> resolve, read the base README, not this one.

## Foundation: emeraude-base

The engine's foundation layer — math, image/audio/mesh factories, hashing, compression,
threading, traits, I/O — lives in the standalone
[emeraude-base](https://github.com/EmeraudeEngine/emeraude-base) library (`EmEn::Base`, the
former `EmEn::Libs`). `cmake/InstallEmeraudeBase.cmake` clones it if absent and adds it as a
subdirectory, so you never manage it by hand.

This is a **real split with independent lifecycles**: emeraude-base evolves on its own, and the
engine builds on a pinned package of it.

```cmake
# Track a base branch other than main when needed:
-DEMERAUDE_BASE_GIT_BRANCH=develop
```

## Features

### Graphics

- **Vulkan 1.2+ only** — no D3D11/D3D12/Metal/OpenGL abstraction layer. Render passes,
  subpasses and layout transitions are first-class citizens; synchronization is explicit.
- **Saphir shader system** — GLSL generated at runtime from material properties and geometry,
  which removes hundreds of hand-written shader variants; pipeline and program caching included.
- **Bindless texture set** and **BC7 texture compression** at load time, with an on-disk cache.
- **Photometric lighting** — light quantities in real-world units (lux for illuminance, lumens
  for luminous power), sky-driven image-based lighting, shadow mapping, offscreen render targets.
- **Post-processing chain** — tone mapping (mandatory sensor stage), bloom, god rays, and
  single-pass lens effects compiled into the composite shader.
- **Overlay** — 2D layer for UI and debug, plus an **ImGui** integration.

### Simulation & data

- **Scene graph** — hierarchical nodes with automatic transform inheritance; several scenes may
  be loaded at once (one active) and switched or destroyed at runtime.
- **Physics** — fixed-timestep simulation, collision models (including capsules), sleep/wake,
  grounded state, adaptive terrain LOD, sea level.
- **Audio** — OpenAL-Soft 3D spatial audio with automatic position updates for scene-attached
  sources; procedural and MIDI/SoundFont playback via the foundation's `WaveFactory`.
- **Resources** — asynchronous loading with **fail-safe fallbacks**: a getter never returns
  null, it returns a valid default instead.
- **Asset loaders** — composite formats (glTF, FBX) on top of the foundation's mesh loaders.
- **Input** — keyboard, pointer and gamepad (SDL controller database).
- **Networking** — HTTP/download, UDP/SSDP discovery, serial port, Wi-Fi scanning.

### Tooling built into the runtime

- **Remote console over TCP (port 7777)** — query the live engine, take screenshots, inject
  keyboard/mouse events, or push a whole JSON scene. See
  [`docs/ai-runtime-control.md`](docs/ai-runtime-control.md).
- **Scene editor primitives** — picking, gizmos, entity manipulation.
- **AVConsole** — virtual audio/video devices for routing and capture.
- **RenderDoc integration** — programmatic GPU frame capture (see below).

### Conventions

- **Right-handed, Y-UP** coordinate system (`+X` right, `+Y` up, `-Z` forward), consistent across
  physics, rendering, scene graph and audio. It is the convention of glTF 2.0, USD and FBX, so scene
  imports are the identity. Gravity pulls toward `-Y`.
- **C++20**, zero-cost abstractions on the hot paths, RAII everywhere, VMA for GPU memory.

## Requirements

The toolchain (CMake, compilers, Python, Git) is specified once, in the
[emeraude-base requirements](https://github.com/EmeraudeEngine/emeraude-base/blob/main/README.md#requirements).
On top of it, the engine needs:

### Vulkan SDK — 1.4.357.0

The SDK must be installed manually, at its default location.

**Linux** (Debian 13+ / Ubuntu 24.04+ / Mint 22.3+) — Vulkan plus the windowing/text system
packages the engine links against:

```bash
sudo apt install libvulkan-dev vulkan-tools vulkan-validationlayers vulkan-validationlayers-dev \
    libfontconfig-dev libwayland-dev libxkbcommon-dev xorg-dev
```

**macOS:** [vulkansdk-macos-1.4.357.0.zip](https://sdk.lunarg.com/sdk/download/1.4.357.0/mac/vulkansdk-macos-1.4.357.0.zip)
→ installed in `~/VulkanSDK/1.4.357.0/`.

**Windows:** [VulkanSDK-1.4.357.0-Installer.exe](https://sdk.lunarg.com/sdk/download/1.4.357.0/windows/VulkanSDK-1.4.357.0-Installer.exe)
→ installed in `C:/VulkanSDK/1.4.357.0/`.

CMake fails at configure time with the download URL if the SDK is not found.

### Git submodules

Cloned with `--recurse-submodules` and compiled with the engine:

| Library | Version                                                  | Repository |
|---|----------------------------------------------------------|---|
| **GLFW** | `3bbf4c12` (2025-01-12)                                  | [EmeraudeEngine/glfw](https://github.com/EmeraudeEngine/glfw) **[FORK]** |
| **ImGui** | 1.92.9b (`f1cc2ae15e53a861a874c3034aae6798fde194ab`)     | [ocornut/imgui](https://github.com/ocornut/imgui) |
| **magic_enum** | 0.9.8 (`1384769c66bd16ec9bb1353f45fe8ec8ccc12dbd`)  | [Neargye/magic_enum](https://github.com/Neargye/magic_enum) |
| **Vulkan Memory Allocator** | 3.4.0 (`3aa921224c154a0d2c43912bc88e1c42ce1f7607`)       | [GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator](https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator) |
| **SDL_GameControllerDB** | unversioned (`92580540a27913da37a34cfcc006f973d471c081`) | [gabomdq/SDL_GameControllerDB](https://github.com/gabomdq/SDL_GameControllerDB) |

Everything else — prebuilt static libraries, `Setup*.cmake` scripts, compile policy — comes from
[emeraude-base](https://github.com/EmeraudeEngine/emeraude-base/blob/main/README.md#external-dependencies)
and is resolved automatically at configure time.

**RenderDoc is deliberately NOT a submodule** (2026-09-07): its ~219 MB of sources serve one
optional debug feature that is `Off` by default, so nothing is cloned until you ask for it.
`cmake/SetupRenderDoc.cmake` fetches them (`FetchContent`, pinned in `cmake/RenderDocPin.cmake`
— currently **v1.46**) only when `EMERAUDE_ENABLE_RENDERDOC=ON`, and reuses any checkout already
sitting at `dependencies/renderdoc` rather than downloading again.

## Building from source

You normally do **not** build the engine on its own: an application clones it (see
[projet-nihil](https://github.com/EmeraudeEngine/projet-nihil/blob/main/README.md)). Build it
standalone to work on the engine itself.

**Linux** (x86_64 or arm64, derived from the compiler's target; any other architecture stops the configure —
emeraude-base `docs/integration.md` § 1):
```bash
git clone --recurse-submodules https://github.com/EmeraudeEngine/emeraude-engine.git
cd emeraude-engine
cmake -S . -B cmake-build-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build cmake-build-release --config Release -j$(nproc)
```

**macOS** (`$(uname -m)` resolves to `arm64` or `x86_64`):
```bash
git clone --recurse-submodules https://github.com/EmeraudeEngine/emeraude-engine.git
cd emeraude-engine
cmake -S . -B cmake-build-release -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_OSX_ARCHITECTURES=$(uname -m)
cmake --build cmake-build-release --config Release -j$(sysctl -n hw.ncpu)
```

**Windows:**
```bash
git clone --recurse-submodules https://github.com/EmeraudeEngine/emeraude-engine.git
cd emeraude-engine
cmake -S . -B cmake-build-release -G "Visual Studio 17 2022" -A x64
cmake --build cmake-build-release --config Release -j
```

For a debug build, swap `Release` → `Debug` everywhere (build directory, `CMAKE_BUILD_TYPE`,
`--config`). The library lands in `cmake-build-<config>/<Config>/`.

### Build options

| Option | Default | Effect |
|---|---|---|
| `EMERAUDE_BUILD_SERVICES_ONLY` | `Off` | Build the engine services without the rendering stack. |
| `EMERAUDE_ENABLE_IMGUI` | `Off` | Compile the ImGui debug UI. |
| `EMERAUDE_ENABLE_RENDERDOC` | `Off` | RenderDoc in-application API (see below). |
| `EMERAUDE_USE_EXPLICIT_EXPORTS` | `On` (MSVC), `Off` elsewhere | Windows: explicit `EMEN_API` export macro instead of `WINDOWS_EXPORT_ALL_SYMBOLS`. **`On` is mandatory on MSVC since 2026-08**: the engine's symbol surface exceeded the hard PE limit of 65535 exported ordinals per DLL, so export-all can no longer link (`LNK1189`). Costs: a longer consuming-application link, and every new consumer-referenced public symbol must carry `EMEN_API`. Inert on non-MSVC platforms (ELF/Mach-O export via symbol visibility). See [`docs/windows-export-api.md`](docs/windows-export-api.md). |
| `EMERAUDE_USE_STATIC_RUNTIME` | `Off` | Windows: static MSVC runtime (`/MT`). Also selects the matching prebuilt archive. |
| `EMERAUDE_ENABLE_ASAN` / `LSAN` / `TSAN` / `UBSAN` / `MSAN` | `Off` | Sanitizers, declared by emeraude-base, which carries their flags to the engine and the application: what each finds and where each exists in [its options](https://github.com/EmeraudeEngine/emeraude-base/blob/main/README.md#options). AppleClang has no LeakSanitizer (`ASAN_OPTIONS=detect_leaks=0`); MSVC has ASan only (`clang_rt.asan_dynamic-x86_64.dll` on `PATH`). |
| `EMERAUDE_DEBUG_KEYBOARD_INPUT`, `EMERAUDE_DEBUG_POINTER_INPUT`, `EMERAUDE_DEBUG_WINDOW_EVENTS`, `EMERAUDE_DEBUG_VULKAN_TRACKING` | `Off` | Console tracing of the matching subsystem. |

Options of the compile policy itself (standards, warnings-as-errors, exceptions, PCH) are
declared by
[emeraude-base](https://github.com/EmeraudeEngine/emeraude-base/blob/main/README.md#options).

## Writing an application

An application derives from `EmEn::Core` and overrides the lifecycle hooks it needs. This is the
whole contract:

```cpp
#include <EmEn/Core.hpp>

class MyApplication final : public EmEn::Core
{
    public:

        MyApplication (int argc, char * * argv) noexcept
            : Core{argc, argv, "MyApp", {1, 0, 0}, "MyOrg", "example.com"}
        {}

    private:

        /* Required: the engine is fully initialized — build your scene here. */
        bool onCoreStarted (const EmEn::Arguments & arguments, EmEn::Settings & settings) noexcept override
        {
            return true;   /* false aborts the run */
        }

        /* Required: called every logic cycle — update your game logic here. */
        void onCoreProcessLogics (size_t engineCycle) noexcept override {}
};

int main (int argc, char * * argv)
{
    MyApplication app{argc, argv};

    return app.run() ? EXIT_SUCCESS : EXIT_FAILURE;
}
```

Optional hooks: `onBeforeCoreSecondaryServicesInitialization()` (pre-init checks such as
`--help`), `onCorePaused()` / `onCoreResumed()`, `onBeforeCoreStop()`, `onCoreKeyPress()` /
`onCoreKeyRelease()`, `onCoreCharacterType()`, `onCoreNotification()`, `onCoreOpenFiles()`
(drag & drop), `onCoreSurfaceRefreshed()`.

> [!TIP]
> For a **complete, commented application** — scene, terrain, camera, photometric lighting,
> post-processing, animations, input — read
> [projet-nihil](https://github.com/EmeraudeEngine/projet-nihil/blob/main/README.md). It is the
> reference implementation of this contract.

## Built-in shortcuts

Every application built on the engine inherits these, before adding its own:

| Shortcut | Action |
|---|---|
| **Shift+Escape** | Quit the application. |
| **Shift+F1** | Print the active scene content in the console. |
| **Shift+F2** | Toggle the physical camera panel (requires ImGui). |
| **Shift+F3** | Toggle scene editor mode. |
| **Shift+F4** | Reset the window size to defaults. |
| **Shift+F5** | Open the settings file in a text editor. |
| **Shift+F6** / **F7** / **F8** | Open the configuration / cache / user-data directory. |
| **Shift+F9** | Clean up unused resources from the managers. |
| **Shift+F10** | Suspend the core thread for 3 seconds. |
| **Shift+F11** | Toggle fullscreen. |
| **Shift+F12** | Take a screenshot. |
| **Shift+Ctrl+F12** | Toggle video recording. |
| **Shift+C** | Trigger a RenderDoc frame capture (when built with RenderDoc). |

## Runtime control

The engine exposes a **remote console on TCP port 7777**, usable while the application runs:

```bash
python3 tools/remote-console.py "Core.RendererService.screenshot()"
python3 tools/remote-console.py "Core.SceneManagerService.getSceneInfo()"
python3 tools/remote-console.py "Core.InputManagerService.keyPress(292, 1)"   # Shift+F3
```

On Linux/macOS `nc` works too (`echo "CMD" | nc -q 2 localhost 7777`, `-w 2` on macOS). Full
command reference: [`docs/ai-runtime-control.md`](docs/ai-runtime-control.md).

## GPU debugging with RenderDoc (optional, Linux only)

Built-in support for [RenderDoc](https://renderdoc.org/) frame capture through the
in-application API. When `EMERAUDE_ENABLE_RENDERDOC=OFF` (the default), all of it compiles to
zero-cost no-ops.

> [!WARNING]
> **Two conditions must be met on Linux, and neither is optional.** Measured Sep 2026 on a Wayland
> session, RTX 3070 Ti, RenderDoc 1.43 *and* 1.46 (identical results):
>
> 1. **RenderDoc has no Wayland support** — `renderdoccmd version` says so itself: *"Windowing
>    systems supported at compile-time: xlib, XCB, Vulkan KHR_display"*. Under Wayland the injected
>    layer does not expose `VK_KHR_wayland_surface`, GLFW reports *"Vulkan: Window surface creation
>    extensions not found"* and the engine dies on `VK_ERROR_EXTENSION_NOT_PRESENT` before the first
>    frame. Force XWayland with `Core/Video/Window/GLFW/UsePlatform` = `"X11"`.
> 2. **The Khronos validation layer and the RenderDoc layer cannot be loaded together.** With both,
>    every present is rejected — `VUID-vkCmdDraw-None-09600` (a descriptor's image is in
>    `PRESENT_SRC_KHR` where the descriptor was written expecting `GENERAL`), then
>    `VUID-vkQueuePresentKHR-pWaitSemaphores-03268` and `VUID-VkPresentInfoKHR-pImageIndices-01430`,
>    ending on `VK_ERROR_VALIDATION_FAILED_EXT`. RenderDoc wraps the swapchain (its own usage flags
>    and layouts) and validation tracks what it saw: a capture triggered from the console is
>    accepted ("captured on the next present") and **no `.rdc` is ever written, because no present
>    succeeds**. Set `Core/Video/VulkanInstance/EnableDebug` to `false` for the capture run.
>
> Term isolation, same binary, same X11 platform: RenderDoc layer alone → capture written, 0
> validation error, 90 draw calls / 18 dispatches / 55 render passes replayed. Validation alone →
> 0 error, frame presented, screenshot fine. Both → nothing is ever presented. ⚠️ This is the
> documented exception to *"validation layers ON for any rendering verification"*: RenderDoc IS the
> instrumentation for that run, and the capture replays the real submitted commands.

**Prerequisites:**

```bash
sudo apt install python3-dev swig bison libxcb-keysyms1-dev

# RenderDoc runtime (renderdoccmd, qrenderdoc):
wget https://renderdoc.org/stable/1.46/renderdoc_1.46.tar.gz
sudo tar xzf renderdoc_1.46.tar.gz -C /opt/
```

> [!IMPORTANT]
> **Register the Vulkan implicit layer yourself** — the tarball ships a manifest with an
> incorrect `library_path`, and without a valid one the loader silently never captures anything.
> Adjust the path to your installation:
> ```bash
> mkdir -p ~/.config/vulkan/implicit_layer.d
> cat > ~/.config/vulkan/implicit_layer.d/renderdoc_capture.json << 'EOF'
> {
>   "file_format_version" : "1.1.2",
>   "layer" : {
>     "name": "VK_LAYER_RENDERDOC_Capture",
>     "type": "GLOBAL",
>     "library_path": "/opt/renderdoc_1.46/lib/librenderdoc.so",
>     "api_version": "1.4.324",
>     "implementation_version": "46",
>     "description": "Debugging capture layer for RenderDoc",
>     "functions": {
>       "vkGetInstanceProcAddr": "VK_LAYER_RENDERDOC_CaptureGetInstanceProcAddr",
>       "vkGetDeviceProcAddr": "VK_LAYER_RENDERDOC_CaptureGetDeviceProcAddr",
>       "vkNegotiateLoaderLayerInterfaceVersion": "VK_LAYER_RENDERDOC_CaptureNegotiateLoaderLayerInterfaceVersion"
>     },
>     "enable_environment": { "ENABLE_VULKAN_RENDERDOC_CAPTURE": "1" },
>     "disable_environment": { "DISABLE_VULKAN_RENDERDOC_CAPTURE_1_46": "1" }
>   }
> }
> EOF
> ```

**Build with capture support.** The engine consumes exactly one file, the MIT-licensed
`renderdoc_app.h` in-application API header; there is nothing to link, the RenderDoc library is
detected at run time through the Vulkan layer. The option alone pulls the sources — no submodule,
no manual step:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DEMERAUDE_ENABLE_RENDERDOC=ON
cmake --build build --config Debug -j$(nproc)
```

The first configure with the option ON clones RenderDoc **v1.46** (~219 MB, shallow) into
`build/_deps/renderdoc-src`. To share one checkout between several build directories, or to reuse
the one `BuildRenderDocPython.cmake` created, put it at `dependencies/renderdoc` (picked up
automatically) or pass `-DFETCHCONTENT_SOURCE_DIR_RENDERDOC=<path>`. The revision is pinned in
`cmake/RenderDocPin.cmake` and overridable with `-DRENDERDOC_GIT_TAG=<tag>`.

**Capture:** launch under `renderdoccmd capture --wait-for-exit ./your-app`, or from
`qrenderdoc` (*File > Launch Application*). Press **F12** (RenderDoc) or **Shift+C** (engine
shortcut) to capture the next presented frame; the `.rdc` file lands in
`{userDataDir}/RenderDoc/{unix_timestamp}_capture.rdc`. In qrenderdoc, the Event Browser,
Pipeline State, Texture, Mesh and Resource views expose every draw call, render target and
buffer of the frame.

**Python analysis module** — for programmatic inspection of `.rdc` captures (draw-call counting,
pipeline state, texture/buffer enumeration):

The script clones the pinned RenderDoc revision into `dependencies/renderdoc` if no sources are
there yet (the full tree is required — the header alone cannot build the module), then builds:

```bash
cmake -P cmake/BuildRenderDocPython.cmake   # builds dependencies/renderdoc/build/lib/renderdoc.so

PYTHONPATH=dependencies/renderdoc/build/lib \
LD_LIBRARY_PATH=dependencies/renderdoc/build/lib \
python3 your_script.py capture.rdc
```

## Troubleshooting

### macOS: correct sky, pure black terrain

**MoltenVK 1.4 or newer is required.** SDK 1.4.357.0 bundles MoltenVK **1.2.11**, which fails to
bind the samplers of a bindless descriptor array into its Metal argument buffer. The scene then
renders with a correct sky but a **pure black terrain**, metal objects invisible — image-based
lighting contributes nothing, and there is no error message.

```bash
vulkaninfo | grep -i moltenvk          # or: MVK_CONFIG_LOG_LEVEL=3 ./your-app
brew install molten-vk
export VK_DRIVER_FILES=/opt/homebrew/Cellar/molten-vk/1.4.2/etc/vulkan/icd.d/MoltenVK_icd.json
```

Installing a newer MoltenVK next to the SDK (its own prefix, SDK untouched) or a newer Vulkan
SDK that bundles MoltenVK ≥ 1.4 both work. More in
[`docs/troubleshooting.md`](docs/troubleshooting.md) § *macOS / MoltenVK Issues*.

### Submodules missing after clone

```bash
git submodule update --init --recursive
```

### External dependencies fail to resolve

Read the
[emeraude-base external dependencies section](https://github.com/EmeraudeEngine/emeraude-base/blob/main/README.md#external-dependencies)
— folder grammar, download fallbacks and overrides all live there.

## Known issues

- **Linux/X11:** multi-monitor setups with the NVIDIA proprietary driver may freeze. See the
  [NVIDIA forums](https://forums.developer.nvidia.com/t/external-monitor-freezes-when-using-dedicated-gpu/265406)
  for workarounds.

## Status

Beta, actively developed. Version history: [`CHANGELOG.md`](CHANGELOG.md). Current tasks and
known defects: [`docs/todo/`](docs/todo/) (one file per open idea) and
[GitHub Issues](https://github.com/EmeraudeEngine/emeraude-engine/issues).

## Documentation

Engine-internal documentation lives in [`docs/`](docs/) — start with:

| Document | Content |
|---|---|
| [`docs/architecture-philosophy.md`](docs/architecture-philosophy.md) | Design axioms and why the engine is shaped this way. |
| [`docs/coordinate-system.md`](docs/coordinate-system.md) | The Y-UP convention, in full. |
| [`docs/graphics-system.md`](docs/graphics-system.md) | Rendering architecture (+ `graphics-subsystems.md`, `render-targets.md`, `shadow-mapping.md`). |
| [`docs/saphir-shader-system.md`](docs/saphir-shader-system.md) | Runtime shader generation. |
| [`docs/scene-graph-architecture.md`](docs/scene-graph-architecture.md) | Scenes, nodes, components (+ `multi-scene-resource-ownership.md`). |
| [`docs/resource-management.md`](docs/resource-management.md) | Async loading and fail-safe resources. |
| [`docs/physics-system.md`](docs/physics-system.md) | Physics and collision. |
| [`docs/ai-runtime-control.md`](docs/ai-runtime-control.md) | Remote console command reference. |
| [`docs/troubleshooting.md`](docs/troubleshooting.md) | Platform and driver issues. |
| [`AGENTS.md`](AGENTS.md) | Guidelines for AI coding assistants. |

## Contributing

1. Fork the repository
2. Create a feature branch (`git checkout -b feature/amazing-feature`)
3. Commit your changes
4. Push the branch and open a Pull Request

Follow the existing style ([`docs/cpp-conventions.md`](docs/cpp-conventions.md) — tabs, C++20,
cross-platform strict) and keep warnings clean: they are errors by default.

## License

**GNU Lesser General Public License v3.0 (LGPLv3)** — see [`LICENSE`](LICENSE). You can use the
engine in open-source **and** commercial projects, link against it without opening your own
code, and modify the engine itself (modifications stay LGPLv3).

A few third-party notices must travel with a binary distribution (the LTC tables, BSD style):
[`docs/third-party-notices.md`](docs/third-party-notices.md).

## Support

- **Issues:** [GitHub Issues](https://github.com/EmeraudeEngine/emeraude-engine/issues)
- **Discussions:** [GitHub Discussions](https://github.com/EmeraudeEngine/emeraude-engine/discussions)
