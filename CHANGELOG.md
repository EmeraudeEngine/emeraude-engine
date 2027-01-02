# Development History Log

## Unreleased
- **A character pushes a crate without making it hop, and no longer moves what is too heavy for it (fix and new, owner decisions 2027-01-02).** The push is applied at the centre of mass of the body, or at the height set by the new `CharacterController::setPushHeight()` (-1 its bottom, 1 its top), and brings it to the character's own speed, never past it; `setPushForce()` is the largest force, shared by all the bodies of a step. The push is solved with the contacts and the joints (`SoftStepSolver::Drive`), and the solver no longer pushes a second time with the character's walk (`SoftStepSolver::Manifold::ignoredApproach`): a crate of 100 kg stays in its place, and a body is no longer thrown by the restitution of the character. API changes: `CharacterWorldInterface::push()` takes a `Push` and answers the present speed of the body, `SoftStepSolver::step()` takes the drives.
- **The on-screen notifications are drawn in Unicode (fix and new, owner decisions 2027-01-02).** An accented letter came out as two wrong characters (emeraude-base read the UTF-8 text byte by byte). A character the default font lacks is now searched in the fonts of the new setting `Core/Video/Overlay/FallbackFonts` (font resources the application provides, `Unifont` by default, loaded in the background), else it is an empty box. Overlay doc 02 § The fallback fonts of the notifications.
- **The effects and the ambience have their volume (fix, owner decisions 2027-01-02).** `Core/Audio/SFXVolume` was declared and never read. It now drives every sound effect, and the new `Core/Audio/AmbienceVolume` the ambience of a scene; both are 1 by default (the first was declared at 0.6): nothing changes until one is lowered. `Audio::Manager::setFamilyVolume(family, volume)` changes them on a playing sound, and the console reads and sets the four volumes (`Core.AudioManagerService.getVolumes`, `setVolume`). **API change:** `Audio::Manager::requestSource()` takes the family of the sound (`Audio::SoundFamily`), and `Audio::Source::gain()` answers the gain as set.
- **The temporal anti-aliasing no longer draws a comb in a swell, nor dark grains where a figure has passed (fix, owner decisions 2027-01-02).** The depth test which rejects the history is graded between 1 and 3 % instead of cut at 1 %, and a rejected history is held among the colours really present around the pixel.
- **The auto-exposure meters on a histogram: a black background no longer turns what is lit white, and the level no longer depends on the resolution (fix, owner decision 2027-01-02).** Every pixel is read once by a compute pass; the black ones (1e-4 nit or less) weigh nothing, and the average is taken between two percentiles of the lit ones, 10 and 90 by default: `Camera::setMeteringPercentiles(low, high)` and the console command `Camera.setMeteringPercentiles` (new). A picture wholly black holds the last exposure. Scenes with an automatic exposure change level (the atrium of Sponza is 0.58 EV darker at 1280 × 720); a pinned exposure does not. Graphics doc 13-12 § 49.
- **A scene with lamps replaced by a scene without one no longer leaves a freed buffer in use (fix, 2027-01-01).** The deferred resolve kept its descriptor sets when the scene target changed; they still named the tile masks of the previous target, and the sun's pass bound them (`VUID-vkDestroyBuffer-buffer-00922`, `VUID-vkFreeMemory-memory-00677`).
- **A scene deleted while it loads gives all its memory back (fix, owner decision 2027-01-01).** `Resources::Manager::unloadUnusedResources()` leaves what is still loading, or held by the pass over the CPU copies; the new `Resources::Manager::unloadSurvivors()`, called by the main loop, unloads it once nobody uses it, with the dependencies its loading asks for after the purge. `ContainerInterface` gains `trackSurvivors()` and `unloadSurvivors()`; `ResourceTrait` gains `LoadingThreadScope`, `markAsRequested()`, `markAsSurvivor()` and `isSurvivor()`.
- **A file viewed gives its GPU memory back when a scene replaces it (fix, 2027-01-01).** The engine still held the viewer scene while deleting it ("The scene '+ModelViewer' is still held…"): the purge released none of its resources, 206 MiB for one glTF model. The same for a file the viewers refuse.
- **`Core::openFiles()` answers what became of each file (API change, owner decision 2027-01-01).** It returns one `Core::FileOpening` per file (`Opened`, `Refused` or `Ignored`, with the notice shown to the user) instead of `Core::UnopenedFiles`, which counted a file taken and not opened as opened. `onCoreOpenFiles()` does not change.
- **`Net::TCPServer` can be closed while `accept()` waits on another thread (fix).** `close()` destroyed the Asio acceptor under the running call: a segmentation fault in `accept()` when the close fell at the end of its timeout. It now wakes the waiting call at once, waits until it has left the acceptor, then destroys it; the state accessors are thread-safe, and a second concurrent `accept()` fails with `std::errc::operation_in_progress`. Check: `tools/net-check/tcp_server_check.cpp`.
- **`Window::executeWithoutCallbacks()` is removed (API change, owner decision 2026-12-27).** Nothing called it any more, and it ran its function under the native-surface lock, against the rule of 2026-11-14.
- **The temporal anti-aliasing no longer smears a swell on its shore (fix, owner decision 2027-01-01).** The foam stayed on the wet sand a wave uncovers, in stripes at a low frame rate. What shows water now says so in the alpha of the reactive mask (`R8G8B8A8_UNORM`, it was `R8G8_UNORM`), and the history is dropped where the water came or left.
- **`DirectionalLight::direction()` answers the light's present direction (fix).** It read the value staged for the GPU, (0, 1, 0) before the first update; it now resolves the direction from the light's world coordinates (`resolveDirection()`).
- **The tools compile in the ISO dialect (owner decision 2026-12-19).** The template guard, the texture bake, the MCP relay and the stress / fault-injection executables took CMake's default `EXTENSIONS ON` (`-std=gnu++20`) while the engine compiles with `-std=c++20`: a GNU extension used by mistake compiled on GCC / Clang and failed on MSVC only. They set `C_EXTENSIONS` / `CXX_EXTENSIONS Off` now; no source needed a change.

## Version 1.5.0 (2026-12-15)
 - Requires emeraude-base 1.7.0.
- **The engine builds without RTTI (API change, owner decisions 2026-12-15).** No `dynamic_cast`, `dynamic_pointer_cast`, `typeid` or `std::type_index` is left, and emeraude-base 1.7.0 turns RTTI off by default (`EMERAUDE_DISABLE_RTTI` = `On`). What replaces them: virtual accessors returning `nullptr` by default — `Renderable::Abstract::skeletalData()`, `Vulkan::TextureInterface::asResource()` / `asRenderTarget()`, `RenderTarget::Abstract::asTexture()`, `AVConsole::AbstractVirtualDevice::asRenderTarget()`, `GroundLevelInterface` / `SeaLevelInterface::asRenderable()`, `Material::Component::Interface::asTexture()`, `ViewMatricesInterface::asCascaded()`, `CollisionModelInterface::asTriangleMesh()`; exact-type witnesses on a per-leaf `classUID()` = FNV1a(`ClassId`) — `Component::Abstract::isComponent< T >()` / `as< T >()` (T must be `final`; they replace the virtual `isComponent(const char *)`), `AbstractEntity::getComponent< T >()` / `getComponentsOfType< T >()` (exact type), `ResourceTrait::as< T >()`, `AbstractEntity::as< T >()`; `Resources::Manager` keys its containers on `containerKey< T >()` and refuses two resource types with one `ClassId` (fatal trace, the service does not start). A consumer that cast an engine object must use these. `docs/cpp-conventions.md` § No Run-Time Type Information; runs `2026-12-15-multi-rtti-free-cascade-validation` and `2026-12-15-multi-rtti-default-flip-validation`.
- **Render lists: the translucent order no longer depends on undefined behaviour (fix).** The translucent lists negated a distance and converted it to `uint64_t`: x86-64 came out back to front by accident, arm64 saturated every key to 0 (octree-walk order). `RenderBatch::distanceKey()` quantizes without any out-of-range conversion (a NaN, an infinity or a distance from 10^15 m is the farthest key), `backToFrontKey()` = `UINT64_MAX − distanceKey()`, and the four translucent lists use `createBackToFront()`. Scenes doc 15 § Sort keys.
- **Auto-exposure: the meter no longer freezes in a frame-rate band (fix).** The adaptation history was a half float, whose spacing swallowed small per-frame steps: the same noon sky metered 0.8 to 1.3 EV short depending on the frame rate. The two 1×1 adaptation targets are `R32G32_SFLOAT` (same VRAM). Run `2026-12-06-rtx-3070-ti-auto-exposure-dead-band-fix`.
- **sRGB swap chain: `Core/Video/EnableSRGB` no longer changes the image (fix).** On a `_SRGB` swap chain every writer (the final pass, the overlay, the gizmos, the compass) wrote display codes that the hardware encoded a second time. They now decode them first (`Renderer::swapChainEncodesSRGB()`, `setSRGBTarget()` on `PostProcessing`, `OverlayRendering`, `GizmoRendering`). A translucent overlay pixel can still differ by a few codes (linear blending). Vulkan doc 02 § Swap-Chain Format Configuration.
- **The MCP relay waits for its first verdict before answering a client (fix).** A client that sent `initialize` as soon as it started the relay got "not running" while the application ran; its lines are now held until the relay knows (bounded by `FirstVerdictTimeout`, 2 s). Console doc 08-7c.
- **The MCP client installer names the `claude` it runs (owner decision 2026-12-12).** When `claude` is found only at a known location (not in PATH), the command handed back to the user starts with its full path instead of a bare `claude` (`ClientInstaller::claudeCodeCommand(context, program)`, `ClientInstaller::quotedArgument()`); the Claude Code status gains `executable` (the binary that runs, empty when none), repeated in the journal line.
- **A console caller reads the MCP client installer's outcome (fix, owner decision 2026-12-12).** `installMCPClient`, `uninstallMCPClient` and `mcpClientStatus` answer the console with their fallback only (their result is deferred), whose note wrongly pointed at `mcpClientStatus()`: the Controller now keeps the last outcome (`Controller::lastMCPClientOutcome()`), traces each one in the journal, and the console-only `Core.lastMCPClientOutcome()` returns it.
- **An MCP client reaches the application across its restarts: the stdio relay and its installer (new, owner decisions 2026-12-12).** `emeraude-mcp-relay` (`tools/mcp-relay/`, target `EmeraudeMCPRelay`, built on demand, links the foundation only) is the program an MCP client starts: it reads the discovery file given as its argument, relays both protocol eras to the running server, keeps the client informed (`list_changed`) when the application comes and goes, and answers by itself while it is closed. An application ships it beside its binary (`add_dependencies(<application> EmeraudeMCPRelay)`). `Console::MCP::ClientInstaller`, owned by `Console::Controller`, registers it with Claude Code (through `claude mcp add --scope user`, never by editing its files) or Claude Desktop (its `claude_desktop_config.json`, merged, the former file kept as `.bak`), on its own thread. Console commands `Core.installMCPClient(client)`, `Core.uninstallMCPClient(client)`, `Core.mcpClientStatus()` (console only); the outcome comes as the new notification `Console::Controller::MCPClientsChanged` (a JSON string), forwarded to the application's `onCoreNotification()`. Console doc 08-7c.
- **Windows: a listening port is exclusive (fix).** The MCP server, the remote console (TCP 7777) and `Net::TCPServer` set `SO_REUSEADDR` on Windows too, where it lets a bind succeed on a port another program's listener holds: both then shared the port. They now set `SO_EXCLUSIVEADDRUSE` on Windows (`SO_REUSEADDR` stays on Linux and macOS) through `Base::Network::setListeningAddressSharing()`.
- **The MCP server never runs without a token, and publishes where it runs (behaviour change, owner decisions 2026-12-11).** With `Core/MCP/BearerToken` empty, each start of the server makes a new random token (`Base::Network::secureRandomHex()`, 256 bits); a generator failure keeps it closed. The token is never traced: the server writes its endpoint, the port actually bound, the token, the process id and its client name in `mcp-endpoint.json`, in the configuration directory (`mcp-endpoint-<PORT>.json` for a run opened by `--enable-mcp=PORT`; not readable by other users: `0600` on POSIX, the ACL of the user's profile on Windows; written aside then renamed, removed when the server stops). ⚠️ `claude mcp add --transport http <name> <url>` without `--header "Authorization: Bearer <token>"` no longer works; `tools/mcp-conformance.py` takes `--discovery <file>` or `--token`. `Core.remoteConsoleStatus()` gives the file's path (`mcpDiscoveryFile`). Console doc 08-7b § Lifecycle, token and discovery file.
- **A taken MCP port no longer keeps the server closed.** When `Core/MCP/Port` is in use (or access denied, as Windows reports a port held exclusively), the server listens on a port the system chooses, with a warning, and the discovery file gives it. `--enable-mcp=PORT` stays strict. `MCP::Server` takes the fallback flag (API change) and gives `port()` and `bearerToken()`.
- **The MCP server starts and stops live (new).** `Console::Controller::setMCPEnabled(bool)` (any thread; applied by the next `poll()`, which saves `Core/MCP/Enabled`, except in a run opened by `--enable-mcp`) and the console command `Core.setMCPEnabled(enabled)` (console only, not an MCP tool). A start reads the settings of that moment and makes a new token; a stop removes the discovery file, then disconnects the clients. `isMCPServerRunning()` and `MCPDiscoveryFile()` (main thread).
- **Deferred console results: one MCP call can carry an action that ends elsewhere (new).** A command returns `CommandResult::deferred(Console::Deferral::create(wait, fallback))` and later calls `Deferral::complete(result)` on the main thread. The MCP server holds that call's answer without blocking the main thread, and answers the result when it comes, or the fallback once `wait` has passed (a later `complete()` is ignored). The in-application console and the remote console answer the fallback at once. New `Console/Deferral.hpp` (`EMEN_LEAN_API`), `OutputKind::Deferred` (the mark every printing channel skips), `Output::deferred()` / `deferralState()`. Console doc 08-7b § Deferred results.
- **Windows lean exports: an application can register its own console commands.** In an application that forces the LEAN exports, a console object of its own (`Console::ControllableTrait` with a typed `bindCommand()`, and so its own MCP tools) failed to link on MSVC (18 unresolved externals). `Console::ControllableTrait`, `CommandResult`, `CommandSignature` with its argument helpers, `Parameter` and `Argument` are now `EMEN_LEAN_API`. This changes nothing on Linux and macOS, nor with the default full exports. `docs/windows-export-api.md` § 7.
- **The console's `exit` never opens the force-quit dialog, and forces itself (behaviour change, owner decisions 2026-12-10).** `exit` / `quit` / `shutdown` from the remote console, from an MCP client (tool `exit`) or as the console's bare built-in still ask the application first (`onBeforeCoreStop()`), but a refusal no longer leads to the modal "Force Quit / Wait More" dialog: it ran on the main thread, which also serves the console and the MCP server, so the caller hung until the user answered. The command gains an optional `force` argument: `exit(force=true)` forces a quit the application has refused for `ForceQuitMinimumDelay` (10 s) or more, and ends as "Force Quit" does (exit code 99, a last `onBeforeCoreStop()`); before that it answers the time left, and with no refused quit pending it says to call `exit` first. `exit` now says whether the application agreed or was only asked. `Core::requestStop()` / `StopOrigin` and `Core::forceStopFromConsole()` (private) carry it; `Core::stop()` is unchanged. Source-tree docs 02 and 09.
- **`Console::MCP::Configuration` replaces `Console::MCP::ApplicationGuide` (API change).** An application shapes its MCP server with one value object, the last argument of `Core`'s constructor, built with chained setters: `setClientName()` (the name clients register the server under), `setGuide()` (the former supplement, same 4096-byte rule), `setEnabledByDefault()` / `setDefaultPort()` (the defaults of `Core/MCP/Enabled` / `Core/MCP/Port`; the settings file still wins) and `expose()`. Replace `Console::MCP::ApplicationGuide{text}` with `Console::MCP::Configuration{}.setGuide(text)`; the header is `Console/MCP/Configuration.hpp`. Console doc 08-7b § The application's part.
- **The MCP exposure is an allowlist the application declares (new).** `expose("Core.WindowService")` exposes a branch of the engine's console tree, `expose("Core.RendererService.screenshot")` one command. Without any call the whole engine is exposed, as before. The application's own console objects are always exposed. A hidden command is absent from `tools/list`, unknown to `tools/call`, and remains a console command. A listed path that covers no command is traced.
- **MCP tool names are `<object>_<command>` (behaviour change).** A tool is named after the object that holds the command, its `Service` suffix dropped: `Core.SceneManagerService.PostProcess.select` is now `PostProcess_select` (was `SceneManager_PostProcess_select`), `Core.SceneManagerService.DirectionalLight.setProjectionBoost` is `DirectionalLight_setProjectionBoost`. The first-level names do not change (`Renderer_screenshot`, `Window_getState`, an application's `Stage_loadDemo`). A client or a script that called a component adapter's tool by its old name must use the new one; the console paths are unchanged.
- **The tool-name budget follows the client name.** Claude Code calls a tool `mcp__<client name>__<tool>` and refuses more than 64 characters: the longest tool name is now `64 − 7 − len(client name)` (it was a fixed 49, sized for `emeraude`). The client name is the one the application declares (1 to 24 characters of `A-Za-z0-9_-`), or one derived from its name. The start-up log gives it with the matching `claude mcp add` command, and every `tools/list` gives it in its `_meta` (`org.emeraude-engine/clientName`, `org.emeraude-engine/maxToolNameLength`). `tools/mcp-conformance.py` checks both (`--expect-client-name`).

## Version 1.4.1 (2026-12-03)
 - Requires emeraude-base 1.6.4.
- **`Vulkan::Sync::MemoryBarrier` is renamed `Vulkan::Sync::GlobalMemoryBarrier` (API change).** Its header is now `Vulkan/Sync/GlobalMemoryBarrier.hpp`. The new name is the specification's term for `VkMemoryBarrier`. The old name could not stay because `winnt.h` defines a `MemoryBarrier` macro. A Windows consumer that included `windows.h` before the engine's headers saw the class under another name: the code compiled, then `CommandBuffer::pipelineBarrier(const Sync::MemoryBarrier &, …)` failed to link (`LNK2019`). Update the type name and the include; the constructor and the behaviour are unchanged. `docs/caution-points.md` § *a public name must not be a Windows macro*.
- **`Vulkan::CommandBuffer::pushConstants()` (new).** An application that records its own pass with the engine's Vulkan wrappers can now push constants. Such an application cannot call the Vulkan entry points itself. Vulkan doc 09 lists the wrapper calls such a pass uses.
- **Windows lean exports: the wrappers needed to record a pass are exported.** In an application that forces the LEAN exports, a pass recorded with the wrappers failed to link. Sixteen `src/Vulkan/` classes are now `EMEN_LEAN_API`: `AbstractDeviceDependentObject`, `CommandBuffer`, `CommandPool`, `ComputePipeline`, `DescriptorPool`, `DescriptorSetLayout`, `Framebuffer`, `GraphicsPipeline`, `ImageView`, `Loader`, `PipelineLayout`, `Queue`, `RenderPass`, `Sampler`, `Sync::Fence` and `VertexBufferObject`. `Saphir::ShaderManager` also gains its export macro. This changes nothing on Linux and macOS, nor with the default full exports. `docs/windows-export-api.md` § 7.

## Version 1.4.0 (2026-12-01)
 - Requires emeraude-base 1.6.3.
- **Every GPU allocation names its memory family, and the movement of memory is counted (new).** `Vulkan::MemoryFamily` (16 families) and `Vulkan::MemoryLedger` (`Device::memoryLedger()`): a `Buffer` or an `Image` declares its family before its creation (`setMemoryFamily(family, ClassId)`); VMA names the allocation `"<Family>/<ClassId>"`, in Release too, and the ledger counts its creation, its destruction (where VMA really frees it), the staging uploads into it and the direct CPU writes (`noteHostWritten()`: `Buffer::writeData()` counts itself, a code writing through `mapMemory()` reports the bytes it wrote). `getGPUMemory` answers a `families` section. An allocation without a family is `Unclassified` and WARNED at its creation: a consumer that creates its own buffers or images tags them. Graphics doc 37 § Memory families.
- **Fixed: SSGI drew a regular grid over sloped geometry at 1280 × 720 (a line every 10 px across, every 45 px down), and SSAO a weaker one.** Their half-resolution passes read the centre's depth and normal on the corner four G-buffer texels share: the texel returned followed the rounding of the interpolated UV, and the position was unprojected half a texel away from it. They now name their texel by integer arithmetic and unproject from its centre (`Graphics/Effects/Shared/GBufferTexelGLSL.hpp`, new: `reducedSize()`, `sourceGLSL()`, GLSL `emGBufferTexel()` / `emGBufferTexelUV()`). The picture changes slightly where those two effects act (graphics doc 13-12 § 45).
- **An ocean is calm where the land shelters its water (new).** A basin enclosed in an island, or joined to the open sea by a passage narrower than `OceanSurfaceParameters::shelterMinimumPassage` (30 m), keeps only the share of each wave cascade `shelteredWaveShares` states: the swell goes, the smallest waves stay. The scene presents its ground to its sea (`Scenes::SeaLevelInterface::adaptToGround()`, a new pure virtual; `Scene` calls it whenever it holds both), `Renderable::OceanResource` builds its shelter map from the ground's heights (`Graphics::SeaShelterMap`, base `VertexFactory::buildShelterMap()`), and `Geometry::OceanSurfaceResource::setShelterMap()` uploads it: one more texture in the surface's set (binding 5), read by the displacement, the normals and the whitecaps through `ocCascadeWeight()`. The open sea is unchanged. Graphics doc 44.
- **One source for where an ocean's surface stands (API change).** The underwater view's waterline compiles the ocean's own GLSL (`Saphir::Generator::getOceanSurfaceStandingSource()`, `ocSurfaceRiseAt()`) over the ocean's own resources; `Graphics::SeaSurfaceWaves` now carries those resources (the displacement, the shelter map, the surface's uniform block of the frame) and no longer the cascades' sizes and weights.
- **The view from under the sea (new): a sea that declares its water gets an underwater view.** `Scenes::WaterMedium` (new) describes the water of a sea — the colour the light keeps after a distance, a scattering per channel — and a sea declares the one its surface material states: `StandardResource::setWaterVolume()` (new; `Material::Interface::waterVolume()`, new) sets in one call the absorption over the real water column, water's index and what the back face shows, and the sea that wears the material answers it (`Scenes::SeaLevelInterface::waterMedium()`, a new pure virtual) — one statement, the view from above and the view from below agree by construction. Such a sea is drawn on both sides, its surface material shades its back face as the interface seen from inside the water (no column, no foam, the index inverted, the total internal reflection around Snell's window), and the scene gets `Effects::Atmosphere::WaterVolume` (new, slot `WaterVolume` after `Fog`, filed by the scene — `Core/Graphics/PostProcessing/WaterVolume/Enabled`): the water between the eye and what it sees, a pixel being under water when its near-plane point stands below the DRAWN surface (`Graphics::SeaSurfaceWaves`, `SeaLevelInterface::surfaceWaves()`, new). Where a frame's view stands against the sea is decided once a frame for every effect (`Graphics::SeaImmersion`, new: `Clear`, `Astride`, `Submerged`; `FrameContext::seaImmersion`). A sea that declares no water is unchanged. Not in it: the sun dimming with depth on what it lights, the caustics, the beams, the sound (their own items). Verified on Linux, macOS and Windows (not on AMD). Graphics doc 13-12 § 44.
- **Fixed: the shore foam drew a thick straight white line along the horizon for an eye near the sea level.** The foam reads the depth where the line of sight lands and is painted where it enters the water: at a grazing view all the water in front of a shore read as shallow. The band is now kept only where the sight lands near where it entered (it fades between two and four foam widths of horizontal run under the surface). The band also thins at moderate heights. Graphics doc 05 § Depth-based opacity and shore foam.
- **`VolumetricLight` sees the sun through the sea's surface when the eye is under it.** Its occlusion mask counted the sea's underside, which writes its depth, as a wall. On a frame whose view is not clear of a sea that declares its water (`FrameContext::seaImmersion`), the pass also reads the depth from before the translucent pass: the sky behind the surface counts, for what the surface transmits from below (Snell's window).
- **`Scenes::WaterMedium::diffuseReflectance()` (new), the material block's `volumeReflectance` (new).** The diffuse reflectance of the water behind a surface that declares it (`StandardResource::setWaterVolume()`): what its back face shows where the reflection is total, lit from the other side of the surface by the sky and by each direct light. The material block grows by one vec4 (152 floats).
- **The participating media are a family (API change).** `Scenes::ParticipatingMedium` is now the common level (absorption and scattering per channel, the phase anisotropy, the enabled state); the air of a scene is `Scenes::AtmosphericMedium` — the former class, same members — set with `Scene::setAtmosphericMedium()` (was `setParticipatingMedium()`) and read with `atmosphericMedium()`. Rendering unchanged (measured on the fog's own scene).
- **The seas are a family (API change).** `Graphics::Renderable::AbstractSea` (new) holds what `BasicSeaResource` and `OceanResource` each carried: the level, the surface material, the flat-level answers. `BasicSeaResource` is `final`; its public `setWaterLevel()` is removed (it moved the answer, never the grid, and nothing called it).
- **Fixed: dark patches in a terrain's hollows near the camera, in the ray-traced lane.** A `TerrainResource`'s ray-tracing proxy takes the finest step its triangle budget allows (5 m cells for a 2048-cell terrain of 1.25 m cells): in a hollow the drawn ground lay under it, and the traced contact shadows, ambient occlusion and indirect light started their rays inside the proxy. The proxy now keeps the terrain's own cells in a window around the camera, reached through nested levels that halve the cells (`CDLODTerrainParameters::rayTracingProxyDetailRadius`, 128 m, and `rayTracingProxyDetailSlack`, 64 m; base `VertexFactory::buildNestedLattice()`); the rest of the proxy keeps its step. The proxy is rebuilt as the camera travels (about every 70 m; a rebuild's BLAS is built synchronously, about 4 ms for 655 000 triangles). `Core/Graphics/RayTracing/TerrainBLASMaxTriangles` is read when the terrain loads; a window that does not fit it is left out with a warning. New constants `RTContactShadows::FadeRangeFactor` and `RTAO::FadeRangeFactor`.
- **`VehicleAidSettings::holdAtStandstill` (new), `holdSpeed`, `VehicleController::isHoldingAtStandstill()`.** A third aid of the wheeled vehicle: without a drive input, once the chassis is slower than `holdSpeed` (0.5 m/s), the vehicle applies its own service brakes in full and keeps them until a drive input comes. A stopped vehicle with its hand brake released rolled away on a slope as soon as something woke its chassis. Off by default. Physics doc 19 § Electronic aids.
- **`Scene::raiseTemporalDiscontinuity()` is public.** The code that switches an emissive material (a vehicle's brake lamps, a sign that lights up) tells the scene its lighting stepped: such an emission is no light of the light set, and the engine could not see it step. The 25 frames that follow are marked and the temporal integrators converge at once. Graphics doc 13-12 § 43 § *The public raise*.
- **The deferred light resolve shades a light that projects a texture.** A point or spot light with a colour projection was a forward pass over every lit batch; the resolve now samples the projection itself (a spot's picture through the light's matrix, a point light's still cubemap), from the bindless table bound as its second set and a parallel buffer of projections (80 bytes a light slot). `LightSet::isDeferredPunctualLight()` takes a fourth argument, `projectionResolved` (API change). Two projecting spots of 100 m of reach: `ScenePass` +0.05 ms instead of +1.47 ms at 1280×720. An animated cubemap keeps its forward passes. Graphics doc 38 § *A light that projects a texture*.
- **Fixed: the traced lanes ignored a light's colour projection.** RTR, RTGI and the irradiance probes shaded their hit points with a projected light's full cone: a spot whose pattern lets a few percent of its cone through (a headlight's dipped beam, a flashlight) lit the reflections and the bounces tens of times too much. `LightSet::GPULightData` grows from four to nine vec4 and carries the projection (kind, bindless index, boost, the light's matrix) from the published block; the three lanes read the list through `Graphics/Effects/Shared/TracedLightGLSL.hpp` (`EmTracedLightStride`, `emTracedLightProjection()`). A spot's picture and a point light's cubemap are carried; a directional light's projection and an animated cubemap are not. Scenes doc 16.
- **Fixed (macOS): a process that shows no window was put into App Nap 30 s after its launch.** The whole process fell to priority 4, the logic thread lost its real-time policy and the simulation ran at about 15 cycles a second instead of 60. `PlatformSpecific::ProcessActivity` (new, macOS) is an RAII token holding an NSProcessInfo activity (user initiated, latency critical, the system's idle sleep still allowed); `PlatformManager` holds it for the whole run, with a window or without one. `docs/caution-points.md` § *macOS: App Nap demoted a window-less process after 30 s*.
- **Fixed: the first frame of a camera cut was streaked from edge to edge when the motion blur was on.** The view matrices' frame history now knows when the previous frame is not its past: `ViewMatricesInterface::breakFrameHistory()` (called when another source feeds a render target), `latchFrameHistory()` (the renderer, once per frame; another scene breaks it too) and `frameHistoryContinues()` (`FrameView`). On such a frame the previous matrices are the frame's own, TAA, the GI denoiser, the volumetric light and the depth of field's focus drop their history, and the motion blur passes the frame through. `Renderer.temporalCapture` writes `"viewDiscontinuity"` per frame. Graphics doc 13-12 § 43.
- **`LoaderOptions::perLoadMaterialNames` / `perLoadKey` (new, glTF loader).** The named materials, and the mesh resources that use them, are created for one load under a caller's key (`…@<key>`) instead of being shared by every load of the file: an object can drive its own material at runtime (a vehicle's brake light) without lighting every other object built from the same file. The geometry, the textures and the other materials stay shared. Scenes-loaders doc 02.
- **`Physics::Vehicle::brakeInput()` (new).** The service brake as `setInput()` left it, beside `forwardInput()`.
- **`Component::Camera::copyPhotographicSetup(const Camera &)` (new).** A camera takes the whole photographic setup of another one (format, exposure triad and its modes, focus mode, glare, the four materialized effects, the view distance, the lens effect stack) and keeps its own shot (framing, nearest object distance, projection kind): cameras that film one scene from several places share one look, and a cut between them (`Scene::switchToCamera()`) changes the point of view only. Refused for a technical camera. Graphics doc 13-12 § 23.
- **`Scene::castRay()` (new).** What a ray meets first in the scene's physics world, as a `Scene::RayHit`: the entity (null for the ground), the point, the surface's normal toward the origin, the distance. The same shapes the bodies collide with. Scenes doc 27.
- **Fixed: a beam whose points move was culled on the box of its last content update.** `ComponentBoundariesModified` refreshes the entity's render box too (`AbstractEntity::refreshRenderBoundaries()`), no longer its collision shape alone. Graphics doc 33.
- **A character is told when a dynamic body runs into it.** `Component::CharacterController::Struck`, data `Physics::CharacterController::Strike`: the body's own speed toward the character and its mass. Until then only the body was told. Physics doc 17 § Struck by a dynamic body.
- **`Scenes::NavigationInterface` (new) and `TileWorld::Navigation` (new).** Where a body may go over a tile layout and the way to a point: `isClear(from, to, clearance)` — the straight way, a line of sight as well — and `waypoint(from, to, clearance)`; the consumer says which cells are open (`build(layout, isOpen)`). TileWorld doc 01 § Navigation.

## Version 1.3.1 (2026-11-20)
 - Requires emeraude-base 1.6.1.
- **Overlay: a missing transition buffer is no longer reported as a size divergence.** `Surface::recreateTransitionBufferToRequestedSize()` printed its "diverges" Warning for a retired or never-created buffer too, with the stale pixmap size ("2x1 diverges from 2x1", 2 417 warnings in one resize storm). The Warning is kept for a valid buffer of another size, with both real sizes; a missing buffer is a Debug line.
 - **Overlay: a hidden surface defers its size rebuild until it is shown.** `Surface::processUpdates()` skips the size rebuild and the provider-driven transition resize while the surface is hidden: the size generation stays ahead, the request stays raised, and `show()` brings the pass that rebuilds once at the current size. Every window resize rebuilt the buffers of every surface of the screen, the hidden ones included.
 - **Fixed: a window resized faster than the swap-chain is recreated never released the retired objects.** Each frame found the swap-chain out of date, recreated it — retiring a whole generation of render targets — and dropped before `DeferredDestructor::tick()`: 1 776 pending entries and 5.5 GiB of device-local memory after 48 s of resizes every 50 ms, then `VK_ERROR_OUT_OF_DEVICE_MEMORY` and the exit-95 stop. `DeferredDestructor::retirementMark()` and `releaseRetiredUpTo(mark)` (new): `Renderer::recreateRenderingSubSystem()` takes the mark before its device-idle wait and releases what was retired up to it right after (a conditional entry still waits for its condition). Same stress for 10 minutes: at most 9 pending entries and 1 482 MiB.
 - **A physical device list that never settles is refused as an outdated driver (exit code 97).** When every enumeration attempt still answers `VK_INCOMPLETE`, querying a device of that list made the Vulkan loader abort the process at every launch. `Instance::preparePhysicalDevices()` queries no device, raises `physicalDeviceListUnstable()` and fails; `Core::diagnoseStartupRefusal()` refuses the startup with a `DeviceRefusal` of `Reason::UnstableDeviceList` naming the GPUs the operating system lists, their driver versions and every vendor's driver page. A list that settles after retries is still used. Test builds: `--inject-unstable-device-list`.
 - **A renderable's flag word says what the type is and is never written after the constructor (API change).** `RenderableFlagBits` keeps `IsSprite` alone. What a load or a creation function declares is a member, written before the renderable is published: the upright billboard (`setUprightBillboard()`, by the sprite's load), the vegetation wind (`enableVegetationWind()`). `Toolkit` declares a generated tree's wind and foliage layer inside the creation function, before the load. **Removed**: `HasSkeletalAnimation` and `hasSkeletalAnimation()` (nothing set the bit nor read it). A data race between a sprite's loader and a component built on it, found by ThreadSanitizer.
 - **A scene not enabled yet acts on its loaded resources through its builder.** `Component::Abstract::settleLoadedResource()` acts once on a recorded load through the virtual `onResourceLoaded()` (`Visual`, `MultipleVisuals`, `ParticlesEmitter`, `SoundEmitter` and `AbstractLightEmitter` moved the block of their `processLogics()` there — the same behaviour on a running scene); `AbstractEntity::settleLoadedContent()` and `Scene::settleLoadedContent()` do it for every component. **Fixed: the model viewer waited its whole 5 s budget at every opening**, then framed on the fallback radius: it waits for the meshes, settles its scene, then reads the boxes (`Core.openFiles` answers in 0.04 s instead of 5.06 s on a box).
 - **The node controllers are one family: a callback records, the logic thread applies (API change).** `Scenes::AbstractNodeController` (new) carries the contract — `controlNode()` / `releaseNode()` / `update()`; `NodeController` and `OrbitController` are its finalities. An input callback only records what the user asked (the keypad's steps in a bounded list of 32, the orbit's canonical state); `update()`, called by `Scene::processLogics()` at each cycle, writes the node: the logic thread is the only writer of a controlled node. The scene releases a node that leaves it from whichever controller holds it. `NodeController::connectDevice()` takes a `StepSizes`; `OrbitController::target()` returns by value. One drag in the model viewer: 31 ThreadSanitizer reports before, 0 after.
 - **Console: the scene service's commands read and write the running scene under its exclusive access.** They took a snapshot of the active scene and used it while the logic thread ran its cycle and the rendering thread built its frame. A command that prepares a resource first does it with no access held, then writes the scene under it (`setGround`, `addMesh`, `addTexturedShape`, `setBackground`, `loadGLTF`). **Refusals at this trust boundary (behaviour change)**: `addTexturedShape` refuses a position or a size that is not finite; `addMesh` and `setBackground` refuse a resource name their container does not know (they served the default one and answered a success).
 - **A frame asks its render state whether an entity draws.** Whether an entity draws anything is published with its extent (`RenderExtentKind::None`, `AbstractEntity::isPublishedRenderable()`): the two render list builders and the tangent-space pass no longer read the live flag. An instance's configuration (its flag word, draw range, shadow distance) is written in the component builder's setup, before the link, or under the scene's exclusive access (`Scene::forEachRenderableInstance()` is new; the console's `enableTBN` takes the access, `Toolkit::generateHLODProxy()` configures its instance in the setup). Four renderer switches written by another thread than the one that reads them are atomics (tangent-space display, grab pass, shadow maps, render-to-textures).
 - **A frame reads the view's near and far planes from its render state (API change).** `ViewMatricesInterface::nearPlane()` / `farPlane(readStateIndex)` (two new pure virtuals), `FrameView::nearPlane()` / `farPlane()` answer from the slot; `SelectionOutline::recordComposite()` takes the frame's view. **Removed**: `RenderTarget::Abstract::viewDistance()` and its six implementations (`ShadowMap`, `Texture`, `ImposterBake`, `SelectionDepthTarget`, `SceneRenderTarget`, `Vulkan::SwapChain`) — the view distance of a frame is `viewMatrices().farPlane(readStateIndex)`; `setViewDistance()` stays.
 - **The extent a frame culls an entity on is published per render state.** `AbstractEntity::publishRenderExtent()`, from `publishStateForRendering()`, writes the world box of what the components draw (else the collision model's, else nothing: the published position decides); `Scene::populateRenderLists()`, `populateShadowCastingRenderList()` and the cascade receiver test read `publishedRenderExtent(readStateIndex)` (`isSeenBy()`). The culling read the entity's logic coordinates, render box and collision model while the logic thread wrote them. `LocatableInterface::isVisibleTo()` stays, documented as the logic thread's. Cost on a terrain of 13 072 static entities: 4.5–5.1 ms per logic cycle before, 5.1–5.5 ms after.
 - **Four more states written by the logic thread and read by the rendering thread have a protocol (API change).** An instance's animation time is a render state slot (`publishAnimationTime()`, `frameIndexFor(passContext, pushContext)`: every pass of a frame draws the same flipbook frame; `animationTimeMS()` removed). The instance's flag word keeps configuration only — "the instanced positions are uploaded", "broken" and "an extra transformation matrix applies" left it (three enumerators removed). The editor's gizmos and the debug compass take the frame's view (`Editor::Manager::render(commandBuffer, readStateIndex)`). The scene's ambient as the traced effects add it comes from the frame's view (`ViewMatricesInterface::ambientChromaticity()` / `ambientIlluminance(readStateIndex)`, two new pure virtuals); `executeIndirectPostProcessEffects()` loses its ambient parameter. ThreadSanitizer sweep of the testbed's scenes: no report left between the logic and the rendering threads.
 - **Fixed: an unused bone influence read before the skinning matrices.** Both skinning shaders read the four matrices of a vertex whatever their weight; an unused slot held -1 in the vertex buffer — a storage buffer read out of bounds (`VUID-vkCmdDrawIndexed-storageBuffers-06936`, GPU-assisted validation only), invisible in the picture because its weight is zero. The foundation writes matrix 0 in an unused slot (emeraude-base, `Shape::writeInfluenceToVertexBuffer()`); the shaders state the precondition (every influence ≥ 0).
 - The post-process chain executor is one run object (`PostProcessor::ChainRun`, private): `PostProcessor::executeIndirectPostProcessEffects()` was one function of 466 lines. No behaviour change, none measured (identical GPU timing zones on eight scenes).
 - **Fixed: a light whose colour projection finished loading after its creation could keep a render state without it** — the registration ran on the loading thread and raced the publication of the light's block: the picture changed from one launch to the next. It runs in the light's logic cycle now.
 - **The lights share ONE logic cycle (API change for a light type).** `AbstractLightEmitter::processLogics()` is `final`: the colour projection's load, the enabled test, the animations, then the virtual `onProcessLightLogics()` — the step of one light type (empty by default; `PointLight` implements it). A light type no longer overrides `processLogics()`.
 - **`SoundEmitter`: a play that awaits its sound starts on the logic thread (behaviour change).** `play()` or `replay()` on a sound still loading awaits it; the sound starts at the logic cycle that follows the end of its load (it started on the loading thread). `stop()` and `clear()` now CANCEL an awaited play — it used to start when the load ended, after the stop. A sound whose load failed is dropped at that cycle.
 - **The frame's view is one value (API change).** `Graphics::FrameView` (new) reads the main render target's view matrices at the render state the scene latched for the frame; the post-process chain receives it in `IndirectPostProcessEffect::FrameContext::frameView`, and the thirteen effects that read the camera, `GIDenoiser` and `PostProcessor` no longer pair `Renderer::mainRenderTarget()->viewMatrices()` with a state index. `PostProcessor::executeIndirectPostProcessEffects()` and `GIDenoiser::updateFrameData()` take a `const FrameView &`.
 - **Removed**: `Renderer::currentReadStateIndex()` (the scene answers `Scene::frameReadStateIndex()`; an effect reads `context.frameView`).
 - **Fixed: the clouds' shadow map was marched on the previous frame's clouds.** `Scene::recordCloudShadowMap()` read the renderer's copy of the state index before the frame wrote it; on the path without post-processing the view archive (`archiveStateAfterRendering()`) used a stale index. Without a scene, a frame capture's camera metadata and `FrameDiagnostics::viewProjectionSparse` keep their defaults instead of reading the view at a stale state.
 - **Ray tracing is one system: a sub-service, a frame value, an effect family (API change).** `Graphics::RayTracing` (new, `final : ServiceInterface`, `Renderer::rayTracing()`) is the renderer's twelfth sub-service: it owns the acceleration structure builder, the ray-tracing set layout and per-frame sets, the skinned geometry processor and the irradiance probe volume, and its `usable()` is "the session can trace". A frame binds what it traces (`RayTracing::bindFrame()` → `Graphics::RayTracingFrame`, bounded by `RayTracing::FrameGuard`) and hands it to the effects in `IndirectPostProcessEffect::FrameContext::rayTracing`. `Graphics::AbstractRayTracedEffect` (new) is the family level of RTGI, RTR, RTAO and RTContactShadows: `requiresRayTracing()` final, `createTraceLayout()`, `bindTraceSets()`. `PostProcessStack::canOccupantRun()` is THE gate, applied by the selection and by the executor with a `PostProcessStack::FrameCapabilities` value. Scenes doc 14 § *The session, the frame, the effect family*.
 - **Removed**: `Renderer::accelerationStructureBuilder()`, `skinnedGeometryProcessor()`, `irradianceProbeVolume()` (ask `Renderer::rayTracing()`), `Renderer::currentTLAS()`, `rtDescriptorSet()`, `rtDescriptorSetLayout()`, `rtLightCount()`, `isRayTracingReady()`, `updateRTDescriptorSet()`, and `Scenes::Scene::TLAS()` (a scene answers `hasAccelerationStructure()`). **Signature changes**: `PostProcessStack::canOccupantRun(effect, capabilities)`, `syncSlotSelection(renderer, capabilities)`, `hasEnabledIndirectDiffuseProvider(capabilities)`.
 - **Fixed: a destroyed acceleration structure was read at the first frame after a scene switch** (`Renderer::m_currentTLAS`, a raw pointer kept across frames: heap-use-after-free on the rendering thread). Nothing of a frame's ray tracing survives the frame any more.
 - The ray-tracing descriptor sets are created with the ray-tracing sub-service — when the device traces AND the lighting lane may need it — no longer on the device alone.
 - **A resource's load reaches a scene object on the logic thread (behaviour change).** `ResourceTrait` notifies `LoadFinished` on the pool worker that finished the load; `Component::Visual`, `MultipleVisuals` and `ParticlesEmitter` rewrote their bounds and their entity there (data races with the logic thread, ThreadSanitizer). Their handler now only records it — `Component::Abstract::recordResourceLoaded()` / `consumeResourceLoaded()` (new, protected) — and their `processLogics()` acts on it; `AbstractEntity` defers a `ComponentContentModified` raised during its component dispatch and derives its properties once after it. An entity gets its extents at the logic cycle that FOLLOWS the end of the load, and a component answers the null bounding box while its renderable is not ready for instantiation. Scenes doc 12 § *A resource's load reaches a scene object on the logic thread*.
 - **The FBX loader honours `LoaderOptions::environmentReflectionIntensity`** (the glTF loader already did): the option was silently ignored for an FBX model. `LoaderOptions::onMeshLoaded` is documented for what it can do — the resources of its descriptor are still being created on pool tasks: read their identity, never configure them (a material setter called there raced the creation). Scenes doc 19.
 - **Six states shared by the logic and rendering threads have a protocol** (data races found by ThreadSanitizer; both threads hold the scene access shared, nothing ordered them). The scene's lifetime is ONE atomic count of logic cycles (`Scene::lifetimeUS()` / `lifetimeMS()` are derived when read); the rendering thread publishes whether an enabled effect provides the indirect diffuse (`Scenes::Scene::publishIndirectDiffuseProvider()`, new) and the logic thread reads that answer instead of walking the effect chain; a renderable's "ready for instantiation" state, `LightSet`'s enabled state and a skinned instance's "resources built" state are atomics. Scenes doc 12 § *Plain state shared by the logic and rendering threads*.
 - **API**: the enumerator `Graphics::Renderable::IsReadyForInstantiation` (bit 0 of `RenderableFlagBits`) is removed — `Renderable::Abstract::isReadyForInstantiation()` and `setReadyForInstantiation()` keep their names and signatures. `PostProcessStack::hasEnabledIndirectDiffuseProvider()` is a rendering-thread function.
 - `resources/tsan_suppressions.txt`: OpenAL Soft's allocator (`race:^al::allocator<`) — the one third-party report left on a ThreadSanitizer run of a static scene; such a run now ends with exit code 0.
 - `Scenes/Scene.hpp` no longer includes `Audio/Ambience.hpp`, `Audio/SoundResource.hpp`, `Graphics/Renderable/AbstractBackground.hpp`, `Graphics/Renderable/Types.hpp` nor `<mutex>` (forward declarations instead): a consumer that used those types, or what those headers brought (a geometry resource), through it includes them itself.
 - **A shader program that fails no longer removes its object.** A program that could not be generated marked the whole instance broken, and a broken instance's component is destroyed by its entity: an object left the scene because its SHADOW program failed. `RenderableInstance::Abstract` now keeps a refusal per render target and per purpose (`isRefusedForRendering()`, `isRefusedForShadowCasting()`): the instance is skipped for that target only, nothing is destroyed, and `retryFailedPrograms()` prepares it again (`Renderer::failedProgramsRetryCount()`). The broken state stays for structural failures.
 - **The final post-processing pass falls back to the program without effects** when the program composed from the display and lens effects cannot be generated: the picture stays (it was black), one warning says the effects are missing.
 - Test builds: `--inject-shader-compilation-failure-containing=TEXT` and `--inject-shader-compilation-failure-count=N`.
 - **A shader program that fails is reported once and not built again.** The program cache held the successes only: a failing program was generated, compiled and written to the log again at every request — at every frame for the final post-processing pass (about 170 times a second, 0.8 MB of journal a second, `onCoreShaderCompilationFailed()` at every frame). `Generator::Abstract::generateShaderProgram()` now remembers a failure under the program's key (`Renderer::hasProgramFailed()`, `rememberFailedProgram()`; `Generator::Abstract::isKnownFailure()` for a caller asked at every frame). `RenderableInstance::Abstract::setBroken(message)` traces when the instance becomes broken, not at every frame after.
 - **Console: `Core.RendererService.retryFailedPrograms()`** forgets the failed programs (each one is generated again at its next request) and answers how many.
 - **`Core::onCoreShaderCompilationFailed()` runs on the main thread (contract change).** The shader manager notifies on the thread that compiled — the rendering thread inside its frame, a build worker; `Core` records the failure there and hands it to the hook from the main loop's next cycle (at most 16 wait at once, the others are traced and their source stays in the log). It used to run on the compiling thread: the default implementation pushed into an unguarded queue the main loop reads, and an application opening its interface from the hook did so inside a rendering frame. An override which relied on running before the frame went on must follow.
 - **`Scenes::Manager::betweenLogicCycles()`** (new): runs a change between two logic cycles. What `Core::onCoreProcessLogics()` reads and another thread changes — an active game object swapped or removed, an input switch — is changed there: the hook runs outside the scene's lock and nothing else ordered the two (five ThreadSanitizer reports in the testbed, and an object could be destroyed under the hook). Never from the logic thread nor from inside an access of the active scene; an exclusive access asked from inside the change is a contract fault, traced and aborted.
 - Test builds (`EMERAUDE_FAULT_INJECTION`): `--inject-shader-compilation-failure=NAME` makes the named shader's compilation fail as a GLSL error does.
 - **Pipeline cache: a driver which crashes while giving its data is asked once.** The save at exit leaves a marker (`pipeline.cache.saving`) around `vkMergePipelineCaches` / `vkGetPipelineCacheData`; a launch which finds it writes a refusal naming the device and its driver (`pipeline.cache.nosave`), and the cache is no longer saved with them until the driver changes or `--clear-renderer-cache` is passed. The cache stored before is still restored. One crash per machine and driver instead of one at every exit (an Intel driver in production). Test builds: `--inject-pipeline-cache-save-crash`.
 - **Window: the fullscreen switch no longer stores the size of a minimised or empty window.** `Window::switchToFullscreenMode()` has the refusal `onTerminate()` already had (a warning, the size stored before is kept, the switch goes on): it was the one writer of the stored window size left without it.
 - **Console: `Core.WindowService.iconify()` and `getBackOnDesktop()`**, and `getState()` gains `"iconified"` (as the window system reports it: never on Wayland).
 - **A render target's dump has a unique file stem.** `Graphics::FrameCapture::firstFreeStem()` (new, public, static) is the naming rule of the captures directory — the first free second — and `dumpRenderTarget` uses it as the screenshots do: two dumps of one layer within a second no longer share a name (the second was refused, "already exists").
 - **A render target is read back on the queue which renders it.** `Vulkan::TransferManager::setReadBackQueue()` (new; the renderer names its queue): `downloadImage()` submits its copy there, where the queue's order places it between two passes, and refuses without it. The copy went on another queue of the family, ordered against nothing: `dumpRenderTarget` could read a target while its pass was running — two faces of a shadow cube read empty in some launches. The command no longer calls `Device::waitIdle()`.
 - **Resource sharing: a cancellation is not an error (status change).** `peerFetchStatus()` gains `"cancelled"` (a stop — `cancelPeerFetch()`, the shutdown — kept the job from doing all its work); a cancellation is traced as information, adds nothing to `errors`, and the file it cut is no longer counted in `filesFailed`.
 - **Resource sharing: a stop ends an exchange parked on a silent peer at once.** With emeraude-base `develop` carrying `TLSConnection::setStopToken()`, `cancelPeerFetch()` and the engine's shutdown no longer wait the transport's timeout when the peer stops answering (28.7 s measured, 0.05 to 0.18 s now); a listing the stop ended is reported "Fetch cancelled.", not "the peer did not list".
 - **Resource sharing: the digest of a large file is polled (protocol change).** `/sha256/<path>` answers a file larger than 64 MiB at once — `202` with the bytes hashed while its hash runs in the background, `200` with the digest once known — and `PeerStore` asks again, its patience counting the time without progress. The answer used to come when the hash was done, on a silent connection: a hash longer than the 30 s request budget made the client delete a complete copy, and a stop waited for it. Both engines of a pair must carry this for a large file. `SharingServer::fileSHA256()` takes an optional progress callback; the server's hashes stop with it.
 - **A shadow map is read back.** `TransferManager::downloadImage()` into a `Pixmap< float >` takes `VK_IMAGE_ASPECT_DEPTH_BIT` on the six depth formats (a one-channel pixmap in [0, 1]); the 8-bit overload refuses a depth format at once — it copied four bytes per pixel into a one-channel 8-bit pixmap, which refused them: no depth had ever been read back. New launch switch `--enable-depth-readback` (`Renderer::isDepthReadbackEnabled()`): the shadow maps are created with the read-back usage for that run only. `dumpRenderTarget` walks the shadow maps too and writes a grey PNG (the depths stretched) and a `.pfm` with the depths as floats. Requires emeraude-base `develop` with `PixelFactory::FileFormatPFM`.
 - Requires emeraude-base `develop` with `Math::halfToFloat()` and `HTTPRequestOptions::stopToken` (after 1.6.0).
 - **Cancellation through `std::stop_token`, not a hand-made atomic flag.** `Resources::SharingServer::fileSHA256(path, stopToken)` (**signature change**: it took a `const std::atomic< bool > *`); `Resources::PeerStore` holds one `std::stop_source` per fetch, stopped by `cancel()` and by its destructor, whose token goes to the HTTP exchanges, to the wait for the peer's digest and to the local hash; `Net::UDPClient` returns a parked `receive()` through a `std::stop_source` armed by each `open()`. Same behaviour and same timings, measured before and after.
 - **An HDR render target is read back.** `TransferManager::downloadImage()` has a second overload filling a `Pixmap< float >` from an `R16G16B16A16_SFLOAT` image (the environment probes); the 8-bit overload keeps refusing that format. The console command `dumpRenderTarget(nameFragment, layer = 0, exposure)` writes, for such a target, the linear values as a Radiance `.hdr` and an exposed 8-bit sRGB PNG: the exposure in stops, or automatic when omitted (the 99th percentile of the brightest channel maps to 1, stated in the reply).
 - **Removed: `RenderTarget::View`, `Scene::createRenderToView()`, `Scene::createRenderToCubicView()` and `RenderTargetType::CubicView` (API removal).** Nothing created such a target and no frame stage rendered one; its cubic form built an invalid image. `Scenes/Scene.hpp` no longer includes `Graphics/RenderTarget/View.hpp`: a consumer that relied on what that header brought (`Graphics/Renderer.hpp`, `Vulkan/Device.hpp`, `Framebuffer.hpp`, `Image.hpp`, `ImageView.hpp`, `Instance.hpp`, `PixelFactory/Processor.hpp`) includes it itself. The idea is kept in the item `secondary-views`.
 - The four local half-float decodings (tone-mapping and ocean read-backs, two debug dumps) use the foundation's `Math::halfToFloat()`.
 - **Wayland: the window surface is committed by one thread at a time.** `Window::lockNativeSurface()` (recursive, Wayland only, empty elsewhere) is held by the rendering thread around `vkQueuePresentKHR()` and the swap-chain creation / recreation, and by the main thread around every GLFW dispatch and every Window method that commits. The driver's present sets the explicit-synchronization points, attaches and commits as separate requests; libdecor commits the toplevel on every pointer motion over the title bar (through GLFW's `libdecorFrameHandleCommit`), and a commit landing between the points and the attach killed the connection (`wp_linux_drm_syncobj_surface_v1` error 3, exit code 96). Attributed with the protocol trace on 2026-11-13.
 - `Window::waitEvents()`: the main loop's wait (`Input::Manager::waitSystemEvents()`). On Wayland its blocking part runs outside the native-surface lock (a reader of the connection around `poll()`), so the rendering thread presents meanwhile; an indefinite wait is bounded to 10 ms there (GLFW's timers are served at the next pass). The libwayland entry points are resolved once by `initializeNativeWindow()`.
 - **Wayland: a GLFW callback records, the pump delivers.** The close button hung the application: the close request ran `Core::stop()` inside the GLFW dispatch, under the native-surface lock, and waited for the scene access the rendering thread held while it waited for that lock. On Wayland (`Window::isDeliveryDeferred()`) the window and input callbacks now record their event in one ordered queue (`Window::RecordedEvent`, `Input::Event` in the new `src/Input/Events.hpp`); `Window::pumpEvents()` delivers after releasing the lock (`Input::Manager::deliverEvent()`). Elsewhere a callback delivers at once, as before. `Window::pumpEvents()` and `Window::waitEvents()` are no longer `const`; on Wayland an event raised by `Window::resize()` is delivered by the next pump instead of before the call returns.
 - `tools/wayland-protocol-trace.py` reads libwayland ≥ 1.23's format (`wl_surface#36`, the proxy's event queue tag on each line) and judges the first commit that carried sync points without an attach, naming the queue, hence the thread, that sent it.
 - **Wayland: a dead display connection no longer keeps the main thread.** `Window::pumpEvents()` and `waitEvents()` test the connection before each GLFW dispatch (`refuseDispatchOnLostDisplay()`): after a compositor protocol error GLFW is not called again (libdecor's reader loop never returned on a display in error: the application could no longer be driven nor stopped), the display loss is raised once and the engine stops with exit code 96.
 - **Wayland: an error that was read, not yet set, is seen before GLFW's dispatch.** `Window::isDisplayConnectionLost()` first dispatches the display's own events (through the always empty reader queue): the engine's two readers never dispatch, so the error they read was only set by the next dispatch, libdecor's, inside the reader loop that then never ended. The GLFW fork gets a third patch (`docs/glfw-fork.md` § 1c): `handleEvents()` leaves on a display in error instead of entering the reader loops.
 - **A file viewer is a transient scene.** `Scenes::Manager::enableTransientScene()`, `deleteTransientScene()` and `isActiveSceneTransient()`: Core enables `+ModelViewer` / `+ImageViewer` as transient scenes, and `enableScene()` deletes an active transient scene instead of refusing the incoming one (a file opened from the menu blocked the next `Stage.loadDemo()`: "The scene '+ModelViewer' is still active"). A regular active scene is still never replaced. **API change:** `Core::openFiles()` returns `Core::UnopenedFiles` (`refused`, `ignored`) instead of a count; the console `Core.openFiles()` answers "ignored", and fails when nothing was opened, for a file a viewer left aside because a scene is running.
 - **A render target is read back layer by layer.** `TransferManager::downloadImage()` takes the array layer to copy (**signature change**), refused when the image has no such layer; `RenderTarget::ShadowMap::capture()` and `Texture::capture()` download the layer they validated (they returned layer 0 whatever was asked). `Core.SceneManagerService.dumpRenderTarget(nameFragment, layer = 0)` dumps one face of a cubemap target; the PNG name carries the layer.
 - `TrackMixer`: the mixer records the track its source holds (`Status::playingTrack`), so a music played by name outside the playlist is reported by `nowPlaying` ("Index: outside the playlist") and `status` instead of "Playing state is inconsistent".
 - `TrackMixer::currentDuration()` returns the duration of the track the source holds: a music played outside the playlist read 0 s, and the console refused every `seek` on it.
 - **Renamed id:** the render target of `Toolkit::generateTexture2DRenderer()` is `<name>Texture2D` (it was `<name>Cubemap`, the suffix of the cubemap renderer). A consumer that looks this target up by its id must follow.
 - **A music or sound load obeys the stop.** `MusicResource::load()` and `SoundResource::load()` hand the loading task's stop token to the decode (`WaveFactory::ReadOptions::stopToken`), to the resampling and to the MIDI rendering: quitting while a track loaded waited for the end of its decode (5.3 s from the stop to the exit measured, 0.37 s now). `ResourceTrait::loadStopToken()` is protected (it was private) for a derived `load()`, and a load the stop cuts short ends abandoned, without an error line, as a completion already did.
 - **An asset whose sibling nodes share a name builds as a node hierarchy.** `SceneDataConsumer` renames the duplicates in its two node paths (hierarchy and flattened) as it did for the static entities: the first holder keeps its name, the next ones get `-<node index>`. `Node::createChild()` refused them, the build failed, and the model viewer could not open such a file once it animated plain nodes.
 - `Renderer::getSampler()` is callable from any thread: its cache lookup and creation are one critical section (a data race between a loading thread and the rendering thread, found by ThreadSanitizer).
 - `ResourceTrait::releaseLocalDataIfIdle()` tests the atomic status before the virtual `releasesLocalData()` (a data race with a resource still being created).
 - A render target can suspend itself: `renderRenderToTextures()` honours `RenderTarget::Abstract::suspendRendering()` as the shadow-map pass does, and an imposter bake target is suspended while its queue is empty (it was traced "not yet ready for rendering" at every frame in Debug).
 - Device selection no longer refuses a GPU without `sampleRateShading` when MSAA is enabled in the settings: multisampling does not need it, and the sample count is clamped to the device's limits.
 - Wayland: `Window::setGamma()` applies nothing and says so (no access to the gamma ramp on that platform; GLFW raised an error at every launch).

## Version 1.3.0 (2026-11-12)
 - Requires emeraude-base 1.6.0.
 - **Swap-chain failure paths.** A refused frame submission recovers; a degraded headless (window-less) swap-chain is recreated without querying a surface (it dereferenced the null window surface); a driver that creates more swap-chain images than the engine handles (5) is refused with an error naming the count, and the image count is checked again at its second query; a degraded swap-chain counts as a renderer debt, so an application rendering on demand keeps retrying it; a given-up swap-chain is no longer retried. libwayland's log goes to the Tracer.
 - **Exit code 95 when the swap-chain is given up for lack of video memory.** `Vulkan::Device::noteAllocationResult()` records the allocations refused with `VK_ERROR_OUT_OF_DEVICE_MEMORY`; `Renderer::isSwapChainGivenUpForVideoMemory()`; `Core::OutOfVideoMemoryExitCode` (95), `GraphicsFailure` (title, message, GPU and its memory), `Core::stopOnVideoMemoryExhaustion()`. The user is told before `onBeforeCoreStop()`, by the application or else by a native dialog. An integrated GPU's memory is described as shared with the system (`GraphicsFailure::sharedMemory`).
 - **Every runtime stop gives the application its last chance.** Video memory exhausted (95), device lost (98) and display lost (96) all call the new `Core::onGraphicsFailure()` hook after `setAppReadyToQuit()` and before `onBeforeCoreStop()`, so the application can save its data. `GraphicsFailure::Cause` gains `DeviceLost` and `DisplayLost`; `diagnoseGraphicsFailure(cause)` fills their texts.
 - Fault injection (test builds only): `--inject-frame-submit-failure`, `--inject-swap-chain-image-count=N`, `--inject-swap-chain-out-of-video-memory`, `--inject-device-loss`, `--inject-display-loss`, `--inject-runtime-failure-delay=N` (`Core::injectRuntimeFailure()`).
 - **GPU ordering of uploads.** An upload is ordered on the GPU before its readers and after the previous writes of the same object: `SynchInfo::waitsFor()` with timeline `SubmissionPoint`s, `Buffer::pendingWrites()` / `Image::pendingWrites()`, `Device::publishUploadPoint()`, `Device::uploadFrontier()`. Fixes a read-after-write hazard on single-queue devices (rejected submit, then a crash) and write-racing-write hazards between overlay region uploads.
 - GPU checkpoints (`VK_NV_device_diagnostic_checkpoints`) through the new `CommandBuffer::setCheckpoint()` on the frame stages, the sky, shadow maps, render-to-textures, every transfer and the overlay copies: a device-loss dump now localizes the fault.
 - Per-frame-in-flight resources: one material uniform-block region and descriptor set per frame in flight (properties under a lock), one RT light SSBO per frame in flight, one bindless IBL group per frame in flight.
 - Device selection: a translation layer (Mesa Dozen, Vulkan on Direct3D 12) never wins over the native driver of the same GPU (`PhysicalDevice::isTranslationLayer()`); the preferred-device match goes from the best-ranked device.
 - Window: a stored size with a zero side falls back to the default size with a warning instead of failing the startup; `Window::wasStoredSizeReplaced()` tells the application.
 - Child processes inherit nothing but their standard streams: the console and `TCPServer` sockets are non-inheritable (base `Network::preventSocketInheritance()`); `runProcessAndWait()` and the new `runProcessCapturingOutput()` close every other descriptor in the child; `runProcessCapturingOutput()` replaces `popen()` in `executeCommand()` and the Wi-Fi scan.
 - Windows: a `vulkan-1.dll` locked by another process is loaded again for 2 s, then the error names the lock.
 - Vulkan instance: a failed instance service terminates itself while the loader is still open; the unused present-rectangles query is removed (MoltenVK loader errors); the core-feature scan is one Info line.
 - Input: GLFW is woken only while it is initialized (`PlatformManager::postEmptyEvent()`). GLFW fork pinned at 27737a13 (Wayland HiDPI cursor frame index bounded).
 - Tracer: no direct `std::cout` / `std::cerr` left in the engine; VMA asserts and the Vulkan debug messenger go through the Tracer, with the message severity mapped (a loader warning is no longer an error).
 - **Temporal discontinuity contract.** TAA's and the GI anti-lag's large-change tests run only on the frames where the lighting stepped; the sky's IBL cycle runs in one frame on a large change and the renderer adopts it in the frame that recorded it; a light's enabled state is published per render state slot; the GI anti-lag is pooled over 5 x 5 and discards its history on a very large step. A time-of-day jump now changes the sky, the ambient and the lights in the same frame. `temporalCapture`'s JSON carries each frame's discontinuity mark.
 - Core: the application's logic (`onCoreProcessLogics()`) runs between the scene's logic and its publication, so its changes render from the same slot; `Scenes::Manager::withLogicCycle()` makes the cycle one unit against exclusive accesses. An exclusive access asked inside the cycle on its own thread is a contract fault (aborts).
 - Shutdown: the stop token goes through the resource completion chain (`ResourceTrait::LoadStopScope`); `Resources::Manager` requests every container's stop before waiting; a texture compression stops per block row; `AnimatedTexture2D` encodes its frames in parallel.
 - Lighting: translucent passes skip the lights the opaque resolve skipped; `RenderableInstance::Abstract::setPunctualLightingEnabled()` and `Scene::setSeaLevelPunctualLighting()`; a disabled main light no longer lights the atmospheric fog.
 - Physical sky: the ground albedo is live (`SkyAtmosphere::setGroundAlbedo()`, console `setDynamicSkyGroundAlbedo(r, g, b)`).
 - Caches keyed exactly through base `ExactKey`: the program cache, the pipeline cache, the samplers and the combine / denoise variants (a hash collision served a spot-shadow program to the sun's cascaded pass).
 - Post-process: the view block's fast forms for marching loops (SSGI builds both variants); `PostProcess.getStatus` names the view-reconstruction variant the frame recorded.
 - Physics: explicit centre of mass; a braked wheel and the tyre friction ellipse fixed; traction control and anti-lock brakes. The world boundaries hold kinematic characters.
 - Audio: follows base's `Frequency` strong type; the playback and capture frequency settings accept any rate in [1 kHz, 384 kHz] (a 22255 Hz file loads and is resampled once); a rate outside it keeps the 48 kHz default with a warning.
 - Net: `APIClient` notifications can be recorded from the console (`watchEvents()`, `events()`); `APIRequestStatus::Unknown` for a ticket never issued, released or evicted (it answered `Error`).
 - CMake: `APP_OSX_DEPLOYMENT_TARGET` defaults to 13.0 (was 12.0).
 - Overlay: a resident surface image is refreshed through the region upload only.
 - Saphir: the TBN debug view projects through the vertex stage's own MVP.

## Version 1.2.1 (2026-11-04)
 - Every error code's text goes through `Base::IO::systemErrorText()` (UTF-8 on Windows). Requires emeraude-base 1.5.4.
 - Windows: `StorageInfo` skips removable drives without media (an empty card reader made every probe log an error).

## Version 1.2.0 (2026-10-29)
 - **`CelestialClock` replaces `SunCourse` (API change).** `Scenes::Component::CelestialClock` places the sun and the moons from a planet, a latitude, a date and a time of day; `CelestialClock::simpleCourse()` reproduces the former `SunCourse`; `Toolkit::generateCelestialClock()` replaces `generateSunCourse()`; `SkyFollowsSun` binds a clock; the console's `CelestialClock` commands replace `SunCourse`'s.
 - **Real sky at a real instant.** `TimeModel::Calendar`: the Sun, the Moon (topocentric) and the precessed star frame at a UTC instant and place; `setInstant()`, `julianDay()`; console `setCalendarDate()`, `setNow()`, `setLongitude()`, `useSystemLocation`, `findObservationWindows`. `PlatformSpecific::approximateLocation()` derives the machine's place from its time zone. A negative time scale runs the sky backwards.
 - **Physical sky.** `Graphics::SkyAtmosphere` (Hillaire 2020 tables, planet-parametric `AtmosphereParameters` with Earth and Mars presets) drawn as the background of `DynamicSkyResource`; the sun's light through the sky's own atmosphere; aerial perspective; the sky's own IBL amortised over frames; tables in RGBA32F so the night no longer flushes to zero.
 - **Sky bodies.** Moons drawn with their light integrated over the disc; stars from the new `StarCatalogueResource` (data store `StarCatalogues`, format `EmeraudeStarCatalogue` v1) drawn as points; planets placed by the calendar, drawn as points, then as lit discs past 2 px.
 - **Scene-colour pre-exposure.** Every scene program stores radiance x the view's pre-exposure; the tone mapper and the luminance metering divide by it; histories rescale; setting `Core/Graphics/PostProcessing/PreExposure/Override` and `Core.RendererService.setPreExposureOverride()`.
 - GI anti-lag in `GIDenoiser`: a lighting change converges in a few frames; squared quantities stored as their root (no pre-exposure fireflies).
 - **Lights at city scale.** `AbstractLightEmitter::setDrawDistance(distance, fadeRange)`; visible lights beyond `MaxLights` are dropped, the farthest first, with a warning, instead of going to the forward passes; `SharedUniformBuffer::MaxBankCount` 64 -> 256; a light without a seat is refused alone at initialization instead of failing the whole scene.
 - Light glints: `AbstractLightEmitter::setVisibleSourceArea()` and the `LightGlints` effect draw a light's visible source as a point that never flickers (setting `Core/Graphics/PostProcessing/LightGlints/Enabled`).
 - HLOD: `Toolkit::generateHLODProxy()` builds one proxy for a multi-layer static mesh, drawn beyond a switch distance; shadow casters honour the draw distance range.
 - Render thread: per-instance readiness without locks (`Renderable::Abstract::programCacheGeneration()`); a draw of 0 instances is skipped; physics skips pairs of two static-world members.
 - Emission in the indirect diffuse: `StandardResource::setLightFace()` (JSON `LightFace`) marks the visible face of a light source, which never re-emits; RTGI adds a free emitter's emission. Material UBO 140 -> 148 floats with the AO response below.
 - SSAO: a depth-precision bias, interleaved gradient noise and `StandardResource::setAOResponse()` (JSON `AOResponse`): the open sea is no longer darkened.
 - Post-process: one view reconstruction for the whole chain (`ViewReconstructionGLSL`, `FrameContext::view`) replaces the scalar depth linearisation, whose clip planes were frozen at 0.1 / 1000.
 - Geometric specular antialiasing for the direct lights, the IBL and the clear coat (`LightGenerator::specularAntialiasedRoughness()`).
 - Decal layers lit by the light passes; a switched-off glow keeps its indirect light. Depth of field puts a sky pixel at infinity; a disabled main light casts no light shaft.
 - glTF: `LoaderOptions::nonEmissiveMaterialNames` drops a material's emission.
 - **TileWorld**, a new optional module (`src/TileWorld`): square tiles with a full autotile, a slope-bounded corner relief, a plinth, arc zones, `TileContext::neighbours`, drawn-only surface slots (`SurfaceSlot::collidable`), `scatter()` over the zones of a kind, `Relief::surfaceHeight()`, public `cellSeed()`.
 - `TerrainResource::loadFractalNoise()`: a seeded fBm terrain sunk toward its border.
 - **Audio.** `SoundEmitter::playOneShot()` (up to 4 voices over the emitter's own sound), `SoundEmitter::setPitch()`, `Scene::playSoundAt()` (world sounds owned by the scene, up to 16), `Audio::Source::isFinished()`, console `getWorldSoundCount()`. The source pool resets a returned source to OpenAL's defaults (it kept its last user's state).
 - Physics: Ackermann steering (`VehicleSettings::ackermann`, 0 by default, which changes nothing); an impact is measured per entity pair along the resultant impulse.
 - Vulkan: a drawn instance's or geometry's buffers are retired through the deferred destructor, never destroyed in place (`DeferredDestructor::close()`); a grown instance-transforms SSBO gets a new descriptor set.
 - Particles: an emitter is culled on its particles' world box, not on its node.
 - Input: `mousePress` / `mouseRelease` also hold the polled button state (`PointerController::injectButtonState()`); `Input::Manager::injectMouseWheelEvent()` and console `mouseWheel()`. A console argument with an exponent is a float.
 - Resources: no false "loaded, but still have N dependencies" error.

## Version 1.1.1 (2026-10-26)
 - **`FileSystem::resourcesDirectory()`: one answer to "where are the shipped resources"** — static and path-only: beside the binary, or `Contents/Resources` inside a macOS bundle, the OUTER bundle's for a binary of a bundle embedded in `Contents/Frameworks` (a CEF helper used to resolve its own empty `Resources`). The `data/` search, the Vulkan layer lookup and the MoltenVK driver pinning use it; `pinVulkanLoaderToBundledDriver()` now takes the resources directory (API change).

## Version 1.1.0 (2026-10-23)
 - **Material texture packing.** A material binds one descriptor per distinct texture; every scalar component honours `SourceChannel`; one shared `TexturePacker` (`TexturePacker::plan()`) for the runtime and the bake tool. Console `Core.RendererService.getTextureMemory(top)` reports every texture's VRAM.
 - **Block format per texture kind.** BC5 for normal maps, BC4 for opaque grey linear textures, BC7 otherwise (`TextureCompressor::selectFormat()`); the normal map is part of a texture's identity (`Usage::normalMap`, `enableNormalMap()`, the `#normal` store variant, the loaders' `-normal` slot); Z is reconstructed in every normal decode. `TextureCompressor::compressedSize()` removed (API change). Needs external dependencies v019.
 - **One mip chain for both texture paths** (`Graphics/MipChain::build()`): Kaiser filter, sRGB filtered in linear light, colour dilated under transparent texels, coverage of a binary mask held, normal maps renormalized. The uncompressed path uploads the CPU chain instead of a GPU box blit. `Vulkan::Image::createFromCompressed()` becomes `createFromMipChain()` (API change). New setting `Core/Graphics/Texture/BlockCompression` (default true).
 - Optional GPU footprint per texture kind: settings `Core/Graphics/Texture/AlbedoSkippedMips`, `NormalSkippedMips`, `DataSkippedMips` (default 0); `Usage::fullResolution` / `enableFullResolution()` (the `#full` variant) exempts sprites, the image viewer and light projections.
 - Animated textures in BC7 (the ocean normal map 640 -> 160 MiB); a grey-scale image keeps one channel.
 - **Baked GPU textures.** `Graphics/KTX2Writer` (BC7 / BC5 / BC4 into zstd-supercompressed KTX2); the `EmeraudeTextureBake` tool (`tools/texture-bake`, material mode `--material` / `--materials`); `tools/gltf-bake-textures.py`, with in-place glTF bake and recorded alpha coverage.
 - **The `GPUTextures` store.** `CompressedImageResource` reads it, with names checked against the `<TextureName>.<Purpose>` convention (base `TextureName`); `ImageResource` refuses a GPU container (`.ktx2`, `.basis`, `.dds`) and points to `GPUTextures`; a JSON material reads its texture set (`TextureSet` key, `StandardResource::planGPUTextures()`).
 - **Stop requests.** `Core::cancelStopRequest()`: the user's Cancel wins over a system stop (`Window::cancelQuitRequest()` answers a suspended macOS "quit" Apple Event "user canceled"); `Core::isSystemStopRequested()`; the force-quit dialog opens only after `MaxStopVetoCount` vetoes and 10 s (`ForceQuitMinimumDelay`) since the first one.
 - macOS: a Dock or AppleScript "quit" is a normal stop (vetoes, force-quit dialog, no deadline); only the end of the session is a system stop; every Dock "Quit" counts as a new attempt.
 - **Exit code 96 for a lost display connection.** `Window::isDisplayConnectionLost()` (Wayland) notifies `OSLostDisplayConnection`, and `Core::stopOnDisplayLoss()` stops without a dialog with `DisplayLostExitCode` (96). `StartupRefusal` exposes the parts of its message for translation; `Core::userExitCode()` reads the exit code a stop will end with.
 - Tracer levels: a failure the engine recovers from (device creation fallback, swap-chain recreation, physics manager) is an Error, not a Fatal.
 - Windows: `Window::getBackOnDesktop()` restores a minimised window.
 - USDLoader: small fix.

## Version 1.0.1 (2026-10-19)
 - **Startup refusals told to the user, exit code 97.** `Core::diagnoseStartupRefusal()` classifies NoVulkanDriver / OutdatedDriver / IncompatibleHardware; the `Core::onStartupRefused()` hook lets the application show its own message, else a native dialog names the GPU, its driver and the vendor's driver page; the process exits with `Core::IncompatibleSystemExitCode` (97). `SystemInfo::fetchGPUInformation()` lists the GPUs through the operating system, independently of Vulkan; `GPUDevice` gains the driver name and version and a software flag.
 - **Vulkan startup.** `Vulkan::enumerate()` treats `VK_INCOMPLETE` as a success; a device below `Instance::MinimumDeviceAPIVersion` (1.3; 1.2 on macOS) is refused with a log line; the required features are checked before `vkCreateDevice()`; when the selected device cannot be created, every other compatible device is tried; `Instance::deviceRefusals()`; one unconditional line names the graphics device.
 - **Target Vulkan API version.** `Core::targetVulkanAPIVersion()` (virtual, default 1.3, lowest 1.1 with `VK_KHR_timeline_semaphore`) and the switch `--vulkan-api-target=X.Y`; below 1.2 the engine draws the overlay only and `newScene()` refuses.
 - Swap-chain: a failed recreation is retried with a limit, then the engine stops; a resize during a recreation is no longer lost; a 0x0 surface (minimised window) is survived.
 - Core pacing: without an active scene the Continuous loop is paced; no sleep after a late frame; the pacing stands down while the present blocks (FIFO). The logic runs at 60 Hz on an absolute deadline; logic clocks count cycles exactly.
 - **Ownership and lifetime (Ave Robustus II).** Every thread-pool job is owned by a task handle or group, and `Core` no longer cancels nor drains the pool; every dedicated thread stops through its stop token; input listeners and shared uniform buffer seats are tokens; no global console instance; OpenAL, GLFW, COM and BSTR handles in RAII holders; Vulkan and OpenAL handle owners are neither copyable nor movable; an entity's component mutex is no longer recursive.
 - Thread-safety annotations on the mutex-protected members of Vulkan, Resources, Scenes, Graphics, Overlay, Console and Net; the races they revealed are fixed (render / logic, the recorder's shutdown, a console use-after-free at exit).
 - Startup fault injection (CMake `EMERAUDE_FAULT_INJECTION`, switch `--inject-startup-failure=NAME`): every Core startup step proven to exit cleanly.
 - Sanitizers: the engine's own block is removed; emeraude-base's switches (`EMERAUDE_ENABLE_ASAN`, `LSAN`, `TSAN`, `UBSAN`, `MSAN`) instrument the whole cascade, on Linux, macOS and MSVC.
 - Loaders: the WAD, FBX, USD and glTF loaders are split into an analysis and a materialization, each with a fuzz target; the engine's readers go through `Base::IO`, and the loaders check a path before their library opens it.
 - Static analysis: cppcheck 2.22.0 and include-what-you-use configured and swept; a template-instantiation guard (it found `Texture3D` dereferencing an unregistered container); clang-tidy with four more checks and `WarningsAsErrors '*'`; MSVC /analyze findings fixed.
 - Windows paths: every path conversion in UTF-8; the hard aborts on a path outside the ANSI code page are gone; a startup warning when the process code page is not UTF-8; `Console::replaceInvalidUTF8()` keeps console and MCP replies valid.
 - Settings: a settings file named on the command line must exist (else the engine stops); the autosave switch holds on every path; the settings version guard writes the fresh file at once.
 - Overlay: geometry setters thread-safe; notifications after the lock; surface buffers retired through the deferred destructor; a size change undone before its commit re-syncs the content provider.
 - Resources: a load cancelled by the stop fails silently, with one summary line per container. Staging buffers are released after the upload (large ones at once, idle ones after 5 s); the pipeline cache is restored on a worker.
 - Textures: the colour space and the normal map flip are part of a texture's identity.
 - Audio: every OpenAL object released while its context and device exist. `MusicResource`: no tag extraction from a script music, a missing tag is no error.
 - Video: the hardware H.265 encode is withheld on AMD (software VP9 is used); H.265 encoder fixes (SPS, encode status, encode-only queue family).
 - macOS: RTTI across images (default visibility for the export macros); the bundled MoltenVK manifest is found from the resolved binary directory; `VK_KHR_portability_subset` enabled on every device, compute included.
 - Paths: a point-count change marks the old shape's screen region reactive (TAA ghost). The TBN display is refused on a device without a geometry stage.
 - `SystemInfo`: the GPU available memory is reported in MiB; the GPU inventory runs in the main process only.

## Version 1.0.0 (2026-10-11)
 - **Physics overhaul.** One contact pipeline with a soft-step solver; oriented boxes, centre of mass, derived inertia, rotation by default; a kinematic character controller; continuous collision of fast bodies, dynamic against dynamic, with exact box sweeps; simulation islands and static triangle meshes; a one-sided, solid-below ground; impacts emitted outside the physics lock.
 - **Wheeled vehicles.** A dynamic chassis on sphere-cast wheels (`VehicleSettings`); a braked wheel locks inside the solve; a wheel ignores a contact steeper than `maxSlopeAngle`.
 - **Deferred punctual lights.** One resolve instead of a forward pass per light, with tiled light culling (16 x 16 tiles) and `MaxLights` 128 -> 1024; console `setDeferredLightTileCulling(0|1)`. The frame's lights are selected by visibility and distance; a light can drive its panel; a switched-off light stops rendering its shadow map.
 - **CPU copies released after the GPU upload.** `ResourceTrait` leases (`LocalDataLease`, `retainLocalData()`, `markLocalDataReleasable()`, `releaseLocalDataIfIdle()`); a released copy comes back from its store source or from its GPU copy. Settings `Core/Resources/ReleaseLocalData` (on by default) and `Core/Resources/LocalDataReleaseDelay` (5 s); console `releaseLocalData()` and `memoryCensus`.
 - **Resource sharing** (off by default). `Resources::SharingServer` serves an engine's data stores over HTTP; `Resources::PeerStore` fetches what a peer lacks, each file SHA-256 verified; `Net::Manager::registerPeer()`; console / MCP `sharingStatus`, `fetchFromPeer`, `peerFetchStatus`, `cancelPeerFetch`. The MCP server runs on base `Network::HTTPServer`.
 - Loaders: identical geometry shared by content (`GeometryDeduplicator`); USD parsed-layer cache, level-of-detail chains, arcs composited to a fixpoint, `.usdz` read into memory when it cannot be mapped, an inventory mode; tinyusdz moves to its `LightUSD` name; `LoaderOptions::cutoutMaterialNames`; glTF `TEXCOORD_1` per map, the meshopt colour filter, skins keep their non-joint ancestors.
 - GPU memory: a budget warning at 98 % with the largest allocation groups; `Vulkan::Device::memoryBudgets()`; console `Core.RendererService.getGPUMemory(top)` and `writeGPUMemoryReport()`.
 - **System stop and device loss.** `Core::requestSystemStop()`: the application's veto lasts `SystemStopGracePeriod` (3 s), then the stop proceeds with exit code 0; `PlatformSpecific::TerminationSignalCatcher` for SIGTERM / SIGHUP / SIGINT; Windows session end (`Core::onCoreSessionEnding()`). Device loss fails fast: `Vulkan::Device::isLost()`, `Core::stopOnDeviceLoss()`, `DeviceLostExitCode` (98), never `std::abort()`.
 - **The engine's own Vulkan loader.** It opens the loader of the external dependencies by explicit path through volk (`Vulkan::Loader`) and links no Vulkan library, while CEF keeps its own. The Vulkan headers, link library and validation layer come from the external dependencies only; the layer ships next to the binary and is put first in `VK_ADD_LAYER_PATH`. A validation layer that cannot be loaded never stops the launch.
 - Device selection: `DeviceAutoSelectMode::RawPerformance`; equal scores no longer drop a device; `Instance::preferGraphicsDevice(DeviceIdentity)`; `Vulkan::probePhysicalDevices()` lists the GPUs before the engine exists.
 - Overlay: `Surface::uploadAcceleratedFrameFromCPU()`, `Surface::fitPopupOrigin()`; partial image updates run on the graphics queue family.
 - Core: a failed start is recorded (`Core::startupFailed()`), never a process exit from the constructor; `Core::run()` returns a failure when `onCoreStarted()` fails; `--help` prints again.
 - Display sleep: setting `Core/Video/Window/PreventDisplaySleep` (default false, opt-in); macOS wakes a sleeping display to start and disables window state restoration.
 - Tracer: the previous journal is kept (`Tracer::previousLogFilepath()`, `*.previous.log`); `Tracer::setLoggerEnabledByDefault()`; `Tracer::setLoggerForcingSettingKey(key, default)`; the log file is closed before exit.
 - **The Observer payload is a `Base::Any` (API change).** `onNotification()` and `notify()` take `const Base::Any &` instead of `const std::any &`.
 - `Vulkan::Device::lockAccess()` returns a guard; the `lock()` / `unlock()` pair is gone (API change).
 - `UserInfo::preferredLanguage()`: the user's interface language as a BCP 47 tag.
 - Net: every URL is traced through `URI::redacted()`; `TCPClient::connect()` uses Happy Eyeballs (RFC 8305); a console client's last line ends with a FIN.
 - Every engine thread starts through `Base::Thread`; caches commit through `IO::renameFile()` (long Windows paths).
 - The paranoid warning set at zero warning on GCC, Clang, AppleClang and MSVC; every lifetime ends in its owner, failure paths included.
 - Automatic LOD jobs never outlive their mesh and are interrupted at shutdown.
 - Vulkan: a buffer or image released during its upload is destroyed once the upload completes; a non-indexed triangle list gets an identity RT index list (device loss); the bindless layout is checked with `vkGetDescriptorSetLayoutSupport`; no power-of-two texture requirement.
 - `Dialog::Message`: Windows boxes come to the foreground; an optional default answer.
 - Materials: JSON `AlphaThreshold` in the Albedo block; the emissive texture takes its factor; the ambient diffuse takes (1 - metalness).

## Beta versions 0.9.52 → 0.9.82 (2026-08-05 – 2026-10-01)
 - **World coordinates are Y-up (API change).** The whole engine moves from the Y-down to the Y-up convention.
 - **One lit material (API change).** The legacy Blinn-Phong `StandardResource` and `BasicResource` are deleted; the Cook-Torrance `PBRResource` is renamed `StandardResource` (ClassId `MaterialStandardResource`). It gains an unlit flag, vertex colours, a per-component UV transform, source channels, an opacity contract and a uniform JSON format. `BlendingMode::Screen` is removed.
 - **glTF.** Compressed glTF (KTX2, meshopt, quantization), `KHR_draco_mesh_compression`, `EXT_texture_webp`, `KHR_texture_transform`, `KHR_materials_specular`, `ior`, `volume`, `clearcoat`, `sheen`, `iridescence`, `anisotropy`, `COLOR_0`, authored tangents, sampler wrap modes; a refused file names the extensions the loader lacks. A glTF conformance bench in `tools/`.
 - **Scene loaders.** An OpenUSD loader (USD `PointInstancer`s become native instance sets), and a non-blocking way to use any loader. `AssetLoaders` became `SceneLoaders`, then moved to `Scenes/Loaders/` (API change); a scene loader registry; mirroring at import (`swapX` / `swapY` / `swapZ`).
 - **Two lighting lanes.** The screen-space and ray-traced lanes are both resident and selectable at runtime (`PostProcessStack::installLightingFamily()`, `setLightingMode()`), under one settings tree; post-process effects split by domain; `PostProcessStack::hasAnyEffect()`.
 - Post-process pipeline restructured: overlay protocol, a shared combine pass, display effects folded into the final shader, bloom folded into tone mapping, batched grab-pass barriers, a shared denoise pass.
 - Global illumination: the shared `GIDenoiser` (SVGF) for RTGI, SSGI and RTR, with albedo demodulation and variance clipping; a GTAO horizon search in SSGI; DDGI probes feed RTR and RTGI.
 - Reflections: Hi-Z SSR at full resolution, glossy cone tracing, RTR normal mapping and ray-cone texture LOD, skinned geometry in the TLAS through a per-frame BLAS refit, GGX-convolved probes, HDR probes, on-demand render targets with per-target exclusion lists.
 - Shadows: cascades fitted by bounding spheres and snapped to the texel grid, a per-cascade bias in metres, cascade cross-fade, each cascade in its own pass culled by receivers, coarser LODs for shadows, alpha-tested shadows.
 - Volumetrics and sky: volumetric clouds placed as scene entities, with their shadows; world-space single scattering through a scene-level participating medium; atmospheric fog in nits; lens flare rewritten; an animated sun (`SunCourse`, `SkyFollowsSun`).
 - **Terrain and water.** CDLOD terrain over a height clipmap; optional task and mesh shaders for displaced grids and the near terrain; parallax occlusion mapping fixed; an FFT ocean on a camera-following CDLOD grid, with whitecaps, shore foam and velocities for TAA.
 - Vegetation: generated trees as renderables with their LOD chain, continuous wind sway (shadows included), octahedral imposters for distant trees, hashed alpha test.
 - New drawables: line lights (LTC), beams (lasers, electric arcs) along curves, paths drawn by vertex pulling, a selection outline and a multi-entity editor panel.
 - **Frame synchronization.** A triple-buffered logic-to-render state (the logic thread no longer laps the renderer); render lists culled from the published state through the rendering octree; the read state latched per frame and uploads behind the fence; the active scene lock gives writers preference.
 - **Load times.** The engine owns its Vulkan pipeline cache (5.7 s of load stall becomes 31 ms); the SPIR-V cache is on by default and validated against its toolchain; a built-in per-pass GPU profiler (`Vulkan::GPUProfiler`, setting `Core/Graphics/GPUProfiler/Enabled`); descriptor pools grow by pages.
 - **Typed console and MCP server (API change).** Every console command has a typed signature and is served as an MCP tool (default port 17778); the untyped command form is deleted; every request is answered with one JSON line; every component type is driven from the console, addressed by the shortest unique node-path suffix.
 - The remote console listener is off by default and binds to loopback (setting `Core/Console/EnableRemoteListener`); Shift+F10 opens or closes it live.
 - Window-less runs render the real frame into a headless swap-chain that can be captured.
 - **Net.** `Net::APIClient` calls a web API without CEF; the download manager downloads over HTTPS with a URL-keyed cache, retries and progress; UDP multicast and interface listing (IPv4 and IPv6); `TCPServer`, `UDPClient` and `SerialPort` fixes.
 - RushMaker overhaul: BT.709, a single studio constant-frame-rate mode, hardware H.265 through Vulkan Video, setting `Core/RushMaker/ForceCPUEncoding`.
 - Robustness: C++ exceptions removed from the engine; the triad pass (robustness, allocations, performance) over every subsystem, with trust boundaries checked and non-throwing `std::filesystem` calls. A settings reset keeps the entries declared in `SettingsKeyRestoration` (an optional Core constructor argument).
 - Build: `EMEN_LEAN_API` with `EMERAUDE_USE_FULL_EXPORTS` / `EMERAUDE_USE_LEAN_EXPORTS`; `EMERAUDE_USE_EXPLICIT_EXPORTS` reverted to Off, then back to On under MSVC; RenderDoc optional and fetched on demand; GLFW 3.5.1 fork pinned; third-party archives kept out of the export table; headers trimmed by forward declarations.
 - **Revert `EMERAUDE_USE_EXPLICIT_EXPORTS` to Off by default** — `On` makes the consuming application's link much longer, on every link (explicit `dllimport`/`dllexport` gives the consumer's linker a far larger import-resolution surface than the compact export-all `.def`), on top of the standing duty to annotate every new consumer-referenced public symbol. Also move the MSVC "export-all excludes the PCH" guard out of emeraude-base's shared helper into the engine's own PCH call site. The engine target is the only one in the cascade using `WINDOWS_EXPORT_ALL_SYMBOLS`, so it is now the only one that loses its precompiled header — every other target keeps it. The explicit-export migration itself stays in the tree and can be turned back on with one line. (0.9.52)
 - **`EMERAUDE_USE_EXPLICIT_EXPORTS` defaults back to On, on MSVC only** — the engine's symbol surface crossed the hard PE limit of 65535 exported ordinals per DLL, so `WINDOWS_EXPORT_ALL_SYMBOLS` can no longer link at all (`LNK1189`, exports.def at ~65.8k symbols). The July revert below is therefore void on Windows: explicit `EMEN_API` exports are the only viable mode there. The option stays Off on non-MSVC platforms, where it is inert (no `.def`; ELF/Mach-O export via symbol visibility). The engine target gets its MSVC PCH back as a side effect. (0.9.53)
 - macOS: portability subset features requested, a dedicated memory block for the skinning SSBO on MoltenVK, an explicit barrier between post-process passes, the Vulkan loader pinned to the bundle's own driver.

## Beta version 0.9.51 (2026-07-30)
 - Fix Vulkan validation errors.
 - Normalise the legacy specular in energy, and read `Shininess` as a glossiness.
 - Add a state reading probe to the input manager.
 - Set the Vulkan SDK to 1.4.357.0.
 - macOS: minor fixes.
 - Docs: the macOS/MoltenVK section (bindless samplers require MoltenVK 1.4+), and what not to re-investigate.
 - Rewrite the README as a layered, non-redundant set across the family: emeraude-base owns the toolchain, the compile policy and all external-dependency detail; the engine owns the Vulkan runtime, the SDK, its submodules and options; the applications own their own demonstration.

## Beta version 0.9.5 (2026-07-30)
 - Release of the photometric lighting + physical camera cycle (see 0.9.42).
 - Cross-platform fixes from macOS and MSVC.

## Beta version 0.9.42 (2026-07-22)
 - **Photometric lighting, phase 1.** The unit vocabulary for lights: a directional light takes an illuminance in **lux**, a point/spot light a luminous power in **lumens**. Physical inverse-square attenuation for point and spot lights, light generators take photometric units, and the legacy compensation is dropped.
 - **Photometric lighting, phase 2.** The ambient term becomes a photometric illuminance; middle grey is 0.18, not 0.5; the auto-exposure gets a photometric clamp range; materials carry an emissive strength and unlit materials apply their emission.
 - **A sky is a light source.** A sky declares its luminance, and that luminance lights the scene. Photometric background contract, **sky-driven lighting**, and removal of the pre-photometry `StaticLighting` shortcut — `SimplePass` is now strictly unlit. Thread-safe `applyBackgroundLighting()`, poll-based background lighting, safe entity removal and sky re-derivation; the default ambient illuminance is **measured** on the sky texels.
 - **Image-based lighting (4 lots).** GPU foundations (BRDF LUT, bakeable IBL textures, cubemap mips, Y convention), per-environment bake (GGX prefilter + irradiance, scene trigger, publication), shading (diffuse irradiance in the ambient pass, split-sum specular), and an SSR environment fallback on the bindless prefiltered slot. HDR environment cubemaps (Radiance RGBE, RGBA16F, D6 calibration).
 - **Physical camera system.** Absolute APEX exposure metered on ISO from the camera triad; the focal length **is** the field of view (derived, not stored) and reframes; the sensor format is a constant-lens change; a style declares a format; camera presets keep the sensor (tone mapping is not a style); the photographic authority is a weak reference that heals to null when a camera dies. A physical camera panel on **Shift+F2**.
 - **Lens effects are the camera's.** Bloom is materialized from the camera with a threshold in nits; depth of field uses the aperture diameter, not the f-number; motion blur joins the camera (McGuire reconstruction driven by the shutter speed). Scoped lens-effect locks, and the camera gets its chain whether or not the scene built one.
 - **Motion vectors (4 steps) and TAA.** Per-instance transforms SSBO replaces the scene-pass matrix push constants, real previous model matrices, an RG16F velocity MRT attachment, and RTGI temporal reprojection by motion vectors; double skinning gives limb-level velocity for skinned meshes; the sky needs the previous INFINITY view-projection. Temporal anti-aliasing with per-draw sub-pixel jitter and filtered source reconstruction.
 - Ray tracing: RTGI temporal accumulation & multi-bounce, RTR shadow rays at reflection hits ("reflections match the raster"), RTAO double-intensity fix with softened defaults, SSGI parameters exposed as settings keys.
 - AssetLoaders: **WADLoader** — a classic Doom-engine map materializer.
 - Lighting: the legacy specular becomes what its name already claimed, Blinn-Phong.
 - Window: the title bar follows the OS appearance, on the only platform that allows it.

## Beta version 0.9.41 (2026-07-22)
 - Core: opt-in settings reset when the settings file predates the current build.

## Beta version 0.9.40 (2026-07-16)
 - macOS: implement `SystemInfo::getFreeMemory()` via `host_statistics64`.
 - Linux: use `MemAvailable` for the free-memory probe.
 - Fix the per-axis scale in `Window::getFramebufferSize()`.
 - Overlay: scale-change notification + async-provider properties latch.
 - Update the clang-tidy rules.

## Beta version 0.9.39 (2026-07-13)
 - Add `Core::scheduleMainLoopCycle()`, a thread-safe main-loop cycle scheduling contract.
 - Linux: portable `INSTALL_RPATH` (`$ORIGIN`) on the shared library.
 - Update the GLFW source.
 - MSVC fixes; remove an excessive log.

## Beta version 0.9.38 (2026-07-08)
 - **Complete the explicit-export migration and enable the STL precompiled header on MSVC.** The public surface consumed by an application carries `EMERAUDE_API`; `EMERAUDE_USE_EXPLICIT_EXPORTS` becomes the default, which resolves the old `WINDOWS_EXPORT_ALL_SYMBOLS` + PCH incompatibility.
 - Add the missing STL includes so the engine still builds with the PCH disabled.
 - CI: add a PCH-OFF Linux lane to catch missing includes, trimmed to the compile-only dependency set, and clone emeraude-base from a configurable branch.
 - Docs: note the macOS Objective-C++ PCH auto-skip.

## Beta version 0.9.37 (2026-06-30)
 - Add an **on-demand rendering mode** to Core (and fix it not redrawing on window resize).
 - Vulkan: a central `DeferredDestructor` for the runtime destruction of GPU-visible objects.
 - Fix BLAS builds racing buffer uploads across transfer queues.
 - Fix the per-light binding: include the dynamic offset in the redundancy check.
 - Two-sided lighting: orient the shading normal with `dot(N,V)`, not `gl_FrontFacing`.
 - Light culling: test the light against the instance bounding sphere.
 - Settings: per-effect ray-tracing sub-groups exposing all RTGI/RTAO parameters, plus a PixelDoubling option for RTR and RTAO; RTGI default sample count 16 → 8 (measured).
 - Enable the overlay surface to use an external API.
 - Windows: redefine the file dialog box ownership (TECH-1927), add DNS hostname retrieval, and fix desktop commands failing on paths containing spaces.
 - Deliver the button release to press-observer surfaces under pointer capture; update the Linux dialog box and the settings key descriptions.

## Beta version 0.9.36 (2026-06-23)
 - Enable the configuration of the main loop update frequency.
 - Change the `Core/Video/VulkanDevice/EnableFailSafe` setting default to `false`.
 - Fix the pointer coordinate space on Wayland and on HiDPI monitor switches.
 - Windows: fix the file dialog box centering (TECH-1838).
 - Hotfix: mouse move tapping between surfaces.

## Beta version 0.9.35 (2026-06-18)
 - **Multi-scene robustness.** Fix the crash on unloading a scene and three render-resource lifetime bugs exposed by scene unload/switch; make the acceleration structure builder a single Renderer-owned instance; make scene switching hitch-free; fix the Overlay shared-sampler destruction; fix the device loss when deleting a scene that uses post-processing; stop the device-lost spam from the acceleration structure builder.
 - **Vulkan debug object naming** (`vkSetDebugUtilsObjectNameEXT`) on every remaining Vulkan object, for validation and GPU captures; restore leak detection for `DescriptorSetLayout`.
 - Include the pipeline layout in the graphics pipeline cache key.
 - MDI: fix the shader generation plus draw-time descriptor and push-constant bugs.
 - Fix `IntermediateRenderTarget` by-region dependency causing stale-frame block corruption.
 - Honor the double-sided material flag in the glTF and FBX loaders, add `LoaderOptions::forceDoubleSided`, and flip the shading normal on back-facing fragments.
 - Wire the `GISampleCount` setting to the RTGI trace (it was a dead key); replace the RTGI `sin()` noise hash with a PCG integer hash.
 - Diamond-square ground/terrain: snap a non-power-of-two division instead of failing.
 - Console: add the `triggerRenderDocCapture` command; fix Settings serialization emitting invalid JSON for empty stores.

## Beta version 0.9.34 (2026-06-17)
 - Update the identification usage.

## Beta version 0.9.33 (2026-06-11)
 - Fix the ImGui integration.
 - Add a manual request to resize a Surface from an external source (such as CEF), a safe-guard for invalid overlay surfaces, and a new overlay surface transfer strategy.
 - Windows: fix the dialog box latency (TECH-1838).
 - Fixes for the PCH option; remove useless default parameters on Surface; overlay and CMake cleanup.

## Beta version 0.9.32 (2026-06-02)
 - **Enable precompiled headers** (the shared STL hot-set from emeraude-base).
 - Uniformize `AARectangle` / `AACuboid`.
 - CMakeLists cleanup; bug fixes.

## Beta version 0.9.31 (2026-05-27)
 - **Split the engine's foundation layer into the standalone [emeraude-base](https://github.com/EmeraudeEngine/emeraude-base) library** — `src/Libs/` (`EmEn::Libs`) becomes `EmEn::Base`, with its own repository, versioning and roadmap. The engine clones it (`cmake/InstallEmeraudeBase.cmake`) and consumes a pinned package; emeraude-base becomes the single source of truth for external dependencies and the compile policy. (Briefly numbered 0.9.4 before the version settled back on the 0.9.3x line.)
 - "Ave robustus A.0": re-export `Severity` from emeraude-base in `CoreTypes`, and route the emeraude-base diagnostics through the Tracer.
 - Improve mouse event tracking on a single UI surface.
 - Remove `LOCAL_LIB_DIR`; CMakeLists cleanup.

## Beta version 0.9.3 (2026-05-19)
 - **Improve compilation time**: includes cleanup, and drop the usage of `__PRETTY_FUNCTION__`.
 - **Large clang-tidy campaign**: tier 1 cleanup + math-parens auto-fix, redundant member-initializers removed, positional → designated initializers, tightened underlying types on bounded-value enums (bitmask `FlagBits` stay `uint32_t` via NOLINT), `OBJVertex` encapsulated, 24 const getters marked `[[nodiscard]]`, and west-const local variables.
 - Improve the user application close policy.
 - Fix the MSVC build: include `<Windows.h>` before other Windows headers.

## Beta version 0.9.26 (2026-05-18)
 - Ultimate fix for `TCPClient`; minor Linux fix.

## Beta version 0.9.25 (2026-05-13)
 - **Automatic download of the external dependencies from GitHub** at configure time, with the build type taken into account when selecting them.
 - Unify the G-buffer.
 - Ray-traced reflections: fix multi-layer objects, sprite display and alpha.
 - Docs: caution-points entries for multi-geometry BLAS and the sprite RT pipeline.

## Beta version 0.9.24 (2026-05-12)
 - Clean up the external libraries to be compiled.

## Beta version 0.9.23 (2026-04-23)
 - Update the FBX loader with animations, fix its UVs, and add a renderable customization option.
 - Network: add `TCPClient` and `TCPServer` — ASIO is now mandatory.
 - OverlayManager: `UIScreen` can now sort surfaces naturally.
 - Update the keyboard/pointer input debug; fix the config file in release mode; update the hash tools and the clang-tidy rules.

## Beta version 0.9.22 (2026-04-21)
 - Support RMID-wrapped MIDI files (Microsoft RIFF MIDI container); WaveFactory MIDI reader cleanup and documented quirks.
 - Console: mandatory help, recursive help dump, MDI telemetry.
 - Fix the Observer/Observable traits for a data race, and a crash in the overlay screen destructor.

## Beta version 0.9.21 (2026-04-17)
 - Add `PlaylistResource` and enhance the TrackMixer remote control; expose playlist management for a runtime UI (`currentPlaylist` + `PlaylistSwapped`).
 - Fix lossy audio loading: VBR frame-count mismatch and int16 peak wraparound.
 - Add a Win32 API fallback for user dialogs.

## Beta version 0.9.2 (2026-04-17)
 - Minor fixes.

## Beta version 0.9.11 (2026-04-08)
 - **Scene Editor system**: CPU picking, standalone gizmo rendering and remote input injection. Interactive **translate** gizmo (drag, hover highlight, local/world space), **rotate** gizmo (3 RGB torus rings, interactive drag), and **scale** gizmo (per-axis and uniform, `setScalingFactor` on `LocatableInterface`); all gizmos pre-created at editor activation, with `Shift+T` to switch back to translation.
 - Geometry: add loading from raw buffers, with interleaved or separate attributes.
 - Promote `SSDPClient` to a general `UDPClient`.
 - Fix crashes caused by incorrect input manager usage.

## Beta version 0.9.1 (2026-03-30)
 - Network: add `SSDPClient`, serial port listening and Wi-Fi scanning (Windows switched from `netsh` to the native API).
 - System: improve the CPU info, add storage info (`DiskInfo` renamed `StorageInfo`), and convert `UserInfo`/`SystemInfo` into services.
 - Window: add monitor info. Core: add a way to specify the user exit code.
 - Fix the TLAS instance transform to include the renderable instance scale.
 - Add a setting to silence HWLOC; add colors in the Windows terminal.

## Beta version 0.9.0 (2026-03-30)
 - Milestone closing the 0.8.6x cycle: cross-platform compilation fixes.

## Beta version 0.8.64 (2026-03-25)
 - **Skeletal animation with GPU skinning**: animation data structures and loader integration, runtime and resource management, bone vertex attributes enabled in the VBO, VBO format bone handling, a `PerModel` descriptor set for the bone matrix SSBO, and generated vertex-shader skinning code.
 - GLTFLoader: new node-mode API, normal generation, hierarchy flattening and crash fixes.
 - MD5 loader rewrite: shared vertices, correct TBN, descriptor pool fix.
 - LOD settings, ThreadPool integration, read-only skinning SSBO fix.
 - Fix the `CartesianFrame` constructor ambiguity with `Quaternion`.

## Beta version 0.8.63 (2026-03-17)
 - **Enable the G-buffer** in the renderer.
 - **Unified console command system** with clean TCP responses: scene creation with camera, node manipulation, window control, `createScene`/`deleteScene`/`setBackground`/`setGround`/`addMesh`, and JSON scene loading through the TCP `RemoteListener` (`SceneDefinition`, a complete JSON scene description format).
 - Vulkan compute pipeline + GPU X-Ray volumetric scanner; fix the remote listener and add an `XRayAnalyzer` unpack option.
 - Rendering: add LOD capability. VertexFactory: add `ShapeSplitter`.
 - Resources: `ControllableTrait`, terrain types, and `ClassId` container identification in the console.
 - Docs: the AI Runtime Control guide, promoted to a GOLD RULE.

## Beta version 0.8.621 (2026-03-13)
 - **Runtime BC7 texture compression**: the `bc7enc_rdo` library, a `TextureCompressor` for block compression, a compressed-texture upload pipeline for multi-mip data, wiring into the `Texture2D` pipeline, and a disk cache for instant loading on subsequent launches.
 - Add sRGB texture format support for correct PBR color handling.
 - **Indirect rendering (MDI)**: phase 1A, then phase 1B activating the dispatch with a full batch fallback.
 - Ray tracing: eliminate the per-frame CPU stall from the synchronous TLAS rebuild, fix the pipeline barrier and TLAS/buffer lifetime for the async build, remove the legacy synchronous `buildTLAS` path, and add a pixel doubling option for RTGI.
 - Renderable: an instance-local program cache eliminates per-draw hash lookups.
 - Fix a race condition in the lazy `PostProcessStack` scene target creation, and a `GrabPass` use-after-free on lazy reconfiguration.
 - Bloom: add a Karis anti-firefly filter and NaN protection.
 - glTF: fix incorrect UV loading, fix scaling when loading as a `StaticEntity`, and defer `Texture2D` creation to material loading. ShadowMapping: fix loading with a mask.

## Beta version 0.8.62 (2026-03-10)
 - **Ray tracing enabled.**
 - GLTFLoader completed.
 - Minor fix for macOS when ray tracing is unavailable.

## Beta version 0.8.611 (2026-03-05)
 - Versioning scheme restructured (0.8.61 → 0.8.6xx) for the new development cycle.
 - macOS: fix the dock icon disappearing when showing message dialogs, fix the duplicate file extension in the save dialog, and only strip an extension when it matches a declared filter.
 - Manage the `not_allowed` cursor; fix a bug on enabling/disabling the post-processor.
 - IO: file/stream decoupling for media formats.

## Beta version 0.8.61 (2026-03-04)
 - New development cycle structuration.
 - Replace some `std::any` usage with `std::variant`.
 - Add a dialog box for data input.
 - Fix `Libs::IO::zipWriter` for MSVC and for multiple files.

## Beta version 0.8.6 "Push It To The Limit 🤟" (2026-02-20)
 - **New framebuffer post-processing family**, replacing the old `Scenes/Effect` lens effects: `ToneMapping`, `Bloom`, `SSR`, `SSAO`, `DepthOfField`, `FXAA` (+ `FXAASharpen`) and `AtmosphericFog`, with a reworked `PostProcessor` and a new `SceneRenderTarget`.
 - **RenderDoc integration**: `SetupRenderDoc.cmake`, `BuildRenderDocPython.cmake` and the RenderDoc submodule, for in-application GPU frame capture and programmatic `.rdc` analysis.
 - Massive `ShapeGenerator` expansion, and a reworked geometry `ResourceGenerator`.
 - Add `CubemapMovieResource` and `DummyColorProjectionTexture`.
 - Add `AI-COLLABORATION.md`.

## Beta version 0.8.52 (2026-02-12)
 - Recorder and `GrabPass` hardening; Vulkan `RenderPass` work.
 - PBR material additions; audio `Recorder` and `ExternalInput` improvements; IO fixes.
 - Add the `update-glfw.sh` helper.

## Beta version 0.8.51 (2026-02-05)
 - **Video capture devices** on Linux, macOS and Windows (`VideoCaptureDevice`), with libVPX and `SetupVideoDeviceCapture.cmake`.
 - **Screen capture / video recording**: a `Graphics::Recorder` and a `GrabPass`.
 - Audio: add a `Listener` and an `ExternalInput`; `AudioRecorder` becomes `Recorder`.
 - Extend the PBR material resource and its light generator.
 - New documentation: `caution-points.md`, `development-patterns.md`, `troubleshooting.md`, `trueglass-screen-capture-implementation.md`.

## Beta version 0.8.5 (2026-01-20)
 - **Bindless texture manager.**
 - **Cascaded shadow maps**: `ViewMatricesCascadedUBO`, an extended `ShadowMap` render target, a shadow-map light generator and a dummy shadow texture — documented in `docs/shadow-mapping.md`.
 - VertexFactory: split the mesh file formats into their own headers (MDx, STL) and rewrite the OBJ reader.

## Beta version 0.8.46b (2026-01-19)
 - Consolidate the platform-specific helpers: the Linux dialogs share a single implementation (~900 lines removed).
 - macOS dialog fixes; update the `PlatformSpecific` documentation.

## Beta version 0.8.46 (2026-01-15)
 - **PBR material**: a full `Material::PBRResource` and its Saphir PBR light generator.
 - Custom message dialogs on Linux, macOS and Windows.
 - Document the pipeline caching system.

## Beta version 0.8.45 (2026-01-12)
 - **Desktop notifications** on Linux, macOS and Windows, behind a `SystemNotification` service.
 - Rework the native dialogs (message, open file, save file), mainly on Linux.
 - Add the project tooling: `build.py`, `format-code.py` (+ `format-code.json`) and `run_unit_tests.py`.

## Beta version 0.8.44 (2026-01-08)
 - Add swap-chain present mode selection.
 - Add software FPS limiter.
 - Add soundfonts (SF2) support for MIDI playback.
 - Fix bug when unloading wave resources.
 - Fix instruction order in CMakeLists.txt.
 - Print compiler flags and definitions in CMake setup output.
 - Fix overlay Surface buffer selection when transition is enabled.
 - Fix unit test code on Linux, macOS and Windows.
 - Update documentation.

## Beta version 0.8.43 (2026-01-08)
 - Move jsonCpp and fastGLTF to pre-compiled binaries.

## Beta version 0.8.42 (2025-12-21)
 - Upgrade physics engine.
 - Add Capsule primitive for collision detection.
 - Add collision detection model interface.
 - Fix AACuboid validity test.
 - Complete modifiers influence with new collision model.
 - Enable "grounded" feature in node physics.
 - Enable sleep/wake for physics simulation.
 - Add adaptive terrain LOD.
 - Enable sea level in scenes.
 - Fix opacity computation in shaders.
 - Add floating-point optimization flags option.
 - Add sRGB swap-chain option.
 - Remove color-space conversion from OverlayManager.
 - Add pre-multiplied alpha and color format (RGBA/BGRA) options to OverlayManager.
 - macOS: Remove redundant NSApplication initialization from dialogs.
 - Update dependencies.
 - Code cleanup.

## Beta version 0.8.41 (2025-12-17)
 - Enable -Werror/-WX flag on GCC, Clang and MSVC to treat warnings as errors.
 - Add C++ exceptions as a CMake option.
 - Add RTTI and exceptions options.
 - macOS: Fix deprecation warnings in dialog file type filters.

## Beta version 0.8.40 (2025-12-08)
 - Remove legacy collision physics system (WIP).
 - Add retro synthesizer for MIDI files and sound effects.
 - Upgrade IO functions.
 - Various minor fixes.
 - Windows: Add terminal wait to read logs after runtime.

## Beta version 0.8.39 (2025-12-08)
 - Unify "showInformation" settings with command-line argument support.
 - Add color-space conversion option per overlay UIScreen.
 - Minor fixes.

## Beta version 0.8.38 (2025-12-03)
 - Update README.md and AI documentation.
 - Improve device detection for PowerSaving mode.
 - Fix Tracer instantiation across multiple processes.
 - Update observable identification.
 - Fix missing default key for Window class.
 - Simplify shader source code generation logs.
 - Add TokenFormatter class for flexible token display.
 - Upgrade SourceCodeParser to control line number display and comment removal.
 - Fix getClassUID() removing unnecessary static local variable.
 - Fix light multi-pass rendering artifact.
 - Complete Program cache in Renderer.
 - Refactor: move program cache from RenderableInstance to Renderable.
 - Make RenderableInstance lightweight (no dynamic allocations).
 - Add ProgramCacheKey for cache lookups.
 - Remove RenderTargetPrograms classes (no longer needed).
 - Upgrade Octree system.
 - Add height shifting to Grid class.
 - Upgrade ThreadPool class.
 - macOS: Fix BlobTrait to use std::string_view.
 - Windows: Force CMake build type variable.
 - Windows: Add attachToParentConsole() to attach to parent console.

## Beta version 0.8.37b (2025-12-03)
 - Add FailSafe GPU selection mode for Nvidia Optimus workaround.
 - Implement automatic detection of Nvidia Optimus configurations (iGPU + dGPU).
 - Add Failsafe mode excluding discrete Nvidia GPU to avoid WSI swapchain deadlock.
 - Add VendorID namespace with known GPU vendor constants.
 - Add HybridGPUConfig struct for hybrid GPU detection results.
 - Distinguish laptop Optimus from desktop hybrid GPU configurations.
 - Add isLikelyMobileGPU() to detect mobile Nvidia GPUs by name patterns.
 - Change default AutoSelectMode from "Performance" to "Failsafe".

## Beta version 0.8.37 (2025-12-02)
 - Remove unintended mutex unlock() on scoped lock.
 - Use std::source_location everywhere and remove workaround include.
 - Fix Settings isArrayEmpty() method.
 - Add Vulkan device extension when necessary.
 - Add user resizing tracking for Windows.
 - Make swap-chain status change atomic.
 - Add atomic operations on Core flags.
 - Add constexpr option to select swap-chain recreation thread.

## Beta version 0.8.36 (2025-12-01)
 - Add option to disable Notifier creation on startup.
 - Fix Settings root variables on file rewrite.

## Beta version 0.8.35 (2025-12-01)
 - Update AI documentation and create Claude agents.
 - Optimize rendering to eliminate std::vector (zero heap allocation).
 - Update push_constant interface in RenderableInstance concept.
 - Enable suspend/wakeup layer.
 - Fix statistics display in terminal with setting option.
 - Add quick unit testing scripts.
 - Add Texture1D, Texture3D and VolumetricImageResource.
 - Refactor resource management.
 - Fix ASIO exception warning and enable ASIO on macOS.
 - Remove PNG longjmp usage.
 - Revert OpenAL to version 1.1 (system) on macOS.
 - Add proper hash for graphics pipeline reusability.
 - Reduce Core methods requiring user-side implementation.
 - Refactor window resize management to avoid graphics pipeline recreation.
 - Implement smooth overlay resizing.
 - Add direct GPU texture mapping for Overlay Surface.
 - Add core settings key sorting.
 - Update dependencies.

## Beta version 0.8.34 (2025-11-24)
 - Improve cross-platform builds.
 - Add ability for entities to query their scene.
 - Remove static variables from Scene layer.
 - Remove static virtual device counter.
 - Suppress spurious macOS extension usage warnings.
 - Fix std::any_cast bug on macOS.
 - Fix resource name extraction from path on Windows.
 - Fix default ImageResource loading.

## Beta version 0.8.33 (2025-11-24)
 - Add FileTimestamps class.
 - Add dynamic resource scanning.
 - Add improved default cubemap in release mode.
 - Add screenshot capture with Shift+F12.
 - Restructure AGENTS.md following Claude Code best practices.
 - Optimize Renderer cache lookups with unordered_map (O(1) average).
 - Continue render-targets implementation (WIP).
 - Fix shader code generation for uniform blocks using structures.
 - Fix missing attributes in geometry primitive generation.
 - Update StaticVector class.
 - Add Entity builder pattern.

## Beta version 0.8.32 (2025-11-19)
 - Update project information.

## Beta version 0.8.31 (2025-11-19)
 - Enable MSAA for swap-chain.
 - Enable frustum culling.
 - Update README.md.

## Beta version 0.8.3 (2025-11-18)
 - Update texture and render-target interfaces.
 - Add AGENTS.md for AI coding agent compatibility.
 - Add RLE support for TARGA file format.
 - Update unit tests.
 - Add robust physics simulation with rotation (WIP).

## Beta version 0.8.2 (2025-10-31)
 - Remove std::array for flags.
 - Update thread throttle management in Core.
 - Add pinch gesture support on macOS.

## Beta version 0.8.1 (2025-10-29)
 - Add windowless mode.
 - Update logging system.
 - Fix light direction to match camera orientation.
 - Fix external command execution on Windows.
 - Add openTextFile() alongside OpenFile() in desktop commands.

## Beta version 0.8.0 (2025-10-22)
 - Stable on all platforms.
 - Improve offscreen rendering (WIP).
 - Fix OpenAL initialization.
 - Split push constants between rendering and shadow casting.
 - Fix GPU freezing issue on Linux.
 - Implement new framebuffer system using Vulkan swap chain only.

## Beta version 0.7.54 (2025-10-19)
 - Improve command pool and buffer usage in renderer.
 - Improve sampler creation by purpose.
 - Update ShadowMap render target.
 - Simplify namespace usage.
 - Add Vulkan Memory Allocator.
 - Update project information.
 - Update external dependencies.

## Beta version 0.7.53 (2025-10-14)
 - Update CommandPool and CommandBuffer usage, removing throwaway command buffers.
 - Fix premature GPU resource cleanup on exit.
 - Standardize ServiceInterface initialization state handling.

## Beta version 0.7.52 (2025-10-13)
 - Rewrite TransferManager for GPU parallel strategy.
 - Rewrite frame rendering code.
 - Rewrite CPU/GPU synchronization.
 - Improve external library selection between Release and Debug.

## Beta version 0.7.51 (2025-09-30)
 - Improve dynamic scene loading.
 - Fix static lighting.
 - Fix render target resizing.
 - Major Settings service improvement.
 - Improve Arguments service.
 - Remove singleton usage.
 - Improve resource manager.
 - Cross-platform fixes.
 - Major CMakeLists.txt update for MSVC.
 - Replace googletest submodule with FetchContent.
 - Unify compilation options.
 - Add observable identification method.
 - Fix MoltenVK binary integration.
 - Add primary services provider build mode.
 - Add windowless mode.
 - Update CMakeLists.txt and scripts.
 - Enable OpenMP for MSVC.
 - Improve synchronization mechanism.
 - Fix TransferManager staging-buffer count bug.
 - Fix MultipleInstance VBO update deadlock.
 - Update VkBuffer.

## Beta version 0.7.5 (2025-09-06)
 - Major multi-threading improvement with extensive thread-safety.
 - Add Scene State Double Buffering to fix visual artifacts.
 - Add fastgltf and magic_enum libraries.
 - Add Libs::StaticVector class (std::vector/std::array hybrid for small structures).
 - Improve FastJSON utility functions reliability.
 - Vulkan: update queue synchronization.
 - Vulkan: replace std::vector with StaticVector at object creation.
 - Vulkan: update object identifier for debugging.
 - Vulkan: fix offscreen-rendering synchronization.
 - Vulkan: fix swap-chain creation with stencil buffer.
 - Vulkan: fix crash on termination.
 - AVConsole: move render target creation to scene.
 - OpenAL: fix initialization on faulty audio system.
 - Attempt to enable TSAN (Vulkan compatibility issues).

## Beta version 0.7.44 (2025-08-07)
 - Set Vulkan 1.1 API as minimum requirement.

## Beta version 0.7.43 (2025-08-07)
 - Clean up code for Clang and MSVC compilation.
 - Add user service layer.
 - Add option to disable default key behavior.
 - Disable notifier surface rendering.
 - Make Tracer standalone (no longer uses service interface).
 - Refactor Tracer initialization to use std::source_location.
 - Update primary services identification.
 - Improve Window fullscreen management.
 - Replace macros with C++ constants.
 - Add per-surface visibility check for input in OverlayManager.
 - Enable Wayland support.
 - Update constexpr usage.
 - Remove GTK3 dependency.
 - Add cancelable state to dialog boxes.
 - Fix various crash scenarios.
 - Improve shader generator flexibility.
 - Improve renderable instance code.
 - Improve semaphores and fences in render service.
 - Add PCH compiler support.
 - Improve thread sleep code.
 - Add dynamic resource loading memory statistics.
 - Make resource manager thread-safe.
 - Update resource manager verbosity and allow running without stores.
 - Remove Core/Window/InputManager singletons.
 - Remove most Renderer singleton usage (two calls remaining).
 - Improve ThreadPool usage.
 - Inline trivial constructors.
 - Remove ObservableTrait from ServiceInterface.
 - Update dependency versions.

## Beta version 0.7.42 (2025-05-22)
 - Add reproc/reproc++ library for external command execution.
 - Add basic throttler to reduce main thread CPU usage.
 - Add sRGB/linear color conversion to OverlayManager rendering.
 - Fix OverlayManager surface resizing (crashes and desync).
 - Fix OverlayManager service termination crashes.
 - Fix event blocking in OverlayManager.
 - Various MSVC and macOS compilation fixes.

## Beta version 0.7.41 (2025-05-11)
 - Enable overlay surface double-buffering for smooth resizing.
 - Fix CMake scripts to prevent full project re-scan.
 - Improve PixelFactory library.
 - Add cross-platform utilities.
 - Fix major Notifier slowdown from thread creation.

## Beta version 0.7.4 (2025-04-13)
 - Improve Libs classes code.
 - Remove all dynamic_cast/dynamic_pointer_cast usage.
 - Update all submodules to release versions.

## Beta version 0.7.36 (2025-03-31)
 - Fix window framebuffer for macOS Retina display.
 - Fix default font resource.
 - Improve logging and debug switches and settings.
 - Sort compilation condition macros.

## Beta version 0.7.35 (2025-03-27)
 - Fix GTK3 tokens with native dialogs.
 - Windows version fixes.
 - Refactor overlay surface (remove pixel buffer abstraction).
 - Fix concurrency crash during window resize and OverlayManager update.

## Beta version 0.7.31 (2025-03-22)
 - Update OverlayManager with pixel buffer surface and resize events.
 - Remove unused Eigen library submodule.

## Beta version 0.7.3 (2025-03-18)
 - Improve engine for use as multimedia framework.
 - Improve CMake scripts for precompiled binary archives.
 - Rename 'Emeraude' namespace to 'EmEn'.
 - Rename 'Libraries' namespace to 'Libs' and include in 'EmEn'.
 - Rename 'MasterControl' to 'AVConsole'.
 - Code cleanup.

## Beta version 0.7.2 (2025-03-11)
 - Switch to LGPLv3 license.
 - Remove embedded precompiled dependencies.
 - Update CMake external library handling.
 - Add local lib directory check.

## Beta version 0.7.12 (2025-02-21)
 - Prepare for Vulkan 1.4 API.
 - Add CursorAtlas for standard and custom cursors.
 - Update window management (centering, monitor selection, gamma).
 - Update OverlayManager resize handling.

## Beta version 0.7.1 (2025-01-16)
 - Enable C++20 features extensively.
 - Enable unit tests.
 - Cross-platform support (Linux, macOS, Windows).
 - Compile external libraries from git sources.
 - Upgrade physics engine.
 - Upgrade settings management.
 - Upgrade filesystem management using std::filesystem.
 - Upgrade input system.
 - Upgrade entity node tree and static entities.
 - Add instancing-based particle system.
 - Fix Euler coordinates with scaling.
 - Make sprite rendering fully functional.
 - Add faulty shader source display.
 - Prepare for skeletal animations.


# Previous Major Iterations

Here is the history of the engine's major refactorizations until finding the right structure.
In short, how an immature video game idea with OpenGL became a game engine with Vulkan, with separate user-application code for testing the engine.

## Alpha version 0.7 (C++20, ~2023)

This is the version that is mostly equivalent to the OpenGL version.
New features, new techniques, and adoption of C++20.

## Alpha version 0.6 [NON-EXISTENT] (C++17, ~2021)

This is a transitional version started in 2020 to rewrite the graphics engine for using Vulkan instead of OpenGL and the first version to draw the minimum on the screen.
This change was a significant decision and a huge step backward in development with many feature losses.
It was a deliberate choice to drop OpenGL support instead of adding a new rendering backend to take full advantage of Vulkan's benefits with multithreading.
From this version, the idea was to recover everything that had been done with the OpenGL version.

## Alpha version 0.5 [ARCHIVED] (C++14, ~2019)

This is a minor rewrite of the engine itself.
The idea behind this change was to make better use of large project management tools like git, CMake, and external libraries.
This is the latest archived version and the very last version of the engine that uses OpenGL.

## Alpha version 0.4 [ARCHIVED] (C++11, ~2015)

This is the third complete rewrite of the engine in C++. It is mainly a new empty structure from scratch, retaining what was good from the previous version.
By learning advanced techniques in C++ and OOP, it led to a new way of thinking about the engine structure.
This version was the last where the entire code structure would be reworked.

## Alpha version 0.3 [ARCHIVED] (C++11, ~2013)

This is the second attempt to rewrite the engine in C++ from scratch.
Learning C++ is challenging and leads to bad decisions... Alpha 2 was a big failure!

## Alpha version 0.2 [ARCHIVED] (C++03/C++0x, ~2012)

This is the first complete rewrite of the engine but using C++.
C++ provides a better way to express abstract concepts for an engine and was the first attempt at engine standardization.

## Alpha version 0.1 [ARCHIVED] (C, ~2010)

This is the first attempt to create an engine with OpenGL using C.
The idea was mainly to automate OpenGL rendering with a scene containing a sky, a ground, and entities.
