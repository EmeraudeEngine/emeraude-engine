/*
 * src/Core.cpp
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

#include "Core.hpp"

/* Project configuration. */
#include "AnyValue.hpp"
#include "Thread.hpp"
#include "emeraude_config.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <chrono>
#include <compare>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <map>
#include <ranges>
#include <ratio>
#include <sstream>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>

/* Third-party inclusions. */
#include "GLFW/glfw3.h"
#include "json/json.h"
#include "volk.h"
#ifdef IMGUI_ENABLED
#include "imgui.h"
#include "Overlay/ImGUIScreen.hpp"
#endif

/* Local inclusions. */
#include "Arguments.hpp"
#include "Audio/ExternalInput.hpp"
#include "Audio/MusicResource.hpp"
#include "Audio/Recorder.hpp"
#include "Audio/TrackMixer.hpp"
#include "Console/Output.hpp"
#include "Constants.hpp"
#include "FastJSON.hpp"
#include "FaultInjection.hpp"
#include "FileSystem.hpp"
#include "Graphics/Effects/Camera/DepthOfField.hpp"
#include "Graphics/Effects/Camera/ToneMapping.hpp"
#include "Graphics/Photometry.hpp"
#include "Graphics/PostProcessStack.hpp"
#include "Graphics/Recorder.hpp"
#include "Graphics/RenderDocCapture.hpp"
#include "Input/KeyboardListenerInterface.hpp"
#include "Input/Types.hpp"
#include "IO/IO.hpp"
#include "Locale.hpp"
#include "Net/APIClient.hpp"
#include "Net/Manager.hpp"
#include "PlatformSpecific/CyclePacer.hpp"
#include "PlatformSpecific/Desktop/Commands.hpp"
#include "PlatformSpecific/Desktop/Dialog/CustomMessage.hpp"
#include "PlatformSpecific/Desktop/Dialog/Message.hpp"
#include "PlatformSpecific/Desktop/Dialog/TextInput.hpp"
#include "PlatformSpecific/Desktop/Dialog/Types.hpp"
#include "Resources/ResourceTrait.hpp"
#include "Saphir/ShaderManager.hpp"
#include "Scenes/Component/Camera.hpp"
#include "Scenes/DefinitionResource.hpp"
#include "Scenes/Editor/Manager.hpp"
#include "Scenes/LightSet.hpp"
#include "Scenes/Scene.hpp"
#include "Scenes/Viewers/ImageViewer.hpp"
#include "Scenes/Viewers/ModelViewer.hpp"
#include "ServiceInterface.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"
#include "StaticVector.hpp"
#include "Time/Elapsed/PrintScopeRealTime.hpp"
#include "Time/Statistics/RealTime.hpp"
#include "Time/Time.hpp"
#include "Tool/GeometryDataPrinter.hpp"
#include "Tool/ShowVulkanInformation.hpp"
#include "Tracer.hpp"
#include "Version.hpp"
#include "Vulkan/AbstractObject.hpp"
#include "Vulkan/Device.hpp"
#include "Vulkan/PhysicalDevice.hpp"

namespace EmEn
{
	using namespace Base;
	using namespace Vulkan;
	using namespace Graphics;
	using namespace Scenes;
	using namespace Input;
	using namespace Resources;

	namespace
	{
		/** @brief Returns the name of a file between quotes, for the notices of Core::openFiles(). */
		[[nodiscard]]
		std::string
		quotedFilename (const std::filesystem::path & filepath) noexcept
		{
			return '\'' + IO::toU8String(filepath.filename()) + '\'';
		}
	}

	Core::Core (int argc, char * * argv, const char * applicationName, const Version & applicationVersion, const char * applicationOrganization, const char * applicationDomain, bool resetSettingsOnNewVersion, SettingsKeyRestoration settingsKeyRestoration, Console::MCP::Configuration MCPConfiguration) noexcept
		: KeyboardListenerInterface{false, false},
		ControllableTrait{ClassId},
		m_identification{applicationName, applicationVersion, applicationOrganization, applicationDomain},
		m_primaryServices{argc, argv, m_identification},
		m_consoleController{m_primaryServices, m_identification, std::move(MCPConfiguration)},
		m_settingsKeyRestoration{std::move(settingsKeyRestoration)},
		m_resetSettingsOnNewVersion{resetSettingsOnNewVersion}
	{
		/* NOTE: A failed base level is RECORDED (StartupMode::Error, startupFailed()), never an exit from here: the
		 * consumer's main() checks startupFailed() and returns a failure code, and every destructor runs (the primary
		 * services started so far are released by ~Core()). Owner decision 2026-10-11. */
		if ( !this->initializeBaseLevel() )
		{
			m_startupMode = StartupMode::Error;

			Tracer::fatal(ClassId, "The engine could not start (base level) : the application must exit.");
		}
	}

#if IS_WINDOWS
	Core::Core (int argc, wchar_t * * wargv, const char * applicationName, const Version & applicationVersion, const char * applicationOrganization, const char * applicationDomain, bool resetSettingsOnNewVersion, SettingsKeyRestoration settingsKeyRestoration, Console::MCP::Configuration MCPConfiguration) noexcept
		: KeyboardListenerInterface{false, false},
		ControllableTrait{ClassId},
		m_identification{applicationName, applicationVersion, applicationOrganization, applicationDomain},
		m_primaryServices{argc, wargv, m_identification},
		m_consoleController{m_primaryServices, m_identification, std::move(MCPConfiguration)},
		m_settingsKeyRestoration{std::move(settingsKeyRestoration)},
		m_resetSettingsOnNewVersion{resetSettingsOnNewVersion}
	{
		/* NOTE: A failed base level is RECORDED (StartupMode::Error, startupFailed()), never an exit from here: the
		 * consumer's main() checks startupFailed() and returns a failure code, and every destructor runs (the primary
		 * services started so far are released by ~Core()). Owner decision 2026-10-11. */
		if ( !this->initializeBaseLevel() )
		{
			m_startupMode = StartupMode::Error;

			Tracer::fatal(ClassId, "The engine could not start (base level) : the application must exit.");
		}
	}
#endif

	Core::~Core ()
	{
		/* NOTE: A safety net (Ave Robustus II, decision D3-a): a path that left user or secondary services registered
		 * releases them here, before the primary services they depend on. terminate() empties both lists, so a normal
		 * run does nothing here. */
		if ( !m_userServiceEnabled.empty() || !m_secondaryServicesEnabled.empty() )
		{
			static_cast< void >(this->terminate());
		}

		/* Terminate primary services. */
		for ( auto * service : std::ranges::reverse_view(m_primaryServicesEnabled) )
		{
			if ( service->terminate() )
			{
				TraceSuccess{ClassId} << service->name() << " primary service terminated gracefully!";
			}
			else
			{
				TraceError{ClassId} << service->name() << " primary service failed to terminate properly!";
			}
		}

		m_primaryServicesEnabled.clear();

		m_primaryServices.terminate();

		Tracer::success(ClassId, "*** Core level terminated ***");
	}

	void
	Core::logicsTask (const std::stop_token & stopToken) noexcept
	{
		constexpr std::chrono::duration< uint64_t, std::micro > logicsUpdateFrequency{WorldPhysicsUpdateCycleDurationUS< uint64_t >};
		/* NOTE: The logic may fall behind (a long cycle, a stalled system) and then runs its missed cycles back to stay on the wall clock;
		 * past this debt it gives the missed time up instead of a long burst. */
		constexpr auto maximumCatchUp = logicsUpdateFrequency * 4;

		/* NOTE: Every cycle starts on time, on macOS too, where the timed waits of an ordinary thread end late. ⚠️ Never the
		 * time-constraint policy on this thread: a cycle may last longer than its period, and macOS then takes the fast
		 * cores from the whole process. See docs/caution-points.md (Platform-Specific). */
		PlatformSpecific::CyclePacer pacer{logicsUpdateFrequency};

		/* NOTE: An ABSOLUTE deadline: a late wake-up shortens the next wait instead of adding to every cycle. The deadline
		 * of cycle N is RECOMPUTED from an origin (origin + N × 1/60 s, exact in microseconds), never accumulated: the
		 * integer 16666 µs step alone would run 60.0024 cycles per second. */
		auto origin = std::chrono::steady_clock::now();
		uint64_t cyclesSinceOrigin = 0;

		while ( !stopToken.stop_requested() )
		{
			if ( m_paused )
			{
				/* NOTE: Nothing moves during a pause, but what a frame shows may still change from outside the logic (the
				 * window's proportions, a console command, a panel): while the picture settles, the state is published again,
				 * without any logic. By this thread, the one that writes the render state, and as ONE unit against the changes
				 * made between two cycles, like a running cycle. A scene that has not run its first cycle is not installed yet:
				 * it stays unpublished, hence not drawn (Scene::hasPublishedStateForRendering()). */
				if ( this->isPausedPictureSettling() )
				{
					m_sceneManager.withLogicCycle([this] {
						m_sceneManager.withSharedActiveScene([this] (const auto & activeScene) {
							if ( activeScene->hasPublishedStateForRendering() )
							{
								activeScene->publishStateForRendering();
							}

							/* NOTE: The editor works in a pause too: its gizmo follows the selection. */
							m_sceneManager.editorManager().processLogics();
						}, true);
					});
				}

				/* NOTE: Fake an engine cycle update based on 30Hz. */
				std::this_thread::sleep_for(std::chrono::milliseconds{33});

				/* NOTE: The paused time is not owed to the logic. */
				origin = std::chrono::steady_clock::now();
				cyclesSinceOrigin = 0;

				continue;
			}

			{
				/* NOTE: Print a warning if this loop takes more than 16.66 ms, which means we are below 60Hz. */
				const Time::Elapsed::PrintScopeRealTimeThreshold stat{"logicsTask", WorldPhysicsUpdateCycleDurationMS< double >};

				/* Core-application cyclic update on the active scene only.
				 * NOTE: It will ask for a shared-access to the active scene
				 * preventing locking the "rendering thread" for updating the scene logic. */
				/* ONE unit against the exclusive accesses (a console command lands between two cycles, never between the
				 * application's logic and the publication: Scenes::Manager::withLogicCycle()). */
				m_sceneManager.withLogicCycle([&] {
					std::weak_ptr< Scenes::Scene > processedScene;

					m_sceneManager.withSharedActiveScene([&] (const auto & activeScene ) {
						/* This should run "freely" on one thread. */
						activeScene->processLogics(m_cycle, m_physicalSimulationEnabled);

						processedScene = activeScene;
					}, true);

					/* User-application cyclic update, BEFORE the publication: what it changes this cycle (a game rule that
					 * lights a city's lamps when the sun sets) is rendered from the same render state slot as the scene's own
					 * logic. After it, its changes reached the next slot, one cycle late (a frame of a sunless city with its
					 * lamps still off after a time-of-day jump, graphics doc 13-12 § 43). Outside the scene's lock, as before;
					 * shared accesses only (an exclusive one here is a contract fault). */
					this->onCoreProcessLogics(m_cycle);

					m_sceneManager.withSharedActiveScene([&] (const auto & activeScene ) {
						/* The scene this cycle processed only (a weak pointer's control block, never the address): a scene
						 * activated meanwhile publishes after its own first cycle. */
						if ( !processedScene.expired() && !processedScene.owner_before(activeScene) && !activeScene.owner_before(processedScene) )
						{
							/* The poses of the characters, once the bodies are in place and the application has decided: a
							 * clip it started in this cycle is drawn in this cycle. */
							activeScene->evaluatePoses();

							/* Tells the system one snapshot of the logic is ready to be synced. */
							activeScene->publishStateForRendering();
						}

						/* Editor logic update (gizmo scale, hover). Inside the scene's shared access, like a frame: the editor is
						 * switched on and off under the exclusive one (Scenes::Manager::toggleEditorMode(), disableActiveScene()). */
						m_sceneManager.editorManager().processLogics();
					}, true);
				});

				/* The release pass of the uploaded resources' CPU copies (about once a second, when enabled). */
				m_resourceManager.releaseIdleLocalData();

				m_cycle++;
				/* NOTE: Derived from the cycle count, never accumulated (Constants.hpp, logicCyclesToMicroseconds()). */
				m_lifetime = logicCyclesToMicroseconds(m_cycle);
			}

			/* NOTE: Let sleep the thread until the next update. */
			++cyclesSinceOrigin;

			const auto nextCycle = origin + std::chrono::microseconds{logicCyclesToMicroseconds(cyclesSinceOrigin)};

			if ( const auto now = std::chrono::steady_clock::now(); now < nextCycle )
			{
				pacer.waitUntil(nextCycle);
			}
			else if ( now - nextCycle > maximumCatchUp )
			{
				origin = now;
				cyclesSinceOrigin = 0;
			}
		}

		Tracer::success(ClassId, "[THREAD] Logics process terminated successfully !");
	}

	void
	Core::requestRedraw () noexcept
	{
		/* NOTE: What a paused engine shows changed: its picture is published (logicsTask()) and drawn (renderingTask()) until
		 * it has settled. */
		if ( m_paused )
		{
			m_pausedPictureDeadlineNS = std::chrono::duration_cast< std::chrono::nanoseconds >((std::chrono::steady_clock::now() + PausedPictureSettlingTime).time_since_epoch()).count();
		}

		this->scheduleFrames();
	}

	bool
	Core::isPausedPictureSettling () const noexcept
	{
		/* NOTE: An ImGUI panel has no repaint event of its own, and what it sets belongs to the scene or to its camera. */
		return m_overlayManager.isImGUIScreenDrawn() || std::chrono::steady_clock::now().time_since_epoch() < std::chrono::nanoseconds{m_pausedPictureDeadlineNS.load()};
	}

	void
	Core::scheduleFrames () noexcept
	{
		/* NOTE: In continuous mode a running engine draws at every iteration, so there is nothing to wake and nothing to
		 * budget. A PAUSED engine draws on demand whatever its mode (renderingTask()). */
		if ( m_renderingMode != RenderingMode::OnDemand && !m_paused )
		{
			return;
		}

		{
			/* NOTE: Mutate the shared budget under the same mutex the rendering thread waits on,
			 * to close the lost-wakeup window between the predicate test and the wait. */
			const MutexLock lock{m_redrawMutex};

			/* NOTE: Budget enough frames to refresh every swap-chain image, otherwise a
			 * multi-buffered swap-chain would keep re-displaying a stale buffer for the images
			 * we did not redraw. framesInFlight() is sized from the swap-chain image count. */
			const auto budget = std::max< uint32_t >(1, m_graphicsRenderer.framesInFlight());

			m_pendingFrames.store(budget, std::memory_order_relaxed);
		}

		m_redrawCondition.notify_one();
	}

	void
	Core::renderingTask (const std::stop_token & stopToken) noexcept
	{
		/* NOTE: A released CPU copy is never reloaded by blocking the frame (docs/subsystems/resources/03 § CPU Copies). */
		Resources::ResourceTrait::forbidBlockingLocalDataReload();

		uint64_t frames = 0;

		/* NOTE: The next frame deadline while no scene is active (Continuous mode). */
		std::chrono::steady_clock::time_point nextNoSceneFrame{};

#if IS_MACOS
		/* NOTE: The frame rate limiter waits on this thread for an absolute deadline (Renderer::applyFrameRateLimit()), and
		 * a non-real-time wait of a macOS thread is coalesced by 4 to 10 ms (a limit of 30 gave 25.7 FPS on an M6): the
		 * time-constraint policy, as the logics thread, with a budget of half a period (fail-safe: the kernel demotes a
		 * thread that keeps running longer; the deadline alone still keeps the average rate). The limit is read once at
		 * the renderer's initialization. See docs/caution-points.md (Platform-Specific). */
		if ( const auto period = m_graphicsRenderer.frameRateLimitPeriod(); period.count() > 0 )
		{
			if ( !PlatformSpecific::setCurrentThreadTimeConstraint(period, period / 2) )
			{
				Tracer::warning(ClassId, "[THREAD] The rendering thread runs without the time-constraint policy: limited frames may end late (the average frame rate stays on the limit).");
			}
		}
#endif

		/* NOTE: On-demand safety re-check period (one 60 FPS frame). On timeout the thread merely
		 * re-evaluates the predicate; it does not force a frame, so the GPU stays idle at rest. */
		constexpr std::chrono::duration< double > onDemandTimeout{1.0 / OnDemandRenderingSafetyRefreshHz< double >};

		while ( !stopToken.stop_requested() )
		{
			/* NOTE: A lost device draws and uploads nothing anymore (the overlay uploads included): the main loop stops
			 * the engine (stopOnDeviceLoss()), this thread idles until then. */
			if ( m_graphicsRenderer.isDeviceLost() )
			{
				std::this_thread::sleep_for(std::chrono::milliseconds{33});

				continue;
			}

			/* NOTE: On-demand rendering gate. The rendering thread sleeps until a redraw is requested
			 * (overlay/WebView repaint, window event, scene enable/disable, or an explicit
			 * requestRedraw()) instead of rendering every iteration, in two cases:
			 *  - RenderingMode::OnDemand without an active 3D scene. An active scene bypasses the gate
			 *    (v1: an active scene is treated as always-dirty and renders continuously);
			 *  - a PAUSED engine, whatever its mode (owner decision 2026-12-22): its scene stands still, so
			 *    it is drawn when something changes what it shows, until the picture has settled
			 *    (isPausedPictureSettling()), and the GPU rests meanwhile. No frame at all during a pause
			 *    left a restored window black and a menu opened over it invisible.
			 * The wait uses a 60 FPS-period safety timeout so a missed dirty signal self-heals within
			 * one frame rather than freezing the display; it also sees the end of the pause.
			 * ⚠️ The renderer's own debts (Renderer::owesFrames(): an armed frame capture, a video recording, a degraded
			 * swap-chain whose recreation attempts run only in frames)
			 * open the gate too, and nothing signals them: the safety timeout picks them up. A screenshot waits
			 * on the MAIN thread, and in a CEF application that thread is the only source of redraw requests
			 * (the WebView repaints), so a gate blind to the capture let every screenshot time out
			 * (a downstream application, 2026-09-30). A capture also needs framesInFlight() frames past its copy to
			 * retire it. */
			const bool paused = m_paused;

			if ( paused || ( m_renderingMode == RenderingMode::OnDemand && !m_sceneManager.hasActiveScene() ) )
			{
				/* NOTE: Asked BEFORE the lock below: it takes the scene's shared access, and whoever holds the exclusive one may
				 * be asking for a redraw. */
				const bool sceneStandsStill = paused && m_sceneManager.hasActiveScene();

				Base::MutexLock lock{m_redrawMutex};

				const auto mustRender = [this, sceneStandsStill] {
					return m_pendingFrames.load(std::memory_order_relaxed) > 0 || m_graphicsRenderer.owesFrames() || ( sceneStandsStill && this->isPausedPictureSettling() );
				};

				if ( !mustRender() )
				{
					/* NOTE: The stop token wakes this wait (std::condition_variable_any): the loop then ends. */
					static_cast< void >(m_redrawCondition.wait_for(lock, stopToken, onDemandTimeout, mustRender));
				}

				/* NOTE: Woke on the safety timeout with nothing to draw: idle again. */
				if ( !mustRender() )
				{
					continue;
				}
			}

			/* ⚠️ The frame slot and the swap-chain image are acquired BEFORE the scene lock: the acquisition waits
			 * on the presentation engine without bound (60 s timeout), and a writer waiting for that lock on the main
			 * thread — the thread pumping the window's events — deadlocked `terrain` for 60 s at every start
			 * (2026-09-25, Renderer::beginFrame()). */
			/* Wayland: the compositor drops a client that leaves its socket unread (1 MiB), and the main thread
			 * does not read it while it loads a scene — the presents keep sending events (Window::drainDisplayConnection()). */
			m_window.drainDisplayConnection();

			/* NOTE: What moves without the logic (the ocean's waves, the clouds) stands still with it. */
			m_graphicsRenderer.advanceAnimationTime(!paused);

			static_cast< void >(m_graphicsRenderer.beginFrame());

			/* NOTE: Ask for a shared-access to the scene content preventing to lock the "logic thread" and draw the scene. */
			m_sceneManager.withSharedActiveScene([&] (const auto & activeScene) {
				if ( m_graphicsRenderer.isShutdownRequested() )
				{
					m_graphicsRenderer.abandonFrame();

					return;
				}

				/* Expose the frame's scene to the overlay screens drawn inside renderFrame():
				 * they run on THIS thread, inside THIS shared lock, and must not re-acquire it
				 * (recursive shared_mutex = UB, deadlocks on Windows once a writer queues). */
				m_frameScene = activeScene.get();

				/* ⚠️ The scene's jitter and UBO upload used to happen HERE, before renderFrame() —
				 * i.e. before the frame's in-flight fence had been waited on. Every buffer they
				 * write is single-instance, so the host was overwriting memory that up to
				 * framesInFlight() - 1 still-executing frames were reading. They now live inside
				 * Renderer::renderFrame(), after the fence and after
				 * Scene::beginRenderFrame() has latched the frame's read state index.
				 * The overlay stays here on purpose: it writes surface IMAGES through the transfer
				 * manager (a staged transfer, a different hazard class) and already sizes per frame. */

				/* This should only synchronize UBOs for the overlay. */
				m_overlayManager.updateVideoMemory();

				/* Render the scene (optional), editor gizmos, and the overlay on top. */
				const auto * editorPtr = m_sceneManager.editorManager().isActive() ? &m_sceneManager.editorManager() : nullptr;

#ifdef IMGUI_ENABLED
				/* The editor panel follows the editor, whoever toggled it (a key, a scene change, the console). */
				if ( m_editorScreen != nullptr )
				{
					m_editorScreen->setVisibility(editorPtr != nullptr && editorPtr->hasPanel());
				}
#endif

				/* NOTE: The same frame with or without a window: a window-less run renders into a HEADLESS
				 * swap-chain (Vulkan::SwapChain::isHeadless()).
				 * NOTE: The RushMaker's copy is recorded inside the frame (Recorder::recordFrameCopy()), never after
				 * the present.
				 * ⚠️ A scene the logic thread has not published yet is NOT drawn: its render state is the default
				 * one, every entity at the origin (Scene::hasPublishedStateForRendering()). The frame keeps the
				 * overlay; the scene appears one logic tick later. */
				static const std::shared_ptr< Scene > NoScene{};

				const auto & frameScene = ( activeScene != nullptr && !activeScene->hasPublishedStateForRendering() ) ? NoScene : activeScene;

				m_graphicsRenderer.renderFrame(frameScene, m_overlayManager, editorPtr);

				/* The frame scope ends with the shared lock: past this point the pointer
				 * would outlive the guarantee. */
				m_frameScene = nullptr;
			}, false);

			/* NOTE: Consume one frame from the on-demand budget. Harmless while the gate is bypassed. */
			if ( m_pendingFrames.load(std::memory_order_relaxed) > 0 )
			{
				m_pendingFrames.fetch_sub(1, std::memory_order_relaxed);
			}

			frames++;

			/* NOTE: Without an active scene, a Continuous loop draws the overlay only and nothing paces it (a mailbox
			 * present never blocks): an absolute deadline per period (updateNoScenePacing()), never an accumulated
			 * sleep. A frame that ended past its deadline does not sleep: the deadline restarts from now. ⚠️ With a
			 * blocking present (FIFO) every frame ends a hair late, and the former restart at now + period slept a
			 * whole period ON TOP of the vertical-sync wait (Intel, FIFO only, 165 Hz: 64.5 FPS; Windows peer
			 * 2026-10-14). A BLOCKING present (FIFO) already paces the loop at the display rate: pacing on top of it
			 * only cost vblanks (Intel, FIFO only, 165 Hz: 128-130 FPS paced against 146-150 unpaced), so it stands
			 * down there (owner decision 2026-10-14, option (a)). */
			if ( m_renderingMode == RenderingMode::Continuous && !m_sceneManager.hasActiveScene() && !m_graphicsRenderer.isPresentBlocking() )
			{
				if ( const std::chrono::nanoseconds period{m_noScenePeriodNS.load()}; period.count() > 0 )
				{
					const auto now = std::chrono::steady_clock::now();

					nextNoSceneFrame += period;

					if ( nextNoSceneFrame <= now )
					{
						nextNoSceneFrame = now;
					}
					else
					{
						std::this_thread::sleep_until(nextNoSceneFrame);
					}
				}
			}
			else
			{
				nextNoSceneFrame = {};
			}
		}

		/* NOTE: Wait until the device has finished all his pending work. */
		m_graphicsRenderer.device()->waitIdle("Core::renderingTask()");

		Tracer::success(ClassId, "[THREAD] Rendering process terminated successfully !");

		TraceInfo{ClassId} <<
			"The rendering produced " << frames << " frames." "\n"
			"Pipelines statistics : " << m_graphicsRenderer.pipelineBuiltCount() << " built during, " << m_graphicsRenderer.pipelineReusedCount() << " were re-used." "\n"
			"Programs statistics : " << m_graphicsRenderer.programBuiltCount() << " built during, " << m_graphicsRenderer.programsReusedCount() << " were re-used.";
	}

	void
	Core::updateNoScenePacing () noexcept
	{
		/* NOTE: Core/Video/FrameRateLimit is the renderer's software limiter, which caps every frame, scene or not.
		 * Pacing on top of it applied the limit twice (30 set: 15 FPS on NVIDIA, 11 on Intel; Windows peer
		 * 2026-10-14): the loop's own pace stands down. */
		if ( m_graphicsRenderer.isSoftwareFrameLimiterEnabled() )
		{
			if ( m_noScenePeriodNS.exchange(0) != 0 )
			{
				TraceInfo{ClassId} << "Without an active scene, the Continuous rendering loop is paced by the frame rate limiter.";
			}

			return;
		}

		int64_t rateHz = 0;

		if ( !m_window.isWindowLessMode() )
		{
			/* NOTE: The monitor holding the window's center, the primary one otherwise. */
			const auto & state = m_window.state();
			const auto centerX = static_cast< int64_t >(state.windowXPosition) + (state.windowWidth / 2);
			const auto centerY = static_cast< int64_t >(state.windowYPosition) + (state.windowHeight / 2);

			for ( const auto & monitor : m_window.monitorDevices() )
			{
				const auto inside =
					centerX >= monitor.positionX && centerX < static_cast< int64_t >(monitor.positionX) + monitor.currentResolutionX &&
					centerY >= monitor.positionY && centerY < static_cast< int64_t >(monitor.positionY) + monitor.currentResolutionY;

				if ( inside && monitor.refreshRate > 0 )
				{
					rateHz = monitor.refreshRate;

					break;
				}

				if ( monitor.primary && monitor.refreshRate > 0 )
				{
					rateHz = monitor.refreshRate;
				}
			}
		}

		if ( rateHz <= 0 )
		{
			rateHz = 60;
		}

		const auto periodNS = static_cast< int64_t >(1'000'000'000) / rateHz;

		if ( m_noScenePeriodNS.exchange(periodNS) != periodNS )
		{
			TraceInfo{ClassId} << "Without an active scene, the Continuous rendering loop is paced at " << rateHz << " Hz (by the present itself when it blocks).";
		}
	}

	void
	Core::onWindowChanged () noexcept
	{
		/* NOTE: The window may have moved to a monitor with another refresh rate. */
		this->updateNoScenePacing();

		if ( !m_overlayManager.onWindowResized() )
		{
			Tracer::error(ClassId, "Unable to resize the overlay manager!");
		}

		this->onCoreSurfaceRefreshed();

		if ( m_graphicsRenderer.recorder().isRecording() )
		{
			TraceInfo{ClassId} << "Stopping recording due to framebuffer resize.";

			this->stopAudioVideoRecording();
		}

		/* NOTE: The surface was recreated (resize, scale change): force a redraw so the new
		 * framebuffer is repainted when the engine draws on demand. */
		this->requestRedraw();

		this->notify(SurfaceRefreshed);
	}

	void
	Core::updatePointerScaling () noexcept
	{
		/* NOTE: Decide whether the cursor must be scaled to physical pixels. Some windowing systems
		 * report it in logical/DIP coordinates, which would mismatch the physical framebuffer
		 * dimensions used by the overlay hit-testing (Overlay::Surface::isBelowPoint / isEventBlocked).
		 *  - macOS: cursor in screen points (DIP) -> always scale.
		 *  - Linux/Wayland: GLFW reports logical surface coordinates (fractional-scale aware) -> scale.
		 *  - Linux/X11, Windows: cursor already in physical pixels -> no scaling. */
		bool requiresScaling = false;

		if constexpr ( IsMacOS )
		{
			requiresScaling = true;
		}

		if constexpr ( IsLinux )
		{
			requiresScaling = PlatformManager::isUsingWayland();
		}

		if ( requiresScaling )
		{
			/* NOTE: Use the surface content scale (glfwGetWindowContentScale), i.e. the same factor the
			 * framebuffer uses (1.5 for a 150% fractional scale) - NOT the per-monitor integer scale. */
			m_inputManager.enablePointerScaling(static_cast< double >(m_window.state().contentXScale), static_cast< double >(m_window.state().contentYScale));
		}
		else
		{
			m_inputManager.disablePointerScaling();
		}
	}

	int
	Core::run () noexcept
	{
		switch ( m_startupMode )
		{
			case StartupMode::Error :
				Tracer::fatal(ClassId, "Engine startup has been aborted by the core constructor !");

				return EXIT_FAILURE;

			case StartupMode::ToolsMode :
				return this->executeToolsMode();

			case StartupMode::Continue :
				/* NOTE: From here on a termination signal is kept for the main loop, whose first cycle makes a clean system stop of
				 * it (requestSystemStop()): a start-up under way is finished, then stopped. Left to the handlers of an
				 * application embedding CEF (CefInitialize(), before run()), SIGHUP and SIGINT were lost, and SIGTERM ended the
				 * process without any shutdown. The tools mode has no main loop: its signals are left alone. */
				m_terminationSignals.emplace();

				/* NOTE: Let the application stop the run. */
				if ( this->onBeforeCoreSecondaryServicesInitialization() )
				{
					m_terminationSignals.reset();

					return this->terminate();
				}

				/* NOTE: Finish the core initialization with secondary services. */
				if ( !this->initializeCoreLevel() )
				{
					/* NOTE: No main loop will take a signal anymore: the previous handlers come back, before a dialog that waits
					 * for a person. One caught until now is taken by tellStartupRefusal(). */
					m_terminationSignals.reset();

					/* NOTE: A startup refused for the graphics hardware or its driver is TOLD to the user (owner decision
					 * 2026-10-15): the application's hook, else a native dialog; then a dedicated exit code. */
					const auto refusal = this->diagnoseStartupRefusal();

					if ( refusal.has_value() )
					{
						this->tellStartupRefusal(*refusal);
					}

					/* NOTE: The secondary services that started before the failing one are registered in
					 * m_secondaryServicesEnabled: terminate() releases them in reverse order (the destructor only knew
					 * the primary ones — Ave Robustus II, H1). */
					static_cast< void >(this->terminate());

					if ( !refusal.has_value() )
					{
						return EXIT_FAILURE;
					}

					return refusal->cause == StartupRefusal::Cause::NoDisplay ? NoDisplayExitCode : IncompatibleSystemExitCode;
				}

				Tracer::success(ClassId, "Engine at application level initialized !");

				m_isMainLoopRunning = true;

				break;
		}

		/* NOTE: Before the rendering loop starts: its pace while no scene is active. */
		this->updateNoScenePacing();

		/* NOTE: Create the logic loop and the rendering loop into threads
		 * automatically joined at the end of this function. */
		Thread logicsThread;
		Thread renderingThread;

		/* NOTE: Both loops follow the Core's own stop source (m_loopsStop), so a stop() that came before this point ends them
		 * at once. */
		const auto loopsStarted =
			logicsThread.start([this, stopToken = m_loopsStop.get_token()] { this->logicsTask(stopToken); }) &&
			renderingThread.start([this, stopToken = m_loopsStop.get_token()] { this->renderingTask(stopToken); });

		if ( !loopsStarted )
		{
			/* The system refused a thread (Base::Thread traced why): a clean start-up failure (owner policy,
			 * 2026-10-07). stop() lowers the loop flags, so the thread that did start ends and is joined below. */
			Tracer::fatal(ClassId, "The system refused to start the logics or the rendering thread ! Exiting ...");

			this->stop(EXIT_FAILURE);
		}
		else
		{
			Tracer::success(ClassId, "Core level execution started !");

			/* Launch the application level. */
			if ( this->onCoreStarted(m_primaryServices.arguments(), m_primaryServices.settings()) )
			{
				Tracer::success(ClassId, "The application successfully started.");

				/* Dispatch the entering in main loop event,
				 * first by sending the event,
				 * then directly to the sub application. */
				this->notify(EnteringMainLoop);
			}
			else
			{
				Tracer::fatal(ClassId, "The application failed to start ! Exiting ...");

				/* NOTE: A failed start is a failed run: without the code, the process would exit with success. */
				this->stop(EXIT_FAILURE);
			}
		}

		auto lastTop = std::chrono::steady_clock::now();

		/* NOTE: Taken back from any library the application started meanwhile. The previous handlers come back after the main
		 * loop. */
		if ( m_terminationSignals.has_value() )
		{
			m_terminationSignals->reinstall();
		}

		/* NOTE: This is the engine main loop. */
		while ( m_isMainLoopRunning )
		{
			/* EventInput: Update user events.
			 * DirectInput: Copy the state of every input device to use it in the engine cycle.
			 * NOTE: The regular timeout is bounded by a pending scheduleMainLoopCycle() deadline. */
			m_inputManager.waitSystemEvents(this->mainLoopWaitTimeout());

			if constexpr ( FaultInjectionEnabled )
			{
				this->injectRuntimeFailure();
			}

			/* NOTE: Check if the graphics render do not have a problem (a lost device, or a swap-chain the renderer gave up
			 * recreating). */
			if ( m_graphicsRenderer.usable() && !m_graphicsRenderer.isDeviceLost() && !m_graphicsRenderer.isSwapChainGivenUp() )
			{
				/* NOTE: Must be done on the main thread. */
				if ( m_windowChanged.exchange(false) )
				{
					this->onWindowChanged();
				}
			}
			else if ( m_graphicsRenderer.isSwapChainGivenUpForVideoMemory() && !m_graphicsRenderer.isDeviceLost() )
			{
				/* ... If the video memory is exhausted, the user is told, then we stop at once (one-shot). */
				this->stopOnVideoMemoryExhaustion();
			}
			else
			{
				/* ... If so, we stop at once (one-shot), letting the user application save its data. */
				this->stopOnDeviceLoss();
			}

			/* NOTE: A termination signal (SIGTERM, SIGHUP, SIGINT) caught since the last cycle: a system stop. */
			if ( m_terminationSignals.has_value() )
			{
				if ( const auto * signalName = PlatformSpecific::TerminationSignalCatcher::takePendingSignalName(); signalName != nullptr )
				{
					this->requestSystemStop(signalName);
				}
			}

			this->checkSystemStopDeadline();

			this->executeMainLoopCycle();

			/* NOTE: The pause is a STATE of this loop, never a loop of its own (owner decision 2026-12-22): whatever is served
			 * above — the window, the signals, the consoles, a stop and its deadline, a lost device — is served while paused
			 * too. The logic and rendering threads idle on the flag by themselves; the scene's timers are told here. */
			this->updateSceneTimersPause();

			/* NOTE: A paused engine draws on demand: a frame rate would mean nothing. */
			if ( m_enableStatistics && !m_paused )
			{
				auto currentTime = std::chrono::steady_clock::now();

				if ( auto elapsedTime = currentTime - lastTop; elapsedTime >= std::chrono::seconds(1) )
				{
					const auto & stats = m_graphicsRenderer.statistics();

					TraceInfo{ClassId} << "[TIME:" << std::setw(5) << std::setfill(' ') << std::right << Time::elapsedSeconds() << " s]"
						"[FPS:" << std::setw(4) << std::setfill(' ') << std::right << stats.executionsPerSecond() << ", " << std::setw(3) << std::setfill(' ') << std::right << stats.duration() << " ms]"
						"[FPS-AVG: " << std::setw(10) << std::setfill(' ') << std::right << stats.averageExecutionsPerSecond() << ", " << std::setw(10) << std::setfill(' ') << std::right << stats.averageDuration() << " ms]";

					lastTop = currentTime;
				}
			}

			if constexpr ( IsDebug )
			{
				if ( !m_coreMessages.empty() )
				{
					this->displayCoreMessages();
				}
			}
		}

		/* NOTE: The previous handlers come back for the teardown (CefShutdown() included). */
		m_terminationSignals.reset();

		/* Dispatch the exiting the main loop event,
		 * first by sending the event,
		 * then directly to the sub application. */
		this->notify(ExitingMainLoop);

		if ( renderingThread.joinable() )
		{
			Tracer::info(ClassId, "Waiting for rendering thread to be joined ...");

			renderingThread.join();
		}

		if ( logicsThread.joinable() )
		{
			Tracer::info(ClassId, "Waiting for core logics thread to be joined ...");

			logicsThread.join();
		}

		/* NOTE: Every thread-pool job that touches an object is OWNED by it (Ave Robustus II, 2026-10-15): its owner stops
		 * and waits for it when it goes. Core neither cancels nor drains the pool for them anymore (the global cancel
		 * flag and the two drains are gone); terminate() stops the resource manager's jobs first. */
		return this->terminate();
	}

	void
	Core::displayCoreMessages () noexcept
	{
		using namespace PlatformSpecific::Desktop::Dialog;

		const auto error = m_coreMessages.front();

		Message dialog{
			"Internal engine message !",
			error,
			ButtonLayout::OK,
			MessageType::Info
		};

		m_coreMessages.pop();

		/* NOTE: The main loop also shows a message while the engine is paused: that pause, and who may lift it, must survive
		 * the dialog. */
		const auto wasPaused = m_paused.load(std::memory_order_acquire);

		if ( !wasPaused )
		{
			this->pause();
		}

		dialog.execute(this->window());

		if ( !wasPaused )
		{
			this->resume();
		}
	}

	void
	Core::toggleRemoteConsoleFromKeyboard () noexcept
	{
		using namespace PlatformSpecific::Desktop::Dialog;

		/* The dialogs are modal and native: the main loop is paused around them exactly like
		 * displayCoreMessages() does. ⚠️ resume() is unconditional, so a pause the user had
		 * deliberately set (the Pause key) must not be lifted on the way out. */
		const auto wasPaused = m_paused.load(std::memory_order_acquire);

		if ( !wasPaused )
		{
			this->pause();
		}

		if ( m_consoleController.isRemoteListenerRunning() )
		{
			const auto endpoint = m_consoleController.remoteListenerEndpoint();

			Message question{
				"Remote console",
				"The remote console is listening on " + endpoint + ".\n\nClose it ? Connected clients will be disconnected.",
				ButtonLayout::YesNo,
				MessageType::Question
			};

			question.execute(this->window());

			if ( question.getUserAnswer() == Answer::Yes )
			{
				m_consoleController.stopRemoteListener();

				TraceInfo{ClassId} << "Remote console closed from the keyboard (was " << endpoint << ").";
			}

			if ( !wasPaused )
			{
				this->resume();
			}

			return;
		}

		std::stringstream prompt;
		prompt <<
			"The remote console is closed.\n\n"
			"Enter the TCP port to listen on, or an address and a port to accept other machines "
			"(e.g. 0.0.0.0:" << m_consoleController.defaultRemoteListenerPort() << ").\n"
			"A bare port listens on " << m_consoleController.defaultRemoteListenerAddress() << " (same host only).\n\n"
			"The console has no authentication: anyone reaching the socket controls the application. "
			"This applies to the current session only, the settings are not changed.";

		TextInput input{
			"Open the remote console",
			prompt.str(),
			InputMode::SingleLine,
			std::to_string(m_consoleController.defaultRemoteListenerPort())
		};

		input.execute(this->window());

		if ( input.hasBeenCanceled() )
		{
			if ( !wasPaused )
			{
				this->resume();
			}

			return;
		}

		std::string address;
		uint16_t port = 0;

		if ( !Console::Controller::parseEndpoint(input.text(), m_consoleController.defaultRemoteListenerAddress(), address, port) )
		{
			Message error{"Remote console", "'" + input.text() + "' is not a valid port nor address:port. The console stays closed.", ButtonLayout::OK, MessageType::Error};
			error.execute(this->window());

			if ( !wasPaused )
			{
				this->resume();
			}

			return;
		}

		if ( m_consoleController.startRemoteListener(address, port) )
		{
			const auto endpoint = m_consoleController.remoteListenerEndpoint();

			TraceSuccess{ClassId} << "Remote console opened from the keyboard on " << endpoint << " (this session only).";

			Message info{"Remote console", "Listening on " + endpoint + ".\n\nExample: python3 tools/remote-console.py --host " + address + " --port " + std::to_string(port) + " \"Core.RendererService.getStatus()\"", ButtonLayout::OK, MessageType::Info};
			info.execute(this->window());
		}
		else
		{
			Message error{"Remote console", "Unable to listen on " + address + ":" + std::to_string(port) + " (port in use, or address not local). See the log.", ButtonLayout::OK, MessageType::Error};
			error.execute(this->window());
		}

		if ( !wasPaused )
		{
			this->resume();
		}
	}

	bool
	Core::initializeBaseLevel () noexcept
	{
		/* The engine serializes floats through the C numeric family (settings, scene files, cache
		 * keys, generated shader code), so it states the numeric locale it needs instead of hoping
		 * nobody changed it: in a comma-decimal locale (fr_BE, fr_FR, de_DE …) every written float
		 * changes format and strtod() stops parsing at the dot. See Base::Locale::enforceNumericC().
		 * ⚠️ This call covers the engine's own bring-up ONLY. A library initialized later can still
		 * change it — CEF is initialized AFTER the engine and Chromium does call
		 * setlocale(LC_ALL, ""), so an application embedding such a library must re-assert it at
		 * that point. */
		if ( Locale::enforceNumericC() )
		{
			TraceWarning{ClassId} << "The C numeric locale was not 'C' when the engine started: something already called setlocale() in this process. Restored, but any float parsed or written before this point may have used a comma as decimal separator.";
		}

		TraceInfo{ClassId} << "\n"
			"Engine	  : " << m_identification.engineId() << "\n"
			"Application : " << m_identification.applicationId() << "\n"
			"Reverse ID  : " << m_identification.applicationReverseId() << "\n";

		/* Registering core help. */
		{
			m_coreHelp.registerArgument("Show this help.", "help", 'h');
			m_coreHelp.registerArgument("Show information about the Core system in terminal.", "show-core-infos");
			m_coreHelp.registerArgument("Show information about the input system in terminal.", "show-input-infos");
			m_coreHelp.registerArgument("Show information about the resource system in terminal.", "show-resources-infos");
			m_coreHelp.registerArgument("Show information about the audio system in terminal.", "show-audio-infos");
			m_coreHelp.registerArgument("Show information about the video system in terminal.", "show-video-infos");
			m_coreHelp.registerArgument("Show information about all systems in terminal.", "show-all-infos");
			m_coreHelp.registerArgument("Disable the window for server version.", "window-less", 'W');
			m_coreHelp.registerArgument("Disable audio layer.", "disable-audio");
			m_coreHelp.registerArgument("Open the remote console for this run only, on 127.0.0.1:PORT; the settings are not written.", "enable-remote-console", 0, {"PORT"});
			m_coreHelp.registerArgument("Start the MCP server for this run only, on 127.0.0.1:PORT; the settings are not written.", "enable-mcp", 0, {"PORT"});
			m_coreHelp.registerArgument("Create the shadow maps readable back for this run: dumpRenderTarget can then dump their depth. A diagnostic: the usage it adds may cost depth compression on some GPUs.", "enable-depth-readback");
			m_coreHelp.registerArgument("Override the Vulkan validation layers for this run only; the settings are neither read nor written. LAYERS is a comma-separated list, an empty value runs without any layer.", "set-vk-layers", 0, {"LAYERS"});
			m_coreHelp.registerArgument("Display only logs which tags appears. TAG is a list of words separated by comma.", "filter-tag", 't', {"TAG"});
			m_coreHelp.registerArgument("Use an existing core settings file at FILE_PATH (writable). The engine stops if it does not exist.", "settings-filepath", 0, {"FILE_PATH"});
			m_coreHelp.registerArgument("Use an existing alternate settings file FILE_NAME in the configuration directory instead of 'settings.json'. The engine stops if it does not exist.", "settings-filename", 0, {"FILE_NAME"});
			m_coreHelp.registerArgument("Disable the generation or the saving of settings files.", "disable-settings-autosave");
			m_coreHelp.registerArgument("Enable log writing.", "enable-log", 'l', {"FILE_PATH"});
			m_coreHelp.registerArgument("Add a custom data directory.", "add-data-directory", 0, {"DIRECTORY_PATH"});
			m_coreHelp.registerArgument("Force the use of a cache directory overriding every others (created if missing; its parent must exist).", "cache-directory", 0, {"DIRECTORY_PATH"});
			m_coreHelp.registerArgument("Force the use of a config directory overriding every others (created if missing; its parent must exist).", "config-directory", 0, {"DIRECTORY_PATH"});
			m_coreHelp.registerArgument("Force the use of a data directory overriding every others.", "data-directory", 0, {"DIRECTORY_PATH"});
			m_coreHelp.registerArgument("Execute a specific tool.", "tools-mode", 't');
			m_coreHelp.registerArgument("List local data that would be wiped (dry run). Settings are preserved.", "wipe-local-data");
			m_coreHelp.registerArgument("Wipe all local data (cache and user data directories). Settings are preserved. The application exits immediately.", "wipe-local-data-confirm");
			m_coreHelp.registerArgument("Backup and reset the settings file. The application exits immediately.", "reset-settings");

			m_coreHelp.registerShortcut("Quit the application.", KeyEscape, ModKeyShift);
			m_coreHelp.registerShortcut("Print the active scene content in console.", KeyF1, ModKeyShift);
			m_coreHelp.registerShortcut("Toggle the physical camera panel (requires ImGui).", KeyF2, ModKeyShift);
			m_coreHelp.registerShortcut("Toggle scene editor mode.", KeyF3, ModKeyShift);
			m_coreHelp.registerShortcut("Reset the window size to defaults.", KeyF4, ModKeyShift);
			m_coreHelp.registerShortcut("Open settings file in text editor.", KeyF5, ModKeyShift);
			m_coreHelp.registerShortcut("Open file explorer to application configuration directory.", KeyF6, ModKeyShift);
			m_coreHelp.registerShortcut("Open file explorer to application cache directory.", KeyF7, ModKeyShift);
			m_coreHelp.registerShortcut("Open file explorer to application user data directory.", KeyF8, ModKeyShift);
			m_coreHelp.registerShortcut("Clean up unused resources from managers.", KeyF9, ModKeyShift);
			m_coreHelp.registerShortcut("Open the remote console (TCP) live on a port asked in a dialog, or close it.", KeyF10, ModKeyShift);
			m_coreHelp.registerShortcut("Toggle the window fullscreen mode.", KeyF11, ModKeyShift);
			m_coreHelp.registerShortcut("Take a screenshot.", KeyF12, ModKeyShift);
			m_coreHelp.registerShortcut("Toggle video recording.", KeyF12, ModKeyShift | ModKeyControl);
			m_coreHelp.registerShortcut("Trigger a RenderDoc frame capture.", KeyC, ModKeyShift);
		}

		if ( m_primaryServices.initialize() )
		{
			Tracer::success(ClassId, "Primary services up !");

			/* We want to know at core level, when something is downloading! */
			this->observe(&m_primaryServices.netManager());
		}
		else
		{
			Tracer::fatal(ClassId, "Unable to initialize primary services !");

			m_startupMode = StartupMode::Error;

			return false;
		}

		/* NOTE: Showing the help is a successful start: the core is valid and the consumer's main() prints
		 * coreHelp() + its own help, then returns without run(). Returning false here made the constructor
		 * quick_exit(2) (std::terminate() on macOS) before anything was printed. */
		if ( m_primaryServices.arguments().isSwitchPresent("-h", "--help") )
		{
			m_showHelp = true;

			return true;
		}

		if ( m_primaryServices.arguments().isSwitchPresent(WipeLocalDataConfirmArg) )
		{
			this->executeWipeLocalData(false);

			m_willNotRun = true;

			return true;
		}

		if ( m_primaryServices.arguments().isSwitchPresent(WipeLocalDataArg) )
		{
			this->executeWipeLocalData(true);

			m_willNotRun = true;

			return true;
		}

		if ( m_primaryServices.arguments().isSwitchPresent(ResetSettingsArg) )
		{
			this->executeResetSettings();

			m_willNotRun = true;

			return true;
		}

		/* NOTE: Per-project settings version guard. The settings file has just been loaded by
		 * m_primaryServices.initialize(); if the project opted in and the file predates the current
		 * engine version, back it up and clear the in-memory store so we keep running on a clean base
		 * (no restart needed, unlike --reset-settings which exits). */
		if ( m_resetSettingsOnNewVersion )
		{
			this->resetSettingsIfOutdated();
		}

		/* Initialize the console. */
		if ( m_consoleController.initialize(m_primaryServicesEnabled) )
		{
			TraceSuccess{ClassId} << m_consoleController.name() << " service up !";

			this->registerToConsole(m_consoleController);

			m_primaryServices.arguments().registerToObject(*this);
			m_primaryServices.fileSystem().registerToObject(*this);
			m_primaryServices.settings().registerToObject(*this);
			m_primaryServices.netManager().registerToObject(*this);
			/* ⚠️ Registered to the console but deliberately NOT observed by Core: unlike a download,
			 * an API response is the business of whoever asked for it, and Core waking on every one
			 * of them would be pure overhead. Consumers observe Net::APIClient themselves. */
			m_primaryServices.apiClient().registerToObject(*this);

			this->observe(&m_consoleController);
		}
		else
		{
			TraceFatal{ClassId} << m_consoleController.name() << " service failed to execute !";

			m_startupMode = StartupMode::Error;

			return false;
		}

		/* Initialize resource manager services. */
		if ( m_resourceManager.initialize(m_primaryServicesEnabled) )
		{
			m_resourceManager.registerToObject(*this);

			TraceSuccess{ClassId} << m_resourceManager.name() << " service up !";
		}
		else
		{
			/* NOTE: Fatal: every service after this one asks it for resources (the renderer's default resources
			 * dereferenced a missing container: a crash found by the startup fault injection, 2026-10-16). */
			TraceFatal{ClassId} << m_resourceManager.name() << " service failed to execute !";

			m_startupMode = StartupMode::Error;

			return false;
		}

		/* Initialize user service. */
		if ( m_user.initialize(m_primaryServicesEnabled) )
		{
			TraceSuccess{ClassId} << m_user.name() << " service up !";
		}
		else
		{
			TraceError{ClassId} << m_user.name() << " service failed to execute !";
		}

		/* Print startup general information. */
		if (
			m_primaryServices.settings().getOrSetDefault< bool >(CoreShowInformationKey, DefaultCoreShowInformation) ||
			m_primaryServices.arguments().isSwitchPresent("--show-all-infos") ||
			m_primaryServices.arguments().isSwitchPresent("--show-core-infos")
		)
		{
			Tracer::info(ClassId, m_primaryServices.information());
		}

		if (
			m_primaryServices.settings().getOrSetDefault< bool >(CoreEnableStatisticsKey, DefaultCoreEnableStatistics) ||
			m_primaryServices.arguments().isSwitchPresent("--show-rendering-stats")
		)
		{
			Tracer::info(ClassId, "Graphics rendering statistics enabled.");

			m_enableStatistics = true;
		}

		/* Checks if we need to execute the engine in tool mode. */
		/* NOTE: The tool name is a VALUE ("-t vulkanInfo", "--tools-mode=vulkanInfo"), which Arguments files as an
		 * argument, never as a switch: the former switch test never entered the mode with a name, and entered it
		 * without one, where the value() below aborted. */
		if ( m_primaryServices.arguments().get(ToolsArg, ToolsLongArg).has_value() )
		{
			m_startupMode = StartupMode::ToolsMode;
		}
		else if ( m_primaryServices.arguments().isSwitchPresent(ToolsArg, ToolsLongArg) )
		{
			TraceError{ClassId} << "The tools mode needs a tool name (" << ToolsArg << " <name> or " << ToolsLongArg << "=<name>) !";
		}

		Tracer::success(ClassId, "*** Core level created ***");

		return true;
	}

	bool
	Core::initializeCoreLevel () noexcept
	{
		/* Initialize platform service (GLFW). */
		if ( m_platformManager.initialize(m_secondaryServicesEnabled) )
		{
			TraceSuccess{ClassId} << m_platformManager.name() << " service up!";
		}
		else
		{
			TraceFatal{ClassId} << m_platformManager.name() << " service failed to execute!";

			m_coreLevelFailure = CoreLevelFailure::Platform;

			return false;
		}

		/* Initialize the Vulkan API, at the version the application targets. */
		m_vulkanInstance.setTargetAPIVersion(this->targetVulkanAPIVersion());

		if ( m_vulkanInstance.initialize(m_secondaryServicesEnabled) )
		{
			TraceSuccess{ClassId} << m_vulkanInstance.name() << " service up!";
		}
		else
		{
			TraceFatal{ClassId} << m_vulkanInstance.name() << " service failed to execute!";

			m_coreLevelFailure = CoreLevelFailure::VulkanInstance;

			return false;
		}

		/* Initialize the handle. */
		if ( m_window.initialize(m_secondaryServicesEnabled) )
		{
			m_window.registerToObject(*this);

			this->observe(&m_window);

			TraceSuccess{ClassId} << m_window.name() << " service up!";
		}
		else
		{
			TraceFatal{ClassId} << m_window.name() << " service failed to execute!";

			m_coreLevelFailure = CoreLevelFailure::Window;

			return false;
		}

		/* Initialization of the input manager. */
		if ( m_inputManager.initialize(m_secondaryServicesEnabled) )
		{
			m_inputManager.registerToObject(*this);

			/* Configure the input manager. */
			m_inputManager.enableKeyboardListening(true);
			m_inputManager.enablePointerListening(true);
			m_inputManager.enableCopyKeyboardState(true);
			m_inputManager.enableCopyPointerState(true);

			/* Adds Core keyboard listener to the input manager. */
			m_coreKeyboardRegistration = m_inputManager.addKeyboardListener(this);

			/* NOTE: Scale the cursor to physical pixels on windowing systems that report it in
			 * logical/DIP coordinates (macOS, Linux/Wayland), so it stays consistent with the
			 * framebuffer dimensions used by the overlay hit-testing. Refreshed on scale changes
			 * via Window::OSRequestsToRescaleContentBy (see onNotification). */
			this->updatePointerScaling();

			this->observe(&m_inputManager);

			TraceSuccess{ClassId} << m_inputManager.name() << " service up!";
		}
		else
		{
			TraceFatal{ClassId} << m_inputManager.name() << " service failed to execute!";

			m_coreLevelFailure = CoreLevelFailure::Input;

			return false;
		}

		/* Initialize graphics renderer. */
		if ( m_graphicsRenderer.initialize(m_secondaryServicesEnabled) )
		{
			m_graphicsRenderer.createDefaultResources(m_resourceManager);
			m_graphicsRenderer.registerToObject(*this);

			this->observe(&m_graphicsRenderer);
			this->observe(&m_graphicsRenderer.shaderManager());

			TraceSuccess{ClassId} << m_graphicsRenderer.name() << " service up!";
		}
		else
		{
			TraceFatal{ClassId} << m_graphicsRenderer.name() << " service failed to execute!";

			m_coreLevelFailure = CoreLevelFailure::GraphicsRenderer;

			return false;
		}

		/* Initialize physics manager. */
		if ( m_physicsManager.initialize(m_secondaryServicesEnabled) )
		{
			TraceSuccess{ClassId} << m_physicsManager.name() << " service up!";
		}
		else
		{
			TraceWarning{ClassId} <<
				m_physicsManager.name() << " service failed to execute!" "\n"
				"No physics acceleration available!";
		}

		/* Initialize audio manager. */
		if ( m_audioManager.initialize(m_secondaryServicesEnabled) )
		{
			m_audioManager.registerToObject(*this);

			this->observe(&m_audioManager.trackMixer());

			TraceSuccess{ClassId} << m_audioManager.name() << " service up!";
		}
		else
		{
			TraceWarning{ClassId} << m_audioManager.name() << " service failed to execute, no audio available!";
		}

		/* Initialize system notification service (OS-level notifications). */
		if ( m_systemNotification.initialize(m_secondaryServicesEnabled) )
		{
			TraceSuccess{ClassId} << m_systemNotification.name() << " service up!";
		}
		else
		{
			TraceWarning{ClassId} << m_systemNotification.name() << " service failed to execute, no system notifications available!";
		}

		/* Initialization of the overlay manager. */
		if ( m_overlayManager.initialize(m_secondaryServicesEnabled) )
		{
			/* NOTE: Observe the overlay manager so its RedrawRequested notifications (any visual
			 * mutation of a screen or surface) drive the on-demand rendering thread. */
			this->observe(&m_overlayManager);

			m_overlayManager.enable(m_inputManager, true);

			TraceSuccess{ClassId} << m_overlayManager.name() << " service up!";

			if ( !m_disableNotifier )
			{
				/* Initialization of the notifier. */
				if ( m_notifier.initialize(m_secondaryServicesEnabled) )
				{
					TraceSuccess{ClassId} << m_notifier.name() << " service up!";
				}
				else
				{
					TraceError{ClassId} << m_notifier.name() << " service failed to execute!";
				}
			}

			/* Initialization of the core screen. */
			if ( !this->initializeCoreScreen() )
			{
				Tracer::warning(ClassId, "Unable to create Core screens for information's and basic functions!");
			}
		}
		else
		{
			TraceFatal{ClassId} << m_overlayManager.name() << " service failed to execute!";

			return false;
		}

		/* Initialize scene manager. */
		if ( m_sceneManager.initialize(m_secondaryServicesEnabled) )
		{
			m_sceneManager.registerToObject(*this);

			this->observe(&m_sceneManager);

			/* Register JSON scene handler on the console controller. */
			m_consoleController.setJsonHandler([this] (const std::string & json, Console::Outputs & outputs) {
				return m_sceneManager.loadSceneFromJson(json, outputs);
			});

			TraceSuccess{ClassId} << m_sceneManager.name() << " service up!";
		}
		else
		{
			TraceError{ClassId} << m_sceneManager.name() << " service failed to execute!";

			return false;
		}

		Tracer::success(ClassId, "Engine at core level initialized ! Now initialization at the application level ...");

		return true;
	}

	bool
	Core::enableUserService (ServiceInterface * userService) noexcept
	{
		if ( !userService->initialize(m_userServiceEnabled) )
		{
			TraceError{ClassId} << userService->name() << " user service failed to execute!";

			return false;
		}

		TraceSuccess{ClassId} << userService->name() << " user service up!";

		return true;
	}

	bool
	Core::initializeCoreScreen () noexcept
	{
#ifdef IMGUI_ENABLED
		const auto screen = m_overlayManager.createImGUIScreen("CoreScreen", []  {
			bool show = true;
			ImGui::ShowDemoWindow(&show);
		});

		screen->setVisibility(false);

		/* PHYSICAL CAMERA panel, toggled with Shift+F2. The camera is the single source of truth
		 * for the photographic behavior of the image — optics, exposure triad, and the effects it
		 * materializes — so a panel bound to it replaces a rebuild for every tweak. The EV100
		 * readout at the bottom is the point: it makes the physics legible while you drag. */
		m_cameraScreen = m_overlayManager.createImGUIScreen("PhysicalCameraScreen", [this] {
			if ( !ImGui::Begin("Physical camera") )
			{
				ImGui::End();

				return;
			}

			/* This callback runs on the RENDER THREAD, inside the frame's shared-scene scope
			 * (Overlay::Manager::render() is called from Renderer::renderFrame(), itself inside
			 * withSharedActiveScene). Re-locking the scene manager here would re-acquire a
			 * shared_mutex this thread already share-owns — UB, and a real deadlock on Windows
			 * SRWLOCK once a writer queues. The frame's scene is read from m_frameScene, the
			 * pointer Core publishes for exactly this scope. */
			[] (Scene * const activeScene) {
				if ( activeScene == nullptr )
				{
					ImGui::TextUnformatted("No active scene.");

					return;
				}

				const auto camera = activeScene->activeCamera();

				if ( camera == nullptr )
				{
					ImGui::TextUnformatted("No active camera.");

					return;
				}

				if ( ImGui::CollapsingHeader("Optics", ImGuiTreeNodeFlags_DefaultOpen) )
				{
					auto focalLength = camera->focalLength();

					if ( ImGui::SliderFloat("Focal length (mm)", &focalLength, 8.0F, 300.0F, "%.0f") )
					{
						camera->setFocalLength(focalLength);
					}

					auto aperture = camera->aperture();

					if ( ImGui::SliderFloat("Aperture (f/N)", &aperture, 1.0F, 32.0F, "f/%.1f") )
					{
						camera->setAperture(aperture);
					}

					auto sensorWidth = camera->sensorWidth();

					if ( ImGui::SliderFloat("Sensor width (mm)", &sensorWidth, 5.5F, 70.0F, "%.1f") )
					{
						camera->setSensorWidth(sensorWidth);
					}

					auto autoFocus = camera->isAutoFocusEnabled();

					if ( ImGui::Checkbox("Auto-focus", &autoFocus) )
					{
						camera->setAutoFocus(autoFocus);
					}

					if ( autoFocus )
					{
						/* The rack-focus position lives on the GPU (1x1 focus history); the
						 * camera-materialized DoF reads it back with framesInFlight frames of
						 * latency. Same frame-scope contract as the metered ISO below. */
						const auto depthOfField = activeScene->postProcessStack() != nullptr ? activeScene->postProcessStack()->cameraDepthOfField() : nullptr;

						if ( depthOfField != nullptr && depthOfField->meteredFocusDistance() > 0.0F )
						{
							ImGui::Text("measured: focus at %.2f m", static_cast< double >(depthOfField->meteredFocusDistance()));
						}
						else
						{
							ImGui::TextDisabled("measuring...");
						}
					}
					else
					{
						auto focusDistance = camera->focusDistance();

						if ( ImGui::SliderFloat("Focus distance (m)", &focusDistance, 0.1F, 200.0F, "%.2f", ImGuiSliderFlags_Logarithmic) )
						{
							camera->setFocusDistance(focusDistance);
						}
					}
				}

				if ( ImGui::CollapsingHeader("Exposure", ImGuiTreeNodeFlags_DefaultOpen) )
				{
					/* Shown as the denominator, the way a shutter speed is actually read. */
					auto shutterDenominator = 1.0F / std::max(camera->shutterSpeed(), 1.0e-6F);

					if ( ImGui::SliderFloat("Shutter (1/x s)", &shutterDenominator, 4.0F, 4000.0F, "1/%.0f", ImGuiSliderFlags_Logarithmic) )
					{
						camera->setShutterSpeed(1.0F / std::max(shutterDenominator, 1.0F));
					}

					auto autoExposure = camera->isAutoExposureEnabled();

					if ( ImGui::Checkbox("Auto-ISO", &autoExposure) )
					{
						camera->setAutoExposure(autoExposure);
					}

					auto sensitivity = camera->sensitivity();

					/* ⚠️ With auto-ISO on, the metering picks the sensitivity on the GPU, so this
					 * slider does NOT show what is in effect — it shows the manual value the panel
					 * would fall back to. The METERED value is displayed below instead, read back
					 * from the adaptation history with framesInFlight frames of latency. */
					ImGui::BeginDisabled(autoExposure);

					if ( ImGui::SliderFloat("ISO", &sensitivity, camera->minSensitivity(), camera->maxSensitivity(), "%.0f", ImGuiSliderFlags_Logarithmic) && !autoExposure )
					{
						camera->setSensitivity(sensitivity);
					}

					ImGui::EndDisabled();

					if ( autoExposure )
					{
						/* The camera-materialized tone mapper owns the metering; the panel draws
						 * on the render thread inside the frame scope, so reading it here is the
						 * documented contract (PostProcessStack::cameraToneMapping()). */
						const auto toneMapping = activeScene->postProcessStack() != nullptr ? activeScene->postProcessStack()->cameraToneMapping() : nullptr;

						if ( toneMapping != nullptr && toneMapping->meteredSensitivity() > 0.0F )
						{
							const auto meteredShutter = toneMapping->meteredShutterSpeed();

							ImGui::Text("metered: ISO %.0f at 1/%.0f s | scene avg %.1f nits", static_cast< double >(toneMapping->meteredSensitivity()), static_cast< double >(meteredShutter > 0.0F ? 1.0F / meteredShutter : 0.0F), static_cast< double >(toneMapping->meteredLuminance()));

							/* Aperture priority: the ISO floor is no longer a bound (the shutter takes over), the
							 * fastest shutter at that floor and the ISO ceiling are. */
							const auto atBrightBound = toneMapping->meteredSensitivity() <= camera->minSensitivity() && meteredShutter <= Scenes::Component::Camera::FastestShutterSpeed * 1.001F;

							if ( atBrightBound || toneMapping->meteredSensitivity() >= camera->maxSensitivity() )
							{
								ImGui::TextDisabled("(saturated at the sensor bound — ISO %.0f-%.0f, fastest shutter 1/%.0f s)", static_cast< double >(camera->minSensitivity()), static_cast< double >(camera->maxSensitivity()), static_cast< double >(1.0F / Scenes::Component::Camera::FastestShutterSpeed));
							}

							/* A GROWING count means the luminance chain is sampling implausible
							 * data every frame — the metering is being held, not measured. This is
							 * a corruption indicator, which is why it is surfaced and not hidden. */
							if ( const auto rejected = toneMapping->meteredRejectedCount(); rejected > 0 )
							{
								ImGui::TextDisabled("(%u metered frame(s) rejected as implausible - held)", rejected);
							}
						}
						else
						{
							ImGui::TextDisabled("metering... — range %.0f-%.0f ISO", static_cast< double >(camera->minSensitivity()), static_cast< double >(camera->maxSensitivity()));
						}
					}

					auto exposureCompensation = camera->exposureCompensation();

					if ( ImGui::SliderFloat("Compensation (EV)", &exposureCompensation, -5.0F, 5.0F, "%+.2f") )
					{
						camera->setExposureCompensation(exposureCompensation);
					}
				}

				if ( ImGui::CollapsingHeader("Photographic effects", ImGuiTreeNodeFlags_DefaultOpen) )
				{
					auto depthOfField = camera->isDepthOfFieldEnabled();

					if ( ImGui::Checkbox("Depth of field", &depthOfField) )
					{
						camera->enableDepthOfField(depthOfField);
					}

					auto motionBlur = camera->isMotionBlurEnabled();

					if ( ImGui::Checkbox("Motion blur", &motionBlur) )
					{
						camera->enableMotionBlur(motionBlur);
					}

					if ( motionBlur )
					{
						/* There is no strength slider by design: the shutter speed above IS the
						 * control, since the smear length is the shutter angle. */
						ImGui::SameLine();
						ImGui::TextDisabled("(length = the shutter speed above)");
					}

					auto HDR = camera->isHDREnabled();

					if ( ImGui::Checkbox("HDR (tone mapping)", &HDR) )
					{
						camera->enableHDR(HDR);
					}

					auto bloom = camera->isBloomEnabled();

					if ( ImGui::Checkbox("Lens glare (bloom)", &bloom) )
					{
						camera->enableBloom(bloom);
					}

					if ( bloom )
					{
						auto threshold = camera->bloomThreshold();

						if ( ImGui::SliderFloat("Glare threshold (nits)", &threshold, 1.0F, 20000.0F, "%.0f", ImGuiSliderFlags_Logarithmic) )
						{
							camera->setBloomThreshold(threshold);
						}

						auto intensity = camera->bloomIntensity();

						/* Physical scattered FRACTION: a clean lens sits at 2-5%, a hazy vintage
						 * one above 10% — 25% is already a heavily veiling glass. */
						if ( ImGui::SliderFloat("Glare intensity", &intensity, 0.0F, 0.25F, "%.3f") )
						{
							camera->setBloomIntensity(intensity);
						}
					}
				}

				/* The readout that makes the model legible: the same APEX equation the tone mapper
				 * uses, so a setting that reads wrong here IS wrong on screen. */
				ImGui::Separator();

				const auto exposureValue = Graphics::Photometry::exposureValue100(camera->aperture(), camera->shutterSpeed(), camera->sensitivity());

				ImGui::Text("EV100 %.2f   exposure %.3e", static_cast< double >(exposureValue), static_cast< double >(Graphics::Photometry::exposureFromValue100(exposureValue)));

				if ( camera->isAutoExposureEnabled() )
				{
					ImGui::TextDisabled("(computed at the manual ISO above — the metered one differs)");
				}
				ImGui::TextDisabled("sunlit 100000 lx ~ EV15 | overcast ~ EV12 | lit interior ~ EV7");
			}(m_frameScene);

			ImGui::End();
		});

		if ( m_cameraScreen != nullptr )
		{
			m_cameraScreen->setVisibility(false);
		}

		/* SCENE EDITOR panel: whatever Scenes::Editor::Manager::setPanel() holds (the engine's default one unless the
		 * application replaced or removed it), shown while the editor is active (see the render loop). */
		m_editorScreen = m_overlayManager.createImGUIScreen("SceneEditorScreen", [this] {
			m_sceneManager.editorManager().drawPanel();
		});

		if ( m_editorScreen != nullptr )
		{
			m_editorScreen->setVisibility(false);
		}
#else
		const auto screen = m_overlayManager.createScreen("CoreScreen", false, false);
#endif

		return screen != nullptr;
	}

	void
	Core::pause () noexcept
	{
		/* NOTE: A pause asked for is the caller's, even over the window's: the window does not lift it any more. */
		m_pausedByWindow = false;

		if ( m_paused )
		{
			return;
		}

		this->onCorePaused();

		/* Dispatch the pause event,
		 * first by sending the event,
		 * then directly to the sub application. */
		this->notify(ExecutionPaused);

		/* Pause the core engine last. */
		m_paused = true;

		/* NOTE: From here on the engine draws on demand: the picture of the pause, with what it changed (an overlay shown by
		 * onCorePaused()). */
		this->requestRedraw();
	}

	void
	Core::resume () noexcept
	{
		m_pausedByWindow = false;

		if ( !m_paused )
		{
			return;
		}

		/* Pause the core engine first. */
		m_paused = false;

		this->onCoreResumed();

		/* Dispatch the resume event,
		 * first by sending the event,
		 * then directly to the sub application. */
		this->notify(ExecutionResumed);
	}

	void
	Core::scheduleMainLoopCycle (int64_t delayMS) noexcept
	{
		const auto dueTimeMS = Base::Time::elapsedMilliseconds() + std::max< int64_t >(delayMS, 0);

		/* NOTE: Contract — a new request replaces any pending one (last call wins). */
		m_scheduledCycleDueTimeMS.store(dueTimeMS, std::memory_order_release);

		if ( delayMS <= 0 )
		{
			/* NOTE: Immediate request — wake the main loop, which may be blocked in
			 * waitSystemEvents() for up to 1/mainLoopFrequencyHz() seconds. */
			Input::Manager::wakeUpEventsLoop();
		}
	}

	void
	Core::recordShaderCompilationFailure (const std::string & shaderIdentifier, const std::string & sourceCode) noexcept
	{
		auto refused = false;

		{
			const Base::MutexLock lock{m_pendingShaderFailuresAccess};

			if ( m_pendingShaderFailures.size() >= MaxPendingShaderFailures )
			{
				refused = true;
			}
			else
			{
				m_pendingShaderFailures.emplace_back(shaderIdentifier, sourceCode);
			}
		}

		if ( refused )
		{
			/* NOTE: Traced outside the lock. The annotated source is already in the log (Saphir::ShaderManager). */
			TraceWarning{ClassId} << MaxPendingShaderFailures << " shader compilation failures already wait for the main loop: the one of '" << shaderIdentifier << "' is not handed to the application.";

			return;
		}

		/* The main loop may be waiting for a system event. */
		Input::Manager::wakeUpEventsLoop();
	}

	void
	Core::dispatchShaderCompilationFailures () noexcept
	{
		std::vector< std::pair< std::string, std::string > > failures;

		{
			const Base::MutexLock lock{m_pendingShaderFailuresAccess};

			if ( m_pendingShaderFailures.empty() )
			{
				return;
			}

			failures.swap(m_pendingShaderFailures);
		}

		/* NOTE: Outside the lock: the hook is the application's code. */
		for ( const auto & [shaderIdentifier, sourceCode] : failures )
		{
			this->onCoreShaderCompilationFailed(shaderIdentifier, sourceCode);
		}
	}

	void
	Core::executeMainLoopCycle () noexcept
	{
		/* Let the console execute pending remote commands. */
		m_consoleController.poll();

		/* Emit the download lifecycle notifications on this thread, whatever thread finished the transfers. */
		m_primaryServices.netManager().dispatchCompleted();

		/* Same contract for the API client: the observers run HERE, on the main thread, whatever
		 * worker completed the exchange. */
		m_primaryServices.apiClient().dispatchCompleted();

		/* And for the shader compilation failures: the application's hook runs HERE, whatever thread compiled. */
		this->dispatchShaderCompilationFailures();

		/* What the last purge had to leave (a resource still loading when its scene was deleted): unloaded once nobody uses it. */
		m_resourceManager.unloadSurvivors();

		/* NOTE: External cycle-scheduling contract (scheduleMainLoopCycle()): the cycle
		 * about to run satisfies a due request. CAS — if a fresher request landed
		 * concurrently, keep its deadline. */
		auto dueTimeMS = m_scheduledCycleDueTimeMS.load(std::memory_order_acquire);

		if ( dueTimeMS != MainLoopCycleNotScheduled && Base::Time::elapsedMilliseconds() >= dueTimeMS )
		{
			m_scheduledCycleDueTimeMS.compare_exchange_strong(dueTimeMS, MainLoopCycleNotScheduled, std::memory_order_acq_rel);
		}

		/* Let the child class get the call event from the main loop. */
		this->onCoreMainLoopCycle();
	}

	void
	Core::updateSceneTimersPause () noexcept
	{
		if ( m_paused )
		{
			/* NOTE: At every cycle, on timers already stopped too: a scene that becomes active during the pause is stopped as
			 * well. The exclusive access waits for the logic cycle under way, whose new timers are stopped with the others. */
			m_sceneManager.withExclusiveActiveScene([] (const auto & activeScene) {
				activeScene->pauseTimers();
			}, true);

			m_sceneTimersPaused = true;
		}
		else if ( m_sceneTimersPaused )
		{
			m_sceneManager.withExclusiveActiveScene([] (const auto & activeScene) {
				activeScene->resumeTimers();
			}, true);

			m_sceneTimersPaused = false;
		}
	}

	double
	Core::mainLoopWaitTimeout () const noexcept
	{
		const auto dueTimeMS = m_scheduledCycleDueTimeMS.load(std::memory_order_acquire);

		if ( dueTimeMS == MainLoopCycleNotScheduled )
		{
			return m_mainLoopEventTimeoutSeconds;
		}

		/* NOTE: glfwWaitEventsTimeout() requires a strictly positive timeout; an already
		 * due deadline degenerates to a minimal wait so the loop keeps draining OS events. */
		constexpr auto MinimalWaitSeconds{0.001};

		const auto remainingSeconds = std::max(static_cast< double >(dueTimeMS - Base::Time::elapsedMilliseconds()) * 0.001, MinimalWaitSeconds);

		return std::min(m_mainLoopEventTimeoutSeconds, remainingSeconds);
	}

	void
	Core::stop (int userExitCode) noexcept
	{
		this->requestStop(userExitCode, StopOrigin::User);
	}

	void
	Core::requestStop (int userExitCode, StopOrigin origin) noexcept
	{
		using namespace PlatformSpecific::Desktop::Dialog;

		/* NOTE: Re-entrancy guard. The force-quit dialog below runs a modal loop that keeps pumping the window events
		 * (the zenity wait on Linux, the MessageBox loop on Windows): a close request arriving meanwhile — the user
		 * clicking the close button again, the desktop's own "not responding" handling — re-entered stop() and stacked
		 * another dialog, then another ("Wait More" / "Force Quit" in a loop). One question at a time: the open dialog
		 * already answers it. */
		if ( m_forceQuitDialogOpen )
		{
			return;
		}

		/* Save the user exit code. */
		m_userExitCode = userExitCode;

		/* Ask the user-application if it agrees to stop. */
		if ( !this->onBeforeCoreStop() )
		{
			/* NOTE: A stop requested by the system is not a user's close: no veto counting, no force-quit dialog — the
			 * deadline of requestSystemStop() decides (checkSystemStopDeadline()). */
			if ( m_systemStopDeadline.has_value() )
			{
				return;
			}

			m_stopVetoCount++;

			const auto now = std::chrono::steady_clock::now();

			if ( !m_firstStopVetoTime.has_value() )
			{
				m_firstStopVetoTime = now;
			}

			/* NOTE: A request of the console or of an MCP client never opens the dialog (owner decision 2026-12-10): the
			 * dialog is modal on the main thread, which also serves the console and the MCP server, so the caller hung
			 * until the user answered a question it had raised. Its force-quit is its own: forceStopFromConsole(). The
			 * veto still counts toward the dialog of the user's next close request. */
			if ( origin == StopOrigin::Console )
			{
				return;
			}

			/* Below the threshold: just defer. NOTE: Attempts AND time (ForceQuitMinimumDelay): clicks in a row on the
			 * close button while the application saves, or while its interface is frozen, no longer open the dialog
			 * within a few seconds. */
			if ( m_stopVetoCount < MaxStopVetoCount || now - m_firstStopVetoTime.value() < ForceQuitMinimumDelay )
			{
				return;
			}

			/* Threshold reached: ask the user whether to force-quit. */
			CustomMessage dialog{
				"Application not responding",
				"The application is not responding to the close request." "\n\n"
				"Do you want to force quit, or keep waiting?",
				ButtonLabels{"Force Quit", "Wait More"},
				MessageType::Question
			};

			m_forceQuitDialogOpen = true;

			dialog.execute(m_window, false);

			m_forceQuitDialogOpen = false;

			/* Index 0 = "Force Quit". Anything else (1 = "Wait More", -1 = dismissed) keeps waiting. */
			if ( dialog.getClickedButtonIndex() != 0 )
			{
				/* NOTE: "Wait More" grants a NEW grace period: without the reset, the counter stayed at the threshold and
				 * the very next close request popped the dialog again at once. */
				m_stopVetoCount = 0;
				m_firstStopVetoTime.reset();

				return;
			}

			/* NOTE: Go for a force quit! */
			this->setAppReadyToQuit(ForceQuitExitCode);

			/* NOTE: Don't care of the return here, we proceed to full termination. */
			(void) this->onBeforeCoreStop();
		}

		this->proceedStop();
	}

	std::optional< std::chrono::seconds >
	Core::forceStopFromConsole () noexcept
	{
		if ( !m_firstStopVetoTime.has_value() )
		{
			return std::nullopt;
		}

		const auto elapsed = std::chrono::duration_cast< std::chrono::seconds >(std::chrono::steady_clock::now() - m_firstStopVetoTime.value());

		if ( elapsed < ForceQuitMinimumDelay )
		{
			return ForceQuitMinimumDelay - elapsed;
		}

		TraceWarning{ClassId} << "A quit is forced from the console " << elapsed.count() << " s after the application refused it.";

		/* NOTE: The same ending as "Force Quit" in the dialog of requestStop(). */
		this->setAppReadyToQuit(ForceQuitExitCode);

		(void) this->onBeforeCoreStop();

		this->proceedStop();

		return std::chrono::seconds{0};
	}

	void
	Core::proceedStop () noexcept
	{
		TraceInfo{ClassId} << "\n"
			"**************************************************************" "\n"
			"   Engine is about to stop (User exit code: " << m_userExitCode << ") !   " "\n" "**************************************************************" "\n";

		/* Dispatch the stop event,
		 * first by sending the event,
		 * then directly to the sub application. */
		this->notify(ExecutionStopping);

		if ( m_graphicsRenderer.recorder().isRecording() )
		{
			this->stopAudioVideoRecording();
		}

		/* Stopping the logics and rendering threads: their stop token (it also wakes the rendering thread idling on the
		 * on-demand condition, which then exits at once instead of waiting the timeout). */
		m_loopsStop.request_stop();

		/* Stopping the main loop. */
		m_isMainLoopRunning = false;

		/* Dispatch the stopped event,
		 * first by sending the event,
		 * then directly to the sub application. */
		this->notify(ExecutionStopped);
	}

	void
	Core::requestSystemStop (const char * reason) noexcept
	{
		if ( m_systemStopDeadline.has_value() || !m_isMainLoopRunning )
		{
			return;
		}

		m_systemStopDeadline = std::chrono::steady_clock::now() + SystemStopGracePeriod;

		TraceInfo{ClassId} << "The system requests the stop (" << reason << ") : the application has " << SystemStopGracePeriod.count() << " ms to acknowledge it.";

		/* NOTE: The application is asked as for a normal stop; its veto only lasts until the deadline. */
		this->stop(EXIT_SUCCESS);
	}

	void
	Core::cancelStopRequest () noexcept
	{
		m_stopVetoCount = 0;
		m_firstStopVetoTime.reset();

		/* NOTE: Any pending quit request of the system is answered as refused, a user's one too (macOS: a "Quit" from
		 * the Dock or an AppleScript `quit` is a normal stop, its Apple Event waits for an answer). */
		m_window.cancelQuitRequest();

		if ( !m_systemStopDeadline.has_value() )
		{
			return;
		}

		m_systemStopDeadline.reset();

		Tracer::info(ClassId, "The application cancelled the system stop: it runs on.");
	}

	void
	Core::checkSystemStopDeadline () noexcept
	{
		if ( !m_systemStopDeadline.has_value() || !m_isMainLoopRunning || std::chrono::steady_clock::now() < m_systemStopDeadline.value() )
		{
			return;
		}

		TraceWarning{ClassId} << "The application did not acknowledge the system stop within " << SystemStopGracePeriod.count() << " ms : the stop proceeds.";

		/* NOTE: A normal end of the run (exit code 0): the system ended it, it did not crash. */
		this->setAppReadyToQuit(EXIT_SUCCESS);

		/* NOTE: Its answer no longer matters: it is told the stop is happening, then the stop proceeds. */
		static_cast< void >(this->onBeforeCoreStop());

		this->proceedStop();
	}

	void
	Core::stopOnDeviceLoss () noexcept
	{
		if ( m_deviceLossStopIssued )
		{
			return;
		}

		m_deviceLossStopIssued = true;

		TraceError{ClassId} << "The graphics device is lost or the renderer is no longer usable : the engine stops now (exit code " << DeviceLostExitCode << ").";

		this->setAppReadyToQuit(DeviceLostExitCode);

		/* NOTE: The application's last chance: it saves its data (owner decision 2026-11-11), nothing is shown. */
		this->tellGraphicsFailure(this->diagnoseGraphicsFailure(GraphicsFailure::Cause::DeviceLost));

		/* NOTE: The application cannot refuse: nothing can be drawn anymore. */
		static_cast< void >(this->onBeforeCoreStop());

		this->proceedStop();
	}

	void
	Core::stopOnDisplayLoss () noexcept
	{
		if ( m_deviceLossStopIssued )
		{
			return;
		}

		m_deviceLossStopIssued = true;

		TraceError{ClassId} << "The connection to the display server is lost (on Wayland a compositor protocol error, printed on stderr by libwayland) : the engine stops now (exit code " << DisplayLostExitCode << ").";

		this->setAppReadyToQuit(DisplayLostExitCode);

		/* NOTE: The application's last chance: it saves its data (owner decision 2026-11-11), nothing is shown. */
		this->tellGraphicsFailure(this->diagnoseGraphicsFailure(GraphicsFailure::Cause::DisplayLost));

		/* NOTE: The application cannot refuse: nothing can be shown anymore. */
		static_cast< void >(this->onBeforeCoreStop());

		this->proceedStop();
	}

	void
	Core::stopOnVideoMemoryExhaustion () noexcept
	{
		if ( m_deviceLossStopIssued )
		{
			return;
		}

		m_deviceLossStopIssued = true;

		TraceError{ClassId} << "The video memory is exhausted and the swap-chain cannot be recreated : the engine stops now (exit code " << OutOfVideoMemoryExitCode << ").";

		this->setAppReadyToQuit(OutOfVideoMemoryExitCode);

		/* NOTE: The application's last chance: it saves its data, then tells the user (owner decisions 2026-11-10/11). */
		this->tellGraphicsFailure(this->diagnoseGraphicsFailure(GraphicsFailure::Cause::OutOfVideoMemory));

		/* NOTE: The application cannot refuse: nothing can be drawn anymore. */
		static_cast< void >(this->onBeforeCoreStop());

		this->proceedStop();
	}

	void
	Core::injectRuntimeFailure () noexcept
	{
		static const auto mainLoopStart = std::chrono::steady_clock::now();

		if ( m_runtimeFailureInjected || std::chrono::steady_clock::now() - mainLoopStart < FaultInjection::runtimeFailureDelay() )
		{
			return;
		}

		if ( FaultInjection::swapChainOutOfVideoMemoryInjected() )
		{
			m_runtimeFailureInjected = true;

			Tracer::warning(ClassId, "FAULT INJECTION: the swap-chain is degraded; its recreations fail for lack of video memory.");

			m_graphicsRenderer.setSwapChainDegraded();
		}
		else if ( FaultInjection::deviceLossInjected() )
		{
			m_runtimeFailureInjected = true;

			Tracer::warning(ClassId, "FAULT INJECTION: the engine stops as on a lost graphics device.");

			this->stopOnDeviceLoss();
		}
		else if ( FaultInjection::displayLossInjected() )
		{
			m_runtimeFailureInjected = true;

			Tracer::warning(ClassId, "FAULT INJECTION: the engine stops as on a lost display connection.");

			this->stopOnDisplayLoss();
		}
		else if ( FaultInjection::frameSubmitFailureInjected() )
		{
			m_runtimeFailureInjected = true;

			Tracer::warning(ClassId, "FAULT INJECTION: the main submission of the next frame fails.");

			m_graphicsRenderer.injectFrameSubmitFailure();
		}
	}

	Core::GraphicsFailure
	Core::diagnoseGraphicsFailure (GraphicsFailure::Cause cause) const noexcept
	{
		constexpr uint64_t MiB{1024ULL * 1024ULL};

		GraphicsFailure failure;
		failure.cause = cause;

		const auto & device = m_graphicsRenderer.device();

		if ( device != nullptr )
		{
			const auto & properties = device->physicalDevice()->propertiesVK10();

			failure.deviceName = properties.deviceName;
			failure.sharedMemory = properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU;
		}

		/* NOTE: The two other causes are never shown by the engine; their texts serve an application that wants them. */
		if ( cause == GraphicsFailure::Cause::DeviceLost )
		{
			failure.title = "Graphics card not responding";
			failure.message = "The graphics card stopped responding" + ( failure.deviceName.empty() ? std::string{} : " (" + failure.deviceName + ")" ) + ": the application must close.";

			return failure;
		}

		if ( cause == GraphicsFailure::Cause::DisplayLost )
		{
			failure.title = "Display connection lost";
			failure.message = "The connection to the display was lost: the application must close.";

			return failure;
		}

		failure.title = "Not enough graphics memory";

		if ( device != nullptr )
		{
			for ( const auto & heap : device->memoryBudgets() )
			{
				if ( heap.deviceLocal && heap.size > failure.videoMemoryBytes )
				{
					failure.videoMemoryBytes = heap.size;
					failure.usageBytes = heap.usage;
					failure.budgetBytes = heap.budget;
				}
			}
		}

		std::string named;

		if ( !failure.deviceName.empty() )
		{
			named = " (" + failure.deviceName;

			if ( failure.videoMemoryBytes > 0 )
			{
				named += ", " + std::to_string(failure.videoMemoryBytes / MiB) + " MiB";
			}

			named += ")";
		}

		/* NOTE: An integrated GPU has no memory of its own: its largest device-local heap is the system memory. The
		 * wording mirrors the downstream application's validated text (owner, 2026-11-11), without an application name. */
		failure.message =
			std::string{failure.sharedMemory ? "The graphics memory, shared with the system, is full" : "The graphics card's memory is full"} + named +
			": the application must close. Restart it to continue working. "
			"If this happens again, close other programs that use the graphics card, or contact support.";

		return failure;
	}

	void
	Core::tellGraphicsFailure (const GraphicsFailure & failure) noexcept
	{
		TraceError{ClassId} << failure.title << ": " << failure.message;

		if ( this->onGraphicsFailure(failure) )
		{
			Tracer::info(ClassId, "The application told the user about the graphics failure itself.");

			return;
		}

		/* NOTE: Only the video memory stop is told by the engine (owner decision 2026-11-10); the two others stay silent. */
		if ( failure.cause != GraphicsFailure::Cause::OutOfVideoMemory )
		{
			return;
		}

		/* NOTE: Unparented, like the startup refusal: the window cannot be drawn any more. */
		PlatformSpecific::Desktop::Dialog::Message dialog{failure.title, failure.message, PlatformSpecific::Desktop::Dialog::ButtonLayout::OK, PlatformSpecific::Desktop::Dialog::MessageType::Error};

		static_cast< void >(dialog.execute(m_window, false));
	}

	int
	Core::terminate () noexcept
	{
		uint32_t errors = 0;

		/* NOTE: The one shutdown ordering Core states for the background jobs: the resource manager is terminated after
		 * the renderer and the Vulkan device (a primary service), so it stops its OWN jobs (loads, reloads, release pass)
		 * first, before the services they touch go. Every path ends here once no other thread asks for resources: the
		 * main loop's threads are joined, or never ran. Idempotent. */
		m_resourceManager.stopBackgroundWork();

		/* Terminate user services. */
		for ( auto * userService : std::ranges::reverse_view(m_userServiceEnabled) )
		{
			if ( userService->terminate() )
			{
				TraceSuccess{ClassId} << userService->name() << " user service terminated gracefully!";
			}
			else
			{
				errors++;

				TraceError{ClassId} << userService->name() << " user service failed to terminate properly!";
			}
		}

		m_userServiceEnabled.clear();

		/* NOTE: Release the possible resources held by the user services. */
		m_resourceManager.unloadUnusedResources();

		/* Terminate secondary services. */
		for ( auto * service : std::ranges::reverse_view(m_secondaryServicesEnabled) )
		{
			if ( service->terminate() )
			{
				TraceSuccess{ClassId} << service->name() << " secondary service terminated gracefully!";
			}
			else
			{
				errors++;

				TraceError{ClassId} << service->name() << " secondary service failed to terminate properly!";
			}

			/* NOTE: Release resources after each service terminates.
			 * This is critical to ensure Vulkan resources (with VMA allocations)
			 * are freed before the Device is destroyed by the Instance service. */
			m_resourceManager.unloadUnusedResources();
		}

		m_secondaryServicesEnabled.clear();

		if constexpr ( VulkanTrackingDebugEnabled )
		{
			if ( const auto aliveObjects = AbstractObject::trackedObjects(); !aliveObjects.empty() )
			{
				TraceError{ClassId} << "There is " << aliveObjects.size() << " Vulkan objects not properly destructed !";

				for ( const auto & [address, identifier] : aliveObjects )
				{
					TraceError{ClassId} << "The Vulkan object @" << address << " '" << identifier << "' still alive !";

					errors++;
				}
			}
			else
			{
				TraceInfo{ClassId} << "All Vulkan objects has been released !";
			}
		}

		return errors > 0 ? EXIT_FAILURE : m_userExitCode;
	}

	std::vector< Core::FileOpening >
	Core::openFiles (const std::vector< std::filesystem::path > & filepaths) noexcept
	{
		std::vector< FileOpening > openings;
		openings.reserve(filepaths.size());

		/* NOTE: The only place that tells the user. A failure used to be told on the screen by the stage that met it, and
		 * the answer counted the file as taken: a remote client believed the scene was there (2027-01-01). */
		const auto report = [this, &openings] (FileOpening opening) {
			this->notifyUser(opening.notice);

			openings.emplace_back(std::move(opening));
		};

		std::vector< std::filesystem::path > remainingFilepaths;
		remainingFilepaths.reserve(filepaths.size());

		/* NOTE: Here Core always has the first view on files to consume engine-level content. */
		for ( const auto & filepath : filepaths )
		{
			if ( auto opening = this->openResourceIndex(filepath); opening.has_value() )
			{
				report(std::move(*opening));
			}
			else
			{
				remainingFilepaths.emplace_back(filepath);
			}
		}

		/* NOTE: If all files are used by Core, we stop the operation. */
		if ( remainingFilepaths.empty() )
		{
			return openings;
		}

		/* NOTE: The application overrides the Core default behaviors by
		 * removing every file it consumes from the list. */
		this->onCoreOpenFiles(remainingFilepaths);

		/* NOTE: Core default behaviors on the files left over by the application. */
		for ( const auto & filepath : remainingFilepaths )
		{
			report(this->openWithDefaultBehavior(filepath));
		}

		return openings;
	}

	std::optional< Core::FileOpening >
	Core::openResourceIndex (const std::filesystem::path & filepath) noexcept
	{
		if ( IO::getFileExtension(filepath, true) != "json" )
		{
			return std::nullopt;
		}

		const auto name = quotedFilename(filepath);

		/* NOTE: A JSON (a store index, a scene definition) is read whole: refused above 64 MiB (owner ruling
		 * 2026-10-01), a multi-GB one aborted on the allocation. */
		constexpr std::uintmax_t MaxOpenedJSONBytes{64ULL * 1024 * 1024};

		std::error_code errorCode;

		const auto fileSize = std::filesystem::file_size(filepath, errorCode);

		if ( errorCode )
		{
			TraceError{ClassId} << "The JSON file '" << IO::toU8String(filepath) << "' is unreadable (" << errorCode.message() << "), refused !";

			return FileOpening{.outcome = FileOutcome::Refused, .notice = "Unable to read the file " + name + "."};
		}

		if ( fileSize > MaxOpenedJSONBytes )
		{
			TraceError{ClassId} << "The JSON file '" << IO::toU8String(filepath) << "' is larger than 64 MiB, refused !";

			return FileOpening{.outcome = FileOutcome::Refused, .notice = "The file " + name + " is too large to open: a JSON holds 64 MiB at most."};
		}

		const auto rootCheck = FastJSON::getRootFromFile(filepath, 16, true);

		/* NOTE: jsoncpp's member access aborts on anything but an object (or null). */
		if ( !rootCheck || !rootCheck->isObject() || !rootCheck->isMember(Resources::Manager::StoresKey) )
		{
			return std::nullopt;
		}

		if ( !m_resourceManager.update(*rootCheck) )
		{
			TraceError{ClassId} << "Unable to update the resource stores from the index '" << IO::toU8String(filepath) << "' !";

			return FileOpening{.outcome = FileOutcome::Refused, .notice = "The resource index " + name + " adds no resource: its entries are invalid, or their names already known."};
		}

		return FileOpening{.outcome = FileOutcome::Opened, .notice = "Resource stores updated from " + name + "."};
	}

	Core::FileOpening
	Core::openWithDefaultBehavior (const std::filesystem::path & filepath) noexcept
	{
		static constexpr std::array< std::string_view, 7 > ImageFileExtensions{
			"jpg", "jpeg", "png", "tga", "tif", "tiff", "hdr"
		};

		static constexpr std::array< std::string_view, 12 > AudioFileExtensions{
			"wav", "flac", "ogg", "oga", "opus", "mp3", "aiff", "aif", "au", "caf", "mid", "midi"
		};

		const auto extension = IO::getFileExtension(filepath, true);

		if ( extension == "json" )
		{
			return this->openSceneDefinition(filepath);
		}

		if ( std::ranges::find(ImageFileExtensions, extension) != ImageFileExtensions.cend() )
		{
			return this->openImageViewer(filepath);
		}

		if ( std::ranges::find(AudioFileExtensions, extension) != AudioFileExtensions.cend() )
		{
			return this->openAudioTrack(filepath);
		}

		/* NOTE: The scene loaders decide the composite asset formats themselves. */
		if ( Viewers::ModelViewer::handlesFile(m_sceneManager, filepath) )
		{
			return this->openModelViewer(filepath);
		}

		TraceWarning{ClassId} << "No default behavior to open the file '" << IO::toU8String(filepath) << "' !";

		return {.outcome = FileOutcome::Refused, .notice = "Unable to open the file " + quotedFilename(filepath) + ": no behavior for this kind of file."};
	}

	Core::FileOpening
	Core::openSceneDefinition (const std::filesystem::path & filepath) noexcept
	{
		const auto name = quotedFilename(filepath);
		const auto rootCheck = FastJSON::getRootFromFile(filepath, 16, true);

		if ( !rootCheck )
		{
			TraceError{ClassId} << "The file '" << IO::toU8String(filepath) << "' is not a valid JSON, or is nested deeper than 16 levels !";

			return {.outcome = FileOutcome::Refused, .notice = "Unable to open the file " + name + ": not a valid JSON, or nested deeper than 16 levels."};
		}

		/* NOTE: The rule of every entry. With three keys of its own, this one left aside the scenes of a data store (a
		 * background and a ground, 2027-01-01). */
		if ( !DefinitionResource::describesScene(*rootCheck) )
		{
			TraceError{ClassId} << "The file '" << IO::toU8String(filepath) << "' is no resource index, and describes no scene: it has none of the keys " << DefinitionResource::listSceneKeys() << " !";

			return {.outcome = FileOutcome::Refused, .notice = "Unable to open the file " + name + ": neither a resource index nor a scene definition."};
		}

		auto [scene, definition] = m_sceneManager.loadScene(filepath);

		if ( scene == nullptr )
		{
			TraceError{ClassId} << "Unable to load the scene definition '" << IO::toU8String(filepath) << "' !";

			/* NOTE: A definition that fails to build leaves no scene behind: the name is taken by another scene. */
			if ( definition != nullptr && definition->isLoaded() && m_sceneManager.hasSceneNamed(definition->getSceneName()) )
			{
				return {.outcome = FileOutcome::Refused, .notice = "Unable to load the scene definition " + name + ": a scene named '" + definition->getSceneName() + "' already exists."};
			}

			return {.outcome = FileOutcome::Refused, .notice = "Unable to load the scene definition " + name + "."};
		}

		const auto sceneName = scene->name();

		/* NOTE: Never disturb a regular active scene, the loaded scene stays available. A viewer scene (transient) is
		 * replaced by enableScene(). */
		if ( m_sceneManager.hasActiveScene() && !m_sceneManager.isActiveSceneTransient() )
		{
			return {.outcome = FileOutcome::Opened, .notice = "Scene '" + sceneName + "' loaded. Disable the active scene to enable it."};
		}

		if ( !m_sceneManager.enableScene(scene) )
		{
			TraceError{ClassId} << "Unable to enable the scene '" << sceneName << "' !";

			/* NOTE: A refused file leaves nothing behind, opening it again would answer that the name is taken. The manager
			 * must hold the last reference (deleteScene()). */
			scene.reset();

			static_cast< void >(m_sceneManager.deleteScene(sceneName));

			return {.outcome = FileOutcome::Refused, .notice = "Unable to enable the scene '" + sceneName + "' of the file " + name + "."};
		}

		return {.outcome = FileOutcome::Opened, .notice = "Scene '" + sceneName + "' enabled."};
	}

	Core::FileOpening
	Core::openAudioTrack (const std::filesystem::path & filepath) noexcept
	{
		const auto name = quotedFilename(filepath);

		auto & trackMixer = m_audioManager.trackMixer();

		if ( !trackMixer.usable() )
		{
			TraceWarning{ClassId} << "The track mixer is unavailable to play the file '" << IO::toU8String(filepath) << "' !";

			return {.outcome = FileOutcome::Refused, .notice = "The audio system is unavailable to play the file " + name + "."};
		}

		const auto track = std::make_shared< Audio::MusicResource >(m_resourceManager, "+" + IO::toU8String(filepath.stem()));

		if ( !track->load(filepath) )
		{
			TraceError{ClassId} << "Unable to read the audio file '" << IO::toU8String(filepath) << "' !";

			return {.outcome = FileOutcome::Refused, .notice = "Unable to read the audio file " + name + "."};
		}

		/* NOTE: The playback starts immediately. A track still loading
		 * (e.g. MIDI rendering) starts by itself when the loading finishes. */
		trackMixer.addToPlaylist(track);

		if ( !trackMixer.play(track) )
		{
			TraceError{ClassId} << "Unable to play the audio file '" << IO::toU8String(filepath) << "' !";

			return {.outcome = FileOutcome::Refused, .notice = "Unable to play the audio file " + name + "."};
		}

		return {.outcome = FileOutcome::Opened, .notice = (track->isLoaded() ? "Playing '" : "Loading '") + track->title() + "' ..."};
	}

	std::optional< Core::FileOpening >
	Core::clearStageForViewerScene (const std::filesystem::path & filepath) noexcept
	{
		if ( !m_sceneManager.hasActiveScene() )
		{
			return std::nullopt;
		}

		/* NOTE: A regular active scene is never disturbed by a viewer. */
		if ( !m_sceneManager.isActiveSceneTransient() )
		{
			return FileOpening{.outcome = FileOutcome::Ignored, .notice = "A scene is running, the file " + quotedFilename(filepath) + " was ignored."};
		}

		/* NOTE: An active viewer scene is replaced by the incoming one, which carries the same name: deleted now,
		 * before the incoming scene is created. */
		if ( !m_sceneManager.deleteTransientScene() )
		{
			return FileOpening{.outcome = FileOutcome::Refused, .notice = "Unable to open the file " + quotedFilename(filepath) + ": the previous viewer cannot be closed."};
		}

		return std::nullopt;
	}

	Core::FileOpening
	Core::openImageViewer (const std::filesystem::path & filepath) noexcept
	{
		if ( auto opening = this->clearStageForViewerScene(filepath); opening.has_value() )
		{
			return std::move(*opening);
		}

		const auto name = quotedFilename(filepath);

		Viewers::ImageViewer viewer{m_resourceManager, m_sceneManager};

		auto scene = viewer.createScene(filepath);

		if ( scene == nullptr )
		{
			return {.outcome = FileOutcome::Refused, .notice = "Unable to display the image " + name + "."};
		}

		/* NOTE: A viewer scene is transient: the scene the application enables next replaces it. */
		if ( !m_sceneManager.enableTransientScene(scene) )
		{
			TraceError{ClassId} << "Unable to enable the image viewer scene for '" << IO::toU8String(filepath) << "' !";

			/* NOTE: The manager must hold the last reference (deleteScene()). */
			scene.reset();

			static_cast< void >(m_sceneManager.deleteScene(Viewers::ImageViewer::SceneName));

			return {.outcome = FileOutcome::Refused, .notice = "Unable to display the image " + name + "."};
		}

		return {.outcome = FileOutcome::Opened, .notice = "Viewing " + name + "."};
	}

	Core::FileOpening
	Core::openModelViewer (const std::filesystem::path & filepath) noexcept
	{
		if ( auto opening = this->clearStageForViewerScene(filepath); opening.has_value() )
		{
			return std::move(*opening);
		}

		const auto name = quotedFilename(filepath);

		Viewers::ModelViewer viewer{m_resourceManager, m_sceneManager, m_primaryServices.settings()};

		auto scene = viewer.createScene(filepath);

		if ( scene == nullptr )
		{
			return {.outcome = FileOutcome::Refused, .notice = "Unable to display the model " + name + "."};
		}

		/* NOTE: A viewer scene is transient: the scene the application enables next replaces it. */
		if ( !m_sceneManager.enableTransientScene(scene) )
		{
			TraceError{ClassId} << "Unable to enable the model viewer scene for '" << IO::toU8String(filepath) << "' !";

			/* NOTE: The manager must hold the last reference (deleteScene()). */
			scene.reset();

			static_cast< void >(m_sceneManager.deleteScene(Viewers::ModelViewer::SceneName));

			return {.outcome = FileOutcome::Refused, .notice = "Unable to display the model " + name + "."};
		}

		/* NOTE: The asset was imported at rest (ModelViewer disables the autoplay), so the cycle
		 * starts on its OFF position and the space bar walks from there. */
		m_viewerClipNames = viewer.clipNames();
		m_viewerAnimationIndex = 0;

		if ( m_viewerClipNames.empty() )
		{
			return {.outcome = FileOutcome::Opened, .notice = "Viewing " + name + "."};
		}

		return {.outcome = FileOutcome::Opened, .notice = "Viewing " + name + " (" + std::to_string(m_viewerClipNames.size()) + " animation(s), space bar to cycle)."};
	}

	bool
	Core::cycleViewerAnimation () noexcept
	{
		std::shared_ptr< Scenes::Scene > viewerScene;

		m_sceneManager.withSharedActiveScene([&viewerScene] (const std::shared_ptr< Scenes::Scene > & scene) {
			if ( scene->name() == Viewers::ModelViewer::SceneName )
			{
				viewerScene = scene;
			}
		}, true);

		if ( viewerScene == nullptr )
		{
			return false;
		}

		if ( m_viewerClipNames.empty() )
		{
			this->notifyUser("This model carries no animation.");

			return false;
		}

		/* NOTE: 0 is the rest pose, so the cycle walks 0...N and wraps back to 0. */
		m_viewerAnimationIndex = (m_viewerAnimationIndex + 1) % (m_viewerClipNames.size() + 1);

		Viewers::ModelViewer::applyAnimation(*viewerScene, m_viewerClipNames, m_viewerAnimationIndex);

		this->notifyUser(m_viewerAnimationIndex == 0 ?
			std::string{"Animation: none (rest pose)"} :
			"Animation " + std::to_string(m_viewerAnimationIndex) + '/' + std::to_string(m_viewerClipNames.size()) + ": " + m_viewerClipNames[m_viewerAnimationIndex - 1]);

		return true;
	}

	bool
	Core::resetViewerAnimation () noexcept
	{
		std::shared_ptr< Scenes::Scene > viewerScene;

		m_sceneManager.withSharedActiveScene([&viewerScene] (const std::shared_ptr< Scenes::Scene > & scene) {
			if ( scene->name() == Viewers::ModelViewer::SceneName )
			{
				viewerScene = scene;
			}
		}, true);

		if ( viewerScene == nullptr )
		{
			return false;
		}

		/* An asset with no clip is already at rest and has nothing to apply: that is a success, not
		 * a failure. A caller uses this command as a PRECONDITION ("the pose is now known"), so
		 * answering false here would force it to special-case every static asset. */
		if ( m_viewerClipNames.empty() )
		{
			return true;
		}

		/* Applied unconditionally rather than only when the index has moved: this is a *force*, and
		 * one apply costs nothing next to reasoning about how the index got where it is. */
		m_viewerAnimationIndex = 0;

		Viewers::ModelViewer::applyAnimation(*viewerScene, m_viewerClipNames, m_viewerAnimationIndex);

		/* ⚠️ NO notifyUser() here, and that is the entire point of this function — see the header.
		 * The toast cycleViewerAnimation() draws is burnt into any screenshot taken within the
		 * notifier's lifetime, which is precisely the pollution this command exists to avoid. */

		return true;
	}

	void
	Core::hangExecution (const std::string & command) noexcept
	{
		TraceWarning{ClassId} << "\n\n\n" "******************************************************************\n" "	 Execution has been hung ! Press SPACE-BAR to continue ...	\n" "******************************************************************\n" "\n\n";

		/* Execute a command (Only in debug) */
		if constexpr ( IsDebug )
		{
			const auto subCode = system(command.c_str());

			if ( subCode > 0 )
			{
				TraceWarning{ClassId} << "Command " << command << " exited with code: " << subCode;
			}
		}

		while ( true )
		{
			m_window.waitEvents(0.0);

			if ( glfwGetKey(m_window.handle(), GLFW_KEY_SPACE) == GLFW_PRESS )
			{
				break;
			}
		}
	}

	bool
	Core::onKeyPress (int32_t key, int32_t scancode, int32_t modifiers, bool repeat) noexcept
	{
		/* NOTE: A key may change what a paused engine shows (a view option of the application, a panel). */
		if ( m_paused )
		{
			this->requestRedraw();
		}

		/* NOTE: Pause the engine: a default key, like those of onKeyRelease(). It used to answer in an application that had
		 * refused them, whose interface then froze (owner decision 2026-12-22). */
		if ( !m_preventDefaultKeyBehaviors && !repeat && key == KeyPause )
		{
			if ( m_paused )
			{
				this->resume();
			}
			else
			{
				this->pause();
			}

			return true;
		}

		/* NOTE: Let the user application consume the event. */
		return this->onCoreKeyPress(key, scancode, modifiers, repeat);
	}

	bool
	Core::onKeyRelease (int32_t key, int32_t scancode, int32_t modifiers) noexcept
	{
		/* NOTE: As in onKeyPress(). */
		if ( m_paused )
		{
			this->requestRedraw();
		}

		/* NOTE: When the shift modifiers are pressed,
		 * the core level has the priority to check the key released. */
		if ( isKeyboardModifierPressed(ModKeyShift, modifiers) )
		{
			switch ( key )
			{
				case KeyEscape :
					Tracer::info(ClassId, "Stop requested by the Escape key.");

					this->stop();
					return true;

				/* Direct keys reserved by core. */
				case KeyF1 :
					m_sceneManager.withSharedActiveScene([] (const auto & activeScene) {
						if ( activeScene != nullptr )
						{
							TraceInfo{ClassId} <<
								"Scene '" << activeScene->name() << "' content:" "\n" <<
								"Octree System : " "\n" << activeScene->getSectorSystemStatistics(true) <<
								"Static entities : " "\n" << activeScene->getStaticEntitySystemStatistics(true) <<
								"Node entities : " "\n" << activeScene->getNodeSystemStatistics(true) <<
								"Light set : " "\n" << activeScene->lightSet();
						}
						else
						{
							Tracer::info(ClassId, "No active scene !");
						}
					}, false);
					return true;

				case KeyF2 :
#ifdef IMGUI_ENABLED
					if ( m_cameraScreen != nullptr )
					{
						m_cameraScreen->setVisibility(!m_cameraScreen->isVisible());
					}
#else
					Tracer::info(ClassId, "The physical camera panel requires EMERAUDE_ENABLE_IMGUI.");
#endif
					return true;

				case KeyF3 :
					m_sceneManager.toggleEditorMode();

					return true;

				case KeyF4 :
					if ( !m_window.isFullscreenMode() )
					{
						TraceInfo{ClassId} << "Reset window size to default " << DefaultWindowWidth << "X" << DefaultWindowHeight;

						if ( m_window.resize(DefaultWindowWidth, DefaultWindowHeight) )
						{
							m_window.centerPosition();
						}
					}
					return true;

				case KeyF5 :
				{
					auto & settings = this->primaryServices().settings();

					this->notifyUser("Opening settings file ...");

					/* NOTE: First, disable the settings auto-save to prevent erasing possible changes made by the user. */
					settings.saveAtExit(false);

					PlatformSpecific::Desktop::openTextFile(settings, settings.filepath());
				}
					return true;

				case KeyF6 :
				{
					this->notifyUser("Showing application configuration directory ...");

					PlatformSpecific::Desktop::openFolder(this->primaryServices().fileSystem().configDirectory());
				}
					return true;

				case KeyF7 :
				{
					this->notifyUser("Showing application cache directory ...");

					PlatformSpecific::Desktop::openFolder(this->primaryServices().fileSystem().cacheDirectory());
				}
					return true;

				case KeyF8 :
				{
					this->notifyUser("Showing application user data directory ...");

					PlatformSpecific::Desktop::openFolder(this->primaryServices().fileSystem().userDataDirectory());
				}
					return true;

				case KeyF9 :
				{
					this->notifyUser("Cleaning unused resources ...");

					const auto count = m_resourceManager.unloadUnusedResources();

					TraceInfo{ClassId} << count << " resources cleaned !";
				}
					return true;

				case KeyF10 :
					this->toggleRemoteConsoleFromKeyboard();
					return true;

				case KeyF11 :
				{
					this->notifyUser("Toggling fullscreen mode ...");

					if ( m_window.isFullscreenMode() )
					{
						m_window.switchToWindowedMode();
					}
					else
					{
						m_window.switchToFullscreenMode();
					}
				}

					return true;

				case KeyF12 :
					if ( isKeyboardModifierPressed(ModKeyControl, modifiers) )
					{
						if ( this->rushRecording() )
						{
							this->stopAudioVideoRecording();
						}
						else
						{
							static_cast< void >(this->startAudioVideoRecording());
						}
					}
					else
					{
						this->screenshot();
					}
					return true;

				case KeyC :
					/* cppcheck-suppress knownConditionTrueFalse ; false only in a build without RenderDoc support (the stub). */
					if ( auto & renderDoc = m_vulkanInstance.renderDocCapture(); renderDoc.isAvailable() )
					{
						renderDoc.triggerCapture();

						this->notifyUser("RenderDoc: triggered frame capture.");
					}
					else
					{
						this->notifyUser("RenderDoc not available (not injected).");
					}
					return true;

				case KeyPad1 :
					m_window.setGamma(0.8F);
					return true;

				case KeyPad2 :
					m_window.setGamma(1.0F);
					return true;

				case KeyPad3 :
					m_window.setGamma(1.2F);
					return true;

				default:
					break;
			}
		}

		/* NOTE: Let the child application looks for the key pressed. */
		if ( this->onCoreKeyRelease(key, scancode, modifiers) )
		{
			return true;
		}

		/* NOTE: If the application does not catch any key, we let the core having a default behavior. */
		if ( !m_preventDefaultKeyBehaviors )
		{
			switch ( key )
			{
				case KeyGraveAccent :
					// TODO: Re-enable this method
					//m_console.enable();

					return true;

				case KeyEscape :
					Tracer::info(ClassId, "Stop requested by the Escape key.");

					this->stop();

					return true;

				/* NOTE: Reached only when the application consumed nothing, so a demo binding the space
				 * bar keeps it. The cycle itself is a no-op unless the model viewer is the active scene. */
				case KeySpace :
					return this->cycleViewerAnimation();

				default:
					return false;
			}
		}

		return false;
	}

	bool
	Core::onCharacterType (uint32_t unicode) noexcept
	{
		/* NOTE: Let the user application consume the event. */
		return this->onCoreCharacterType(unicode);
	}

	bool
	Core::screenshot () noexcept
	{
		/* The next presented frame, copied inside that frame (Graphics::FrameCapture). */
		const auto result = m_graphicsRenderer.captureFrames(1, false, std::chrono::seconds{5});

		if ( !result.success || result.files.empty() )
		{
			TraceError{ClassId} << "Unable to take the screenshot: " << result.error;

			return false;
		}

		TraceSuccess{ClassId} << "The screenshot is saved to " << result.files.front();

		return true;
	}

	bool
	Core::startAudioVideoRecording () noexcept
	{
		if ( !m_graphicsRenderer.recorder().usable() && !m_audioManager.recorder().usable() )
		{
			Tracer::warning(ClassId, "No recorder enabled!");

			return false;
		}

		/* Guard: refuse a new rush if the audio recorder is still active from a previous one. */
		if ( m_audioManager.recorder().isRecording() )
		{
			TraceWarning{ClassId} << "Cannot start new recording: audio recorder is still active from previous rush.";

			return false;
		}

		/* Gets the capture directory. */
		const auto captureDirectory = m_primaryServices.fileSystem().userDataDirectory("captures");

		if ( !IO::writable(captureDirectory) )
		{
			TraceError{ClassId} << "Unable to write in captures directory " << captureDirectory << " !";

			return false;
		}

		/* Generate a timestamp-based base name. */
		std::stringstream baseName;
		baseName << std::chrono::duration_cast< std::chrono::seconds >(std::chrono::system_clock::now().time_since_epoch()).count();

		const auto filename = baseName.str();

		if ( m_graphicsRenderer.recorder().usable() )
		{
			if ( m_graphicsRenderer.recorder().startRecording(captureDirectory / IO::u8path(filename + "." + m_graphicsRenderer.recorder().videoFileExtension())) )
			{
				this->notifyUser("Video recording started...");
			}
		}

		if ( m_audioManager.recorder().usable() )
		{
			if ( m_audioManager.recorder().startRecording(captureDirectory / IO::u8path(filename + ".wav")) )
			{
				this->notifyUser("Audio recording started...");
			}
		}

		/* Voice-over: start microphone capture if enabled. */
		auto & settings = m_primaryServices.settings();

		if ( settings.getOrSetDefault< bool >(RushMakerEnableVoiceOverKey, DefaultRushMakerEnableVoiceOver) )
		{
			if ( m_audioManager.externalInput().usable() )
			{
				m_rushVoiceOverPath = captureDirectory / IO::u8path(filename + "-voice.wav");

				if ( m_audioManager.externalInput().start(m_rushVoiceOverPath) )
				{
					TraceSuccess{ClassId} << "Voice-over recording started -> " << m_rushVoiceOverPath;
				}
				else
				{
					TraceError{ClassId} << "Failed to start voice-over recording to " << m_rushVoiceOverPath;

					m_rushVoiceOverPath.clear();
				}
			}
			else
			{
				TraceWarning{ClassId} <<
					"Voice-over is enabled but the audio capture service is not available. "
					"Ensure '" << AudioCaptureEnableKey << "' is set to true in settings to allow microphone access.";
			}
		}

		/* RushMaker: generate the assembly script when video is active. */
		if ( m_graphicsRenderer.recorder().isRecording() )
		{
			const auto hasGameAudio = m_audioManager.recorder().isRecording();
			const auto hasVoiceOver = !m_rushVoiceOverPath.empty();
			const auto audioBitrate = hasGameAudio
				? m_graphicsRenderer.recorder().recommendedAudioBitrate() * m_audioManager.recorder().channelCount() / 2
				: 128U;

			/* Hardware H.265 -> MP4/AAC (the raw elementary stream needs the input
			 * framerate); software VP9/IVF -> WebM/Opus. */
			const std::string videoExtension{m_graphicsRenderer.recorder().videoFileExtension()};
			const auto hardware = videoExtension == "h265";
			const std::string videoInputOptions = hardware ? "-framerate " + std::to_string(m_graphicsRenderer.recorder().targetFramerate()) + " " : "";
			const std::string audioCodec = hardware ? "aac" : "libopus";
			const std::string containerExtension = hardware ? ".mp4" : ".webm";

#if IS_WINDOWS
			const auto scriptPath = captureDirectory / IO::u8path(filename + "_assemble.ps1");
			std::ofstream script{scriptPath};

			if ( script.is_open() )
			{
				/* NOTE: A UTF-8 BOM first: Windows PowerShell 5.1 reads a script without one in the ANSI code page, and the
				 * paths below are UTF-8. */
				script << "\xEF\xBB\xBF";
				script << "# RushMaker - Auto-generated script to assemble the recording.\n";
				script << "# Run this script after stopping the recording.\n";
				script << "Set-Location \"" << Base::IO::toU8String(captureDirectory) << "\"\n";
				script << "ffmpeg.exe " << videoInputOptions << "-i \"" << filename << "." << videoExtension << "\"";

				if ( hasGameAudio && hasVoiceOver )
				{
					script << " -i \"" << filename << ".wav\" -i \"" << filename << "-voice.wav\"";
					script << " -filter_complex \"[1:a][2:a]amix=inputs=2:duration=longest:normalize=0[aout]\"";
					script << " -map 0:v -map \"[aout]\" -c:v copy -c:a " << audioCodec << " -b:a " << audioBitrate << "k";
				}
				else if ( hasGameAudio )
				{
					script << " -i \"" << filename << ".wav\" -c:v copy -c:a " << audioCodec << " -b:a " << audioBitrate << "k";
				}
				else if ( hasVoiceOver )
				{
					script << " -i \"" << filename << "-voice.wav\" -c:v copy -c:a " << audioCodec << " -b:a " << audioBitrate << "k";
				}
				else
				{
					script << " -c:v copy";
				}

				/* Container-level color tags (the VP9 bitstream itself already carries BT.709). */
			script << " -colorspace bt709 -color_primaries bt709 -color_trc bt709";

			script << " \"" << filename << containerExtension << "\"\n";

				TraceSuccess{ClassId} << "RushMaker assemble script written to " << scriptPath;
			}
#else
			const auto scriptPath = captureDirectory / IO::u8path(filename + "_assemble.sh");
			std::ofstream script{scriptPath};

			if ( script.is_open() )
			{
				script << "#!/bin/bash\n";
				script << "# RushMaker - Auto-generated script to assemble the recording.\n";
				script << "# Run this script after stopping the recording.\n";
				script << "cd \"" << Base::IO::toU8String(captureDirectory) << "\"\n";
				script << "ffmpeg " << videoInputOptions << "-i \"" << filename << "." << videoExtension << "\"";

				if ( hasGameAudio && hasVoiceOver )
				{
					script << " -i \"" << filename << ".wav\" -i \"" << filename << "-voice.wav\" \\\n";
					script << "  -filter_complex \"[1:a][2:a]amix=inputs=2:duration=longest:normalize=0[aout]\" \\\n";
					script << "  -map 0:v -map \"[aout]\" -c:v copy -c:a " << audioCodec << " -b:a " << audioBitrate << "k";
				}
				else if ( hasGameAudio )
				{
					script << " -i \"" << filename << ".wav\" -c:v copy -c:a " << audioCodec << " -b:a " << audioBitrate << "k";
				}
				else if ( hasVoiceOver )
				{
					script << " -i \"" << filename << "-voice.wav\" -c:v copy -c:a " << audioCodec << " -b:a " << audioBitrate << "k";
				}
				else
				{
					script << " -c:v copy";
				}

				/* Container-level color tags (the VP9 bitstream itself already carries BT.709). */
			script << " -colorspace bt709 -color_primaries bt709 -color_trc bt709";

			script << " \"" << filename << containerExtension << "\"\n";

				script.close();

				std::error_code permissionError;

				std::filesystem::permissions(scriptPath,
					std::filesystem::perms::owner_exec | std::filesystem::perms::group_exec,
					std::filesystem::perm_options::add, permissionError);

				if ( permissionError )
				{
					TraceWarning{ClassId} << "Unable to make " << scriptPath << " executable (" << Base::IO::systemErrorText(permissionError) << "): run it with 'sh'.";
				}

				TraceSuccess{ClassId} << "RushMaker assemble script written to " << scriptPath;
			}
#endif
		}

		return true;
	}

	bool
	Core::rushRecording () noexcept
	{
		return m_graphicsRenderer.recorder().isRecording() || m_audioManager.recorder().isRecording() || m_audioManager.externalInput().isRecording();
	}

	void
	Core::stopAudioVideoRecording () noexcept
	{
		/* Voice-over: stop streaming capture (finalizes WAV header and closes file). */
		if ( m_audioManager.externalInput().isRecording() )
		{
			m_audioManager.externalInput().stop();

			m_rushVoiceOverPath.clear();
		}

		if ( m_audioManager.recorder().isRecording() )
		{
			m_audioManager.recorder().stopRecording();
		}

		if ( m_graphicsRenderer.recorder().isRecording() )
		{
			m_graphicsRenderer.recorder().stopRecording();
		}

		this->notifyUser("Recording stopped.");
	}

	bool
	Core::dumpFramebuffer () const noexcept
	{
		/* Framebuffer dumping directory. */
		const auto directory = m_primaryServices.fileSystem().userDataDirectory("framebuffer-snapshots");

		if ( !IO::directoryExists(directory) )
		{
			if ( !IO::createDirectory(directory) )
			{
				TraceError{ClassId} << "Unable to create the directory '" << directory << "' !";

				return false;
			}
		}
		else
		{
			if ( !IO::writable(directory) )
			{
				TraceError{ClassId} << "Unable to write into directory '" << directory << "' !";

				return false;
			}
		}

		return true;
	}

	bool
	Core::onNotification (const ObservableTrait * observable, int notificationCode, const Base::Any & data) noexcept
	{
		if ( observable == &m_consoleController )
		{
			if constexpr ( ObserverDebugEnabled )
			{
				TraceInfo{ClassId} << "Receiving an event from '" << Console::Controller::ClassId << "' (code:" << notificationCode << ") ...";
			}

			switch ( notificationCode )
			{
				case Console::Controller::Exit :
					Tracer::info(ClassId, "Stop requested by the console.");

					/* NOTE: The bare built-in `exit` of the console: a console request, no force-quit dialog (requestStop()). */
					this->requestStop(EXIT_SUCCESS, StopOrigin::Console);
					break;

				case Console::Controller::HardExit :
					/* NOTE: Hard cord termination of the program! */
					std::terminate();

				case Console::Controller::StateCommandExecuted :
					/* NOTE: A light moved, a camera set, an entity removed: nothing else tells it to an engine that draws on demand. */
					this->requestRedraw();
					break;

				case Console::Controller::MCPClientsChanged :
					/* NOTE: the outcome of an MCP client operation is the application's to show (its interface). */
					return this->onCoreNotification(observable, notificationCode, data);

				default:
					TraceDebug{ClassId} << "Event #" << notificationCode << " from '" << Console::Controller::ClassId << "' ignored or unknown.";
					break;
			}

			return true;
		}

		if ( observable == &m_primaryServices.netManager() )
		{
			if constexpr ( ObserverDebugEnabled )
			{
				TraceInfo{ClassId} << "Receiving an event from '" << Net::Manager::ClassId << "' (code:" << notificationCode << ") ...";
			}

			switch ( notificationCode )
			{
				case Net::Manager::Unknown :
				case Net::Manager::DownloadingStarted :
				case Net::Manager::FileDownloaded :
				case Net::Manager::DownloadingFinished :
				case Net::Manager::Progress :
					break;

				default:
					TraceDebug{ClassId} << "Event #" << notificationCode << " from '" << Net::Manager::ClassId << "' ignored or unknown.";
					break;
			}

			return true;
		}

		if ( observable == &m_window )
		{
			if constexpr ( ObserverDebugEnabled )
			{
				TraceInfo{ClassId} << "Receiving an event from '" << Window::ClassId << "' (code:" << notificationCode << ") ...";
			}

			switch ( notificationCode )
			{
				case Window::OSNotifiesWindowGetFocus :
				case Window::OSNotifiesWindowVisible :
					/* NOTE: The window lifts the pause it set, never another one: the user's, the application's or a dialog's
					 * must survive a trip to another window (owner decision 2026-12-22). */
					if ( m_pausedByWindow )
					{
						this->resume();
					}

					/* NOTE: The window became visible/focused again: repaint once so a freshly
					 * revealed surface is not left showing a stale image when the engine draws on demand. */
					this->scheduleFrames();
					break;

				case Window::OSNotifiesWindowLostFocus :
				case Window::OSNotifiesWindowHidden :
					if ( m_pausable && !m_paused )
					{
						this->pause();

						m_pausedByWindow = true;
					}
					break;

				/* NOTE: Framebuffer size change — the swap-chain is marked degraded by Renderer::onNotification.
				 * In on-demand rendering the render thread is asleep, so it would never notice the degraded
				 * swap-chain nor recreate it (the WindowContentRefreshed -> onWindowChanged -> requestRedraw
				 * path only fires AFTER a recreation, which never happens). Wake it here so it processes the
				 * resize; onWindowChanged() then re-budgets a redraw at the new size. */
				case Window::OSNotifiesFramebufferResized :
					/* NOTE: Commented for excessive logs. */
					//Tracer::debug(ClassId, "The GLFW API detected a framebuffer content size change.");
					this->requestRedraw();
					break;

				/* NOTE: The window system asks for the content again (X11 without a compositor: an uncovered area
				 * keeps the picture of what covered it). */
				case Window::OSRequestsToRefreshContent :
					this->scheduleFrames();
					break;

				/* NOTE: The surface content scale changed (window moved to a monitor with a different
				 * scale, or a fractional-scale change). Refresh the pointer scaling so cursor coordinates
				 * stay consistent with the framebuffer used by the overlay hit-testing. */
				case Window::OSRequestsToRescaleContentBy :
					this->updatePointerScaling();
					/* NOTE: A scale change also degrades the swap-chain (see Renderer::onNotification):
					 * wake the render thread for the same reason as OSNotifiesFramebufferResized above. */
					this->requestRedraw();
					break;

				case Window::OSRequestsToTerminate :
					Tracer::info(ClassId, "Stop requested by the window system (close request).");

					this->stop();
					break;

				case Window::OSLostDisplayConnection :
					this->stopOnDisplayLoss();
					break;

				case Window::OSRequestsToEndSession :
					this->requestSystemStop("the system asks the application to quit");
					break;

				case Window::OSEndsSession :
					/* NOTE: The process may be killed as soon as this returns: the application records what must survive. */
					this->requestSystemStop("the Windows session ends");

					this->onCoreSessionEnding();
					break;

				default:
					TraceDebug{ClassId} << "Event #" << notificationCode << " from '" << Window::ClassId << "' ignored or unknown.";
					break;
			}

			return true;
		}

		if ( observable == &m_inputManager )
		{
			if constexpr ( ObserverDebugEnabled )
			{
				TraceInfo{ClassId} << "Receiving an event from '" << Input::Manager::ClassId << "' (code:" << notificationCode << ") ...";
			}

			switch ( notificationCode )
			{
				case Input::Manager::DroppedFiles :
				{
					const auto * const filepathsPayload = Base::anyValue< std::vector< std::filesystem::path > >(data, ClassId);

					if ( filepathsPayload == nullptr )
					{
						return true;
					}

					const auto & filepaths = *filepathsPayload;

					/* NOTE: Every file already raised its own notification. */
					static_cast< void >(this->openFiles(filepaths));
				}
					break;

				default:
					TraceDebug{ClassId} << "Event #" << notificationCode << " from '" << Input::Manager::ClassId << "' ignored or unknown.";
					break;
			}

			return true;
		}

		if ( observable == &m_graphicsRenderer )
		{
			if constexpr ( ObserverDebugEnabled )
			{
				TraceInfo{ClassId} << "Receiving an event from '" << Renderer::ClassId << "' (code:" << notificationCode << ") ...";
			}

			switch ( notificationCode )
			{
				case Renderer::WindowContentRefreshed :
					/* NOTE: If the swap-chain has been refreshed, we refresh
					 * the application according to the new framebuffer. */
					m_windowChanged = true;
					break;

				default:
					TraceDebug{ClassId} << "Event #" << notificationCode << " from '" << Renderer::ClassId << "' ignored or unknown.";
					break;
			}

			return true;
		}

		if ( observable == &m_graphicsRenderer.shaderManager() )
		{
			if constexpr ( ObserverDebugEnabled )
			{
				TraceInfo{ClassId} << "Receiving an event from '" << Saphir::ShaderManager::ClassId << "' (code:" << notificationCode << ") ...";
			}

			switch ( notificationCode )
			{
				case Saphir::ShaderManager::ShaderCompilationSucceed :
					if ( const auto * const payload = Base::anyValue< std::string >(data, ClassId) )
					{
						TraceDebug{ClassId}  << "Shader '" << *payload << "' compilation succeeded!";
					}
					break;

				case Saphir::ShaderManager::ShaderCompilationFailed :
				{
					if ( const auto * const payload = Base::anyValue< std::pair< std::string, std::string > >(data, ClassId) )
					{
						const auto & [identifier, sourceCode] = *payload;

						/* NOTE: This notification runs on the thread that compiled the shader (the rendering thread inside its
						 * frame, a build worker): the application's hook runs on the main thread, from the main loop. */
						this->recordShaderCompilationFailure(identifier, sourceCode);
					}
				}
					break;

				case Saphir::ShaderManager::ShaderVersionChanged :
					this->requestRedraw();
					break;

				default:
					TraceDebug{ClassId} << "Event #" << notificationCode << " from '" << Saphir::ShaderManager::ClassId << "' ignored or unknown.";
					break;
			}

			return true;
		}

		if ( observable == &m_audioManager.trackMixer() )
		{
			if constexpr ( ObserverDebugEnabled )
			{
				TraceInfo{ClassId} << "Receiving an event from '" << Audio::TrackMixer::ClassId << "' (code:" << notificationCode << ") ...";
			}

			switch ( notificationCode )
			{
				case Audio::TrackMixer::MusicPlaying :
				case Audio::TrackMixer::MusicSwitching :
					if ( const auto * const payload = Base::anyValue< std::string >(data, ClassId) )
					{
						this->notifyUser(*payload);
					}
					break;

				case Audio::TrackMixer::MusicPaused :
					this->notifyUser("Music paused!");
					break;

				case Audio::TrackMixer::MusicResumed :
					this->notifyUser("Music resumed!");
					break;

				case Audio::TrackMixer::MusicStopped :
					this->notifyUser("Music stopped!");
					break;

				default:
					TraceDebug{ClassId} << "Event #" << notificationCode << " from '" << Audio::TrackMixer::ClassId << "' ignored or unknown.";
					break;
			}

			/* NOTE: Also forward to derived class for additional handling (e.g., UI updates). */
			return this->onCoreNotification(observable, notificationCode, data);
		}

		if ( observable == &m_overlayManager )
		{
			if constexpr ( ObserverDebugEnabled )
			{
				TraceInfo{ClassId} << "Receiving an event from '" << Overlay::Manager::ClassId << "' (code:" << notificationCode << ") ...";
			}

			switch ( notificationCode )
			{
				case Overlay::Manager::RedrawRequested :
					/* NOTE: The overlay signaled a visual change (surface content/geometry/visibility/order,
					 * or a screen lifecycle/visibility change). Wake the on-demand rendering thread. The scene under it
					 * did not change: a paused one has nothing to settle. */
					this->scheduleFrames();
					break;

				default:
					TraceDebug{ClassId} << "Event #" << notificationCode << " from '" << Overlay::Manager::ClassId << "' ignored or unknown.";
					break;
			}

			return true;
		}

		if ( observable == &m_sceneManager )
		{
			if constexpr ( ObserverDebugEnabled )
			{
				TraceInfo{ClassId} << "Receiving an event from '" << Scenes::Manager::ClassId << "' (code:" << notificationCode << ") ...";
			}

			switch ( notificationCode )
			{
				case Scenes::Manager::SceneDestroyed :
					m_resourceManager.unloadUnusedResources();
					break;

				case Scenes::Manager::SceneEnabled :
					/* NOTE: A scene starts running (owner decision 2026-12-22): it needs its first cycles to be installed, and
					 * would leave the window without a picture until the resume. The window's own pause stays: it is about the
					 * window, not about a scene. */
					if ( !m_pausedByWindow )
					{
						this->resume();
					}

					/* NOTE: On-demand rendering: wake the rendering thread so it starts drawing the scene without the
					 * safety-timeout latency. */
					this->requestRedraw();
					break;

				case Scenes::Manager::SceneDisabled :
					/* NOTE: On-demand rendering: a final frame, so the display falls back to the bare clear color instead of
					 * keeping the last rendered scene image. */
					this->requestRedraw();
					break;

				default:
					TraceDebug{ClassId} << "Event #" << notificationCode << " from '" << Scenes::Manager::ClassId << "' ignored or unknown.";
					break;
			}

			return true;
		}

		/* NOTE: If no event observable is identified by core, we pass it to the application level. */
		return this->onCoreNotification(observable, notificationCode, data);
	}

	int
	Core::executeToolsMode () noexcept
	{
		Tracer::info(ClassId, "Executing in tools mode ...");

		const auto tools = m_primaryServices.arguments().get(ToolsArg, ToolsLongArg).value_or(std::string{});

		if ( tools == VulkanInformationToolName )
		{
			Tool::ShowVulkanInformation tool{m_vulkanInstance};

			return tool.execute() ? EXIT_SUCCESS : EXIT_FAILURE;
		}

		if ( tools == PrintGeometryToolName )
		{
			Tool::GeometryDataPrinter tool{m_primaryServices.arguments()};

			return tool.execute() ? EXIT_SUCCESS : EXIT_FAILURE;
		}

		if ( tools == ConvertGeometryToolName )
		{
			TraceDebug{ClassId} << "FIXME: ...";

			return EXIT_SUCCESS;
		}

		TraceWarning{ClassId} << "Unrecognized tools '" << tools << "' !";

		return EXIT_FAILURE;
	}

	void
	Core::executeWipeLocalData (bool dryRun) noexcept
	{
		const auto & fileSystem = m_primaryServices.fileSystem();

		const auto & cacheDir = fileSystem.cacheDirectory();
		const auto & userDataDir = fileSystem.userDataDirectory();

		/* Format byte size to human-readable string. */
		const auto formatSize = [] (uintmax_t bytes) noexcept -> std::string {
			if ( bytes >= 1024ULL * 1024ULL )
			{
				return std::to_string(bytes / (1024ULL * 1024ULL)) + " MiB";
			}

			if ( bytes >= 1024ULL )
			{
				return std::to_string(bytes / 1024ULL) + " KiB";
			}

			return std::to_string(bytes) + " bytes";
		};

		/* Build the entire report in a single trace message. */
		TraceWarning trace{ClassId};

		trace <<
			"\n"
			"======================================================================" "\n"
			<< (dryRun ? "  LOCAL DATA WIPE - DRY RUN (nothing will be deleted)" : "  LOCAL DATA WIPE - CONFIRM (data will be permanently deleted)") <<
			"\n"
			"======================================================================" "\n";

		size_t totalFiles = 0;
		uintmax_t totalBytes = 0;

		/* Scan a directory: list content into trace and collect stats. */
		const auto scanDirectory = [&trace] (const std::filesystem::path & directory) noexcept -> std::pair< size_t, uintmax_t > {
			size_t fileCount = 0;
			uintmax_t totalSize = 0;

			/* NOTE: never a range-for over directory_iterator: its operator++ throws (terminate under -fno-exceptions). */
			static_cast< void >(IO::forEachDirectoryEntry(directory, true, [&trace, &fileCount, &totalSize] (const std::filesystem::directory_entry & entry) {
				std::error_code errorCode;

				if ( entry.is_regular_file(errorCode) )
				{
					/* NOTE: file_size() answers static_cast< uintmax_t >(-1) on error: it would wrap the total. */
					const auto fileSize = entry.file_size(errorCode);
					const auto countedSize = errorCode ? uintmax_t{0} : fileSize;

					trace << "	" << Base::IO::toU8String(entry.path()) << " (" << countedSize << " bytes)" "\n";

					fileCount++;
					totalSize += countedSize;
				}
				else if ( entry.is_directory(errorCode) )
				{
					trace << "	" << Base::IO::toU8String(entry.path()) << "/" "\n";
				}

				return true;
			}));

			return {fileCount, totalSize};
		};

		if ( IO::directoryExists(cacheDir) )
		{
			trace << "[WIPE TARGET] Cache: " << Base::IO::toU8String(cacheDir) << "\n";

			const auto [fileCount, dirSize] = scanDirectory(cacheDir);

			trace << "  => " << fileCount << " files, " << formatSize(dirSize) << "\n";

			totalFiles += fileCount;
			totalBytes += dirSize;

			if ( !dryRun )
			{
				if ( IO::eraseDirectory(cacheDir, true) )
				{
					trace << "  * Cache directory wiped." "\n";
				}
				else
				{
					trace << "  ! Failed to wipe cache directory!" "\n";
				}
			}
		}

		if ( IO::directoryExists(userDataDir) )
		{
			trace << "[WIPE TARGET] User data: " << Base::IO::toU8String(userDataDir) << "\n";

			const auto [fileCount, dirSize] = scanDirectory(userDataDir);

			trace << "  => " << fileCount << " files, " << formatSize(dirSize) << "\n";

			totalFiles += fileCount;
			totalBytes += dirSize;

			if ( !dryRun )
			{
				if ( IO::eraseDirectory(userDataDir, true) )
				{
					trace << "  * User data directory wiped." "\n";
				}
				else
				{
					trace << "  ! Failed to wipe user data directory!" "\n";
				}
			}
		}

		trace <<
			"----------------------------------------------------------------------" "\n"
			"[PRESERVED] Settings: " << Base::IO::toU8String(fileSystem.configDirectory()) <<
			"\n"
			"Total: " << totalFiles << " files, " << formatSize(totalBytes) <<
			"\n"
			"----------------------------------------------------------------------" "\n";

		if ( dryRun )
		{
			trace << "This was a dry run. Use --wipe-local-data-confirm to actually delete." "\n";
		}
		else
		{
			trace << "Local data wipe complete." "\n";
		}

		trace << "======================================================================";
	}

	void
	Core::executeResetSettings () noexcept
	{
		const auto & settingsPath = m_primaryServices.settings().filepath();

		if ( !IO::exists(settingsPath) )
		{
			TraceWarning trace{ClassId};
			trace <<
				"\n"
				"======================================================================" "\n"
				"  SETTINGS RESET" "\n"
				"======================================================================" "\n"
				"No settings file found. Nothing to reset." "\n"
				"----------------------------------------------------------------------" "\n"
				"Restart the application without --reset-settings." "\n"
				"======================================================================";

			return;
		}

		const auto timestamp = std::chrono::duration_cast< std::chrono::seconds >(std::chrono::system_clock::now().time_since_epoch()).count();
		const auto backupPath = IO::u8path(IO::toU8String(settingsPath) + "." + std::to_string(timestamp) + "-bck");

		std::error_code errorCode;
		std::filesystem::rename(settingsPath, backupPath, errorCode);

		if ( errorCode )
		{
			TraceError{ClassId} << "Failed to backup settings file: " << Base::IO::systemErrorText(errorCode);

			return;
		}

		/* Carry the declared entries over: the store is cleared, the entries are read back from the
		 * backup, and when at least one was found a minimal file holding them (plus the current version
		 * stamps) is written now — the service refuses to save at exit under --reset-settings. */
		auto & settings = m_primaryServices.settings();

		settings.clear();

		SettingsKeyRestoration::Report report;

		if ( !m_settingsKeyRestoration.restore(backupPath, settings, report) )
		{
			TraceError{ClassId} << "Settings reset: unable to read the entries to keep back from the backup. Fresh settings will be generated on the next launch.";
		}

		std::string restorationOutcome;

		if ( !report.restored.empty() )
		{
			if ( settings.save() )
			{
				restorationOutcome = "A minimal settings file has been written holding these kept entries:" "\n" + Core::formatRestorationReport(report);
			}
			else
			{
				TraceError{ClassId} << "Settings reset: unable to write the minimal settings file with the kept entries.";

				restorationOutcome = "The kept entries could not be written; fresh settings will be generated on the next launch.";
			}
		}
		else
		{
			restorationOutcome = "No declared entry was found in the backup." "\n" + Core::formatRestorationReport(report);
		}

		TraceWarning trace{ClassId};
		trace <<
			"\n"
			"======================================================================" "\n"
			"  SETTINGS RESET" "\n"
			"======================================================================" "\n"
			"Settings file backed up to:" "\n"
			"  " << Base::IO::toU8String(backupPath) <<
			"\n"
			"----------------------------------------------------------------------" "\n" <<
			restorationOutcome <<
			"----------------------------------------------------------------------" "\n"
			"Restart the application without --reset-settings." "\n"
			"======================================================================";
	}

	std::string
	Core::formatRestorationReport (const SettingsKeyRestoration::Report & report) noexcept
	{
		std::string output;

		for ( const auto & entry : report.restored )
		{
			output += "  [KEPT]   " + entry + "\n";
		}

		for ( const auto & entry : report.absent )
		{
			output += "  [ABSENT] " + entry + "\n";
		}

		return output;
	}

	void
	Core::resetSettingsIfOutdated () noexcept
	{
		auto & settings = m_primaryServices.settings();
		const auto & settingsPath = settings.filepath();

		/* Fresh install (no file yet): nothing to reset. */
		if ( settingsPath.empty() || !IO::exists(settingsPath) )
		{
			return;
		}

		/* Reset when the file predates the current build — checked in order, any hit wins:
		 *  1. either version stamp is missing/unparsable (a file written before these keys existed);
		 *  2. the engine version increased (stored WrittenByEngineVersion < current engine version);
		 *  3. the application version increased (stored WrittenByApplicationVersion < Core's applicationVersion).
		 * An exact match, or a downgrade (stored newer than current), keeps the settings. */
		const auto storedEngineVersion = Version::FromString(settings.get< std::string >(Settings::EngineVersionKey, std::string{}));
		const auto storedApplicationVersion = Version::FromString(settings.get< std::string >(Settings::ApplicationVersionKey, std::string{}));

		std::string reason;

		if ( !storedEngineVersion || !storedApplicationVersion )
		{
			reason = "missing version stamp (file predates the version keys)";
		}
		else if ( storedEngineVersion.value() < Identification::EngineVersion )
		{
			reason = "engine version " + Base::to_string(storedEngineVersion.value()) + " older than " + Base::to_string(Identification::EngineVersion);
		}
		else if ( storedApplicationVersion.value() < m_identification.applicationVersion() )
		{
			reason = "application version " + Base::to_string(storedApplicationVersion.value()) + " older than " + Base::to_string(m_identification.applicationVersion());
		}

		/* Up to date (or a downgrade): keep the settings. */
		if ( reason.empty() )
		{
			return;
		}

		/* NOTE: A run that must not write the settings (--disable-settings-autosave) resets IN MEMORY only: the file on
		 * disk stays exactly as it is — no backup rename, no fresh file — and the entries to keep are read from it
		 * (owner decision 2026-10-15: the rename used to happen anyway, and with no fresh file a helper given the same
		 * --settings-filepath stopped; docs/subsystems/source-tree/02-main-components.md § settings version guard). */
		if ( !settings.isSaveAtExitEnabled() )
		{
			settings.clear();

			SettingsKeyRestoration::Report report;

			if ( !m_settingsKeyRestoration.restore(settingsPath, settings, report) )
			{
				TraceError{ClassId} << "Settings version guard: unable to read the entries to keep back from the settings file. The run starts on fully fresh settings.";
			}

			TraceWarning{ClassId} <<
				"\n"
				"======================================================================" "\n"
				"  SETTINGS RESET IN MEMORY (version guard, the file is not written)" "\n"
				"======================================================================" "\n"
				"Reset reason: " << reason << "." "\n"
				"The settings file is left untouched (the settings are not saved in this run):" "\n"
				"  " << Base::IO::toU8String(settingsPath) << "\n"
				"The run uses fresh settings, except the entries kept from the file:" "\n" <<
				Core::formatRestorationReport(report) <<
				"======================================================================";

			return;
		}

		const auto timestamp = std::chrono::duration_cast< std::chrono::seconds >(std::chrono::system_clock::now().time_since_epoch()).count();
		const auto backupPath = IO::u8path(IO::toU8String(settingsPath) + "." + std::to_string(timestamp) + "-bck");

		std::error_code errorCode;
		std::filesystem::rename(settingsPath, backupPath, errorCode);

		if ( errorCode )
		{
			/* Backup failed: leave the settings untouched — better an outdated file than clearing the
			 * store and overwriting the user's settings with empties at save-at-exit (data loss). */
			TraceError{ClassId} << "Settings version guard: failed to back up '" << Base::IO::toU8String(settingsPath) << "': " << Base::IO::systemErrorText(errorCode) << " - keeping the current settings.";

			return;
		}

		/* Clear the loaded store: the application keeps running on a clean base, every service
		 * re-generates its defaults lazily (save-at-exit writes them with the current version). */
		settings.clear();

		/* Read the declared entries back from the backup into the fresh store. A backup that cannot be
		 * reparsed is reported and the reset stands: it was parsed a moment ago, and the entries are a
		 * convenience on top of a reset that has already happened on disk. */
		SettingsKeyRestoration::Report report;

		if ( !m_settingsKeyRestoration.restore(backupPath, settings, report) )
		{
			TraceError{ClassId} << "Settings version guard: unable to read the entries to keep back from the backup. The application starts on fully fresh settings.";
		}

		/* NOTE: The fresh file (the kept entries and the current version stamps) is written NOW: the path never stays empty
		 * until save-at-exit, where every process reading it (the CEF helpers, given the same --settings-filepath) found
		 * nothing and a crash before the exit left no settings at all (owner decision 2026-10-15). A failure is reported;
		 * save-at-exit still writes the file then. */
		if ( !settings.save() )
		{
			TraceError{ClassId} << "Settings version guard: unable to write the fresh settings file '" << Base::IO::toU8String(settingsPath) << "' now; it will be written at exit.";
		}

		TraceWarning{ClassId} <<
			"\n"
			"======================================================================" "\n"
			"  SETTINGS RESET (version guard)" "\n"
			"======================================================================" "\n"
			"Reset reason: " << reason << "." "\n"
			"The settings file has been backed up to:" "\n"
			"  " << Base::IO::toU8String(backupPath) << "\n"
			"The application starts on fresh settings, written at once, except the entries kept from the backup:" "\n" <<
			Core::formatRestorationReport(report) <<
			"======================================================================";
	}
}
