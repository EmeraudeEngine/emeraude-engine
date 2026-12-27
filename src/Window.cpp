/*
 * src/Window.cpp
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

#include "Window.hpp"

/* Project configuration. */
#include "emeraude_config.hpp"

/* STL inclusions. */
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <sstream>
#include <thread>
#include <utility>
#include <variant>

/* Third-party inclusions. */
#include "GLFW/glfw3.h"
#include "volk.h"

/* Local inclusions. */
#include "Any.hpp"
#include "Arguments.hpp"
#include "BlobTrait.hpp"
#include "CoreTypes.hpp"
#include "FaultInjection.hpp"
#include "Input/Events.hpp"
#include "Input/Manager.hpp"
#include "PlatformManager.hpp"
#include "PrimaryServices.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"
#include "Tracer.hpp"
#include "Vulkan/Device.hpp"
#include "Vulkan/Instance.hpp"
#include "Vulkan/PhysicalDevice.hpp"
#include "Vulkan/Utility.hpp"

namespace EmEn
{
	using namespace Base;
	using namespace Graphics;
	using namespace Vulkan;

	bool
	Window::showInformation () const noexcept
	{
		if ( m_primaryServices.arguments().isSwitchPresent("--show-all-infos") )
		{
			return true;
		}

		if ( m_primaryServices.arguments().isSwitchPresent("--show-video-infos") )
		{
			return true;
		}

		return m_primaryServices.settings().getOrSetDefault< bool >(VideoShowInformationKey, DefaultVideoShowInformation);
	}

	bool
	Window::onInitialize () noexcept
	{
		const auto & arguments = m_primaryServices.arguments();
		auto & settings = m_primaryServices.settings();

		const auto showInformation = this->showInformation();

		m_windowLess = arguments.isSwitchPresent("-W", "--window-less");
		m_saveWindowPropertiesAtExit = settings.getOrSetDefault< bool >(VideoSavePropertiesAtExitKey, DefaultVideoSavePropertiesAtExit);

		if ( !m_instance.usable() )
		{
			Tracer::fatal(ClassId, "There is no vulkan instance available !");

			return false;
		}

		if ( m_windowLess )
		{
			TraceInfo{ClassId} << "Creating a fake window ...";

			this->initializeState(true);

			this->notify(Created);

			return true;
		}

		/* Checks monitor presence.
		 * NOTE: An empty list may be transient (a display waking up, a dock or a KVM reconnecting, a driver resetting the
		 * display): it is read again, the events pumped in between (GLFW updates its list from them), for
		 * NoMonitorRetryCount x NoMonitorRetryInterval. Only then is the startup refused, TOLD to the user
		 * (Core::StartupRefusal::Cause::NoDisplay): an error here, the told refusal traces the Fatal (owner decisions
		 * 2026-11-11). */
		bool monitorFound = this->checkMonitors(showInformation);

		for ( uint32_t attempt = 1; !monitorFound && attempt <= NoMonitorRetryCount; ++attempt )
		{
			if ( attempt == 1 )
			{
				TraceWarning{ClassId} << "The system reports no monitor : reading the list again for " << NoMonitorRetryCount * NoMonitorRetryInterval.count() << " ms.";
			}

			std::this_thread::sleep_for(NoMonitorRetryInterval);

			glfwPollEvents();

			monitorFound = this->checkMonitors(showInformation);

			if ( monitorFound )
			{
				TraceInfo{ClassId} << "A monitor appeared after " << attempt << " new read(s) of the list.";
			}
		}

		if ( !monitorFound )
		{
			m_noMonitorFound = true;

			Tracer::error(ClassId, "There is no monitor connected to the system : the window cannot be shown !");

			return false;
		}

		/* NOTE: One multi monitors system, the preferred monitor, will be used to display the window and fetch physical information. */
		const auto preferredMonitor = settings.getOrSetDefault< int32_t >(VideoPreferredMonitorKey, DefaultVideoPreferredMonitor);

		/* NOTE: Disabling OpenGL context creation for Vulkan API */
		glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);

		/* Creating the window in windowed or fullscreen mode */
		if ( settings.getOrSetDefault< bool >(VideoFullscreenEnabledKey, DefaultVideoFullscreenEnabled) )
		{
			const auto fullscreenWidth = settings.getOrSetDefault< int32_t >(VideoFullscreenWidthKey, DefaultVideoFullscreenWidth);
			const auto fullscreenHeight = settings.getOrSetDefault< int32_t >(VideoFullscreenHeightKey, DefaultVideoFullscreenHeight);
			const auto refreshRate = settings.getOrSetDefault< int32_t >(VideoFullscreenRefreshRateKey, DefaultVideoFullscreenRefreshRate);

			if ( refreshRate > 0 )
			{
				glfwWindowHint(GLFW_REFRESH_RATE, refreshRate);

				if ( showInformation )
				{
					TraceInfo{ClassId} << refreshRate << "Hz monitor refresh rate requested.";
				}
			}
			else
			{
				glfwWindowHint(GLFW_REFRESH_RATE, GLFW_DONT_CARE);
			}

			/* GLFW_AUTO_ICONIFY specifies whether the full-screen window will
			 * automatically iconify and restore the previous video mode on
			 * input focus loss. Possible values are GLFW_TRUE and GLFW_FALSE.
			 * This hint is ignored for windowed mode windows. */
			glfwWindowHint(GLFW_AUTO_ICONIFY, GLFW_TRUE);

			if ( !this->create(fullscreenWidth, fullscreenHeight, preferredMonitor, true) )
			{
				Tracer::fatal(ClassId, "Unable to get a valid fullscreen window !");

				/* NOTE: Set back settings by default to avoid failing start in loop. */
				settings.set< int32_t >(VideoFullscreenWidthKey, DefaultVideoFullscreenWidth);
				settings.set< int32_t >(VideoFullscreenHeightKey, DefaultVideoFullscreenHeight);

				return false;
			}
		}
		else
		{
			auto windowWidth = settings.getOrSetDefault< int32_t >(WindowWidthKey, DefaultWindowWidth);
			auto windowHeight = settings.getOrSetDefault< int32_t >(WindowHeightKey, DefaultWindowHeight);

			/* NOTE: A stored size the window cannot have (0x0, 144x0: production, 8.0.2 to 8.0.4, 12 reports on 10
			 * machines, its writer unknown) used to fail the startup with a Fatal, the defaults restored for the next
			 * launch only. It is replaced now, and this launch goes on. */
			if ( windowWidth <= 0 || windowHeight <= 0 )
			{
				TraceWarning{ClassId} << "The stored window size " << windowWidth << "x" << windowHeight << " is invalid : the default size " << DefaultWindowWidth << "x" << DefaultWindowHeight << " is used.";

				windowWidth = static_cast< int32_t >(DefaultWindowWidth);
				windowHeight = static_cast< int32_t >(DefaultWindowHeight);

				settings.set< int32_t >(WindowWidthKey, windowWidth);
				settings.set< int32_t >(WindowHeightKey, windowHeight);

				m_storedSizeReplaced = true;
			}

			const auto frameless = settings.getOrSetDefault< bool >(WindowFramelessKey, DefaultWindowFrameless);

			/* GLFW_RESIZABLE specifies whether the windowed mode window
			 * will be resizable by the user. The window will still be resizable
			 * using the glfwSetWindowSize function. Possible values are
			 * GLFW_TRUE and GLFW_FALSE. This hint is ignored for fullscreen
			 * and undecorated windows. */
			glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);

			/* GLFW_VISIBLE specifies whether the windowed mode window will
			 * be initially visible. Possible values are GLFW_TRUE
			 * and GLFW_FALSE. This hint is ignored for full-screen windows. */
			glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE); /* NOTE: Start hidden! */

			/* GLFW_DECORATED specifies whether the windowed mode window will
			 * have window decorations such as a border, a close widget, etc.
			 * An undecorated window will not be resizable by the user but will
			 * still allow the user to generate close events on some platforms.
			 * Possible values are GLFW_TRUE and GLFW_FALSE. This hint is ignored
			 * for full-screen windows. */
			glfwWindowHint(GLFW_DECORATED, frameless ? GLFW_FALSE : GLFW_TRUE);

			/* GLFW_FOCUSED specifies whether the windowed mode window will be
			 * given input focus when created. Possible values are GLFW_TRUE
			 * and GLFW_FALSE. This hint is ignored for full screen and initially
			 * hidden windows. */
			glfwWindowHint(GLFW_FOCUSED, GLFW_TRUE);

			/* GLFW_FLOATING specifies whether the windowed mode window will be
			 * floating above other regular windows, also called topmost or always-on-top.
			 * This is intended primarily for debugging purposes and cannot be used to
			 * implement proper full-screen windows. Possible values are GLFW_TRUE and GLFW_FALSE.
			 * This hint is ignored for full-screen windows. */
			glfwWindowHint(GLFW_FLOATING, GLFW_FALSE);

			/* GLFW_MAXIMIZED specifies whether the windowed mode window will be maximized when created.
			 * Possible values are GLFW_TRUE and GLFW_FALSE. This hint is ignored for full-screen windows. */
			glfwWindowHint(GLFW_MAXIMIZED, GLFW_FALSE);

			/* GLFW_CENTER_CURSOR specifies whether the cursor should be centered over newly
			 * created full-screen windows. Possible values are GLFW_TRUE and GLFW_FALSE.
			 * This hint is ignored for windowed mode windows. */
			glfwWindowHint(GLFW_CENTER_CURSOR, GLFW_TRUE);

			/* GLFW_TRANSPARENT_FRAMEBUFFER specifies whether the window framebuffer will
			 * be transparent. If enabled and supported by the system, the window framebuffer
			 * alpha channel will be used to combine the framebuffer with the background.
			 * This does not affect window decorations. Possible values are GLFW_TRUE and GLFW_FALSE. */
			glfwWindowHint(GLFW_TRANSPARENT_FRAMEBUFFER, GLFW_FALSE);

			/* GLFW_FOCUS_ON_SHOW specifies whether the window will be given input
			 * focus when glfwShowWindow is called. Possible values are GLFW_TRUE and GLFW_FALSE. */
			glfwWindowHint(GLFW_FOCUS_ON_SHOW, GLFW_TRUE);

			/* GLFW_SCALE_TO_MONITOR specified whether the window content area should be
			 * resized based on the monitor content scale of any monitor it is placed on.
			 * This includes the initial placement when the window is created.
			 * Possible values are GLFW_TRUE and GLFW_FALSE.
			 *
			 * This hint only affects platforms where screen coordinates
			 * and pixels always map 1:1 such as Windows and X11. On platforms like
			 * macOS, the resolution of the framebuffer is changed independently
			 * of the window size.*/
			glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_FALSE);

			if constexpr ( IsLinux )
			{
				/* GLFW_X11_CLASS_NAME and GLFW_X11_INSTANCE_NAME specifies the desired ASCII-encoded
				 * class and instance parts of the ICCCM WM_CLASS window property. */
				glfwWindowHintString(GLFW_X11_CLASS_NAME, EngineName);
				glfwWindowHintString(GLFW_X11_INSTANCE_NAME, ENGINE_NAME "_instance"); // FIXME: Check to pass the application name here.
			}

			if constexpr ( IsWindows )
			{
				/* GLFW_COCOA_RETINA_FRAMEBUFFER specifies whether to use full-resolution framebuffers on Retina displays.
				 * Possible values are GLFW_TRUE and GLFW_FALSE. This is ignored on other platforms. */
				glfwWindowHint(GLFW_COCOA_RETINA_FRAMEBUFFER, GLFW_TRUE);
				/* GLFW_COCOA_FRAME_NAME specifies the UTF-8 encoded name to use for autosaving the window frame, or if
				 * empty disables frame autosaving for the window. This is ignored on other platforms. */
				glfwWindowHintString(GLFW_COCOA_FRAME_NAME, EngineName);
				/* GLFW_COCOA_GRAPHICS_SWITCHING specifies whether to in Automatic Graphics Switching, i.e., to allow the
				 * system to choose the integrated GPU for the OpenGL context and move it between GPUs if necessary or
				 * whether to force it to always run on the discrete GPU. This only affects systems with both integrated
				 * and discrete GPUs. Possible values are GLFW_TRUE and GLFW_FALSE. This is ignored on other platforms. */
				glfwWindowHint(GLFW_COCOA_GRAPHICS_SWITCHING, GLFW_FALSE);
			}

			if ( this->create(windowWidth, windowHeight, preferredMonitor, false) )
			{
				/* NOTE: If the resize fails (invalid size), set back settings to defaults. */
				if ( !this->resize(windowWidth, windowHeight) )
				{
					settings.set< int32_t >(WindowWidthKey, DefaultWindowWidth);
					settings.set< int32_t >(WindowHeightKey, DefaultWindowHeight);
				}
			}
			else
			{
				/* NOTE: Back to the defaults, as the resize failure above does: a stored size the window cannot have
				 * (saved by an older build) would fail every launch. */
				settings.set< int32_t >(WindowWidthKey, DefaultWindowWidth);
				settings.set< int32_t >(WindowHeightKey, DefaultWindowHeight);

				Tracer::fatal(ClassId, "Unable to get a valid window !");

				return false;
			}
		}

		if ( this->isFullscreenMode() )
		{
			const auto gamma = settings.getOrSetDefault< float >(VideoFullscreenGammaKey, DefaultVideoFullscreenGamma);

			this->setGamma(gamma, preferredMonitor);
		}
		else
		{
			if ( settings.getOrSetDefault< bool >(WindowAlwaysCenterOnStartupKey, DefaultWindowAlwaysCenterOnStartup) )
			{
				const auto windowWidth = settings.getOrSetDefault< uint32_t >(WindowWidthKey, DefaultWindowWidth);
				const auto windowHeight = settings.getOrSetDefault< uint32_t >(WindowHeightKey, DefaultWindowHeight);
				const auto centeredPosition = Window::getCenteredPosition({windowWidth, windowHeight}, preferredMonitor);

				if ( showInformation )
				{
					TraceInfo{ClassId} << "Center the window position to X: " << centeredPosition[0] << ", Y: " << centeredPosition[1] << " ...";
				}

				this->setPosition(centeredPosition[0], centeredPosition[1]);
			}
			else
			{
				const auto XPosition = settings.getOrSetDefault< int32_t >(WindowXPositionKey, DefaultWindowXPosition);
				const auto YPosition = settings.getOrSetDefault< int32_t >(WindowYPositionKey, DefaultWindowYPosition);

				if ( showInformation )
				{
					TraceInfo{ClassId} << "Setting window position to X: " << XPosition << ", Y: " << YPosition << " ...";
				}

				this->setPosition(XPosition, YPosition);
			}

			const auto gamma =settings.getOrSetDefault< float >(WindowGammaKey, DefaultWindowGamma);

			this->setGamma(gamma, preferredMonitor);
		}

		if ( !this->createSurface() )
		{
			Tracer::fatal(ClassId, "Unable to get a valid surface !");

			return false;
		}

		this->initializeState(false);

		/* NOTE: Applied while the window is still hidden, otherwise the OS shows the default
		 * (light) title bar for a frame before repainting it. */
		this->applyTitleBarTheme();

		/* NOTE: The window starts non-visible. */
		glfwShowWindow(m_handle.get());

#if IS_MACOS || IS_WINDOWS
		/* NOTE: A sleeping display makes GLFW lose its monitor: the display stays awake while the window exists
		 * (owner decision 2026-10-11). */
		if ( settings.getOrSetDefault< bool >(WindowPreventDisplaySleepKey, DefaultWindowPreventDisplaySleep) )
		{
			if ( m_displaySleepInhibitor.acquire() )
			{
				Tracer::info(ClassId, "The display is kept awake while the window is open.");
			}
			else
			{
				Tracer::warning(ClassId, "Unable to keep the display awake (the system refused the power assertion).");
			}
		}
#endif

		if ( showInformation )
		{
			TraceInfo{ClassId} <<
				this->getWindowStateString(false) << "\n" <<
				this->getWindowAttribString();

			TraceSuccess{ClassId} << "A new " << m_state.framebufferWidth << "x" << m_state.framebufferHeight << " window created.";
		}

		this->notify(Created);

		/* NOTE: Decided once, before the logic and rendering threads exist: they read it through lockNativeSurface(). */
		m_nativeSurfaceSerialized = PlatformManager::isUsingWayland();

		if ( !this->initializeNativeWindow() )
		{
			Tracer::error(ClassId, "Native dialogs are not available !");
		}

		return true;
	}

	bool
	Window::onTerminate () noexcept
	{
		this->releaseNativeWindow();

		if ( m_saveWindowPropertiesAtExit )
		{
			if ( this->showInformation() )
			{
				Tracer::info(ClassId, "Saving the window properties ...");
			}

			/* NOTE: Never a minimised window's state (0 × 0, the position about -32000 on Windows): the next launch
			 * failed to create it, for good. */
			if ( this->isIconified() || m_state.windowWidth == 0 || m_state.windowHeight == 0 )
			{
				Tracer::warning(ClassId, "The window is minimised or empty: its properties are not saved.");
			}
			else if ( this->isFullscreenMode() )
			{
				m_primaryServices.settings().set(VideoFullscreenWidthKey, m_state.framebufferWidth);
				m_primaryServices.settings().set(VideoFullscreenHeightKey, m_state.framebufferHeight);
			}
			else
			{
				m_primaryServices.settings().set(WindowXPositionKey, m_state.windowXPosition);
				m_primaryServices.settings().set(WindowYPositionKey, m_state.windowYPosition);
				m_primaryServices.settings().set(WindowWidthKey, m_state.windowWidth);
				m_primaryServices.settings().set(WindowHeightKey, m_state.windowHeight);
			}
		}

#if IS_MACOS || IS_WINDOWS
		m_displaySleepInhibitor.release();
#endif

		m_surface.reset();

#if IS_WINDOWS
		/* NOTE: The window procedure must not reach this object while GLFW destroys the window. */
		this->restoreWindowProcedure();
#endif

		/* Reset the window pointer.
		 * NOTE: It will automatically remove all callbacks. */
		m_handle.reset();

		/* NOTE: What the last dispatch recorded has nobody left to reach. */
		m_recordedEvents.clear();
		m_recordedEventCursor = 0;

		m_monitorCallbackRegistration.reset();

		return true;
	}

	void
	Window::setTitle (const std::string & title) noexcept
	{
		if ( !m_windowLess )
		{
			const auto surfaceLock = this->lockNativeSurface();

			glfwSetWindowTitle(m_handle.get(), title.c_str());
		}

		this->notify(TitleChanged, title);
	}

	bool
	Window::resize (int32_t width, int32_t height) noexcept
	{
		if ( width <= 0 || height <= 0 )
		{
			TraceError{ClassId} << width << "x" << height << " is an invalid resolution.";

			return false;
		}

		if ( m_windowLess )
		{
			/* NOTE: Save the state. */
			m_state.windowWidth = static_cast< uint32_t >(width);
			m_state.windowHeight = static_cast< uint32_t >(height);
			this->setFramebufferState(static_cast< uint32_t >(width), static_cast< uint32_t >(height));

			/* NOTE: This follow the GLFW framework events order. */
			this->notify(OSNotifiesFramebufferResized);
			this->notify(OSRequestsToRefreshContent);
			this->notify(OSNotifiesWindowResized);
			this->notify(OSNotifiesWindowMovedTo);

			return true;
		}

		if ( this->isFullscreenMode() )
		{
			/* Gets the closest acceptable width/height. NOTE: The largest mode within the request, else the smallest
			 * mode of the monitor: the former search started from 1920 × 1080 and only took modes above it, so any
			 * request below 1080p got 1920 × 1080, larger than asked and maybe not a mode at all. */
			auto perfectFitFound = false;

			std::array< int32_t, 2 > closest{0, 0};
			std::array< int32_t, 2 > smallest{0, 0};

			auto * monitor = glfwGetWindowMonitor(m_handle.get());

			for ( const auto & mode : Window::getMonitorModes(monitor) )
			{
				if ( width == mode.width && height == mode.height )
				{
					perfectFitFound = true;

					break;
				}

				const auto area = static_cast< int64_t >(mode.width) * mode.height;

				if ( mode.width <= width && mode.height <= height && area > static_cast< int64_t >(closest[0]) * closest[1] )
				{
					closest = {mode.width, mode.height};
				}

				if ( smallest[0] == 0 || area < static_cast< int64_t >(smallest[0]) * smallest[1] )
				{
					smallest = {mode.width, mode.height};
				}
			}

			if ( closest[0] == 0 )
			{
				closest = smallest[0] != 0 ? smallest : std::array< int32_t, 2 >{DefaultVideoFullscreenWidth, DefaultVideoFullscreenHeight};
			}

			if ( !perfectFitFound )
			{
				TraceWarning{ClassId} <<
					"Monitor cannot window the desired resolution " << width << "x" << height << ". "
					"Setting to " << closest[0] << "x" << closest[1]<< ".";

				width = closest[0];
				height = closest[1];
			}
		}

		const auto surfaceLock = this->lockNativeSurface();

		glfwSetWindowSize(m_handle.get(), width, height);

		return true;
	}

	bool
	Window::setPosition (int32_t xPosition, int32_t yPosition) noexcept
	{
		if ( m_windowLess )
		{
			Tracer::warning(ClassId, "This is a windowless instance, the position is disabled!");

			return false;
		}

		/* NOTE: Wayland does not support setting window positions. */
		if ( PlatformManager::isUsingWayland() )
		{
			return false;
		}

		glfwSetWindowPos(m_handle.get(), xPosition, yPosition);

		switch ( glfwGetError(nullptr) )
		{
			case GLFW_NOT_INITIALIZED :
			case GLFW_PLATFORM_ERROR :
			case GLFW_FEATURE_UNAVAILABLE :
				return false;

			default:
				this->notify(Centered);

				return true;
		}
	}

	void
	Window::centerPosition (int32_t desiredMonitor) noexcept
	{
		const auto centeredPosition = this->getCenteredPosition(desiredMonitor);

		this->setPosition(centeredPosition[0], centeredPosition[1]);
	}

	std::array< int32_t, 2 >
	Window::getCenteredPosition (const std::array< uint32_t , 2 > & windowSize, int32_t desiredMonitor) const noexcept
	{
		auto * monitor = Window::getMonitor(desiredMonitor);

		/* Get the monitor virtual position and dimensions and the window dimension. */
		const auto desktopPosition = this->getDesktopPosition(monitor);
		const auto desktopSize = this->getDesktopSize(monitor);

		TraceDebug{ClassId} <<
			"Desktop position (X: " << desktopPosition[0] << ", Y: " << desktopPosition[1] << ")" "\n"
			"Desktop dimension (Width: " << desktopSize[0] << ", Height: " << desktopSize[1] << ")" "\n"
			"Window dimension (Width: " << windowSize[0] << ", Height: " << windowSize[1] << ")" "\n";

		/* Get the window position center on the selected monitor. NOTE: In int64, clamped to the desktop origin: the
		 * unsigned difference underflowed (about 2.1e9, off-screen) for a window larger than the desktop, or a
		 * desktop size of 0 on failure. */
		const auto centered = [] (int32_t origin, uint32_t desktop, uint32_t window) {
			const auto offset = (static_cast< int64_t >(desktop) - static_cast< int64_t >(window)) / 2;

			return static_cast< int32_t >(static_cast< int64_t >(origin) + std::max< int64_t >(offset, 0));
		};

		return {
			centered(desktopPosition[0], desktopSize[0], windowSize[0]),
			centered(desktopPosition[1], desktopSize[1], windowSize[1])
		};
	}

	bool
	Window::createSurface () noexcept
	{
		VkSurfaceKHR surfaceHandle{VK_NULL_HANDLE};

		if ( const auto result = glfwCreateWindowSurface(m_instance.handle(), m_handle.get(), nullptr, &surfaceHandle); result != VK_SUCCESS )
		{
			TraceFatal{ClassId} << "Unable to create the Vulkan surface : " << Vulkan::vkResultToCString(result) << " !";

			return false;
		}

		m_surface = std::make_unique< Vulkan::Surface >(m_instance, surfaceHandle);
		m_surface->setIdentifier(ClassId, "OSVideoFramebuffer", "Surface");

		return true;
	}

	void
	Window::destroySurface () noexcept
	{
		if ( m_surface != nullptr )
		{
			Tracer::debug(ClassId, "Destroying Vulkan surface...");

			m_surface.reset();
		}
	}

	bool
	Window::recreateSurface () noexcept
	{
		Tracer::debug(ClassId, "Recreating Vulkan surface...");

		this->destroySurface();

		return this->createSurface();
	}

	std::array< uint32_t, 2 >
	Window::maximumWindowSize () const noexcept
	{
		std::array< uint32_t, 2 > maximum{std::numeric_limits< uint32_t >::max(), std::numeric_limits< uint32_t >::max()};

		/* NOTE: The framebuffer (size × content scale) must fit the device's 2D images. */
		if ( const auto & device = m_instance.graphicsDevice(); device != nullptr )
		{
			const auto maxImageDimension = device->physicalDevice()->propertiesVK10().limits.maxImageDimension2D;
			const auto scaleX = std::isfinite(m_state.contentXScale) && m_state.contentXScale > 0.0F ? m_state.contentXScale : 1.0F;
			const auto scaleY = std::isfinite(m_state.contentYScale) && m_state.contentYScale > 0.0F ? m_state.contentYScale : 1.0F;

			maximum[0] = static_cast< uint32_t >(std::floor(static_cast< float >(maxImageDimension) / scaleX));
			maximum[1] = static_cast< uint32_t >(std::floor(static_cast< float >(maxImageDimension) / scaleY));
		}

		/* NOTE: A window must fit a monitor's work area (the largest one: the window can be moved to it). */
		if ( !m_windowLess && !this->isFullscreenMode() )
		{
			int monitorCount = 0;
			auto * const * monitors = glfwGetMonitors(&monitorCount);
			std::array< uint32_t, 2 > largestWorkArea{0, 0};

			for ( int index = 0; monitors != nullptr && index < monitorCount; ++index )
			{
				int workX = 0;
				int workY = 0;
				int workWidth = 0;
				int workHeight = 0;

				glfwGetMonitorWorkarea(monitors[index], &workX, &workY, &workWidth, &workHeight);

				largestWorkArea[0] = std::max(largestWorkArea[0], static_cast< uint32_t >(std::max(workWidth, 0)));
				largestWorkArea[1] = std::max(largestWorkArea[1], static_cast< uint32_t >(std::max(workHeight, 0)));
			}

			if ( largestWorkArea[0] > 0 && largestWorkArea[1] > 0 )
			{
				maximum[0] = std::min(maximum[0], largestWorkArea[0]);
				maximum[1] = std::min(maximum[1], largestWorkArea[1]);
			}
		}

		return maximum;
	}

	bool
	Window::isVisibleOnDesktop () const noexcept
	{
		if ( m_windowLess )
		{
			return false;
		}

		return glfwGetWindowAttrib(m_handle.get(), GLFW_VISIBLE) == GLFW_TRUE;
	}

	bool
	Window::isIconified () const noexcept
	{
		if ( m_windowLess )
		{
			return false;
		}

		return glfwGetWindowAttrib(m_handle.get(), GLFW_ICONIFIED) == GLFW_TRUE;
	}

	void
	Window::iconify () const noexcept
	{
		if ( m_windowLess || this->isIconified() )
		{
			return;
		}

		const auto surfaceLock = this->lockNativeSurface();

		glfwIconifyWindow(m_handle.get());
	}

	void
	Window::getBackOnDesktop () const noexcept
	{
		/* NOTE: The test is GLFW_ICONIFIED, not GLFW_VISIBLE: on Windows a minimised window stays "visible" (visible means
		 * not hidden), so the restore never happened there (measured 2026-10-22; macOS reports a minimised window as not
		 * visible, which hid the defect). */
		if ( m_windowLess || !this->isIconified() )
		{
			return;
		}

		const auto surfaceLock = this->lockNativeSurface();

		glfwRestoreWindow(m_handle.get());
	}

	bool
	Window::isSizeMaximized () const noexcept
	{
		if ( m_windowLess )
		{
			return false;
		}

		return glfwGetWindowAttrib(m_handle.get(), GLFW_MAXIMIZED) == GLFW_TRUE;
	}

	bool
	Window::isSizeReduced () const noexcept
	{
		return !this->isSizeMaximized();
	}

	void
	Window::maximizeSize () const noexcept
	{
		if ( m_windowLess || this->isSizeMaximized() )
		{
			return;
		}

		const auto surfaceLock = this->lockNativeSurface();

		glfwMaximizeWindow(m_handle.get());
	}

	void
	Window::restoreSize () const noexcept
	{
		if ( m_windowLess || this->isSizeReduced() )
		{
			return;
		}

		const auto surfaceLock = this->lockNativeSurface();

		glfwRestoreWindow(m_handle.get());
	}

	bool
	Window::isFocused () const noexcept
	{
		if ( m_windowLess )
		{
			return false;
		}

		return glfwGetWindowAttrib(m_handle.get(), GLFW_FOCUSED) == GLFW_TRUE;
	}

	bool
	Window::isBlurred () const noexcept
	{
		if ( m_windowLess )
		{
			return false;
		}

		return !this->isFocused();
	}

	void
	Window::focus () const noexcept
	{
		if ( m_windowLess || this->isFocused() )
		{
			return;
		}

		const auto surfaceLock = this->lockNativeSurface();

		glfwFocusWindow(m_handle.get());
	}

	bool
	Window::isVisible () const noexcept
	{
		if ( m_windowLess )
		{
			return false;
		}

		return glfwGetWindowAttrib(m_handle.get(), GLFW_VISIBLE) == GLFW_TRUE;
	}

	bool
	Window::isHidden () const noexcept
	{
		return !this->isVisible();
	}

	void
	Window::hide () const noexcept
	{
		if ( m_windowLess || this->isHidden() )
		{
			return;
		}

		const auto surfaceLock = this->lockNativeSurface();

		glfwHideWindow(m_handle.get());
	}

	void
	Window::show () const noexcept
	{
		if ( m_windowLess || this->isVisible() )
		{
			return;
		}

		const auto surfaceLock = this->lockNativeSurface();

		glfwShowWindow(m_handle.get());
	}

	void
	Window::setGamma (float value, int32_t desiredMonitor) const noexcept
	{
		if ( m_windowLess )
		{
			Tracer::warning(ClassId, "This is a windowless instance, the gamma is disabled!");

			return;
		}

		/* NOTE: GLFW asserts a finite, positive gamma (a Debug abort on 0 or NaN from the settings). */
		if ( !std::isfinite(value) || value <= 0.0F )
		{
			TraceWarning{ClassId} << "The gamma " << value << " is not a finite positive value, ignored !";

			return;
		}

		/* NOTE: Wayland gives a client no access to a monitor's gamma ramp (a privileged protocol): GLFW's call can only
		 * raise GLFW_FEATURE_UNAVAILABLE there, an [Error] line at every launch for a request that never succeeds
		 * (owner, 2026-11-14: no call on Wayland, and the refusal is said). */
		if ( PlatformManager::isUsingWayland() )
		{
			TraceInfo{ClassId} << "The monitor gamma (" << value << ") is not applied: Wayland gives no access to the gamma ramp.";

			return;
		}

		if ( auto * monitor = Window::getMonitor(desiredMonitor); monitor != nullptr )
		{
			glfwSetGamma(monitor, value);
		}
	}

	void
	Window::switchToFullscreenMode (bool useNativeResolution, int32_t desiredMonitor) const noexcept
	{
		if ( m_windowLess || this->isFullscreenMode() )
		{
			return;
		}

		/* NOTE: Get the right system monitor. */
		auto * monitor = Window::getMonitor(desiredMonitor);

		auto & settings = m_primaryServices.settings();

		/* Save the current window size. NOTE: In screen coordinates (getSize()), as the key is read back: the
		 * framebuffer size is in PIXELS, and on a 2× display every fullscreen round trip doubled the window.
		 * ⚠️ Never a minimised or an empty window's (0 × 0 on Windows, a client area without height at the system's
		 * minimum size): the same refusal as onTerminate(). The size stored before is kept, and the switch goes on.
		 * This was the one writer of these keys left without it (2026-11-15; a stored 0x0 failed the next startup). */
		if ( const auto currentSize = this->getSize(); this->isIconified() || currentSize[0] == 0 || currentSize[1] == 0 )
		{
			Tracer::warning(ClassId, "The window is minimised or empty: its size is not saved before the switch to fullscreen.");
		}
		else
		{
			settings.set< uint32_t >(WindowWidthKey, currentSize[0]);
			settings.set< uint32_t >(WindowHeightKey, currentSize[1]);
		}

		const auto refreshRate = settings.getOrSetDefault< int32_t >(VideoFullscreenRefreshRateKey, DefaultVideoFullscreenRefreshRate);

		if ( useNativeResolution )
		{
			const auto monitorSize = getDesktopSize(monitor);

			const auto surfaceLock = this->lockNativeSurface();

			glfwSetWindowMonitor(
				m_handle.get(),
				monitor,
				0, 0,
				static_cast< int32_t >(monitorSize[0]), static_cast< int32_t >(monitorSize[1]),
				refreshRate
			);
		}
		else
		{
			auto width = settings.getOrSetDefault< int32_t >(VideoFullscreenWidthKey, DefaultVideoFullscreenWidth);
			auto height = settings.getOrSetDefault< int32_t >(VideoFullscreenHeightKey, DefaultVideoFullscreenHeight);

			/* NOTE: A negative size from the settings file is as unusable as a zero one. */
			if ( width <= 0 || height <= 0 )
			{
				width = DefaultVideoFullscreenWidth;
				height = DefaultVideoFullscreenHeight;

				/* Save fullscreen settings. */
				settings.set< uint32_t >(VideoFullscreenWidthKey, static_cast< uint32_t >(width));
				settings.set< uint32_t >(VideoFullscreenHeightKey, static_cast< uint32_t >(height));
			}

			const auto surfaceLock = this->lockNativeSurface();

			glfwSetWindowMonitor(m_handle.get(), monitor, 0, 0, width, height, refreshRate);
		}
	}

	void
	Window::switchToWindowedMode () const noexcept
	{
		if ( m_windowLess || this->isWindowedMode() )
		{
			return;
		}

		auto & settings = m_primaryServices.settings();

		const auto windowWidth = settings.getOrSetDefault< int32_t >(WindowWidthKey, DefaultWindowWidth);
		const auto windowHeight = settings.getOrSetDefault< int32_t >(WindowHeightKey, DefaultWindowHeight);
		const auto XPosition = settings.getOrSetDefault< int32_t >(WindowXPositionKey, DefaultWindowXPosition);
		const auto YPosition = settings.getOrSetDefault< int32_t >(WindowYPositionKey, DefaultWindowYPosition);

		const auto surfaceLock = this->lockNativeSurface();

		glfwSetWindowMonitor(m_handle.get(), nullptr, XPosition, YPosition, windowWidth, windowHeight, GLFW_DONT_CARE);
	}

	bool
	Window::isFullscreenMode () const noexcept
	{
		if ( m_windowLess )
		{
			return false;
		}

		/* If there is no monitor attached to the handle,
		 * so this is not a fullscreen mode. */
		return glfwGetWindowMonitor(m_handle.get()) != nullptr;
	}

	std::array< int32_t, 2 >
	Window::getPosition () const noexcept
	{
		if ( m_windowLess )
		{
			return {0, 0};
		}

		/* NOTE: Wayland does not support querying window positions. */
		if ( PlatformManager::isUsingWayland() )
		{
			return {0, 0};
		}

		int xPosition = -1;
		int yPosition = -1;

		/* NOTE: Clear a stale error first: the switch below reads the LAST error of the thread, and a leftover one
		 * from an unrelated call made this getter return its defaults. */
		static_cast< void >(glfwGetError(nullptr));

		glfwGetWindowPos(m_handle.get(), &xPosition, &yPosition);

		/* NOTE: We use the glfw handler to display errors. */
		switch ( glfwGetError(nullptr) )
		{
			case GLFW_NOT_INITIALIZED :
			case GLFW_PLATFORM_ERROR :
			case GLFW_FEATURE_UNAVAILABLE :
				return {0, 0};

			case GLFW_NO_ERROR :
			default:
				break;
		}

		return {xPosition, yPosition};
	}

	std::array< uint32_t, 2 >
	Window::getSize () const noexcept
	{
		if ( m_windowLess )
		{
			return {m_state.windowWidth, m_state.windowHeight};
		}

		int widthPts = -1;
		int heightPts = -1;

		/* NOTE: Clear a stale error first: the switch below reads the LAST error of the thread, and a leftover one
		 * from an unrelated call made this getter return its defaults. */
		static_cast< void >(glfwGetError(nullptr));

		glfwGetWindowSize(m_handle.get(), &widthPts, &heightPts);

		/* NOTE: We use the glfw handler to display errors. */
		switch ( glfwGetError(nullptr) )
		{
			case GLFW_NOT_INITIALIZED :
			case GLFW_PLATFORM_ERROR :
				return {DefaultWindowWidth, DefaultWindowHeight};

			case GLFW_NO_ERROR :
			default:
				break;
		}

		return {
			static_cast< uint32_t >(widthPts),
			static_cast< uint32_t >(heightPts)
		};
	}

	std::array< uint32_t, 4 >
	Window::getBorderSize () const noexcept
	{
		if ( m_windowLess )
		{
			return {
				static_cast< uint32_t >(m_state.borderLeftSize),
				static_cast< uint32_t >(m_state.borderTopSize),
				static_cast< uint32_t >(m_state.borderRightSize),
				static_cast< uint32_t >(m_state.borderBottomSize)
			};
		}

		int leftPts = -1;
		int topPts = -1;
		int rightPts = -1;
		int bottomPts = -1;

		/* NOTE: Clear a stale error first: the switch below reads the LAST error of the thread, and a leftover one
		 * from an unrelated call made this getter return its defaults. */
		static_cast< void >(glfwGetError(nullptr));

		glfwGetWindowFrameSize(m_handle.get(), &leftPts, &topPts, &rightPts, &bottomPts);

		/* NOTE: We use the glfw handler to display errors. */
		switch ( glfwGetError(nullptr) )
		{
			case GLFW_NOT_INITIALIZED :
			case GLFW_PLATFORM_ERROR :
				return {0, 0, 0, 0};

			case GLFW_NO_ERROR :
			default:
				break;
		}

		return {
			static_cast< uint32_t >(leftPts),
			static_cast< uint32_t >(topPts),
			static_cast< uint32_t >(rightPts),
			static_cast< uint32_t >(bottomPts)
		};
	}

	std::array< int32_t, 2 >
	Window::getDesktopPosition (GLFWmonitor * monitor) const noexcept
	{
		if ( m_windowLess )
		{
			return {0, 0};
		}

		/* Get the proper monitor to query */
		if ( monitor == nullptr )
		{
			monitor = glfwGetPrimaryMonitor();

			if ( monitor == nullptr )
			{
				Tracer::error(ClassId, "Unable to query the primary monitor !");

				return {0, 0};
			}
		}

		int xPosition = -1;
		int yPosition = -1;

		/* NOTE: Clear a stale error first: the switch below reads the LAST error of the thread, and a leftover one
		 * from an unrelated call made this getter return its defaults. */
		static_cast< void >(glfwGetError(nullptr));

		glfwGetMonitorPos(monitor, &xPosition, &yPosition);

		/* NOTE: We use the glfw handler to display errors. */
		switch ( glfwGetError(nullptr) )
		{
			case GLFW_NOT_INITIALIZED :
			case GLFW_PLATFORM_ERROR :
				return {0, 0};

			case GLFW_NO_ERROR :
				default:
					break;
		}

		return {xPosition, yPosition};
	}

	std::array< uint32_t, 2 >
	Window::getDesktopSize (GLFWmonitor * monitor) const noexcept
	{
		if ( m_windowLess )
		{
			/* NOTE: Deluxe monitor! */
			return {4096, 4096};
		}

		/* Get the proper monitor to query */
		if ( monitor == nullptr )
		{
			monitor = glfwGetPrimaryMonitor();

			if ( monitor == nullptr )
			{
				Tracer::error(ClassId, "Unable to query the primary monitor !");

				return {0, 0};
			}
		}

		const auto * mode = glfwGetVideoMode(monitor);

		/* NOTE: We use the glfw handler to display errors. */
		if ( mode == nullptr )
		{
			return {0, 0};
		}

		return {
			static_cast< uint32_t >(mode->width),
			static_cast< uint32_t >(mode->height)
		};
	}

	void
	Window::refreshMonitorDevices () noexcept
	{
		m_monitorDevices.clear();

		const auto monitors = Window::getMonitors();

		if ( monitors.empty() )
		{
			return;
		}

		auto * primaryMonitor = glfwGetPrimaryMonitor();

		for ( auto * monitor : monitors )
		{
			if ( m_monitorDevices.full() )
			{
				break;
			}

			MonitorDevice device;

			/* Name. */
			if ( const auto * monitorName = glfwGetMonitorName(monitor); monitorName != nullptr )
			{
				device.name = monitorName;
			}

			/* Primary flag. */
			device.primary = (monitor == primaryMonitor);

			/* Physical size in millimeters. */
			int widthMM = 0;
			int heightMM = 0;
			glfwGetMonitorPhysicalSize(monitor, &widthMM, &heightMM);
			device.physicalWidthMM = widthMM;
			device.physicalHeightMM = heightMM;

			/* Position on virtual desktop. */
			int xPos = 0;
			int yPos = 0;
			glfwGetMonitorPos(monitor, &xPos, &yPos);
			device.positionX = xPos;
			device.positionY = yPos;

			/* Current video mode (resolution, refresh rate, color depth). */
			if ( const auto * mode = glfwGetVideoMode(monitor); mode != nullptr )
			{
				device.currentResolutionX = mode->width;
				device.currentResolutionY = mode->height;
				device.refreshRate = mode->refreshRate;
				device.colorDepth = mode->redBits + mode->greenBits + mode->blueBits;
			}

			/* Content scale (HiDPI). */
			float xScale = 1.0F;
			float yScale = 1.0F;
			glfwGetMonitorContentScale(monitor, &xScale, &yScale);
			device.contentScaleX = xScale;
			device.contentScaleY = yScale;

			m_monitorDevices.emplace_back(std::move(device));
		}
	}

	std::array< uint32_t, 2 >
	Window::getFramebufferSize (bool applyScale) const noexcept
	{
		if ( m_windowLess )
		{
			return {m_state.windowWidth, m_state.windowHeight};
		}

		int widthPx = -1;
		int heightPx = -1;

		/* NOTE: Clear a stale error first: the switch below reads the LAST error of the thread, and a leftover one
		 * from an unrelated call made this getter return its defaults. */
		static_cast< void >(glfwGetError(nullptr));

		glfwGetFramebufferSize(m_handle.get(), &widthPx, &heightPx);

		/* NOTE: We use the glfw handler to display errors. */
		switch ( glfwGetError(nullptr) )
		{
			case GLFW_NOT_INITIALIZED :
			case GLFW_PLATFORM_ERROR :
				return {DefaultWindowWidth, DefaultWindowHeight};

			case GLFW_NO_ERROR :
			default:
				break;
		}

		if ( applyScale )
		{
			const auto scale = this->getContentScale();

			/* NOTE: A zero, negative or non-finite scale gives the unscaled size (a division by it was cast to an
			 * integer: UB on an infinity). */
			if ( !std::isfinite(scale[0]) || !std::isfinite(scale[1]) || scale[0] <= 0.0F || scale[1] <= 0.0F )
			{
				return {static_cast< uint32_t >(std::max(widthPx, 0)), static_cast< uint32_t >(std::max(heightPx, 0))};
			}

			const auto scaledWidth = std::floor(static_cast< float >(widthPx) / scale[0]);
			/* NOTE: Per-axis scale — the height uses the Y scale. */
			const auto scaledHeight = std::floor(static_cast< float >(heightPx) / scale[1]);

			return {
				static_cast< uint32_t >(scaledWidth),
				static_cast< uint32_t >(scaledHeight)
			};
		}

		return {
			static_cast< uint32_t >(widthPx),
			static_cast< uint32_t >(heightPx)
		};
	}

	std::array< float, 2 >
	Window::getContentScale () const noexcept
	{
		if ( m_windowLess )
		{
			return {m_state.contentXScale, m_state.contentYScale};
		}

		std::array< float, 2 > scale{0.0F, 0.0F};

		/* NOTE: Clear a stale error first: the switch below reads the LAST error of the thread, and a leftover one
		 * from an unrelated call made this getter return its defaults. */
		static_cast< void >(glfwGetError(nullptr));

		glfwGetWindowContentScale(m_handle.get(), scale.data(), scale.data()+1);

		/* NOTE: We use the glfw handler to display errors. */
		switch ( glfwGetError(nullptr) )
		{
			case GLFW_NOT_INITIALIZED :
			case GLFW_PLATFORM_ERROR :
				scale[0] = 1.0F;
				scale[1] = 1.0F;
				break;

			case GLFW_NO_ERROR :
			default:
				break;
		}

		return scale;
	}

	float
	Window::aspectRatio () const noexcept
	{
		if ( m_state.framebufferWidth == 0 || m_state.framebufferHeight == 0 )
		{
			return 1.0F;
		}

		return static_cast< float >(m_state.framebufferWidth) / static_cast< float >(m_state.framebufferHeight);
	}

	std::string
	Window::getWindowStateString (bool directData) const noexcept
	{
		std::stringstream output;

		if ( directData )
		{
			const auto position = this->getPosition();
			const auto size = this->getSize();
			const auto borderSize = this->getBorderSize();
			const auto scale = this->getContentScale();
			const auto framebufferSize = this->getFramebufferSize();

			output <<
				"Desktop direct info :" "\n"
				" - Window X position : " << position[0] << "\n"
				" - Window Y position : " << position[1] << "\n"

				"Window direct info :" "\n"
				" - Width : " << size[0] << "pt" "\n"
				" - Height : " << size[1] << "pt" "\n"
				" - Left border size : " << borderSize[0] << "pt" "\n"
				" - Top border size : " << borderSize[1] << "pt" "\n"
				" - Right border size : " << borderSize[2] << "pt" "\n"
				" - Bottom border size : " << borderSize[3] << "pt" "\n"
				" - Content scale on X axis : " << scale[0] << "\n"
				" - Content scale on Y axis : " << scale[1] << "\n"

				"Framebuffer direct info :" "\n"
				" - Width : " << framebufferSize[0] << "px" "\n"
				" - Height : " << framebufferSize[1] << "px" "\n";
		}
		else
		{
			output <<
				"Desktop info :" "\n"
				" - Window X position : " << m_state.windowXPosition << "\n"
				" - Window Y position : " << m_state.windowYPosition << "\n"

				"Window info :" "\n"
				" - Width : " << m_state.windowWidth << "pt" "\n"
				" - Height : " << m_state.windowHeight << "pt" "\n"
				" - Left border size : " << m_state.borderLeftSize << "pt" "\n"
				" - Top border size : " << m_state.borderTopSize << "pt" "\n"
				" - Right border size : " << m_state.borderRightSize << "pt" "\n"
				" - Bottom border size : " << m_state.borderBottomSize << "pt" "\n"
				" - Content scale on X axis : " << m_state.contentXScale << "\n"
				" - Content scale on Y axis : " << m_state.contentYScale << "\n"

				"Framebuffer info :" "\n"
				" - Width : " << m_state.framebufferWidth << "px" "\n"
				" - Height : " << m_state.framebufferHeight << "px" "\n";
		}

		return output.str();
	}

	std::string
	Window::getWindowAttribString () const noexcept
	{
		if ( m_windowLess )
		{
			return "Windowless mode!";
		}

		std::stringstream output;

		output <<
			"Window related attributes :" "\n"
			" - GLFW_FOCUSED : " << glfwGetWindowAttrib(m_handle.get(), GLFW_FOCUSED) << "\n"
			" - GLFW_ICONIFIED : " << glfwGetWindowAttrib(m_handle.get(), GLFW_ICONIFIED) << "\n"
			" - GLFW_MAXIMIZED : " << glfwGetWindowAttrib(m_handle.get(), GLFW_MAXIMIZED) << "\n"
			" - GLFW_HOVERED : " << glfwGetWindowAttrib(m_handle.get(), GLFW_HOVERED) << "\n"
			" - GLFW_VISIBLE : " << glfwGetWindowAttrib(m_handle.get(), GLFW_VISIBLE) << "\n"
			" - GLFW_RESIZABLE : " << glfwGetWindowAttrib(m_handle.get(), GLFW_RESIZABLE) << "\n"
			" - GLFW_DECORATED : " << glfwGetWindowAttrib(m_handle.get(), GLFW_DECORATED) << "\n"
			" - GLFW_AUTO_ICONIFY : " << glfwGetWindowAttrib(m_handle.get(), GLFW_AUTO_ICONIFY) << "\n"
			" - GLFW_FLOATING : " << glfwGetWindowAttrib(m_handle.get(), GLFW_FLOATING) << "\n"
			" - GLFW_TRANSPARENT_FRAMEBUFFER : " << glfwGetWindowAttrib(m_handle.get(), GLFW_TRANSPARENT_FRAMEBUFFER) << "\n"
			" - GLFW_FOCUS_ON_SHOW : " << glfwGetWindowAttrib(m_handle.get(), GLFW_FOCUS_ON_SHOW) << "\n\n"

			"Context related attributes :" "\n"
			" - GLFW_CLIENT_API : " << glfwGetWindowAttrib(m_handle.get(), GLFW_CLIENT_API) << "\n"
			" - GLFW_CONTEXT_CREATION_API : " << glfwGetWindowAttrib(m_handle.get(), GLFW_CONTEXT_CREATION_API) << "\n"
			" - GLFW_CONTEXT_VERSION_MAJOR : " << glfwGetWindowAttrib(m_handle.get(), GLFW_CONTEXT_VERSION_MAJOR) << "\n"
			" - GLFW_CONTEXT_VERSION_MINOR : " << glfwGetWindowAttrib(m_handle.get(), GLFW_CONTEXT_VERSION_MINOR) << "\n"
			" - GLFW_CONTEXT_REVISION : " << glfwGetWindowAttrib(m_handle.get(), GLFW_CONTEXT_REVISION) << "\n"
			" - GLFW_OPENGL_FORWARD_COMPAT : " << glfwGetWindowAttrib(m_handle.get(), GLFW_OPENGL_FORWARD_COMPAT) << "\n"
			" - GLFW_OPENGL_DEBUG_CONTEXT : " << glfwGetWindowAttrib(m_handle.get(), GLFW_OPENGL_DEBUG_CONTEXT) << "\n"
			" - GLFW_OPENGL_PROFILE : " << glfwGetWindowAttrib(m_handle.get(), GLFW_OPENGL_PROFILE) << "\n"
			" - GLFW_CONTEXT_RELEASE_BEHAVIOR : " << glfwGetWindowAttrib(m_handle.get(), GLFW_CONTEXT_RELEASE_BEHAVIOR) << "\n"
			" - GLFW_CONTEXT_NO_ERROR : " << glfwGetWindowAttrib(m_handle.get(), GLFW_CONTEXT_NO_ERROR) << "\n"
			" - GLFW_CONTEXT_ROBUSTNESS : " << glfwGetWindowAttrib(m_handle.get(), GLFW_CONTEXT_ROBUSTNESS) << '\n';

		return output.str();
	}

	bool
	Window::create (int width, int height, int monitorNumber, bool fullscreenMode) noexcept
	{
		/* Parameters for creating the handle. */
		GLFWmonitor * monitor = nullptr;

		if ( fullscreenMode )
		{
			monitor = Window::getMonitor(monitorNumber);

			/* If one of the size is automatic,
			 * we use the current mode of the monitor */
			if ( width == Automatic || height == Automatic )
			{
				const auto * currentMode = monitor != nullptr ? glfwGetVideoMode(monitor) : nullptr;

				/* NOTE: No monitor (or no mode) to take the size from: refused, it was dereferenced. */
				if ( currentMode == nullptr )
				{
					Tracer::error(ClassId, "No video mode to take the automatic fullscreen size from !");

					return false;
				}

				width = currentMode->width;
				height = currentMode->height;
			}
		}

		/* Checks sizes parameters. */
		if ( width <= 0 || height <= 0 )
		{
			TraceFatal{ClassId} << "Trying to create a window with invalid size (" << width << "x" << height << ") !";

			return false;
		}

		/* Creates the new handle. */
		m_handle = std::unique_ptr< GLFWwindow, std::function< void (GLFWwindow *) > >(
			glfwCreateWindow(width, height, m_title.c_str(), monitor, nullptr),
			glfwDestroyWindow
		);

		if ( m_handle == nullptr )
		{
			TraceFatal{ClassId} << "Unable to create a " << width << "x" << height << " window !";

			return false;
		}

		this->setFramebufferState(static_cast< uint32_t >(width), static_cast< uint32_t >(height));

		/* Register all callbacks related to the window object. */
		glfwSetWindowUserPointer(m_handle.get(), &m_callbackContext);
		glfwSetWindowPosCallback(m_handle.get(), windowPositionCallback);
		glfwSetWindowSizeCallback(m_handle.get(), windowSizeCallback);
		glfwSetWindowCloseCallback(m_handle.get(), windowCloseCallback);
		glfwSetWindowRefreshCallback(m_handle.get(), windowRefreshCallback);
		glfwSetWindowFocusCallback(m_handle.get(), windowFocusCallback);
		glfwSetWindowIconifyCallback(m_handle.get(), windowIconifyCallback);
		glfwSetWindowMaximizeCallback(m_handle.get(), windowMaximizeCallback);
		glfwSetFramebufferSizeCallback(m_handle.get(), framebufferSizeCallback);
		glfwSetWindowContentScaleCallback(m_handle.get(), windowContentScaleCallback);

#if IS_WINDOWS
		/* NOTE: Always subclassed for the end of the user session (a clean stop instead of a killed process, owner
		 * decision 2026-10-11). The resize pause stays disabled.
		 * TODO: Make the resize pause global on all systems and optional. */
		this->setupWindowsResizeHandling(false);
#endif

		return true;
	}

	void
	Window::initializeState (bool fakeWindow) noexcept
	{
		if ( fakeWindow )
		{
			/* The position (top left) of the window in the desktop screen. */
			m_state.windowXPosition = 0;
			m_state.windowYPosition = 0;

			/* The window dimension expressed in the OS/desktop screen. */
			m_state.windowWidth = DefaultWindowWidth;
			m_state.windowHeight = DefaultWindowHeight;

			/* The window borders sizes (Depend on the OS/desktop). */
			m_state.borderLeftSize = 0;
			m_state.borderTopSize = 0;
			m_state.borderRightSize = 0;
			m_state.borderBottomSize = 0;

			/* The content scale factor from the desktop (HDPI screen). */
			m_state.contentXScale = 1.0F;
			m_state.contentYScale = 1.0F;

			/* The framebuffer of the window expressed in pixels. */
			this->setFramebufferState(DefaultWindowWidth, DefaultWindowHeight);
		}
		else
		{
			/* The position (top left) of the window in the desktop screen. */
			const auto position = this->getPosition();

			m_state.windowXPosition = position[0];
			m_state.windowYPosition = position[1];

			/* The window dimension expressed in the OS/desktop screen. */
			const auto size = this->getSize();

			m_state.windowWidth = size[0];
			m_state.windowHeight = size[1];

			/* The window borders sizes (Depend on the OS/desktop). */
			const auto borderSize = this->getBorderSize();

			m_state.borderLeftSize = static_cast< int32_t >(borderSize[0]);
			m_state.borderTopSize = static_cast< int32_t >(borderSize[1]);
			m_state.borderRightSize = static_cast< int32_t >(borderSize[2]);
			m_state.borderBottomSize = static_cast< int32_t >(borderSize[3]);

			/* The content scale factor from the desktop (HDPI screen). */
			const auto scale = this->getContentScale();

			m_state.contentXScale = scale[0];
			m_state.contentYScale = scale[1];

			/* The framebuffer of the window expressed in pixels. */
			const auto framebufferSize = this->getFramebufferSize(); // Gives incorrect data at startup.

			this->setFramebufferState(framebufferSize[0], framebufferSize[1]);
		}
	}

	bool
	Window::checkMonitors (bool showInformation) noexcept
	{
		/* Populate the monitor cache. */
		this->refreshMonitorDevices();

		/* Fault injection: no monitor found (test builds only). */
		if constexpr ( FaultInjectionEnabled )
		{
			if ( FaultInjection::consumeNoMonitorRead() )
			{
				Tracer::warning(ClassId, "FAULT INJECTION: the monitor list is reported empty.");

				m_monitorDevices.clear();
			}
		}

		/* NOTE: The caller decides (Window::onInitialize() reads the list again before refusing). */
		if ( m_monitorDevices.empty() )
		{
			return false;
		}

		if ( showInformation )
		{
			TraceInfo{ClassId} << m_monitorDevices.size() << " monitor(s) available(s).";

			/* Detailed logging per monitor uses GLFW handles for video modes. */
			const auto monitors = Window::getMonitors();

			for ( auto * monitor : monitors )
			{
				const auto modes = Window::getMonitorModes(monitor);

				TraceInfo info{ClassId};

				info << "Monitor '" << glfwGetMonitorName(monitor) << "' added with " << modes.size() << " modes available :" "\n";

				for ( const auto & mode : modes )
				{
					const auto bits = mode.redBits + mode.greenBits + mode.blueBits;

					info << "\t" " - " << mode.width << 'x' << mode.height << 'x' << bits << '@' << mode.refreshRate << "hz" "\n";
				}
			}
		}

		/* Register the hot-plug callback and its receiver (the callback carries no user pointer). */
		if ( !m_monitorCallbackRegistration.active() )
		{
			if ( s_monitorCallbackReceiver != nullptr )
			{
				Tracer::error(ClassId, "Another window already receives the monitor hot-plug events : this one will not.");
			}
			else
			{
				s_monitorCallbackReceiver = this;

				glfwSetMonitorCallback(monitorConfigurationChanged);

				m_monitorCallbackRegistration = ScopedRegistration{[] () {
					/* NOTE: After glfwTerminate() GLFW refuses the call (GLFW_NOT_INITIALIZED, no effect). */
					glfwSetMonitorCallback(nullptr);

					s_monitorCallbackReceiver = nullptr;
				}};
			}
		}

		return true;
	}

	std::vector< GLFWmonitor * >
	Window::getMonitors () noexcept
	{
		std::vector< GLFWmonitor * > list;

		int count = 0;

		GLFWmonitor *  const * monitors = glfwGetMonitors(&count);

		if ( count > 0 && monitors != nullptr )
		{
			list.reserve(static_cast< size_t >(count));

			for ( int index = 0; index < count; index++ )
			{
				list.emplace_back(monitors[index]);
			}
		}

		return list;
	}

	GLFWmonitor *
	Window::getMonitor (int32_t desiredMonitorIndex) const noexcept
	{
		const auto monitors = Window::getMonitors();

		if ( monitors.empty() )
		{
			Tracer::error(ClassId, "The is no monitor on this system !");

			return nullptr;
		}

		const auto monitorIndex = desiredMonitorIndex < 0 ?
			m_primaryServices.settings().getOrSetDefault< uint32_t >(VideoPreferredMonitorKey, DefaultVideoPreferredMonitor) :
			static_cast< uint32_t >(desiredMonitorIndex);

		if ( monitorIndex >= monitors.size() )
		{
			TraceError{ClassId} <<
				"The monitor #" << monitorIndex << " doesn't exists. "
				"Using the primary monitor.";

			return glfwGetPrimaryMonitor();
		}

		return monitors[monitorIndex];
	}

	std::vector< GLFWvidmode >
	Window::getMonitorModes (GLFWmonitor * monitor) noexcept
	{
		std::vector< GLFWvidmode > list;

		int count = 0;

		const GLFWvidmode * modes = glfwGetVideoModes(monitor, &count);

		if ( count > 0 && modes != nullptr )
		{
			list.reserve(static_cast< size_t >(count));

			for ( int index = 0; index < count; index++ )
			{
				list.emplace_back(modes[index]);
			}
		}

		return list;
	}

	ScopedRegistration
	Window::attachInputManager (Input::Manager & inputManager) noexcept
	{
		if ( m_callbackContext.inputManager != nullptr )
		{
			Tracer::error(ClassId, "An input manager is already attached to this window !");

			return {};
		}

		m_callbackContext.inputManager = &inputManager;

		return ScopedRegistration{[this] () {
			m_callbackContext.inputManager = nullptr;
		}};
	}

	void
	Window::raiseNotification (NotificationCode code) noexcept
	{
		/* NOTE: A GLFW callback of a Wayland window runs under the native-surface lock, which the rendering thread takes
		 * to present while it holds the scene access: nothing but the record may run there. An observer that waits for
		 * the rendering thread (Core::stop() removes the scene) would never return. pumpEvents() delivers. */
		if ( this->isDeliveryDeferred() )
		{
			m_recordedEvents.emplace_back(RecordedNotification{.code = code});

			return;
		}

		this->notify(code);
	}

	bool
	Window::refuseDispatchOnLostDisplay () noexcept
	{
		if ( m_displayConnectionLost )
		{
			return true;
		}

		if ( !this->isDisplayConnectionLost() )
		{
			return false;
		}

		m_displayConnectionLost = true;

		/* NOTE: Once. The engine stops on its own (Core::stopOnDisplayLoss()); GLFW would have said it through a close
		 * request at its next flush, had its dispatch come back. */
		this->raiseNotification(OSLostDisplayConnection);

		return true;
	}

	void
	Window::deliverRecordedEvents () noexcept
	{
		while ( m_recordedEventCursor < m_recordedEvents.size() )
		{
			/* NOTE: Taken by value and counted as delivered FIRST: a handler may pump the window again (a native dialog's
			 * modal loop), which appends to the queue, delivers what follows from here and leaves the queue empty. */
			const auto recorded = m_recordedEvents[m_recordedEventCursor];

			++m_recordedEventCursor;

			if ( const auto * notification = std::get_if< RecordedNotification >(&recorded); notification != nullptr )
			{
				this->notify(notification->code);
			}
			else if ( const auto * inputEvent = std::get_if< Input::Event >(&recorded); inputEvent != nullptr && m_callbackContext.inputManager != nullptr )
			{
				m_callbackContext.inputManager->deliverEvent(*inputEvent);
			}
		}

		m_recordedEvents.clear();
		m_recordedEventCursor = 0;
	}

	void
	Window::framebufferSizeCallback (GLFWwindow * window, int width, int height) noexcept
	{
		if constexpr ( WindowEventsDebugEnabled )
		{
			TraceInfo{ClassId} << "Framebuffer size changed to " << width << "x" << height << " px." "\n";
		}

		auto * _this = Window::fromHandle(window);

		if ( _this == nullptr )
		{
			return;
		}

		/* NOTE: Save the state. */
		_this->setFramebufferState(static_cast< uint32_t >(width), static_cast< uint32_t >(height));

		/* NOTE: Refresh the window size too: on Wayland, glfwSetWindowSize() calls back only the framebuffer size
		 * (GLFW 3.5 wl_window.c resizeWindow()), so the window size stayed the old one and was saved as such. */
		int widthPts = 0;
		int heightPts = 0;

		glfwGetWindowSize(window, &widthPts, &heightPts);

		if ( widthPts > 0 && heightPts > 0 )
		{
			_this->m_state.windowWidth = static_cast< uint32_t >(widthPts);
			_this->m_state.windowHeight = static_cast< uint32_t >(heightPts);
		}

		_this->raiseNotification(OSNotifiesFramebufferResized);
	}

	void
	Window::windowRefreshCallback (GLFWwindow * window) noexcept
	{
		if constexpr ( WindowEventsDebugEnabled )
		{
			TraceInfo{ClassId} << "Window refresh request." "\n";
		}

		auto * _this = Window::fromHandle(window);

		if ( _this == nullptr )
		{
			return;
		}

		_this->raiseNotification(OSRequestsToRefreshContent);
	}

	void
	Window::windowSizeCallback (GLFWwindow * window, int width, int height) noexcept
	{
		if constexpr ( WindowEventsDebugEnabled )
		{
			TraceInfo{ClassId} << "Window size changed to " << width << "x" << height << " pt." "\n";
		}

		auto * _this = Window::fromHandle(window);

		if ( _this == nullptr )
		{
			return;
		}

		/* NOTE: Save the state. */
		_this->m_state.windowWidth = static_cast< uint32_t >(width);
		_this->m_state.windowHeight = static_cast< uint32_t >(height);

		/* NOTE: Refresh the window border sizes in case of, there is no event for this. */
		glfwGetWindowFrameSize(
			window,
			&_this->m_state.borderLeftSize,
			&_this->m_state.borderTopSize,
			&_this->m_state.borderRightSize,
			&_this->m_state.borderBottomSize
		);

		/* NOTE: macOS: a zoom (-[NSWindow zoom:]: Window > Zoom, the green button, glfwMaximizeWindow()) moves the window
		 * as it resizes it, and GLFW calls back the size only, never the position: getState() kept the place before the
		 * zoom through every maximize / restore (Apple M6, macOS 27.2.1, 2026-12-19). The position is read with the size.
		 * GLFW calls this back on the main thread (from glfwPollEvents()), the thread that reads the cached state
		 * (console commands, Core::onWindowChanged()). Linux and Windows call the position back themselves. */
		if constexpr ( IsMacOS )
		{
			int xPosition = 0;
			int yPosition = 0;

			glfwGetWindowPos(window, &xPosition, &yPosition);

			if ( xPosition != _this->m_state.windowXPosition || yPosition != _this->m_state.windowYPosition )
			{
				_this->m_state.windowXPosition = xPosition;
				_this->m_state.windowYPosition = yPosition;

				_this->raiseNotification(OSNotifiesWindowMovedTo);
			}
		}

		_this->raiseNotification(OSNotifiesWindowResized);
	}

	void
	Window::windowPositionCallback (GLFWwindow * window, int xPosition, int yPosition) noexcept
	{
		if constexpr ( WindowEventsDebugEnabled )
		{
			TraceInfo{ClassId} << "Window position changed to X:" << xPosition << ", Y:" << yPosition << "." "\n";
		}

		auto * _this = Window::fromHandle(window);

		if ( _this == nullptr )
		{
			return;
		}

		/* NOTE: Save the state. */
		_this->m_state.windowXPosition = xPosition;
		_this->m_state.windowYPosition = yPosition;

		_this->raiseNotification(OSNotifiesWindowMovedTo);
	}

	void
	Window::monitorConfigurationChanged (GLFWmonitor * /*monitor*/, int event) noexcept
	{
		if constexpr ( WindowEventsDebugEnabled )
		{
			TraceInfo{ClassId} << "Monitor configuration changed (Monitor " << ( event == GLFW_CONNECTED ? "connected" : "disconnected") << ")." "\n";
		}

		switch ( event )
		{
			case GLFW_CONNECTED :
				Tracer::info(ClassId, "New monitor added to the configuration !");
				break;

			case GLFW_DISCONNECTED :
				Tracer::info(ClassId, "New monitor removed from the configuration !");
				break;

			default:
				break;
		}

		/* Refresh the monitor cache and notify observers. */
		if ( s_monitorCallbackReceiver != nullptr )
		{
			s_monitorCallbackReceiver->refreshMonitorDevices();
			s_monitorCallbackReceiver->raiseNotification(OSMonitorConfigurationChanged);
		}
	}

	void
	Window::windowCloseCallback (GLFWwindow * window) noexcept
	{
		if constexpr ( WindowEventsDebugEnabled )
		{
			TraceInfo{ClassId} << "Window close requested." "\n";
		}

		auto * _this = Window::fromHandle(window);

		if ( _this == nullptr )
		{
			return;
		}

		/* We clear the close bit.
		 * The engine window itself is in the running state. */
		glfwSetWindowShouldClose(window, GLFW_FALSE);

		/* NOTE: GLFW (Wayland) also raises a close request when the display connection died, at every event poll: that is
		 * no user's close, the engine must stop on its own (Core::stopOnDisplayLoss()). */
		if ( _this->isDisplayConnectionLost() )
		{
			/* Once: the pump's own test (refuseDispatchOnLostDisplay()) then stays silent, and so does the next poll. */
			if ( !_this->m_displayConnectionLost )
			{
				_this->m_displayConnectionLost = true;

				_this->raiseNotification(OSLostDisplayConnection);
			}

			return;
		}

		/* Send the signal to the engine */
		_this->raiseNotification(OSRequestsToTerminate);
	}

	void
	Window::windowFocusCallback (GLFWwindow * window, int focused) noexcept
	{
		if constexpr ( WindowEventsDebugEnabled )
		{
			TraceInfo{ClassId} << "Window is " << ( focused == GLFW_TRUE ? "focused" : "blurred" ) << "." "\n";
		}

		auto * _this = Window::fromHandle(window);

		if ( _this == nullptr )
		{
			return;
		}

		_this->raiseNotification(focused == GLFW_TRUE ? OSNotifiesWindowGetFocus : OSNotifiesWindowLostFocus);
	}

	void
	Window::windowIconifyCallback (GLFWwindow * window, int hidden) noexcept
	{
		if constexpr ( WindowEventsDebugEnabled )
		{
			TraceInfo{ClassId} << "Window is " << ( hidden == GLFW_TRUE ? "hidden" : "visible" ) << "." "\n";
		}

		auto * _this = Window::fromHandle(window);

		if ( _this == nullptr )
		{
			return;
		}

		_this->raiseNotification(hidden == GLFW_TRUE ? OSNotifiesWindowHidden : OSNotifiesWindowVisible);
	}

	void
	Window::windowMaximizeCallback (GLFWwindow * window, int maximized) noexcept
	{
		if constexpr ( WindowEventsDebugEnabled )
		{
			TraceInfo{ClassId} << "Window is " << ( maximized == GLFW_TRUE ? "maximized" : "minimized" ) << "." "\n";
		}

		auto * _this = Window::fromHandle(window);

		if ( _this == nullptr )
		{
			return;
		}

		_this->raiseNotification(maximized == GLFW_TRUE ? OSNotifiesWindowSizeMaximized : OSNotifiesWindowSizeMinimized);
	}

	void
	Window::windowContentScaleCallback (GLFWwindow * window, float xScale, float yScale) noexcept
	{
		if constexpr ( WindowEventsDebugEnabled )
		{
			TraceInfo{ClassId} << "Window scale changed to X:" << xScale << ", Y:" << yScale << "." "\n";
		}

		auto * _this = Window::fromHandle(window);

		if ( _this == nullptr )
		{
			return;
		}

		/* NOTE: Save the state. */
		_this->m_state.contentXScale = xScale;
		_this->m_state.contentYScale = yScale;

		_this->raiseNotification(OSRequestsToRescaleContentBy);
	}
}
