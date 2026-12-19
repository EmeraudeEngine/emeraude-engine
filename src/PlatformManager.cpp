/*
 * src/PlatformManager.cpp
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

#include "PlatformManager.hpp"

/* Project configuration. */
#include "emeraude_platform.hpp"

/* STL inclusions. */
#include <cstdint> // IWYU pragma: keep (the macOS branch: uint32_t)
#include <filesystem>
#include <string_view> // IWYU pragma: keep (the macOS branch: isSwitchPresent() with two names)

/* Third-party inclusions. */
#include "GLFW/glfw3.h"

/* Local inclusions. */
#include "Arguments.hpp"
#include "BlobTrait.hpp"
#include "FileSystem.hpp"
#include "IO/IO.hpp"
#include "PlatformSpecific/Helpers.hpp"
#include "PlatformSpecific/SystemInfo.hpp"
#include "PrimaryServices.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"
#include "SharedMutex.hpp"
#include "Tracer.hpp"

namespace EmEn
{
	using namespace Base;

	bool
	PlatformManager::onInitialize () noexcept
	{
		const auto & arguments = m_primaryServices.arguments();
		auto & settings = m_primaryServices.settings();
		
		m_showInformation =
			settings.getOrSetDefault< bool >(VideoShowInformationKey, DefaultVideoShowInformation) ||
			arguments.isSwitchPresent("--show-all-infos") ||
			arguments.isSwitchPresent("--show-video-infos");

		glfwSetErrorCallback(Tracer::traceGLFW);

#if IS_WINDOWS
		/* NOTE: Owner rule C (2026-10-12): the engine converts every path explicitly, and the application manifest declares
		 * the UTF-8 code page for the third-party code that uses the ANSI APIs. Without it, the Vulkan loader lists no
		 * layer under a non-ASCII install directory (docs/caution-points.md). */
		if ( const auto codePage = PlatformSpecific::getActiveCodePage(); codePage != CP_UTF8 )
		{
			TraceWarning{ClassId} <<
				"The process code page is " << codePage << ", not UTF-8 (" << CP_UTF8 << ") : the application manifest lacks "
				"<activeCodePage>UTF-8</activeCodePage>. Third-party code using the ANSI file APIs (the Vulkan loader) cannot "
				"open a path outside that code page.";
		}
#endif

		/* GLFW_JOYSTICK_HAT_BUTTONS specifies whether to also expose joystick hats as buttons,
		 * for compatibility with earlier versions of GLFW that did not have glfwGetJoystickHats.
		 * Possible values are GLFW_TRUE and GLFW_FALSE. */
		glfwInitHint(GLFW_JOYSTICK_HAT_BUTTONS, GLFW_TRUE);

		if constexpr ( IsMacOS)
		{
			/* GLFW_COCOA_CHDIR_RESOURCES specifies whether to set the current directory to the application
			 * to the Contents/Resources subdirectory of the application's bundle, if present. */
			glfwInitHint(GLFW_COCOA_CHDIR_RESOURCES, GLFW_TRUE);
			/* GLFW_COCOA_MENUBAR specifies whether to create a basic menu bar, either from a nib or manually,
			 * when the first window is created, which is when AppKit is initialized. */
			glfwInitHint(GLFW_COCOA_MENUBAR, GLFW_TRUE);
		}

		/* NOTE: The loader's environment (shipped layers, macOS bundled driver) was written by
		 * prepareVulkanLoaderEnvironment(), called by the consumer's main() before any thread: only READ here. */
		{
			const auto layerPath = PlatformSpecific::readEnvironmentVariable("VK_ADD_LAYER_PATH");

			if ( layerPath.find("explicit_layer.d") != std::string::npos )
			{
				TraceInfo{ClassId} << "Vulkan layer search path : '" << layerPath << "'.";
			}
			else
			{
				TraceWarning{ClassId} <<
					"No shipped layer directory in VK_ADD_LAYER_PATH : either main() did not call "
					"PlatformManager::prepareVulkanLoaderEnvironment() before any thread, or no 'vulkan/explicit_layer.d' sits "
					"beside the binary (nor in a macOS bundle's Contents/Resources). The validation layer may not be found.";
			}

#if IS_MACOS
			if ( const auto driverFiles = PlatformSpecific::readEnvironmentVariable("VK_DRIVER_FILES"); !driverFiles.empty() )
			{
				TraceInfo{ClassId} << "Vulkan loader restricted to the driver manifest '" << driverFiles << "'.";
			}
#endif
		}

#if IS_MACOS
		/* NOTE: Before glfwInit() (the application checks in with the system there, and App Nap counts from that
		 * moment): a process that shows no window is otherwise demoted 30 s later, its logic thread losing its real-time
		 * policy (owner decision 2026-11-22: every run). A refusal costs the timing of a window-less run, never the
		 * start. */
		if ( m_processActivity.begin() )
		{
			TraceInfo{ClassId} << "The process is declared active to the system (no App Nap, latency critical).";
		}
		else
		{
			TraceWarning{ClassId} << "Unable to declare the process active to the system : App Nap may demote it when it shows no window.";
		}

		/* NOTE: Before glfwInit() (NSApplication starts there): a crash must never make the next launch wait on AppKit's
		 * "reopen the windows?" modal. NSUserDefaults is thread-safe. */
		PlatformSpecific::disableWindowStateRestoration();

		/* NOTE: Before glfwInit() (the monitors are listed there, and GLFW skips a sleeping display): a launch while the
		 * display sleeps must still find a monitor (owner decision 2026-10-11). A window-less run creates no window and
		 * lists no monitor (Window::onInitialize() returns before its monitor check, every monitor getter answers its
		 * window-less value): it leaves the displays asleep (owner decision 2026-12-19, the switch read here like in
		 * Window, Graphics::Renderer and Input::Manager). */
		if ( !arguments.isSwitchPresent("-W", "--window-less") )
		{
			constexpr uint32_t DisplayWakeTimeoutMilliseconds{5000};

			switch ( PlatformSpecific::wakeDisplays(DisplayWakeTimeoutMilliseconds) )
			{
				case PlatformSpecific::DisplayWakeResult::AlreadyAwake :
					break;

				case PlatformSpecific::DisplayWakeResult::Woken :
					TraceInfo{ClassId} << "Every display was asleep : woken to create the window.";
					break;

				case PlatformSpecific::DisplayWakeResult::StillAsleep :
					TraceWarning{ClassId} << "Every display is asleep and none woke up within " << DisplayWakeTimeoutMilliseconds << " ms : the window may find no monitor.";
					break;

				case PlatformSpecific::DisplayWakeResult::Failed :
					TraceWarning{ClassId} << "Unable to check or wake the displays (CoreGraphics / IOKit power management).";
					break;
			}
		}
#endif

		if constexpr ( IsLinux )
		{
			const auto enableWaylandLibDecor = settings.getOrSetDefault< bool >(GLFWWaylandEnableLibDecorKey, DefaultGLFWWaylandEnableLibDecor);
			const auto useX11XCB = settings.getOrSetDefault< bool >(GLFWX11UseXCBInsteadOfXLibKey, DefaultGLFWX11UseXCBInsteadOfXLib);
			const auto usePlatform = settings.getOrSetDefault< std::string >(GLFWUsePlatformKey, DefaultGLFWUsePlatform);

			int platform = GLFW_ANY_PLATFORM;
			
			if ( usePlatform == "Wayland" )
			{
				platform = GLFW_PLATFORM_WAYLAND;
			}
			else if ( usePlatform == "X11" )
			{
				platform = GLFW_PLATFORM_X11;
			}

			/* GLFW_PLATFORM specifies the platform to use for windowing and input. Possible values are GLFW_ANY_PLATFORM, GLFW_PLATFORM_WIN32, 
			 * GLFW_PLATFORM_COCOA, GLFW_PLATFORM_WAYLAND, GLFW_PLATFORM_X11 and GLFW_PLATFORM_NULL. The default value is GLFW_ANY_PLATFORM, 
			 * which will choose any platform the library includes support for except for the Null backend. */
			glfwInitHint(GLFW_PLATFORM, platform);

			/* GLFW_WAYLAND_LIBDECOR specifies whether to use libdecor for window decorations where available.
			 * Possible values are GLFW_WAYLAND_PREFER_LIBDECOR and GLFW_WAYLAND_DISABLE_LIBDECOR.
			 * This is ignored on other platforms. */
			glfwInitHint(GLFW_WAYLAND_LIBDECOR, enableWaylandLibDecor ? GLFW_WAYLAND_PREFER_LIBDECOR : GLFW_WAYLAND_DISABLE_LIBDECOR);

			/* GLFW_X11_XCB_VULKAN_SURFACE specifies whether to prefer the VK_KHR_xcb_surface extension for creating
			 * Vulkan surface, or whether to use the VK_KHR_xlib_surface extension. Possible values are GLFW_TRUE and GLFW_FALSE.
			 * This is ignored on other platforms. */
			glfwInitHint(GLFW_X11_XCB_VULKAN_SURFACE, useX11XCB ? GLFW_TRUE : GLFW_FALSE);
		}

		/* NOTE: The engine's own Vulkan loader (the external dependencies' one, by explicit path), opened before the
		 * first loader call and handed to GLFW, so GLFW never loads another one (CEF ships its own libvulkan /
		 * vulkan-1.dll next to the application, for its GPU process). */
		if ( !m_vulkanLoader.open(m_primaryServices.fileSystem().binaryDirectory()) )
		{
			return false;
		}

		glfwInitVulkanLoader(m_vulkanLoader.getInstanceProcAddr());

		if ( !m_glfw.initialize() )
		{
			Tracer::fatal(ClassId, "Unable to initialize GLFW. Aborting ...");

			return false;
		}

		/* Checks for Vulkan API support. */
		if ( glfwVulkanSupported() == GLFW_FALSE )
		{
			Tracer::fatal(ClassId, "Vulkan API is not supported by this system ! Aborting ...");

			/* NOTE: A service that fails is never terminated: GLFW is terminated here (its holder would otherwise do it
			 * at the destruction, after the loader is long unused). */
			m_glfw.terminate();

			return false;
		}

		if ( m_showInformation )
		{
			int glfwMajor = 0;
			int glfwMin = 0;
			int glfwRev = 0;

			glfwGetVersion(&glfwMajor, &glfwMin, &glfwRev);

			TraceSuccess{ClassId} << "GLFW version : " << glfwMajor << '.' << glfwMin << '.' << glfwRev << " initialized !";
		}

		return true;
	}

	bool
	PlatformManager::prepareVulkanLoaderEnvironment () noexcept
	{
		const auto binaryDirectory = PlatformSpecific::SystemInfo::getRealApplicationDir();

		if ( binaryDirectory.empty() )
		{
			return false;
		}

		/* NOTE: Beside the binary, or in Contents/Resources inside a macOS bundle. */
		const auto resourcesDirectory = FileSystem::resourcesDirectory(binaryDirectory);

		/* NOTE: The layers shipped with the application (the external dependencies' validation layer, copied by CMake)
		 * are found before any installed one. Nothing is enabled here: the layers stay what the settings or
		 * --set-vk-layers request. */
		const auto layerDirectory = resourcesDirectory / "vulkan" / "explicit_layer.d";

		bool prepared = false;

		if ( IO::directoryExists(layerDirectory) )
		{
			prepared = PlatformSpecific::prependVulkanLayerDirectory(layerDirectory);
		}

#if IS_MACOS
		/* NOTE: The first loader call scans every driver manifest, and a MoltenVK loaded from a second manifest (the
		 * LunarG SDK one) can never be unloaded. See pinVulkanLoaderToBundledDriver(). */
		static_cast< void >(PlatformSpecific::pinVulkanLoaderToBundledDriver(resourcesDirectory));
#endif

		return prepared;
	}

	Base::SharedMutex PlatformManager::s_GLFWAccess;
	bool PlatformManager::s_GLFWReady{false};

	PlatformManager::GLFWLibrary::~GLFWLibrary ()
	{
		this->terminate();
	}

	bool
	PlatformManager::GLFWLibrary::initialize () noexcept
	{
		if ( !m_initialized )
		{
			const Base::SharedMutexWriteLock lock{s_GLFWAccess};

			m_initialized = glfwInit() == GLFW_TRUE;
			s_GLFWReady = m_initialized;
		}

		return m_initialized;
	}

	void
	PlatformManager::GLFWLibrary::terminate () noexcept
	{
		if ( m_initialized )
		{
			const Base::SharedMutexWriteLock lock{s_GLFWAccess};

			s_GLFWReady = false;

			glfwTerminate();

			m_initialized = false;
		}
	}

	void
	PlatformManager::postEmptyEvent () noexcept
	{
		const Base::SharedMutexReadLock lock{s_GLFWAccess};

		if ( s_GLFWReady )
		{
			glfwPostEmptyEvent();
		}
	}

	bool
	PlatformManager::onTerminate () noexcept
	{
		m_glfw.terminate();

		/* Removing callback. */
		glfwSetErrorCallback(nullptr);

		/* NOTE: Last: GLFW and the Vulkan instance (terminated before this service) no longer use the loader. */
		m_vulkanLoader.close();

#if IS_MACOS
		m_processActivity.end();
#endif

		return true;
	}

	bool
	PlatformManager::isLinux () noexcept
	{
		const auto token = glfwGetPlatform();

		return token == GLFW_PLATFORM_WAYLAND || token == GLFW_PLATFORM_X11;
	}

	bool
	PlatformManager::isMacOS () noexcept
	{
		return glfwGetPlatform() == GLFW_PLATFORM_COCOA;
	}

	bool
	PlatformManager::isWindows () noexcept
	{
		return glfwGetPlatform() == GLFW_PLATFORM_WIN32;
	}

	bool
	PlatformManager::isUsingX11 () noexcept
	{
		return glfwGetPlatform() == GLFW_PLATFORM_X11;
	}

	bool
	PlatformManager::isUsingWayland () noexcept
	{
		return glfwGetPlatform() == GLFW_PLATFORM_WAYLAND;
	}
}
