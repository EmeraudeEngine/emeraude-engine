/*
 * src/Core.hpp
 * This file is part of Emeraude-Engine
 *
 * Copyright (C) 2010-2026 - Sébastien Léon Claude Christian Bémelmans "LondNoir" <londnoir@gmail.com>
 *
 * Emeraude-Engine is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 3 of the License, or (at your option) any later version.
 *
 * Emeraude-Engine is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with Emeraude-Engine; if not, write to the Free Software Foundation,
 * Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 *
 * Complete project and additional information can be found at :
 * https://github.com/EmeraudeEngine/emeraude-engine
 *
 * --- THIS IS AUTOMATICALLY GENERATED, DO NOT CHANGE ---
 */

/**
 * @file Core.hpp
 * @brief Defines the Core class, the central orchestrator of Emeraude Engine.
 * @details The Core class is the heart of Emeraude Engine. It manages the complete
 * lifecycle of the engine, from initialization to termination, and coordinates all
 * engine subsystems including graphics, physics, audio, input, resources, and scenes.
 *
 * ## Architecture Overview
 *
 * The Core class follows a service-oriented architecture where each major subsystem
 * is represented as a service. Services are categorized into three levels:
 *
 * ### Primary Services (Always Available)
 * - **PrimaryServices**: System info, user info, arguments, tracer, filesystem, settings, network
 * - **Console::Controller**: Console command processing
 * - **Resources::Manager**: Resource loading and caching
 * - **User**: User preferences and settings
 *
 * ### Secondary Services (Graphics Context Required)
 * - **PlatformManager**: Platform-specific operations
 * - **Vulkan::Instance**: Vulkan API abstraction
 * - **Window**: Display window management
 * - **Input::Manager**: Keyboard, mouse, and gamepad input
 * - **Graphics::Renderer**: Vulkan-based rendering pipeline
 * - **Physics::Manager**: Physics simulation
 * - **Audio::Manager**: OpenAL-based 3D audio
 * - **Overlay::Manager**: ImGui-based UI system
 * - **Notifier**: On-screen notifications
 * - **Scenes::Manager**: Scene graph management
 *
 * ## Usage Pattern
 *
 * Applications extend the Core class and implement the pure virtual methods:
 * @code
 * class MyApplication : public EmEn::Core
 * {
 * public:
 *	 MyApplication(int argc, char** argv)
 *		 : Core(argc, argv, "MyApp", {1, 0, 0}, "MyOrg", "myorg.com")
 *	 {}
 *
 * protected:
 *	 // Required: Setup your scene here
 *	 bool onCoreStarted(const EmEn::Arguments &, EmEn::Settings &) noexcept override { return true; }
 *
 *	 // Required: Update game logic here (runs on logic thread)
 *	 void onCoreProcessLogics(size_t cycle) noexcept override {}
 *
 *	 // Optional overrides available:
 *	 // - onBeforeCoreSecondaryServicesInitialization() : Pre-init checks
 *	 // - onCorePaused() / onCoreResumed() : Pause handling
 *	 // - onBeforeCoreStop() : Cleanup before shutdown
 *	 // - onCoreKeyPress() / onCoreKeyRelease() : Keyboard input
 *	 // - onCoreCharacterType() : Text input
 *	 // - onCoreNotification() : Observer pattern events
 *	 // - onCoreOpenFiles() : Drag & drop files
 *	 // - onCoreSurfaceRefreshed() : Window resize handling
 * };
 *
 * int main(int argc, char** argv)
 * {
 *	 MyApplication app(argc, argv);
 *	 return app.run() ? EXIT_SUCCESS : EXIT_FAILURE;
 * }
 * @endcode
 *
 * ## Main Loop Architecture
 *
 * The engine uses a multi-threaded main loop:
 * - **Main Thread**: Window events, input processing, Vulkan presentation
 * - **Logic Thread**: Physics, scene updates, game logic (via onCoreProcessLogics)
 * - **Rendering Thread**: Frame preparation and GPU command submission
 *
 * ## Observer Pattern
 *
 * Core implements both ObserverTrait and ObservableTrait for event-driven communication:
 * - **As Observer**: Receives notifications from subsystems (window resize, etc.)
 * - **As Observable**: Broadcasts execution state changes to listeners
 *
 * @see PrimaryServices
 * @see Graphics::Renderer
 * @see Scenes::Manager
 * @see Resources::Manager
 * @version 0.8.35
 */

#pragma once

/* Project configuration. */
#include "emeraude_config.hpp"
#include "emeraude_export.hpp"
#include "emeraude_platform.hpp"

/* STL inclusions. */
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <memory>
#include <optional>
#include <queue>
#include <stop_token>
#include <string>
#include <utility>
#include <vector>

/* Local inclusions for inheritances. */
#include "Input/KeyboardListenerInterface.hpp"
#include "Console/ControllableTrait.hpp"
#include "ObserverTrait.hpp"
#include "ObservableTrait.hpp"

/* Local inclusions for usages. */
#include "Audio/Manager.hpp"
#include "BlobTrait.hpp"
#include "Console/Controller.hpp"
#include "Console/MCP/Configuration.hpp"
#include "Constants.hpp"
#include "CursorAtlas.hpp"
#include "Graphics/Renderer.hpp"
#include "Help/Lexicon.hpp"
#include "Identification.hpp"
#include "Input/Manager.hpp"
#include "Mutex.hpp"
#include "Notifier.hpp"
#include "Overlay/Manager.hpp"
#include "Physics/Manager.hpp"
#include "PixelFactory/Pixmap.hpp"
#include "PlatformManager.hpp"
#include "PlatformSpecific/Helpers.hpp"
#include "PrimaryServices.hpp"
#include "Resources/Manager.hpp"
#include "Scenes/Manager.hpp"
#include "ScopedRegistration.hpp"
#include "SettingsKeyRestoration.hpp"
#include "SystemNotification.hpp"
#include "ThreadSafety.hpp"
#include "User.hpp"
#include "Version.hpp"
#include "Vulkan/Instance.hpp"
#include "Window.hpp"

/* Forward declarations. */
namespace EmEn
{
	class Arguments;
	class ServiceInterface;
	class Settings;
	enum class CursorType : uint8_t;
}

namespace EmEn::Base
{
	class Any;
}

namespace EmEn::Graphics
{
	class ImageResource;
}

namespace EmEn::Overlay
{
	class ImGUIScreen;
}

namespace EmEn::Scenes
{
	class Scene;
}

namespace EmEn
{
	/**
	 * @brief Core object of Emeraude-Engine. One of his main roles is to hold all services.
	 * @note [OBS][STATIC-OBSERVER][STATIC-OBSERVABLE]
	 * @extends EmEn::Input::KeyboardListenerInterface The core needs to get events from the keyboard for low-level interaction.
	 * @extends EmEn::Console::ControllableTrait The core can be controlled by the console.
	 * @extends EmEn::Base::ObserverTrait The core is an observer.
	 * @extends EmEn::Base::ObservableTrait The core is observable.
	 * @version 0.8.35
	 */
	class EMEN_LEAN_API Core : private Input::KeyboardListenerInterface, private Console::ControllableTrait, public Base::ObserverTrait, public Base::ObservableTrait
	{
		public:

			/** @brief Class identifier for logging and debugging. */
			static constexpr auto ClassId{"Core"};

			/** @name Command-Line Argument Keys
			 * @brief Constants for parsing command-line arguments.
			 * @{
			 */
			static constexpr auto ToolsArg{"-t"}; ///< Short argument for tools mode.
			static constexpr auto ToolsLongArg{"--tools-mode"}; ///< Long argument for tools mode.
			static constexpr auto WipeLocalDataArg{"--wipe-local-data"}; ///< Argument to preview local data wipe (dry run).
			static constexpr auto WipeLocalDataConfirmArg{"--wipe-local-data-confirm"}; ///< Argument to actually wipe local data.
			static constexpr auto ResetSettingsArg{"--reset-settings"}; ///< Argument to back up and reset settings file.
			/** @} */

			/** @brief Number of consecutive `onBeforeCoreStop()` vetoes after which Core prompts the user for a force-quit.
			 * @see stop()
			 */
			static constexpr int MaxStopVetoCount{3};

			/** @brief Sentinel exit code assigned by Core when the user confirms a force-quit via the safety dialog.
			 * @details Overrides the original user exit code so the OS can distinguish a force-quit from a clean shutdown.
			 * @see stop()
			 */
			static constexpr int ForceQuitExitCode{99};

			/** @brief Exit code of a run stopped because the graphics device was lost (VK_ERROR_DEVICE_LOST).
			 * @details Non-zero on purpose: a downstream crash reporter keeps the run as an incident.
			 * @see stopOnDeviceLoss()
			 */
			static constexpr int DeviceLostExitCode{98};

			/** @brief Exit code of a startup refused for the graphics hardware or its driver (startupRefusal()).
			 * @details Distinct from a crash: a downstream crash reporter can tell "incompatible system" from an incident
			 * (docs/subsystems/vulkan/22-startup-refusals-told-to-the-user.md, owner decision 2026-10-15).
			 */
			static constexpr int IncompatibleSystemExitCode{97};

			/** @brief Exit code of a run stopped because the connection to the display server died (stopOnDisplayLoss()).
			 * @details Non-zero on purpose: a real incident (on Wayland, a compositor protocol error killed the connection),
			 * kept by a downstream crash reporter — no longer disguised as a user's force-quit (ForceQuitExitCode).
			 */
			static constexpr int DisplayLostExitCode{96};

			/** @brief Exit code of a run stopped because the swap-chain could not be recreated for lack of video memory
			 * (stopOnVideoMemoryExhaustion()).
			 * @details Distinct from DeviceLostExitCode: a downstream crash reporter tells a full video memory (often filled
			 * by another process on the same GPU) from a graphics device that stopped answering (owner decision 2026-11-10).
			 */
			static constexpr int OutOfVideoMemoryExitCode{95};

			/** @brief Exit code of a startup refused because the system reports no monitor (StartupRefusal::Cause::NoDisplay).
			 * @details Distinct from IncompatibleSystemExitCode: nothing is wrong with the hardware, the session shows no
			 * screen (a remote session, a switched-off display) — owner decision 2026-11-11.
			 */
			static constexpr int NoDisplayExitCode{94};

			/**
			 * @brief The shader compilation failures that may wait for the main loop at once
			 * (onCoreShaderCompilationFailed()): beyond it a failure is traced and not handed to the application.
			 */
			static constexpr size_t MaxPendingShaderFailures{16};

			/** @brief The force-quit dialog of stop() opens at MaxStopVetoCount vetoes AND this long after the first one.
			 * @details Owner decision 2026-10-22: three clicks on the close button within a few seconds, while the
			 * application is saving or its interface is frozen, opened the dialog at once (≈ 35 force-quits of the
			 * production crash reports chosen 3 to 20 s after the first click). Aligned with the 10 s fallback of the
			 * downstream application's own close sequence.
			 */
			static constexpr std::chrono::seconds ForceQuitMinimumDelay{10};

			/**
			 * @brief Why the startup was refused for the graphics hardware or driver, in terms a user can act on (owner
			 * decision 2026-10-15: the user is told the hardware is not compatible, or to update an outdated driver).
			 */
			struct StartupRefusal final
			{
				/** @brief The cause. */
				enum class Cause : uint8_t
				{
					/** @brief No driver supporting Vulkan (vkCreateInstance answered VK_ERROR_INCOMPATIBLE_DRIVER, or no device). */
					NoVulkanDriver,
					/** @brief A GPU whose driver is too old (below Vulkan::Instance::minimumDeviceAPIVersion(), or without timeline semaphores). */
					OutdatedDriver,
					/** @brief No GPU that can run the engine, whatever its driver (a required feature missing). */
					IncompatibleHardware,
					/** @brief The system reports no monitor: the window cannot be shown (Window::noMonitorFound()). Exit code
					 * NoDisplayExitCode, not IncompatibleSystemExitCode. */
					NoDisplay,
					/** @brief Anything else: the log says why. */
					Other
				};

				/** @brief The dialog title (English). */
				std::string title;
				/** @brief The message (English), naming the GPU and its driver when known. */
				std::string message;
				/** @brief The GPU vendor's driver page when the vendor is known (NVIDIA, AMD, Intel), else empty. */
				std::string driverURL;
				/** @brief The physical devices refused, and why (Vulkan::Instance::deviceRefusals()). */
				std::vector< Vulkan::Instance::DeviceRefusal > refusals;
				/** @name The parts of the message, for an application that writes its own (its translations).
				 * @{ */
				/** @brief The Vulkan version the application requires ("Vulkan 1.1"). */
				std::string requiredVersion;
				/** @brief The GPUs the operating system lists, comma-separated (empty when the platform cannot list them). */
				std::string knownGPUs;
				/** @brief One driver page per vendor among them, one per line. */
				std::string driverPages;
				/** @brief OutdatedDriver: the version the named device supports ("Vulkan 1.2.198"); empty when it reaches the
				 * required version but lacks what it requires (the detail of its refusal says what). */
				std::string supportedVersion;
				/** @brief OutdatedDriver, IncompatibleHardware: the index in refusals of the device the message names. */
				std::optional< size_t > namedDevice;
				/** @} */
				Cause cause{Cause::Other};
			};

			/**
			 * @brief Why a running engine stops because the graphics can no longer be drawn or shown, in terms a user can
			 * act on. The three runtime stops of the engine (owner decisions 2026-11-10/11: a failed load never stops the
			 * engine; each stop first lets the application save its data, through onGraphicsFailure(); only the video
			 * memory one is TOLD to the user, by the application or else by the engine's own dialog).
			 */
			struct GraphicsFailure final
			{
				/** @brief The cause. */
				enum class Cause : uint8_t
				{
					/** @brief The swap-chain could not be recreated for lack of video memory
					 * (Graphics::Renderer::isSwapChainGivenUpForVideoMemory()). Exit code OutOfVideoMemoryExitCode. */
					OutOfVideoMemory,
					/** @brief The graphics device was lost (VK_ERROR_DEVICE_LOST) or the renderer is no longer usable.
					 * Exit code DeviceLostExitCode. */
					DeviceLost,
					/** @brief The connection to the display server died (Window::OSLostDisplayConnection). Exit code
					 * DisplayLostExitCode. */
					DisplayLost
				};

				/** @brief The dialog title (English). */
				std::string title;
				/** @brief The message (English), naming the GPU and its video memory when known. */
				std::string message;
				/** @name The parts of the message, for an application that writes its own (its translations).
				 * @{ */
				/** @brief The graphics device's name; empty when unknown. */
				std::string deviceName;
				/** @brief The size of its largest device-local memory heap, in bytes; 0 when unknown (and for the causes
				 * other than OutOfVideoMemory, as the three below). */
				uint64_t videoMemoryBytes{0};
				/** @brief What this process used on that heap when it stopped (VK_EXT_memory_budget), in bytes. */
				uint64_t usageBytes{0};
				/** @brief The budget the driver gave this process on that heap when it stopped, in bytes. */
				uint64_t budgetBytes{0};
				/** @} */
				Cause cause{Cause::OutOfVideoMemory};
				/** @brief An integrated GPU (Apple silicon, Intel UHD…): its "video memory" is the system memory, shared
				 * (the message says so instead of naming a graphics card's own memory, macOS-PA 2026-11-10). */
				bool sharedMemory{false};
			};

			/** @brief How long the application may take to acknowledge a stop requested by the system (end of the user
			 * session, SIGTERM / SIGHUP / SIGINT, Windows shutdown) before the stop proceeds anyway (owner decision
			 * 2026-10-11).
			 * @see requestSystemStop()
			 */
			static constexpr std::chrono::milliseconds SystemStopGracePeriod{3000};

			/** @name Available Tool Names
			 * @brief Names of built-in tools accessible via tools mode.
			 * @details Use with `-t <tool_name>` or `--tools-mode <tool_name>`.
			 * @{
			 */
			static constexpr auto VulkanInformationToolName{"vulkanInfo"}; ///< Displays Vulkan instance/device info.
			static constexpr auto PrintGeometryToolName{"printGeometry"}; ///< Prints geometry file contents.
			static constexpr auto ConvertGeometryToolName{"convertGeometry"};///< Converts between geometry formats.
			/** @} */

			/**
			 * @brief Observable notification codes broadcast by the Core.
			 * @details These codes are sent to observers when the engine execution state changes.
			 * Observers can subscribe to Core notifications to react to lifecycle events.
			 *
			 * Example usage:
			 * @code
			 * void MyObserver::onNotification(const ObservableTrait* obs, int code, const Base::Any& data)
			 * {
			 *	 if (code == Core::ExecutionPaused) {
			 *		 // Pause audio, physics, etc.
			 *	 }
			 * }
			 * @endcode
			 */
			enum NotificationCode : std::uint8_t
			{
				EnteringMainLoop, ///< Engine main loop has started.
				ExitingMainLoop, ///< Engine main loop is stopped.
				ExecutionPaused, ///< Engine execution is paused (game pause).
				ExecutionResumed, ///< Engine execution has resumed after pause.
				ExecutionStopping, ///< Engine is shutting down.
				ExecutionStopped, ///< Engine is stopped.
				SurfaceRefreshed, ///< Render surface was recreated (resize, etc.).
				/* Enumeration boundary. */
				MaxEnum ///< Sentinel value for iteration.
			};

			/**
			 * @brief Defines the engine startup mode.
			 * @details Determines how the engine should behave after argument parsing
			 * and initial setup. This allows running auxiliary tools without full
			 * engine initialization.
			 */
			enum class StartupMode : uint8_t
			{
				Error, ///< An error occurred during initialization; engine cannot start.
				ToolsMode, ///< Engine runs in tools mode (vulkanInfo, geometry tools, etc.).
				Continue ///< Normal startup; proceed with full engine initialization.
			};

			/**
			 * @brief Defines how the rendering thread is paced.
			 * @details Continuous is the classic game-style loop: the rendering thread renders
			 * as fast as the present mode allows (VSync / frame-rate limiter), keeping the GPU
			 * busy every frame. OnDemand only renders when something actually changed on screen
			 * (an overlay/WebView repaint, a window event, an active 3D scene, or an explicit
			 * Core::requestRedraw()); otherwise the rendering thread sleeps and the GPU stays idle.
			 * OnDemand suits overlay-centric applications (e.g. a CEF-based UI) where most frames
			 * are identical, while Continuous suits animated 3D real-time rendering.
			 * @note A PAUSED engine draws on demand in both modes, its active scene included (Core::pause()).
			 * @note Only the rendering thread is affected; the main event loop keeps ticking (it
			 * still drives, for instance, a windowless consumer's SendExternalBeginFrame cadence).
			 * @see setRenderingMode(), requestRedraw()
			 */
			enum class RenderingMode : uint8_t
			{
				Continuous, ///< Render every loop iteration (default; game-style, GPU always active), except during a pause.
				OnDemand ///< Render only when the frame content changed; sleep otherwise.
			};

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			Core (const Core & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			Core (Core && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return Core &
			 */
			Core & operator= (const Core & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return Core &
			 */
			Core & operator= (Core && copy) noexcept = delete;

			/**
			 * @brief Destructs the engine core.
			 */
			~Core () override;

			/**
			 * @brief Runs the engine main loop.
			 * @details This is the main entry point for engine execution. The method performs
			 * the following sequence:
			 * 1. Calls initializeCoreLevel() to set up all secondary services
			 * 2. Calls onCoreStarted() to allow application-specific initialization
			 * 3. Enters the main loop (processing events, logic, and rendering)
			 * 4. On exit, calls terminate() which invokes onBeforeCoreStop()
			 *
			 * The main loop continues until stop() is called or a fatal error occurs.
			 *
			 * @note Linux / macOS: a termination signal (SIGTERM, SIGHUP, SIGINT) received since the beginning of this method
			 * is a clean system stop (requestSystemStop()). One received during the start-up waits for the first cycle of the
			 * main loop, so for the end of onCoreStarted().
			 * @return int Exit code (0 for success).
			 * @see stop()
			 * @see onCoreStarted()
			 */
			[[nodiscard]]
			int run () noexcept;

			/**
			 * @brief Pauses the engine: the logic and the timers of the active scene stand still, and so does its picture.
			 * @details The main loop keeps running at its cadence (mainLoopFrequencyHz()): the window, the remote console, the
			 * MCP server, a termination signal, a stop and its deadline, a lost device and onCoreMainLoopCycle() are served as
			 * usual. Broadcasts the ExecutionPaused notification to all observers. Does nothing when already paused.
			 * @note resume() lifts it, and so does a scene that becomes active: a scene starts running. The window, when it gets the
			 * focus back or becomes visible again, lifts the pauses it set itself, never this one.
			 * @note The engine then draws on demand, whatever its RenderingMode: an overlay repaint (a menu), a window restored
			 * or resized, a key, a console command or MCP tool that is not read-only, a screenshot, requestRedraw(). The frames
			 * show the scene where it stopped — the ocean's waves and the clouds included (Graphics::Renderer::animationTime())
			 * — and the GPU rests between two requests. A video recording goes on.
			 * @note What needs the logic waits for the end of the pause: an animation, the physics, an object that finishes loading.
			 * @see resume()
			 * @see NotificationCode::ExecutionPaused
			 */
			void pause () noexcept;

			/**
			 * @brief Resumes the logic and the timers of the active scene after a pause, whoever set it.
			 * @details Broadcasts the ExecutionResumed notification to all observers. Does nothing when not paused.
			 * @see pause()
			 * @see NotificationCode::ExecutionResumed
			 */
			void resume () noexcept;

			/**
			 * @brief Enables or disables the physical simulation of the active scene.
			 * @details When disabled, Scene::processLogics() skips resolveCollisions() entirely:
			 * entities still move under their own logic, but no collision, no boundary clipping
			 * and no ground response is applied. This is a DEBUG affordance meant to isolate a
			 * rendering or logic defect from a physics one — it is not a pause, and it is not a
			 * scene setting.
			 * @note Callable from any thread; read once per logic cycle.
			 * @param state The state.
			 * @see physicalSimulationEnabled()
			 */
			void
			enablePhysicalSimulation (bool state) noexcept
			{
				m_physicalSimulationEnabled = state;
			}

			/**
			 * @brief Returns whether the physical simulation of the active scene is enabled.
			 * @note Callable from any thread.
			 * @return bool
			 * @see enablePhysicalSimulation()
			 */
			[[nodiscard]]
			bool
			physicalSimulationEnabled () const noexcept
			{
				return m_physicalSimulationEnabled;
			}

			/**
			 * @brief Requests a main-loop cycle to run within a given delay (thread-safe).
			 * @details Generic integration contract for external subsystems hooked into the main
			 * loop through onCoreMainLoopCycle(), e.g., an external message pump such as CEF's
			 * CefBrowserProcessHandler::OnScheduleMessagePumpWork(). Guarantees that a main-loop
			 * cycle runs within the requested delay: the wait timeout of the next iteration is
			 * bounded by the pending deadline (including while paused), and an immediate request
			 * wakes the loop if it is blocked in Input::Manager::waitSystemEvents(). A new request
			 * replaces any pending one (last call wins). The regular cadence (mainLoopFrequencyHz())
			 * acts as a floor; this call only tightens the next wake-up, never delays it.
			 * @note Callable from any thread.
			 * @param delayMS The requested delay in milliseconds. A value <= 0 means "as soon as possible".
			 * @see onCoreMainLoopCycle()
			 * @see mainLoopFrequencyHz()
			 */
			void scheduleMainLoopCycle (int64_t delayMS) noexcept;

			/**
			 * @brief Stops the engine and initiates shutdown.
			 * @param userExitCode The user exit code. Default 0.
			 * @details This method signals the main loop to exit. The shutdown sequence:
			 * 1. Broadcasts ExecutionStopped notification
			 * 2. Calls onBeforeCoreStop() for application cleanup
			 * 3. Terminates all services in reverse initialization order
			 *
			 * @warning After calling stop(), the engine cannot be restarted.
			 * @note A refused request counts toward the force-quit dialog (MaxStopVetoCount, ForceQuitMinimumDelay). A
			 * request of the console or of an MCP client (the `exit` command) never opens it: see forceStopFromConsole().
			 * @see run()
			 * @see onBeforeCoreStop()
			 * @see NotificationCode::ExecutionStopped
			 */
			void stop (int userExitCode = 0) noexcept;

			/**
			 * @brief Stops the engine at the system's request (end of the user session, a termination signal).
			 * @details The application is asked as for a normal stop (onBeforeCoreStop(), its own handshake may run), but
			 * its veto only buys SystemStopGracePeriod: past it the stop proceeds anyway, with the exit code 0 — the run
			 * ended normally, it was not a crash. No force-quit dialog. One-shot: a second request is ignored.
			 * @note Main thread.
			 * @param reason A short text for the trace (e.g. "SIGTERM").
			 */
			void requestSystemStop (const char * reason) noexcept;

			/**
			 * @brief The application gives up a stop it was asked for (its user cancelled it: "save?" → Cancel).
			 * @details Disarms the deadline of a system stop (requestSystemStop()): a cancelled stop no longer proceeds
			 * once SystemStopGracePeriod is over (owner decision 2026-10-22: the user's Cancel wins); a pending quit request
			 * of the system — of any stop — is answered as refused (Window::cancelQuitRequest()). Resets the veto count, so the next stop
			 * gets the whole grace before the force-quit dialog. An application that never answers is still stopped
			 * past the deadline, as before. No effect once the stop proceeds.
			 * @note Main thread.
			 */
			void cancelStopRequest () noexcept;

			/**
			 * @brief What became of a file given to openFiles().
			 */
			enum class FileOutcome : uint8_t
			{
				/** @brief The content of the file is there: shown, played, added to the resource stores, or a scene that waits
				 * for the active one to be disabled. */
				Opened,
				/** @brief Nothing of the file is there: unreadable, invalid, a name already taken, or no behavior for it. */
				Refused,
				/** @brief A viewer left the file aside: a regular scene is running and is never disturbed. */
				Ignored
			};

			/**
			 * @brief The answer of openFiles() for one file.
			 */
			struct FileOpening final
			{
				/** @brief What became of the file. */
				FileOutcome outcome{FileOutcome::Refused};
				/** @brief What the user was told on the screen: the content opened, or the reason why it is not. */
				std::string notice;
			};

			/**
			 * @brief Handles files dropped onto the application window.
			 * @details This method is called when users drag and drop files onto the window.
			 * The files go through three stages, in order :
			 *  -# Core first view : engine-level content is consumed directly (a JSON resource
			 *     index carrying the Resources::Manager::StoresKey object completes the resource stores).
			 *  -# Application : onCoreOpenFiles() receives the remaining files and removes
			 *     every file the application consumes from the list. An application that removes them all
			 *     never gets a Core default behavior: no viewer scene, no playback.
			 *  -# Core default behaviors : a JSON scene definition is loaded through the scene
			 *     manager, an image or a composite asset is shown in a viewer scene (a TRANSIENT scene,
			 *     Scenes::Manager::enableTransientScene()) and an audio file is played through the track
			 *     mixer. Any other file is refused.
			 *
			 * Every file the application did not consume raises one on-screen notification, which is the notice of the
			 * answer too: a remote client reads what the user sees.
			 * @note This runs synchronously on the main thread.
			 * @note A viewer never disturbs a regular active scene: its file is ignored. A viewer scene is replaced by
			 * the next viewer and by any scene enabled afterwards.
			 * @param filepaths A reference to a vector of filesystem paths representing the dropped files.
			 * @note What ends after the call is not judged: a music still loading (a MIDI song waiting for its soundfont),
			 * the meshes and the textures of a model on the thread pool.
			 * @return std::vector< FileOpening > One answer per file, the resource indexes first, then the others in the
			 * order given. A file the application consumed has none: the application answers for it.
			 * @see onCoreOpenFiles()
			 */
			[[nodiscard]]
			std::vector< FileOpening > openFiles (const std::vector< std::filesystem::path > & filepaths) noexcept;

			/**
			 * @brief Walks the animation clips of the asset shown by the model viewer.
			 * @details The cycle is OFF -> clip 1 -> ... -> clip N -> OFF, so a full turn always comes
			 * back to the rest pose. Bound to the space bar, and exposed to the console under the same
			 * name so the path can be exercised remotely — keyboard events injected through
			 * Input::Manager never reach a Core-level binding.
			 * @note Does nothing unless the model viewer scene is the active one.
			 * @return bool True when the cycle moved, false when there is nothing to cycle.
			 */
			bool cycleViewerAnimation () noexcept;

			/**
			 * @brief Forces the asset shown by the model viewer back to its rest pose.
			 * @details The deterministic counterpart of cycleViewerAnimation(): that one only
			 * advances by one step, so reaching the rest pose from an unknown position takes as many
			 * calls as the asset has clips, and a caller cannot know how many without tracking the
			 * state itself. This sets the cycle back to 0 in one call, whatever it was on.
			 * @note ⚠️ Deliberately draws NO on-screen notification, unlike cycleViewerAnimation().
			 * It exists so an automated capture can guarantee a known pose, and a toast burnt into
			 * the frame would defeat exactly that — the notification is what corrupted a
			 * conformance-bench capture on 2026-09-18 and cost a false regression diagnosis.
			 * @note Console-only on purpose: no key is bound to it, so a human never triggers a
			 * silent state change.
			 * @note An asset carrying no animation is already at rest, and counts as a success.
			 * @return bool True once the rest pose is guaranteed, false when the model viewer is not
			 * the active scene.
			 */
			bool resetViewerAnimation () noexcept;

			/**
			 * @brief Suspends engine execution to run an external system command.
			 * @details Pauses all engine processing, executes the specified command through
			 * the system shell, then resumes engine operation. Useful for launching external
			 * editors, file managers, or other tools.
			 * @warning This blocks the entire engine. Use sparingly and only for user-initiated actions.
			 * @param command The shell command to execute.
			 */
			void hangExecution (const std::string & command) noexcept;

			/**
			 * @brief Displays an on-screen notification message.
			 * @details The notification appears in the overlay and fades out after the
			 * specified duration. Useful for non-intrusive user feedback.
			 * @param message The message text to display.
			 * @param duration Display duration in milliseconds. Default is Notifier::DefaultDuration (3000ms).
			 * @see Notifier
			 */
			void
			notifyUser (const std::string & message, uint32_t duration = Notifier::DefaultDuration) noexcept
			{
				// TODO: On no duration expressed, use the length of the string to compute an optimal duration for the user to read.
				this->notifier().push(message, duration);
			}

			/**
			 * @brief Displays an on-screen notification message from a BlobTrait.
			 * @details Overload accepting a BlobTrait for building messages with stream syntax.
			 * @code
			 * notifyUser(Base::BlobTrait{} << "Score: " << score);
			 * @endcode
			 * @param message A BlobTrait containing the message text.
			 * @param duration Display duration in milliseconds. Default is Notifier::DefaultDuration (3000ms).
			 * @see Notifier
			 * @see Base::BlobTrait
			 */
			void
			notifyUser (const Base::BlobTrait & message, uint32_t duration = Notifier::DefaultDuration) noexcept
			{
				// TODO: On no duration expressed, use the length of the string to compute an optimal duration for the user to read.
				this->notifier().push(message.get(), duration);
			}

			/**
			 * @brief Returns whether the engine failed to start in its constructor (base level: primary services,
			 * console, …).
			 * @note The consumer's main() checks it FIRST and returns a failure code (EXIT_FAILURE) without calling
			 * run(): the core never ends the process itself (owner decision 2026-10-11). run() also refuses to start.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			startupFailed () const noexcept
			{
				return m_startupMode == StartupMode::Error;
			}

			/**
			 * @brief Prevents application from running.
			 * @note No reading this variable won't avoid the core to continue.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			willNotRun () const noexcept
			{
				return m_willNotRun;
			}

			/**
			 * @brief Checks if the application was launched with --help.
			 * @details When true, the application should display help text and exit
			 * without initializing the graphics subsystem.
			 * @return true if help was requested, false otherwise.
			 */
			[[nodiscard]]
			bool
			showHelp () const noexcept
			{
				return m_showHelp;
			}

			/**
			 * @brief Returns the application identification structure.
			 * @details Contains application name, version, organization, and domain
			 * as specified in the constructor.
			 * @return Const reference to the Identification structure.
			 * @see Identification
			 */
			[[nodiscard]]
			const Identification &
			identification () const noexcept
			{
				return m_identification;
			}

			/**
			 * @brief Returns the core help service.
			 * @details Provides access to command-line help text and argument documentation.
			 * @return Const reference to the Help service.
			 * @see Help
			 */
			[[nodiscard]]
			const Help::Lexicon &
			coreHelp () const noexcept
			{
				return m_coreHelp;
			}

			/** @name Service Accessors
			 * @brief Accessors for engine subsystem services.
			 * @details All services are initialized during Core construction and remain
			 * valid for the lifetime of the Core object. Services are categorized as:
			 * - **Primary**: Available immediately after construction
			 * - **Secondary**: Available after graphics context initialization
			 * @{
			 */

			/**
			 * @brief Returns the primary services container (const).
			 * @details PrimaryServices bundles system info, user info, arguments,
			 * tracer, filesystem, settings, and network manager.
			 * @return Const reference to PrimaryServices.
			 * @see PrimaryServices
			 */
			[[nodiscard]]
			const PrimaryServices &
			primaryServices () const noexcept
			{
				return m_primaryServices;
			}

			/**
			 * @brief Returns the primary service container.
			 * @return Reference to PrimaryServices.
			 * @see PrimaryServices
			 */
			[[nodiscard]]
			PrimaryServices &
			primaryServices () noexcept
			{
				return m_primaryServices;
			}

			/**
			 * @brief Returns the console controller service.
			 * @details Manages console commands and variables. Allows registering
			 * custom commands and variables accessible from the in-game console.
			 * @return Reference to Console::Controller.
			 * @see Console::Controller
			 * @see Console::ControllableTrait
			 */
			[[nodiscard]]
			Console::Controller &
			consoleController () noexcept
			{
				return m_consoleController;
			}

			/**
			 * @brief Returns the console controller service (const).
			 * @return Const reference to Console::Controller.
			 * @see Console::Controller
			 */
			[[nodiscard]]
			const Console::Controller &
			consoleController () const noexcept
			{
				return m_consoleController;
			}

			/**
			 * @brief Returns the resource manager service.
			 * @details Handles loading, caching, and lifecycle of all engine resources
			 * (textures, meshes, sounds, etc.). Implements fail-safe resource loading.
			 * @return Reference to Resources::Manager.
			 * @see Resources::Manager
			 */
			[[nodiscard]]
			Resources::Manager &
			resourceManager () noexcept
			{
				return m_resourceManager;
			}

			/**
			 * @brief Returns the resource manager service (const).
			 * @return Const reference to Resources::Manager.
			 * @see Resources::Manager
			 */
			[[nodiscard]]
			const Resources::Manager &
			resourceManager () const noexcept
			{
				return m_resourceManager;
			}

			/**
			 * @brief Returns the user service.
			 * @details Manages user preferences, settings persistence, and
			 * user-specific configuration.
			 * @return Reference to User.
			 * @see User
			 */
			[[nodiscard]]
			User &
			user () noexcept
			{
				return m_user;
			}

			/**
			 * @brief Returns the user service (const).
			 * @return Const reference to User.
			 * @see User
			 */
			[[nodiscard]]
			const User &
			user () const noexcept
			{
				return m_user;
			}

			/**
			 * @brief Returns the platform manager service.
			 * @details Provides platform-specific operations and abstractions
			 * for OS-level functionality.
			 * @return Reference to PlatformManager.
			 * @see PlatformManager
			 */
			[[nodiscard]]
			PlatformManager &
			platformManager () noexcept
			{
				return m_platformManager;
			}

			/**
			 * @brief Returns the platform manager service (const).
			 * @return Const reference to PlatformManager.
			 * @see PlatformManager
			 */
			[[nodiscard]]
			const PlatformManager &
			platformManager () const noexcept
			{
				return m_platformManager;
			}

			/**
			 * @brief Returns the Vulkan instance service.
			 * @details Provides access to the Vulkan API abstraction layer,
			 * including physical device selection and instance management.
			 * @return Reference to Vulkan::Instance.
			 * @see Vulkan::Instance
			 */
			[[nodiscard]]
			Vulkan::Instance &
			vulkanInstance () noexcept
			{
				return m_vulkanInstance;
			}

			/**
			 * @brief Returns the Vulkan instance service (const).
			 * @return Const reference to Vulkan::Instance.
			 * @see Vulkan::Instance
			 */
			[[nodiscard]]
			const Vulkan::Instance &
			vulkanInstance () const noexcept
			{
				return m_vulkanInstance;
			}

			/**
			 * @brief Returns the window service.
			 * @details Manages the application window, including creation,
			 * resizing, fullscreen toggle, and input event routing.
			 * @return Reference to Window.
			 * @see Window
			 */
			[[nodiscard]]
			Window &
			window () noexcept
			{
				return m_window;
			}

			/**
			 * @brief Returns the window service (const).
			 * @return Const reference to Window.
			 * @see Window
			 */
			[[nodiscard]]
			const Window &
			window () const noexcept
			{
				return m_window;
			}

			/**
			 * @brief Returns the input manager service.
			 * @details Handles keyboard, mouse, and gamepad input. Provides
			 * input state queries and event listener registration.
			 * @return Reference to Input::Manager.
			 * @see Input::Manager
			 */
			[[nodiscard]]
			Input::Manager &
			inputManager () noexcept
			{
				return m_inputManager;
			}

			/**
			 * @brief Returns the input manager service (const).
			 * @return Const reference to Input::Manager.
			 * @see Input::Manager
			 */
			[[nodiscard]]
			const Input::Manager &
			inputManager () const noexcept
			{
				return m_inputManager;
			}

			/**
			 * @brief Returns the graphics renderer service.
			 * @details Main rendering pipeline built on Vulkan. Handles frame
			 * submission, render passes, and GPU resource management.
			 * @return Reference to Graphics::Renderer.
			 * @see Graphics::Renderer
			 */
			[[nodiscard]]
			Graphics::Renderer &
			graphicsRenderer () noexcept
			{
				return m_graphicsRenderer;
			}

			/**
			 * @brief Returns the graphics renderer service (const).
			 * @return Const reference to Graphics::Renderer.
			 * @see Graphics::Renderer
			 */
			[[nodiscard]]
			const Graphics::Renderer &
			graphicsRenderer () const noexcept
			{
				return m_graphicsRenderer;
			}

			/**
			 * @brief Returns the physics manager service.
			 * @details Handles physics simulation, collision detection, and rigid body
			 * dynamics. Uses a 4-entity type system (Boundaries, Ground, StaticEntity, Nodes).
			 * @return Reference to Physics::Manager.
			 * @see Physics::Manager
			 */
			[[nodiscard]]
			Physics::Manager &
			physicsManager () noexcept
			{
				return m_physicsManager;
			}

			/**
			 * @brief Returns the physics manager service (const).
			 * @return Const reference to Physics::Manager.
			 * @see Physics::Manager
			 */
			[[nodiscard]]
			const Physics::Manager &
			physicsManager () const noexcept
			{
				return m_physicsManager;
			}

			/**
			 * @brief Returns the audio manager service.
			 * @details OpenAL-based 3D spatial audio system. Manages sound sources,
			 * listeners, and audio resource playback.
			 * @return Reference to Audio::Manager.
			 * @see Audio::Manager
			 */
			[[nodiscard]]
			Audio::Manager &
			audioManager () noexcept
			{
				return m_audioManager;
			}

			/**
			 * @brief Returns the audio manager service (const).
			 * @return Const reference to Audio::Manager.
			 * @see Audio::Manager
			 */
			[[nodiscard]]
			const Audio::Manager &
			audioManager () const noexcept
			{
				return m_audioManager;
			}

			/**
			 * @brief Returns the overlay manager service.
			 * @details ImGui-based 2D overlay system for UI, debug panels,
			 * and heads-up display elements.
			 * @return Reference to Overlay::Manager.
			 * @see Overlay::Manager
			 */
			[[nodiscard]]
			Overlay::Manager &
			overlayManager () noexcept
			{
				return m_overlayManager;
			}

			/**
			 * @brief Returns the overlay manager service (const).
			 * @return Const reference to Overlay::Manager.
			 * @see Overlay::Manager
			 */
			[[nodiscard]]
			const Overlay::Manager &
			overlayManager () const noexcept
			{
				return m_overlayManager;
			}

			/**
			 * @brief Returns the notifier service.
			 * @details Manages temporary on-screen notification messages.
			 * @return Reference to Notifier.
			 * @see Notifier
			 * @see notifyUser()
			 */
			[[nodiscard]]
			Notifier &
			notifier () noexcept
			{
				return m_notifier;
			}

			/**
			 * @brief Returns the notifier service (const).
			 * @return Const reference to Notifier.
			 * @see Notifier
			 */
			[[nodiscard]]
			const Notifier &
			notifier () const noexcept
			{
				return m_notifier;
			}

			/**
			 * @brief Returns the system notification service.
			 * @details Provides cross-platform OS-level notifications (system tray notifications).
			 * @return Reference to SystemNotification.
			 * @see SystemNotification
			 */
			[[nodiscard]]
			SystemNotification &
			systemNotification () noexcept
			{
				return m_systemNotification;
			}

			/**
			 * @brief Returns the system notification service (const).
			 * @return Const reference to SystemNotification.
			 * @see SystemNotification
			 */
			[[nodiscard]]
			const SystemNotification &
			systemNotification () const noexcept
			{
				return m_systemNotification;
			}

			/**
			 * @brief Returns the scene manager service.
			 * @details Manages the hierarchical scene graph, entity creation,
			 * and scene lifecycle (loading, activation, transitions).
			 * @return Reference to Scenes::Manager.
			 * @see Scenes::Manager
			 */
			[[nodiscard]]
			Scenes::Manager &
			sceneManager () noexcept
			{
				return m_sceneManager;
			}

			/**
			 * @brief Returns the scene manager service (const).
			 * @return Const reference to Scenes::Manager.
			 * @see Scenes::Manager
			 */
			[[nodiscard]]
			const Scenes::Manager &
			sceneManager () const noexcept
			{
				return m_sceneManager;
			}

			/**
			 * @brief Returns the total engine execution time in microseconds.
			 * @details Accumulated time since run() was called. Useful for timing,
			 * animations, and performance monitoring.
			 * @return Engine lifetime in microseconds.
			 */
			[[nodiscard]]
			uint64_t
			lifetime () const noexcept
			{
				return m_lifetime;
			}

			/**
			 * @brief Returns the current main loop cycle count.
			 * @details Incremented each frame. Useful for frame-based timing
			 * and periodic operations.
			 * @return Number of completed engine cycles.
			 */
			[[nodiscard]]
			size_t
			cycle () const noexcept
			{
				return m_cycle;
			}

			/**
			 * @brief Returns the engine main event-loop frequency ceiling, in Hz.
			 * @details Idle tick ceiling of the main loop: it is the inverse of the timeout passed to
			 * waitSystemEvents(), so the loop returns earlier when OS events arrive (the effective rate
			 * can be higher under input) but never idles slower than this. Governs the cadence of
			 * onCoreMainLoopCycle() -- and thus, for windowless consumers driving SendExternalBeginFrame
			 * there, the begin-frame cadence. Distinct from WorldPhysicsUpdateFrequency, which paces the
			 * fixed-timestep logics loop.
			 * @return Frequency in Hz.
			 */
			[[nodiscard]]
			uint32_t
			mainLoopFrequencyHz () const noexcept
			{
				return m_mainLoopFrequency;
			}

			/**
			 * @brief Returns the current rendering thread pacing mode.
			 * @return RenderingMode
			 * @see setRenderingMode()
			 */
			[[nodiscard]]
			RenderingMode
			renderingMode () const noexcept
			{
				return m_renderingMode;
			}

			/**
			 * @brief Requests the rendering thread to produce new frames [Thread-safe].
			 * @details In RenderingMode::OnDemand this wakes the (possibly sleeping) rendering
			 * thread and schedules enough frames to refresh every swap-chain image, so a
			 * multi-buffered swap-chain never presents a stale buffer. In RenderingMode::Continuous
			 * it is a cheap no-op (the thread already renders every iteration). During a pause, in both
			 * modes, the state of the active scene is also published again, and drawn until the picture
			 * has settled (PausedPictureSettlingTime). Call it whenever something affecting the rendered
			 * image changed outside the engine's own triggers (overlay repaint, window event, key, console
			 * command, scene enable/disable are already wired internally).
			 * @see setRenderingMode()
			 */
			void requestRedraw () noexcept;

			/** @} */ // End of Service Accessors group

		protected:

			/**
			 * @brief Constructs the engine core.
			 * @details Initializes all primary services and prepares the engine for execution.
			 * The constructor is protected because Core is designed to be subclassed.
			 *
			 * Example:
			 * @code
			 * class MyGame : public EmEn::Core
			 * {
			 * public:
			 *	 MyGame(int argc, char** argv)
			 *		 : Core(argc, argv, "MyGame", {1, 0, 0}, "MyCompany", "mycompany.com")
			 *	 {}
			 * };
			 * @endcode
			 *
			 * @param argc The argument count from main().
			 * @param argv The argument values from main().
			 * @param applicationName Name displayed in window title and logs. Default "UnknownApplication".
			 * @param applicationVersion Semantic version for the application. Default 0.0.0.
			 * @param applicationOrganization Organization name for settings paths. Default "UnknownOrganization".
			 * @param applicationDomain Domain for network identification. Default "localhost".
			 * @param resetSettingsOnNewVersion When true, the settings file is backed up and reset if it
			 * predates the current build (either version stamp missing, or the stored engine/application
			 * version older than the current one — see resetSettingsIfOutdated()). Done early, so the
			 * application starts on a clean settings base without needing a restart. Default false
			 * (per-project opt-in). This is the per-release switch: flip it when a release deserves a
			 * clean settings.json, without touching the restoration list.
			 * @param settingsKeyRestoration The entries carried over from the backup into the fresh store
			 * on any reset (the version guard above and @c --reset-settings alike). Default: the engine base
			 * (SettingsKeyRestoration::EngineKeys); an application adds its own keys on top, typically from
			 * a constexpr array declared above its constructor. Independent of the switch.
			 * @param MCPConfiguration How the application shapes its MCP server: the name clients register it
			 * under, its instructions for the model (sent after the engine's), its default parameters and the part
			 * of the engine it exposes. Given HERE because the MCP server starts inside this constructor. Default:
			 * the engine's (everything exposed); the announced identity (`serverInfo`) is always
			 * @p applicationName and @p applicationVersion. @see Console::MCP::Configuration
			 * @see Identification, SettingsKeyRestoration
			 */
			Core (int argc, char * * argv, const char * applicationName = "UnknownApplication", const Base::Version & applicationVersion = {0, 0, 0}, const char * applicationOrganization = "UnknownOrganization", const char * applicationDomain = "localhost", bool resetSettingsOnNewVersion = false, SettingsKeyRestoration settingsKeyRestoration = {}, Console::MCP::Configuration MCPConfiguration = {}) noexcept;

#if IS_WINDOWS
			/**
			 * @brief Constructs the engine core (Windows wide-character variant).
			 * @details Windows-specific overload accepting wide-character arguments
			 * for proper Unicode path handling.
			 * @param argc The argument count from wmain().
			 * @param wargv The wide-character argument values from wmain().
			 * @param applicationName Name displayed in window title and logs. Default "UnknownApplication".
			 * @param applicationVersion Semantic version for the application. Default 0.0.0.
			 * @param applicationOrganization Organization name for settings paths. Default "UnknownOrganization".
			 * @param applicationDomain Domain for network identification. Default "unknown.org".
			 * @param resetSettingsOnNewVersion When true, the settings file is backed up and reset if it
			 * predates the current build. Default false (per-project opt-in). See the narrow-character overload.
			 * @param settingsKeyRestoration The entries carried over on any reset. Default: the engine base.
			 * See the narrow-character overload.
			 * @param MCPConfiguration How the application shapes its MCP server. Default: the engine's.
			 * See the narrow-character overload.
			 */
			Core (int argc, wchar_t * * wargv, const char * applicationName = "UnknownApplication", const Base::Version & applicationVersion = {0, 0, 0}, const char * applicationOrganization = "UnknownOrganization", const char * applicationDomain = "unknown.org", bool resetSettingsOnNewVersion = false, SettingsKeyRestoration settingsKeyRestoration = {}, Console::MCP::Configuration MCPConfiguration = {}) noexcept;
#endif

			/**
			 * @brief Returns the settings entries carried over across a settings reset.
			 * @details Fixed at construction; the engine base plus what the application declared.
			 * @return const SettingsKeyRestoration &
			 */
			[[nodiscard]]
			const SettingsKeyRestoration &
			settingsKeyRestoration () const noexcept
			{
				return m_settingsKeyRestoration;
			}

			/**
			 * @brief Disables default keyboard handling by the Core.
			 * @details When enabled, the Core will not process unhandled keyboard events
			 * (like Escape, which stops the application) nor the Pause key, which it otherwise takes
			 * before the application. Use this when your application handles all keyboard input directly.
			 * @warning Only enable this if your application provides complete keyboard handling.
			 */
			void
			preventDefaultKeyBehaviors () noexcept
			{
				m_preventDefaultKeyBehaviors = true;
			}

			/**
			 * @brief Disables the notifier creation by the Core.
			 */
			void
			disableNotifier () noexcept
			{
				m_disableNotifier = true;
			}

			/**
			 * @brief Set the main loop frequency in hertz. The default is 100Hz
			 * @param frequency The value hertz (Hz).
			 */
			void
			setMainLoopFrequency (uint32_t frequency) noexcept
			{
				/* NOTE: 0 gave an infinite timeout, which glfwWaitEventsTimeout() rejects: the loop busy-spun. */
				if ( frequency == 0 )
				{
					return;
				}

				m_mainLoopFrequency = frequency;
				m_mainLoopEventTimeoutSeconds = 1.0 / static_cast< double >(frequency);
			}

			/**
			 * @brief Sets the rendering thread pacing mode. The default is RenderingMode::Continuous.
			 * @details In RenderingMode::OnDemand the rendering thread sleeps until a redraw is
			 * requested (see requestRedraw()), leaving the GPU idle when nothing changes on screen.
			 * An active 3D scene forces continuous rendering regardless, except during a pause. Set this
			 * before the engine main loop starts, typically in the sub-application constructor.
			 * @param mode The rendering mode.
			 * @see requestRedraw()
			 */
			void
			setRenderingMode (RenderingMode mode) noexcept
			{
				m_renderingMode = mode;
			}

			/**
			 * @brief Captures a screenshot and saves it to the user's images folder.
			 * @details The image is saved in PNG format with a timestamped filename.
			 * The exact path depends on the operating system.
			 * @return true if the screenshot was saved successfully, false otherwise.
			 */
			bool screenshot () noexcept;

			/**
			 * @brief Starts both audio and video recording with synchronized output paths.
			 * @return true if video recording started successfully, false otherwise.
			 */
			[[nodiscard]]
			bool startAudioVideoRecording () noexcept;

			/**
			 * @brief Stops both audio and video recording if active.
			 */
			void stopAudioVideoRecording () noexcept;

			/**
			 * @brief Returns whether a part of the rush is still recording (video, audio or voice-over).
			 * @note The video stops by itself when its file can no longer be written: the rush is then still running
			 * while its audio is, and the toggle stops it rather than starting a new one.
			 * @return bool
			 */
			[[nodiscard]]
			bool rushRecording () noexcept;

			/**
			 * @brief Dumps all framebuffers to files for debugging.
			 * @details Saves each render target's content to separate image files.
			 * Useful for debugging rendering pipeline issues.
			 * @return true if all framebuffers were dumped successfully.
			 */
			[[nodiscard]]
			bool dumpFramebuffer () const noexcept;

			/** @name Cursor Management
			 * @brief Methods for changing the mouse cursor appearance.
			 * @{
			 */

			/**
			 * @brief Sets the cursor to a standard system cursor type.
			 * @param cursorType The standard cursor type (arrow, hand, resize, etc.).
			 * @see CursorType
			 */
			void
			setCursor (CursorType cursorType) noexcept
			{
				m_cursorAtlas.setCursor(m_window, cursorType);
			}

			/**
			 * @brief Sets a custom cursor from a pixmap.
			 * @param label Unique identifier for caching this cursor.
			 * @param pixmap The cursor image data.
			 * @param hotSpot Click point offset from top-left corner. Default {0, 0}.
			 * @see Base::PixelFactory::Pixmap
			 */
			void
			setCursor (const std::string & label, const Base::PixelFactory::Pixmap< uint8_t > & pixmap, const std::array< int, 2 > & hotSpot = {0, 0}) noexcept
			{
				m_cursorAtlas.setCursor(m_window, label, pixmap, hotSpot);
			}

			/**
			 * @brief Sets a custom cursor from raw RGBA data.
			 * @warning Low-level interface for GLFW compatibility. Prefer other overloads.
			 * @param label Unique identifier for caching this cursor.
			 * @param size Cursor dimensions as {width, height}.
			 * @param data Raw RGBA pixel data (width * height * 4 bytes).
			 * @param hotSpot Click point offset from top-left corner. Default {0, 0}.
			 */
			void
			setCursor (const std::string & label, const std::array< int, 2 > & size, unsigned char * data, const std::array< int, 2 > & hotSpot = {0, 0}) noexcept
			{
				m_cursorAtlas.setCursor(m_window, label, size, data, hotSpot);
			}

			/**
			 * @brief Sets a custom cursor from an image resource.
			 * @details Recommended method for custom cursors as it integrates
			 * with the resource management system.
			 * @param imageResource The image resource to use as cursor.
			 * @param hotSpot Click point offset from top-left corner. Default {0, 0}.
			 * @see Graphics::ImageResource
			 */
			void
			setCursor (const std::shared_ptr< Graphics::ImageResource > & imageResource, const std::array< int, 2 > & hotSpot = {0, 0}) noexcept
			{
				m_cursorAtlas.setCursor(m_window, imageResource, hotSpot);
			}

			/**
			 * @brief Resets the cursor to the default arrow.
			 */
			void
			resetCursor () noexcept
			{
				m_cursorAtlas.resetCursor(m_window);
			}

			/** @} */ // End of Cursor Management group

			/**
			 * @brief Registers a user-defined service with the engine.
			 * @details User services are initialized after secondary services and
			 * terminated before them. Use this to integrate custom subsystems
			 * into the engine lifecycle.
			 * @param userService Pointer to a service implementing ServiceInterface.
			 * @return true if the service was registered successfully.
			 * @see ServiceInterface
			 */
			[[nodiscard]]
			bool enableUserService (ServiceInterface * userService) noexcept;

			/**
			 * @brief Declares the user application ready to quit.
			 */
			void
			setAppReadyToQuit () noexcept
			{
				m_userApplicationReadyToQuit = true;
			}

			/**
			 * @brief Declares the user application ready to quit.
			 * @param userExitCode The user application exit code.
			 */
			void
			setAppReadyToQuit (int userExitCode) noexcept
			{
				m_userExitCode = userExitCode;
				m_userApplicationReadyToQuit = true;
			}

			/**
			 * @brief Returns the exit code the run will end with (setAppReadyToQuit(), stop(); ForceQuitExitCode once the
			 * user chose "Force Quit").
			 * @return int
			 */
			[[nodiscard]]
			int
			userExitCode () const noexcept
			{
				return m_userExitCode;
			}

			/**
			 * @brief Tells whether the running stop was requested by the system (requestSystemStop(): the end of the
			 * session, a termination signal) — the application may record that the system, not the user, ends the run.
			 * @note Main thread (onBeforeCoreStop() included).
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isSystemStopRequested () const noexcept
			{
				return m_systemStopDeadline.has_value();
			}

			/**
			 * @brief Returns if the user application is safe to quit.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isAppSafeToQuit () const noexcept
			{
				return m_userApplicationReadyToQuit;
			}

		private:

			/** @name Interface Implementations
			 * @brief Implementations of inherited interface methods.
			 * @{
			 */

			/** @copydoc EmEn::Input::KeyboardListenerInterface::onKeyPress() */
			bool onKeyPress (int32_t key, int32_t scancode, int32_t modifiers, bool repeat) noexcept final;

			/** @copydoc EmEn::Input::KeyboardListenerInterface::onKeyRelease() */
			bool onKeyRelease (int32_t key, int32_t scancode, int32_t modifiers) noexcept final;

			/** @copydoc EmEn::Input::KeyboardListenerInterface::onCharacterType() */
			bool onCharacterType (uint32_t unicode) noexcept final;

			/** @copydoc EmEn::Base::ObserverTrait::onNotification() */
			[[nodiscard]]
			bool onNotification (const ObservableTrait * observable, int notificationCode, const Base::Any & data) noexcept final;

			/** @copydoc EmEn::Console::ControllableTrait::onRegisterToConsole. */
			void onRegisterToConsole () noexcept override;

			/** @} */ // End of Interface Implementations group

			/** @name Internal Engine Methods
			 * @brief Core engine lifecycle and processing methods.
			 * @{
			 */

			/**
			 * @brief Initializes basic engine functionality (no graphics).
			 * @details Sets up primary services, parses arguments, and prepares
			 * for either tools mode or full engine initialization.
			 * @return true if initialization succeeded.
			 */
			[[nodiscard]]
			bool initializeBaseLevel () noexcept;

			/**
			 * @brief Initializes all secondary services requiring graphics context.
			 * @details After this method, Graphics::Renderer, Audio::Manager,
			 * Input::Manager, and all other secondary services are available.
			 * @return true if initialization succeeded; false aborts engine startup.
			 */
			bool initializeCoreLevel () noexcept;

			/** @brief The secondary service whose initialization failed (initializeCoreLevel()), for the refusal diagnosis. */
			enum class CoreLevelFailure : uint8_t
			{
				None,
				Platform,
				VulkanInstance,
				Window,
				Input,
				GraphicsRenderer
			};

			/**
			 * @brief Classifies a startup refused by the Vulkan instance or the graphics renderer
			 * (m_coreLevelFailure), from what the Vulkan instance recorded: its creation result, the devices found, the
			 * devices refused and why.
			 * @return std::optional< StartupRefusal > None when the failure is not a graphics hardware / driver one.
			 */
			[[nodiscard]]
			std::optional< StartupRefusal > diagnoseStartupRefusal () const noexcept;

			/**
			 * @brief Tells the user why the startup was refused: the application's hook first, else a native dialog.
			 * @param refusal The classified refusal.
			 */
			void tellStartupRefusal (const StartupRefusal & refusal) noexcept;

			/**
			 * @brief Initializes the rendering surface and swap-chain.
			 * @return true if screen initialization succeeded.
			 */
			bool initializeCoreScreen () noexcept;

			/**
			 * @brief Logic thread entry point.
			 * @details Runs physics simulation, scene updates, and calls onCoreProcessLogics().
			 * Executes on a dedicated thread separate from rendering.
			 * @param stopToken The loops' stop token (m_loopsStop): stop() requests it.
			 */
			void logicsTask (const std::stop_token & stopToken) noexcept;

			/**
			 * @brief Rendering thread entry point.
			 * @details Handles frame preparation, command buffer recording,
			 * and GPU submission. Executes on a dedicated thread.
			 * @param stopToken The loops' stop token (m_loopsStop): stop() requests it, which also wakes the on-demand wait.
			 */
			void renderingTask (const std::stop_token & stopToken) noexcept;

			/**
			 * @brief Recreates the render surface after resize or mode change.
			 * @details Handles swap-chain recreation and notifies observers via
			 * ApplicationSurfaceRefreshed notification.
			 */
			void onWindowChanged () noexcept;

			/**
			 * @brief Budgets the frames that refresh every swap-chain image and wakes the rendering thread [Thread-safe].
			 * @details What requestRedraw() does, minus the settling of a paused scene: for a change of the overlay or of the
			 * window alone. A no-op while the rendering thread draws at every iteration (a running engine in continuous mode).
			 */
			void scheduleFrames () noexcept;

			/**
			 * @brief Returns whether what a paused engine shows changed less than PausedPictureSettlingTime ago, or an ImGUI
			 * screen is on display [Thread-safe].
			 * @details Meanwhile the logic thread publishes the active scene's state again and the rendering thread draws it.
			 * @return bool Without meaning when the engine is not paused.
			 */
			[[nodiscard]]
			bool isPausedPictureSettling () const noexcept;

			/**
			 * @brief Computes the frame period of the rendering loop while no scene is active, in Continuous mode.
			 * @details Without a scene the loop draws the overlay only, and nothing paces it: a mailbox present never
			 * blocks (Windows: ~4800 FPS on the bare menu; docs/caution-points.md § "without a scene, the Continuous
			 * loop rendered uncapped"). Owner decision 2026-10-13: capped at Core/Video/FrameRateLimit when set — by the
			 * renderer's software limiter alone, the period is then 0 —, else at the refresh rate of the monitor holding
			 * the window's centre (the primary one otherwise, 60 Hz without any). The rendering loop applies it only while
			 * the present does not block (MAILBOX, IMMEDIATE): a FIFO present already paces at the display rate (owner
			 * decision 2026-10-14, Renderer::isPresentBlocking()).
			 * @note Main thread (the monitor list is GLFW's); called before the loops start and on every window change.
			 */
			void updateNoScenePacing () noexcept;

			/** @brief Where a stop request comes from (requestStop()). */
			enum class StopOrigin : uint8_t
			{
				User,	///< The window's close button, the application's own code, a quit of the system menu.
				Console ///< The console's `exit` command: the remote console or an MCP client.
			};

			/**
			 * @brief Asks the application to stop (onBeforeCoreStop()) and stops once it agrees.
			 * @details A refused request is counted. For a User request, the force-quit dialog opens past MaxStopVetoCount
			 * refusals and ForceQuitMinimumDelay. A Console request never opens it (owner decision 2026-12-10): the dialog
			 * is modal on the main thread, which also serves the console and the MCP server.
			 * @note Main thread.
			 * @param userExitCode The user exit code.
			 * @param origin Where the request comes from.
			 */
			void requestStop (int userExitCode, StopOrigin origin) noexcept;

			/**
			 * @brief The console's force-quit (`exit` with force=true), in place of the dialog a console request never opens.
			 * @details Accepted only once the application has refused a stop for ForceQuitMinimumDelay (owner decision
			 * 2026-12-10: the application always gets its time to save). Ends like "Force Quit" in the dialog: the exit code
			 * becomes ForceQuitExitCode. A refusal the application withdrew (cancelStopRequest(): its user chose to keep it
			 * open) leaves nothing to force.
			 * @note Main thread.
			 * @return std::optional< std::chrono::seconds > No value when no refused stop is pending; the time left before
			 * a quit can be forced; or 0 s when the quit was forced.
			 */
			[[nodiscard]]
			std::optional< std::chrono::seconds > forceStopFromConsole () noexcept;

			/**
			 * @brief The tail of a stop, once the application accepted it (or may no longer refuse it): notifies the
			 * stop, lowers the loop flags and wakes the rendering thread.
			 * @note Main thread. Called by stop(), requestSystemStop() past its deadline, stopOnDeviceLoss().
			 */
			void proceedStop () noexcept;

			/**
			 * @brief Stops the engine once, at once, after the graphics device was lost (VK_ERROR_DEVICE_LOST).
			 * @details The application is told (onBeforeCoreStop(): it may save its data) but cannot refuse: nothing can
			 * be drawn any more. Exit code DeviceLostExitCode. No force-quit dialog, no 60 s wait, no abort.
			 * @note Main thread. One-shot.
			 */
			void stopOnDeviceLoss () noexcept;

			/**
			 * @brief Stops the engine because the connection to the display server died (Window::OSLostDisplayConnection).
			 * @details As stopOnDeviceLoss(): the application is told (onBeforeCoreStop(), it may save its data) and cannot
			 * refuse; exit code DisplayLostExitCode. No force-quit dialog. One-shot (shared with stopOnDeviceLoss()).
			 * @note Main thread.
			 */
			void stopOnDisplayLoss () noexcept;

			/**
			 * @brief Stops the engine once, at once, after the renderer gave up its swap-chain for lack of video memory
			 * (Graphics::Renderer::isSwapChainGivenUpForVideoMemory()).
			 * @details The application is called first (tellGraphicsFailure(): it saves its data, then tells the user),
			 * then onBeforeCoreStop() (it cannot refuse). Exit code OutOfVideoMemoryExitCode. No force-quit dialog.
			 * One-shot (shared with stopOnDeviceLoss()).
			 * @note Main thread.
			 */
			void stopOnVideoMemoryExhaustion () noexcept;

			/**
			 * @brief Test builds only (EMERAUDE_FAULT_INJECTION): once FaultInjection::runtimeFailureDelay() after the
			 * main loop started, provokes the runtime failure the arguments ask for — degrades the swap-chain (its
			 * recreations then fail for lack of video memory), or stops as on a lost device or display. One-shot.
			 * @note Main thread, once per main-loop cycle.
			 */
			void injectRuntimeFailure () noexcept;

			/**
			 * @brief Describes the failure that stops the engine: the GPU, and for OutOfVideoMemory its largest
			 * device-local heap and this process's usage and budget on it (never queried on a lost device).
			 * @param cause The cause.
			 * @return GraphicsFailure
			 */
			[[nodiscard]]
			GraphicsFailure diagnoseGraphicsFailure (GraphicsFailure::Cause cause) const noexcept;

			/**
			 * @brief Gives the application its last chance before a runtime stop (onGraphicsFailure(): it saves its data,
			 * and tells the user itself when it wants); for OutOfVideoMemory only, the engine's native dialog when the
			 * application told nothing.
			 * @param failure The classified failure.
			 */
			void tellGraphicsFailure (const GraphicsFailure & failure) noexcept;

			/**
			 * @brief Main-loop check of a system stop: past its deadline, the stop proceeds whatever the application said.
			 * @note Main thread.
			 */
			void checkSystemStopDeadline () noexcept;

			/**
			 * @brief Records a shader compilation failure for onCoreShaderCompilationFailed() and wakes the main loop
			 * [Thread-safe].
			 * @note Called on the thread that compiled the shader (Saphir::ShaderManager's notification).
			 * @param shaderIdentifier The failed shader.
			 * @param sourceCode Its annotated source code.
			 */
			void recordShaderCompilationFailure (const std::string & shaderIdentifier, const std::string & sourceCode) noexcept;

			/**
			 * @brief Calls onCoreShaderCompilationFailed() for every failure recorded since the last main-loop cycle.
			 * @note Main thread (executeMainLoopCycle()). The hook runs outside the record's lock.
			 */
			void dispatchShaderCompilationFailures () noexcept;

			/**
			 * @brief Executes the body of one main-loop cycle.
			 * @details Polls the console controller, hands the recorded shader compilation failures to the
			 * application, consumes a pending scheduleMainLoopCycle() request when due,
			 * then calls the onCoreMainLoopCycle() application hook. Paused or not, at the same cadence.
			 * @see scheduleMainLoopCycle()
			 * @see onCoreMainLoopCycle()
			 */
			void executeMainLoopCycle () noexcept;

			/**
			 * @brief Makes the timers of the active scene follow the pause: stopped while the engine is paused, restarted after.
			 * @details Called at every main-loop cycle: a scene that becomes active during the pause is stopped too. The one it
			 * replaces keeps its timers stopped, for whoever enables it again to restart.
			 * @note Main thread.
			 * @see pause()
			 */
			void updateSceneTimersPause () noexcept;

			/**
			 * @brief Computes the wait timeout for the next main-loop iteration, in seconds.
			 * @details The regular timeout (mainLoopFrequencyHz()), shortened by the deadline of a pending
			 * scheduleMainLoopCycle() request.
			 * @return double
			 * @see scheduleMainLoopCycle()
			 */
			[[nodiscard]]
			double mainLoopWaitTimeout () const noexcept;

			/**
			 * @brief Refreshes the pointer-coordinate scaling according to the current surface content scale.
			 * @details Some windowing systems report the cursor position in logical/DIP coordinates instead
			 * of physical pixels (macOS screen points; Linux/Wayland logical surface coordinates). On those,
			 * the cursor must be scaled to physical pixels so it stays consistent with the framebuffer
			 * dimensions used by the overlay hit-testing. On Linux/X11 and Windows the cursor is already in
			 * physical pixels, so scaling is disabled. This is called at initialization and again whenever the
			 * surface content scale changes (Window::OSRequestsToRescaleContentBy), e.g. when the window moves
			 * to a monitor with a different scale or a fractional-scale change occurs.
			 */
			void updatePointerScaling () noexcept;

			/**
			 * @brief Performs engine shutdown sequence.
			 * @details Terminates all services in reverse initialization order.
			 * @return int Exit code (0 for success).
			 */
			int terminate () noexcept;

			/**
			 * @brief Executes command-line tools without full engine initialization.
			 * @details Handles tools like vulkanInfo and geometry conversion.
			 * @return int Exit code (0 for success).
			 * @see StartupMode::ToolsMode
			 */
			int executeToolsMode () noexcept;

			/**
			 * @brief Wipes local data directories (cache and user data) and exits.
			 * @details Removes cache and user data directories while preserving the config directory.
			 * @param dryRun Safe-guard
			 * @see StartupMode::WipeLocalData
			 */
			void executeWipeLocalData (bool dryRun) noexcept;

			/**
			 * @brief Backs up the settings file and exits.
			 * @details Renames settings.json to settings.json.[timestamp]-bck. When the restoration list
			 * (@ref settingsKeyRestoration()) finds entries in that backup, a minimal settings.json holding
			 * only those entries and the current version stamps is written before exiting, so they survive
			 * the manual reset exactly as they survive the version guard.
			 */
			void executeResetSettings () noexcept;

			/**
			 * @brief Backs up and resets the settings file when it predates the current build.
			 * @details Enabled per-project via the @c resetSettingsOnNewVersion constructor flag. Runs early
			 * in @ref initializeBaseLevel() (right after the settings are loaded), so the application keeps
			 * running on a clean settings base without a restart. Resets — checked in this order, any hit
			 * wins — when:
			 *  -# either version stamp is missing/unparsable (@c Settings::EngineVersionKey /
			 *     @c Settings::ApplicationVersionKey — a file written before these keys existed);
			 *  -# the engine version increased (stored @c WrittenByEngineVersion < @c Identification::EngineVersion);
			 *  -# the application version increased (stored @c WrittenByApplicationVersion < the
			 *     @c applicationVersion passed to the @c Core constructor).
			 * On a hit the file is renamed to settings.json.[timestamp]-bck (like @ref executeResetSettings()),
			 * the in-memory store is cleared, then the entries declared in @ref settingsKeyRestoration() are
			 * read back from that backup into the fresh store. An exact match or a downgrade keeps the
			 * settings. Does nothing if no settings file exists (fresh install). On a backup failure it
			 * leaves the settings untouched (no data loss, no reset). The fresh file (kept entries and version
			 * stamps) is written at once after the backup, so the path never stays empty. A run that does not
			 * save its settings (--disable-settings-autosave) resets in memory only: the file is not touched.
			 */
			void resetSettingsIfOutdated () noexcept;

			/**
			 * @brief Formats a restoration report as banner lines, one entry per line.
			 * @param report The outcome of SettingsKeyRestoration::restore().
			 * @return std::string Empty when nothing was declared.
			 */
			[[nodiscard]]
			static std::string formatRestorationReport (const SettingsKeyRestoration::Report & report) noexcept;

			/**
			 * @brief Processes and displays queued core messages.
			 * @details Shows error dialogs and shader compilation failures.
			 */
			void displayCoreMessages () noexcept;

			/**
			 * @brief Shift+F10: opens the remote console live, or closes it, after a native dialog.
			 * @note Closed: a text-input dialog pre-filled with the configured port asks for "port" or
			 * "address:port", then the listener starts on it — for this session only, the settings are
			 * not written. Open: a Yes/No dialog offers to stop it. Every outcome is shown in a message
			 * dialog and traced.
			 */
			void toggleRemoteConsoleFromKeyboard () noexcept;

			/**
			 * @brief Consumes an opened file when it is a resource store index.
			 * @details First stage of openFiles() : a JSON file whose root carries the
			 * Resources::Manager::StoresKey object completes the resource stores at
			 * runtime through Resources::Manager::update(). A JSON file above 64 MiB, or that
			 * cannot be read, is refused here, whatever it holds.
			 * @param filepath A reference to a filesystem path.
			 * @return std::optional< FileOpening > Nothing when the file is not a resource index: the next stages receive it.
			 * @see openFiles()
			 */
			[[nodiscard]]
			std::optional< FileOpening > openResourceIndex (const std::filesystem::path & filepath) noexcept;

			/**
			 * @brief Last stage of openFiles() : the Core default behavior for a file, chosen by its extension.
			 * @param filepath A reference to a filesystem path.
			 * @return FileOpening
			 * @see openFiles()
			 */
			[[nodiscard]]
			FileOpening openWithDefaultBehavior (const std::filesystem::path & filepath) noexcept;

			/**
			 * @brief Default behavior for an opened JSON file : a scene definition.
			 * @details Identifies a scene definition (Scenes::DefinitionResource::describesScene()), loads
			 * it through Scenes::Manager::loadScene() and enables the scene when none is active, or in
			 * place of a viewer scene. When a regular scene is already active, the loaded scene is kept
			 * available but not enabled. A refused file leaves no scene behind.
			 * @param filepath A reference to a filesystem path.
			 * @return FileOpening Never Ignored.
			 * @see openFiles()
			 */
			[[nodiscard]]
			FileOpening openSceneDefinition (const std::filesystem::path & filepath) noexcept;

			/**
			 * @brief Default behavior for an opened audio file : play it through the track mixer.
			 * @details Creates an ad-hoc music resource from the file, appends it to the
			 * playlist and starts the playback immediately, or as soon as it is loaded.
			 * @param filepath A reference to a filesystem path.
			 * @return FileOpening Never Ignored.
			 * @see openFiles()
			 */
			[[nodiscard]]
			FileOpening openAudioTrack (const std::filesystem::path & filepath) noexcept;

			/**
			 * @brief Clears the stage for a viewer scene, respecting the running application.
			 * @details A viewer scene may appear when no scene is active, and replaces an active viewer scene (a
			 * transient scene, deleted here: the incoming viewer scene carries the same name). A regular active scene is
			 * never disturbed.
			 * @param filepath The file of the viewer, for the notice.
			 * @return std::optional< FileOpening > Nothing when a viewer scene can be enabled, otherwise the answer for the file.
			 * @see openImageViewer()
			 * @see openModelViewer()
			 */
			[[nodiscard]]
			std::optional< FileOpening > clearStageForViewerScene (const std::filesystem::path & filepath) noexcept;

			/**
			 * @brief Default behavior for an opened image file : display it in the image viewer scene.
			 * @param filepath A reference to a filesystem path.
			 * @return FileOpening
			 * @see Scenes::Viewers::ImageViewer
			 * @see openFiles()
			 */
			[[nodiscard]]
			FileOpening openImageViewer (const std::filesystem::path & filepath) noexcept;

			/**
			 * @brief Default behavior for an opened composite asset file : display it in the model viewer scene.
			 * @pre Scenes::Viewers::ModelViewer::handlesFile() accepts the file.
			 * @param filepath A reference to a filesystem path.
			 * @return FileOpening
			 * @see Scenes::Viewers::ModelViewer
			 * @see openFiles()
			 */
			[[nodiscard]]
			FileOpening openModelViewer (const std::filesystem::path & filepath) noexcept;

			/** @} */ // End of Internal Engine Methods group

			/** @name Application Callbacks
			 * @brief Virtual methods to be implemented by derived application classes.
			 * @details These methods define the application lifecycle hooks. Pure virtual
			 * methods must be implemented; others have default implementations.
			 * @{
			 */

			/**
			 * @brief Called when a shader fails to compile.
			 * @details Default implementation notifies the user and queues the source
			 * code for display. Override to customize error handling.
			 * @note MAIN THREAD, from the main loop (since 2026-11-15): the failure is recorded on the thread that compiled
			 * the shader (the rendering thread inside its frame, a build worker) and handed over at the main loop's next
			 * cycle. At most MaxPendingShaderFailures failures wait at once (the others are traced, their source is in the
			 * log); a failure recorded after the main loop's last cycle is not handed over.
			 * @param shaderIdentifier Name/path of the failed shader.
			 * @param sourceCode The shader source that failed to compile.
			 */
			virtual
			void
			onCoreShaderCompilationFailed (const std::string & shaderIdentifier, const std::string & sourceCode) noexcept
			{
				this->notifyUser(Base::BlobTrait{} << "Shader '" << shaderIdentifier << "' compilation failed!");

				m_coreMessages.emplace(sourceCode);
			}

			/**
			 * @brief Called before secondary services are initialized.
			 * @details Use this hook to display help, validate configuration,
			 * or perform early checks that don't require graphics.
			 * @return true to abort startup (e.g., after showing help), false to continue.
			 */
			[[nodiscard]]
			virtual
			bool
			onBeforeCoreSecondaryServicesInitialization () noexcept
			{
				return false;
			}

			/**
			 * @brief Returns the Vulkan API version the application targets: the engine uses nothing above it, on any
			 * device, and refuses a device below it (an outdated driver: the user is told to update it).
			 * @details From Vulkan 1.2 (Vulkan::Instance::SceneRenderingAPIVersion) the whole engine is available; below,
			 * the overlay only (no scene: enabling one is refused). The lowest target is 1.1
			 * (Vulkan::Instance::LowestTargetAPIVersion, with VK_KHR_timeline_semaphore), the highest and default 1.3. Read
			 * once at startup, before the Vulkan instance exists; `--vulkan-api-target=X.Y` may LOWER it for one run.
			 * @return uint32_t A packed version (VK_API_VERSION_1_1, VK_API_VERSION_1_2 or VK_API_VERSION_1_3).
			 */
			[[nodiscard]]
			virtual
			uint32_t
			targetVulkanAPIVersion () const noexcept
			{
				return Vulkan::Instance::HighestTargetAPIVersion;
			}

			/**
			 * @brief Called when the startup is refused for the graphics hardware or its driver, before the engine shows
			 * its own native dialog and exits with IncompatibleSystemExitCode.
			 * @details The application may show its own message (its wording, its translations) and record the refusal in
			 * its reports; returning true replaces the engine's dialog. The window may not exist yet.
			 * @note Linux / macOS: not called when a termination signal was caught during the start-up. The system already ends
			 * this run and a dialog would hold it: the refusal is only logged, the exit code is the same.
			 * @param refusal The classified refusal.
			 * @return bool True when the application told the user itself (the engine shows nothing).
			 */
			[[nodiscard]]
			virtual
			bool
			onStartupRefused ([[maybe_unused]] const StartupRefusal & refusal) noexcept
			{
				return false;
			}

			/**
			 * @brief Called when the running engine stops because the graphics can no longer be drawn or shown
			 * (GraphicsFailure: video memory full, device lost, display lost), before onBeforeCoreStop().
			 * @details The application's last chance: save its data (its web content and its logic still run, only the
			 * drawing or the display is gone — owner decision 2026-11-11, the emergency save), record the failure in its
			 * reports, and tell the user with its own message (its wording, its translations). Only a native dialog can
			 * show: anything the engine draws (a web view, an overlay) needs what just failed. The engine's own dialog
			 * exists for OutOfVideoMemory only, and returning true replaces it. Main thread; the engine's loop is
			 * stopped meanwhile.
			 * @param failure The classified failure.
			 * @return bool True when the application told the user itself (for OutOfVideoMemory, the engine then shows
			 * nothing).
			 */
			[[nodiscard]]
			virtual
			bool
			onGraphicsFailure ([[maybe_unused]] const GraphicsFailure & failure) noexcept
			{
				return false;
			}

			/**
			 * @brief Called after all services are initialized, before the main loop.
			 * @details This is the primary initialization hook for applications.
			 * Load scenes, create entities, and set up game state here.
			 * @param arguments A reference to the arguments for a quick-access.
			 * @param settings A writable reference to the settings for a quick-access.
			 * @return true to enter main loop, false to abort with error.
			 */
			virtual bool onCoreStarted (const Arguments & arguments, Settings & settings) noexcept = 0;

			/**
			 * @brief Hook called at every main-loop cycle (mainLoopFrequencyHz()), after the input processing.
			 * @note Called while the engine is paused too, at the same cadence: test it there if the work must stand still.
			 */
			virtual
			void
			onCoreMainLoopCycle () noexcept
			{
				/* Makes nothing special here. */
			}

			/**
			 * @brief Called every logic frame for game logic processing.
			 * @details Runs on the logic thread, separate from rendering, after the active scene's own logic and BEFORE its
			 * publication for rendering (since 2026-11-03): what it changes is rendered from the same render state slot
			 * as the scene's logic of this cycle. It runs outside the scene's lock.
			 * Update game state, AI, and non-physics logic here.
			 * @note What this hook reads and another thread changes (an active game object swapped or removed, an input
			 * switch) is changed inside Scenes::Manager::betweenLogicCycles(): nothing else orders the two.
			 * @warning Thread safety: Do not access rendering resources directly.
			 * @param engineCycle The current frame number since engine start.
			 */
			virtual void onCoreProcessLogics (size_t engineCycle) noexcept = 0;

			/**
			 * @brief Called when the engine is paused.
			 * @details Pause game-specific systems (timers, AI, etc.) here.
			 * The logic (physics, animations), the rendering and the active scene's timers stand still by themselves.
			 * The audio does not: the music and the sounds already started go on, unless the application pauses them here.
			 * @see pause()
			 */
			virtual
			void
			onCorePaused () noexcept
			{
				/* Nothing by default. */
			}

			/**
			 * @brief Called when the engine resumes from pause.
			 * @details Resume game-specific systems paused in onCorePaused().
			 * @see resume()
			 */
			virtual
			void
			onCoreResumed () noexcept
			{
				/* Nothing by default. */
			}

			/**
			 * @brief Called when the engine is stopping. This function can prevent the exit by returning 'false'.
			 * @details Clean up game state, save progress, and release
			 * application-specific resources here. Services are still available.
			 * @return bool
			 * @see stop()
			 */
			[[nodiscard]]
			virtual
			bool
			onBeforeCoreStop () noexcept
			{
				/* Nothing to do by default.
				 * Return 'true' to let the application stops. */
				return true;
			}

			/**
			 * @brief Called when the user session ends and the process may be killed at any moment after this returns
			 * (Windows WM_ENDSESSION). Record what must survive (e.g. a normal end of the run for a crash reporter); a
			 * system stop is already in progress (requestSystemStop()).
			 * @note Main thread, synchronous, inside the window message handling: keep it short, no CEF pumping.
			 */
			virtual
			void
			onCoreSessionEnding () noexcept
			{
				/* Nothing to do by default. */
			}

			/**
			 * @brief Application-level key press handler.
			 * @details Called after Core processes its reserved keys (F11 fullscreen, etc.).
			 * Implement to handle application-specific keyboard shortcuts.
			 * @param key Platform-independent key code (GLFW key codes).
			 * @param scancode Platform-specific scancode.
			 * @param modifiers Modifier key bitmask (Shift, Ctrl, Alt, Super).
			 * @param repeat true if this is a key repeat event.
			 * @return true if the event was handled, false to pass to next listener.
			 */
			virtual
			bool
			onCoreKeyPress ([[maybe_unused]] int32_t key, [[maybe_unused]] int32_t scancode, [[maybe_unused]] int32_t modifiers, [[maybe_unused]] bool repeat) noexcept
			{
				return false;
			}

			/**
			 * @brief Application-level key release handler.
			 * @details Called after Core processes reserved keys.
			 * @param key Platform-independent key code (GLFW key codes).
			 * @param scancode Platform-specific scancode.
			 * @param modifiers Modifier key bitmask (Shift, Ctrl, Alt, Super).
			 * @return true if the event was handled, false to pass to next listener.
			 */
			virtual
			bool
			onCoreKeyRelease ([[maybe_unused]] int32_t key, [[maybe_unused]] int32_t scancode, [[maybe_unused]] int32_t modifiers) noexcept
			{
				return false;
			}

			/**
			 * @brief Application-level character input handler.
			 * @details Called for text input (after key translation). Use for text fields
			 * and Unicode character input rather than key press events.
			 * @param unicode The Unicode code point of the typed character.
			 * @return true if the event was handled, false to pass to next listener.
			 */
			virtual
			bool
			onCoreCharacterType ([[maybe_unused]] uint32_t unicode) noexcept
			{
				return false;
			}

			/**
			 * @brief Application-level notification handler.
			 * @details Called for notifications not consumed by Core. Implement to
			 * react to subsystem events (window resize, resource loading, etc.).
			 * @param observable The source of the notification.
			 * @param notificationCode Notification type identifier.
			 * @param data Optional notification payload.
			 * @return true to remain attached as observer, false to detach.
			 */
			virtual
			bool
			onCoreNotification ([[maybe_unused]] const ObservableTrait * observable, [[maybe_unused]] int notificationCode, [[maybe_unused]] const Base::Any & data) noexcept
			{
				return true;
			}

			/**
			 * @brief Called when files are dropped onto the application window.
			 * @details Core has already consumed engine-level files (resource store indexes).
			 * Implement to handle application-specific files : remove from the list every file
			 * the application consumes. The remaining files fall back to the Core default
			 * behaviors (scene definitions, audio tracks, ...).
			 * @param filepaths A reference to the files not yet consumed. Erase the entries handled by the application.
			 * @see openFiles()
			 */
			virtual
			void
			onCoreOpenFiles ([[maybe_unused]] std::vector< std::filesystem::path > & filepaths) noexcept
			{
				/* Nothing by default. */
			}

			/**
			 * @brief Called when the core engine refresh the visible surface of the application.
			 * @note The overlay manager and the scene manager is already refreshed at this point.
			 * @details Implement to handle a resize into the user-application.
			 * @see refreshSurface()
			 */
			virtual
			void
			onCoreSurfaceRefreshed () noexcept
			{
				/* Nothing by default. */
			}

			/** @} */ // End of Application Callbacks group

			/** @name Member Variables
			 * @brief Internal state and service instances.
			 * @details Services are initialized in declaration order and destroyed
			 * in reverse order. Primary services are listed first, then secondary.
			 * @{
			 */
			Identification m_identification;										   ///< Application identity (name, version, org).
			Help::Lexicon m_coreHelp{"Core engine"};							///< Command-line help system.
			/* Primary Services - Available immediately after construction. */
			PrimaryServices m_primaryServices;										 ///< Bundled primary service container.
			Console::Controller m_consoleController;				///< Console command processor.
			Resources::Manager m_resourceManager{m_primaryServices, m_graphicsRenderer, m_audioManager}; ///< Resource loading and caching.
			User m_user{m_primaryServices};											///< User preferences and settings.
			/* Secondary Services - Require graphics context. */
			PlatformManager m_platformManager{m_primaryServices};					  ///< Platform abstraction layer.
			Vulkan::Instance m_vulkanInstance{m_identification, m_primaryServices, false};	///< Vulkan instance wrapper. FIXME: Find a nice way to let user-application sets the boolean
			Window m_window{m_primaryServices, m_vulkanInstance, m_identification};	///< Application window.
			Input::Manager m_inputManager{m_primaryServices, m_window};				///< Input device management.
			Graphics::Renderer m_graphicsRenderer{m_primaryServices, m_resourceManager, m_vulkanInstance, m_window}; ///< Vulkan rendering pipeline.
			Physics::Manager m_physicsManager{m_primaryServices, m_vulkanInstance};	///< Physics simulation.
			Audio::Manager m_audioManager{m_primaryServices, m_resourceManager};	   ///< OpenAL audio system.
			Overlay::Manager m_overlayManager{m_primaryServices, m_resourceManager}; ///< ImGui overlay system.
			Notifier m_notifier{m_overlayManager};				  ///< On-screen notifications.
			SystemNotification m_systemNotification{m_primaryServices.settings(), m_window};	  ///< OS-level system notifications.
			Scenes::Manager m_sceneManager{m_primaryServices, m_resourceManager, m_inputManager, m_notifier}; ///< Scene graph management.
			/* Service tracking. */
			std::vector< ServiceInterface * > m_primaryServicesEnabled;   ///< Enabled primary service pointers.
			std::vector< ServiceInterface * > m_secondaryServicesEnabled; ///< Enabled secondary service pointers.
			std::vector< ServiceInterface * > m_userServiceEnabled;	   ///< User-registered service pointers.
			/* Runtime state. */
			CursorAtlas m_cursorAtlas;						  ///< Custom cursor cache.
			Base::ScopedRegistration m_coreKeyboardRegistration; ///< Core's keyboard registration with m_inputManager (declared after it: destroyed first).
			uint64_t m_lifetime{0};							 ///< Total runtime in microseconds.
			size_t m_cycle{0};								  ///< Main loop iteration count.
			StartupMode m_startupMode{StartupMode::Continue};   ///< Startup behavior mode.
			CoreLevelFailure m_coreLevelFailure{CoreLevelFailure::None}; ///< The service that stopped initializeCoreLevel().
			std::queue< std::string > m_coreMessages;		   ///< Pending messages for display. @todo Display in ImGui.
			std::filesystem::path m_rushVoiceOverPath;
			int m_userExitCode{0};
			int m_stopVetoCount{0}; ///< Consecutive `onBeforeCoreStop()` veto count. See stop().
			std::optional< std::chrono::steady_clock::time_point > m_firstStopVetoTime; ///< When the first of these vetoes happened (ForceQuitMinimumDelay). Main thread only.
			std::optional< std::chrono::steady_clock::time_point > m_systemStopDeadline; ///< Set by requestSystemStop(): past it, the stop proceeds whatever the application answers. Main thread only.
			bool m_runtimeFailureInjected{false}; ///< injectRuntimeFailure() did its work (test builds). Main thread only.
			bool m_deviceLossStopIssued{false}; ///< stopOnDeviceLoss() or stopOnDisplayLoss() ran (one-shot). Main thread only.
			bool m_sceneTimersPaused{false}; ///< The pause stopped the timers of the active scene. @see updateSceneTimersPause(). Main thread only.
			std::optional< PlatformSpecific::TerminationSignalCatcher > m_terminationSignals; ///< Catches SIGTERM / SIGHUP / SIGINT from the beginning of run() to the end of the main loop. Main thread only.
			uint32_t m_mainLoopFrequency{DefaultMainLoopFrequencyHz< uint32_t >}; ///< Main event-loop tick ceiling (Hz), set at construction. @see mainLoopFrequencyHz()
			double m_mainLoopEventTimeoutSeconds{1.0 / DefaultMainLoopFrequencyHz< double >}; ///< Precomputed 1/Hz wait timeout passed to waitSystemEvents().
			/* External main-loop cycle scheduling. @see scheduleMainLoopCycle() */
			static constexpr auto MainLoopCycleNotScheduled{std::numeric_limits< int64_t >::max()}; ///< Sentinel for m_scheduledCycleDueTimeMS when no external cycle request is pending.
			std::atomic< int64_t > m_scheduledCycleDueTimeMS{MainLoopCycleNotScheduled}; ///< Monotonic deadline (ms, Base::Time::elapsedMilliseconds() clock) of the next main-loop cycle requested via scheduleMainLoopCycle(). Written from any thread, consumed by the main loop.
			/** @brief Guards 'm_pendingShaderFailures'. Never held while the application's hook runs. */
			Base::Mutex m_pendingShaderFailuresAccess;
			/** @brief The shader compilation failures recorded since the last main-loop cycle (identifier, annotated
			 * source), at most MaxPendingShaderFailures: written by the thread that compiled the shader, taken by the main
			 * loop (dispatchShaderCompilationFailures()). */
			std::vector< std::pair< std::string, std::string > > m_pendingShaderFailures EMEN_GUARDED_BY(m_pendingShaderFailuresAccess);
			/* On-demand rendering (RenderingMode::OnDemand, or a pause in any mode). @see setRenderingMode(), pause(), requestRedraw() */
			/** @brief How long a paused engine draws its scene after a change, for the picture to settle: the automatic exposure
			 * closes 99 % of a gap in 3 s (time constants of 0.5 and 0.67 s), the temporal anti-aliasing in as much at 35-45 FPS. */
			static constexpr std::chrono::seconds PausedPictureSettlingTime{3};
			Base::Mutex m_redrawMutex; ///< Guards the redraw condition variable / pending-frame budget against lost wakeups.
			std::condition_variable_any m_redrawCondition; ///< Wakes the sleeping rendering thread when a redraw is requested (_any: its wait also takes the loops' stop token).
			std::atomic< int64_t > m_pausedPictureDeadlineNS{0}; ///< When the picture of a paused engine has settled after its last change (steady clock). Written by requestRedraw(), any thread. @see isPausedPictureSettling()
			std::atomic< uint32_t > m_pendingFrames{0}; ///< Frames still owed before the rendering thread may idle (multi-buffer refresh budget).
			RenderingMode m_renderingMode{RenderingMode::Continuous}; ///< Rendering thread pacing mode. @see setRenderingMode()
			std::atomic< int64_t > m_noScenePeriodNS{0}; ///< Frame period without an active scene (Continuous mode). Written by the main thread (updateNoScenePacing()), read by the rendering thread.
#ifdef IMGUI_ENABLED
			/** @brief The physical camera panel, toggled with Shift+F2. */
			std::shared_ptr< Overlay::ImGUIScreen > m_cameraScreen;
			/** @brief The scene editor panel (Scenes::Editor::Manager::drawPanel()), visible while the editor is active. */
			std::shared_ptr< Overlay::ImGUIScreen > m_editorScreen;
#endif
			/** @brief The scene of the frame BEING RECORDED, exposed to overlay screens.
			 * @warning RENDER THREAD ONLY, and only valid inside the shared-scene frame scope:
			 * it is set/cleared around the render block that already holds the scene manager's
			 * shared lock. Overlay/ImGui draw callbacks run inside that scope and MUST read
			 * this instead of calling withSharedActiveScene() again — re-acquiring a
			 * std::shared_mutex the thread already share-owns is undefined behaviour, and
			 * deadlocks on Windows SRWLOCK as soon as an exclusive waiter is queued. */
			Scenes::Scene * m_frameScene{nullptr};
			/* NOTE: The stop of the logic and rendering loops (Ave Robustus II: a std::stop_source, never a hand-made flag).
			 * A member, not the threads' own tokens: stop() may run before run() starts the threads, which then end at once;
			 * request_stop() is thread-safe, from any thread. */
			std::stop_source m_loopsStop;
			/* Control flags. */
			std::atomic< bool > m_isMainLoopRunning{true}; ///< Main loop active flag (atomic for thread-safe access).
			std::atomic< bool > m_paused{false}; ///< Current pause state (atomic for thread-safe access).
			std::atomic< bool > m_pausedByWindow{false}; ///< The window set the current pause, so it lifts it when it comes back. An explicit pause() or resume() clears it (atomic as m_paused).
			std::atomic< bool > m_physicalSimulationEnabled{true}; ///< Whether Scene::processLogics() runs resolveCollisions(). Debug affordance, written from the console thread and read by the logic thread, hence atomic. @see enablePhysicalSimulation()
			SettingsKeyRestoration m_settingsKeyRestoration; ///< Settings entries read back from the backup on a reset. @see resetSettingsIfOutdated(), executeResetSettings()
			bool m_willNotRun{false};
			bool m_resetSettingsOnNewVersion{false}; ///< Reset settings when the file was written by an older engine version. @see resetSettingsIfOutdated()
			bool m_pausable{false}; ///< Whether the window pauses the engine when it loses the focus or is hidden. Off: nothing sets it yet.
			bool m_showHelp{false}; ///< Help display requested via --help.
			std::vector< std::string > m_viewerClipNames; ///< Clips of the asset in the model viewer, empty otherwise.
			size_t m_viewerAnimationIndex{0}; ///< Position in the viewer animation cycle, 0 being the rest pose.
			bool m_preventDefaultKeyBehaviors{false}; ///< Disable Core's default key handling.
			bool m_disableNotifier{false}; ///< Disable Core's notifier.
			bool m_enableStatistics{false}; ///< Enable statistics display in the terminal.
			/* NOTE: Atomic: set by the render thread (WindowContentRefreshed), consumed by the main thread with
			 * exchange(false) — a plain bool raced, and a refresh landing between the read and the reset was lost. */
			std::atomic< bool > m_windowChanged{false};
			bool m_userApplicationReadyToQuit{false};
			bool m_forceQuitDialogOpen{false}; ///< The force-quit dialog of stop() is on screen: a re-entrant stop() is ignored. Main thread only.
			/** @} */ // End of Member Variables group
	};
}
