/*
 * src/PlatformSpecific/Helpers.hpp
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

#pragma once

/* Project configuration. */
#include "emeraude_platform.hpp"
#include "emeraude_export.hpp"

/* STL inclusions. */
#if IS_WINDOWS
	#include <functional>
	#include <map>
	#include <optional>
#endif
#include <array>
#include <chrono> // IWYU pragma: keep (the time-constraint policy of macOS)
#include <cstdint> // IWYU pragma: keep (the Windows and macOS declarations)
#include <filesystem>
#include <optional>
#if IS_LINUX || IS_MACOS
	#include <csignal>
#endif
#include <functional>
#include <string>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#if IS_WINDOWS
	#ifndef NOMINMAX
	#define NOMINMAX
	#endif

	#ifndef WIN32_LEAN_AND_MEAN
	#define WIN32_LEAN_AND_MEAN
	#endif

	#include <Windows.h>
	#include <shtypes.h>
#endif

#if IS_WINDOWS
/* Forward declarations. */
namespace EmEn
{
	class Window;
}
#endif

namespace EmEn::PlatformSpecific
{
#if IS_WINDOWS
	/**
	 * @brief Returns a REG_SZ value from the Windows registry, under HKEY_LOCAL_MACHINE.
	 * @note The engine is built without exceptions: a missing key or an access failure is reported
	 * as an empty optional (the Windows error code is printed on the error stream), never thrown.
	 * @param regSubKey The sub-key path below HKLM.
	 * @param regValue The value name inside that key.
	 * @return std::optional< std::wstring > The value, or std::nullopt on failure.
	 */
	[[nodiscard]]
	EMEN_API std::optional< std::wstring > getStringValueFromHKLM (const std::wstring & regSubKey, const std::wstring & regValue) noexcept;

	/**
	 * @brief Converts a wide string to an ASCII string.
	 * @param input A reference to a wide string.
	 * @return std::string
	 */
	EMEN_API std::string
	convertWideToANSI (const std::wstring & input);

	/**
	 * @brief Converts an ASCII string to a wide string.
	 * @param input A reference to a string.
	 * @return std::string
	 */
	EMEN_API std::wstring
	convertANSIToWide (const std::string & input);

	/**
	 * @brief Converts a wide string to a UTF-8 string.
	 * @param input A reference to a wide string.
	 * @return std::string
	 */
	EMEN_API std::string
	convertWideToUTF8 (const std::wstring & input);

	/**
	 * @brief Converts a UTF-8 string to a wide string.
	 * @param input A reference to a string.
	 * @return std::string
	 */
	EMEN_API std::wstring
	convertUTF8ToWide (const std::string & input);

	/**
	 * @brief Returns the process command line as UTF-8 arguments (GetCommandLineW() + CommandLineToArgvW()).
	 * @note The argv a narrow main() receives is in the ANSI code page: a character outside it is lost, and one inside
	 * it (é = 0xE9) is not UTF-8, while the engine reads every argument as UTF-8.
	 * @return std::optional< std::vector< std::string > > nullopt when the command line cannot be read or split.
	 */
	[[nodiscard]]
	EMEN_API std::optional< std::vector< std::string > > getUTF8CommandLineArguments () noexcept;

	/**
	 * @brief Returns the ANSI code page of the process (GetACP()): CP_UTF8 (65001) when the application manifest declares
	 * <activeCodePage>UTF-8</activeCodePage> (Windows 10 1903+), the system code page otherwise.
	 * @note The engine converts every path explicitly either way (owner rule C, 2026-10-12); the UTF-8 code page is the
	 * second line of defence, for third-party code that uses the ANSI APIs. Only the executable's manifest sets it: a DLL
	 * cannot.
	 * @return uint32_t
	 */
	[[nodiscard]]
	EMEN_API uint32_t getActiveCodePage () noexcept;

	/**
	 * @brief Displays a console.
	 * @warning Used only for Windows OS since the logs are displayed in their own process.
	 * @param title A reference to a string.
	 */
	EMEN_API bool createConsole (const std::string & title);

	/**
	* @brief Attaches to the parent process console.
	* @warning Used only for Windows OS. Fails if the parent has no console.
	* @return bool
	*/
	EMEN_LEAN_API bool attachToParentConsole ();

	/**
	 * @brief Enables ANSI escape sequence processing on stdout and stderr.
	 * @warning Used only for Windows OS. Requires an already attached console.
	 */
	EMEN_LEAN_API void enableConsoleANSI ();

	/**
	 * @brief Waits for a key press before closing the console.
	 * @note Displays "Press any key to close this window..." and waits.
	 */
	EMEN_API void waitBeforeConsoleClose ();

	/**
	 * @brief Returns the parent process ID on Windows.
	 * @return int
	 */
	[[nodiscard]]
	EMEN_API int getParentProcessId (DWORD pid) noexcept;

	/**
	 * @brief Returns a filter list for windows using std::wstring instead of std::string.
	 * @param filters A reference to a vector.
	 * @param dataHolder A writable reference to a map.
	 * @return std::vector< COMDLG_FILTERSPEC >
	 */
	[[nodiscard]]
	EMEN_API std::vector< COMDLG_FILTERSPEC > createExtensionFilter (const std::vector< std::pair< std::string, std::vector< std::string > > > & filters, std::map< std::wstring, std::wstring > & dataHolder);

	/**
	 * @brief Runs a native Windows file-dialog body on a DEDICATED STA thread, owned by the real
	 * application window so the OS provides native modality, centering and Z-order.
	 *
	 * Shared machinery for OpenFile/SaveFile (the dialog-specific COM code is the @a dialogBody).
	 * It reconciles two otherwise-conflicting needs:
	 *
	 * 1. **Perf:** the dialog runs on a fresh STA thread whose message queue is empty, instead of
	 *    the engine's main thread. On the main thread the modal message loop pumps the heavy main
	 *    traffic (rendering, input, CEF), making the Windows shell re-resolve its navigation pane
	 *    thousands of times (empty SyncRootManager / known-folder lookups) — a 3-5 s delay on
	 *    cloud-redirected-known-folder machines. A quiet thread resolves the pane once (~140 ms).
	 *
	 * 2. **Native owner behavior:** the dialog is shown OWNED BY the real main window (passed to
	 *    @a dialogBody as the parent HWND). The OS then disables the owner (modality), centers the
	 *    dialog on it (placement), and keeps it above the owner in Z-order — so it resurfaces with
	 *    the main window after an alt-tab / taskbar click, instead of being buried. The owner is
	 *    cross-thread (dialog on the worker, owner on the main thread); this is made safe by (a) the
	 *    caller PUMPING messages while it waits — see the implementation — so the owner's
	 *    enable/disable/activation sends complete instead of deadlocking, and (b) AttachThreadInput
	 *    merging the two threads' input state for the dialog's lifetime so activation / focus return
	 *    behave as if same-thread. The worker also replicates the owner's DPI awareness context.
	 *
	 * COM (CoInitializeEx STA / CoUninitialize) wraps the body. If the worker thread cannot be
	 * spawned, the body runs inline on the caller thread (slower, but functional).
	 *
	 * @param window A reference to the application window (read on the caller thread only).
	 * @param parentToWindow Whether to own/center on @a window. When false, the body receives a null
	 * owner: the dialog is shown ownerless — no modality, no centering.
	 * @param dialogBody The dialog-specific work. Receives the owner window handle to pass to
	 * IFileDialog::Show() (and the legacy hwndOwner). Runs on the dedicated STA thread. Returns
	 * its own success flag, which becomes this function's return value.
	 * @return bool
	 */
	[[nodiscard]]
	EMEN_API bool runFileDialogOnDedicatedThread (Window & window, bool parentToWindow, const std::function< bool (HWND ownerWindow) > & dialogBody) noexcept;
#endif

#if IS_LINUX
	/** @brief Extension filter type for file dialogs. */
	using ExtensionFilters = std::vector< std::pair< std::string, std::vector< std::string > > >;

	/**
	 * @brief Checks if a program is available in the system PATH.
	 * @param program The program name to check.
	 * @return bool True if the program exists.
	 */
	[[nodiscard]]
	EMEN_API bool checkProgram (const std::string & program) noexcept;

	/**
	 * @brief Checks if zenity is available on the system.
	 * @note Result is cached after first call.
	 * @return bool
	 */
	[[nodiscard]]
	EMEN_API bool hasZenity () noexcept;

	/**
	 * @brief Checks if kdialog is available on the system.
	 * @note Result is cached after first call.
	 * @return bool
	 */
	[[nodiscard]]
	EMEN_API bool hasKdialog () noexcept;

	/**
	 * @brief Checks if the current desktop environment is KDE.
	 * @return bool
	 */
	[[nodiscard]]
	EMEN_API bool isKdeDesktop () noexcept;

	/**
	 * @brief Escapes a string for safe use as a shell argument.
	 * @param arg The argument to escape.
	 * @return std::string The escaped argument wrapped in single quotes.
	 */
	[[nodiscard]]
	EMEN_API std::string escapeShellArg (const std::string & arg) noexcept;

	/**
	 * @brief Wraps a desktop-tool command so it runs with a pristine dynamic-loader environment.
	 * @note External GUI helpers (zenity, kdialog) are system programs that must load the system
	 * libraries. When the host application is launched with its bundled library directory pushed into
	 * @c LD_LIBRARY_PATH (AppImage AppRun, development wrappers, Steam-like parents), that value is
	 * inherited by every spawned child. A bundled library then shadows its system counterpart in the
	 * child; for example CEF ships a stripped @c libvulkan.so.1 that does not export
	 * @c vkCreateXlibSurfaceKHR, so a GTK-4 zenity built with the Vulkan renderer (Fedora 43+) aborts
	 * at startup with "undefined symbol: vkCreateXlibSurfaceKHR". Stripping @c LD_LIBRARY_PATH and
	 * @c LD_PRELOAD for the child restores a pristine system environment and avoids the collision.
	 * @param command The desktop-tool command to run.
	 * @return std::string The command prefixed to clear the dynamic-loader environment variables.
	 */
	[[nodiscard]]
	EMEN_API std::string cleanLoaderEnvCommand (const std::string & command) noexcept;

	/**
	 * @brief Executes a shell command and captures its output.
	 * @param command The command to execute.
	 * @param exitCode Output parameter for the command's exit code.
	 * @return std::string The command's stdout output with trailing newlines removed.
	 */
	[[nodiscard]]
	EMEN_API std::string executeCommand (const std::string & command, int & exitCode) noexcept;

	/**
	 * @brief Executes a command that owns the screen - a zenity/kdialog box - without letting the
	 * caller's window die.
	 * @details executeCommand() parks the calling thread in read() for as long as the child lives.
	 * When that thread is the main one, nothing drains the window event queue any more, and a
	 * Wayland compositor that stops receiving its xdg_wm_base pong declares the application
	 * unresponsive: the user is offered "Force quit / Wait" over a perfectly healthy program.
	 * This variant runs the child on a worker thread and calls @a pumpEvents on the caller's thread
	 * until it exits - the very pattern Window::pumpEvents() documents for long operations.
	 * @note Only Linux needs this. The native modal dialogs of Windows and macOS pump the OS event
	 * loop themselves; spawning a helper process pumps nothing.
	 * @warning @a pumpEvents delivers window callbacks, so whatever it invokes runs re-entrantly
	 * with respect to the dialog being waited on. A nested call (a callback opening a second dialog)
	 * falls back to the plain blocking executeCommand() instead of nesting one pump inside another.
	 * @param command The command to execute.
	 * @param exitCode Output parameter for the command's exit code.
	 * @param pumpEvents Called repeatedly on the caller's thread while the child runs. An empty
	 * function falls back to executeCommand().
	 * @return std::string The command's stdout output with trailing newlines removed.
	 */
	[[nodiscard]]
	EMEN_API std::string executeCommandPumpingEvents (const std::string & command, int & exitCode, const std::function< void () > & pumpEvents) noexcept;

	/**
	 * @brief Builds zenity file filter arguments from extension filters.
	 * @param filters The extension filters.
	 * @return std::string The zenity --file-filter arguments.
	 */
	[[nodiscard]]
	EMEN_API std::string buildZenityFilters (const ExtensionFilters & filters) noexcept;

	/**
	 * @brief Builds kdialog file filter arguments from extension filters.
	 * @param filters The extension filters.
	 * @return std::string The kdialog filter string.
	 */
	[[nodiscard]]
	EMEN_API std::string buildKdialogFilters (const ExtensionFilters & filters) noexcept;
#endif

	/**
	 * @brief Puts a directory FIRST in the VK_ADD_LAYER_PATH environment variable, so the Vulkan loader finds the layers
	 * shipped with the application (the external dependencies' validation layer) before any installed one.
	 * @note Must run before the first loader call (glfwInit() already scans the layers). The other entries of
	 * VK_ADD_LAYER_PATH are kept, after this one. No-op when VK_LAYER_PATH is set: it replaces every search path, an
	 * explicit choice that wins. Inherited by child processes (the CEF helpers create no Vulkan instance).
	 * @param directory The layer manifest directory (an absolute path).
	 * @return bool True when the variable now starts with the directory.
	 */
	[[nodiscard]]
	bool prependVulkanLayerDirectory (const std::filesystem::path & directory) noexcept;

	/**
	 * @brief Reads an environment variable from the PROCESS environment, the one the Vulkan loader reads.
	 * @note Windows: GetEnvironmentVariableW, never getenv()/_dupenv_s(): those read the C runtime's copy taken at
	 * startup, which never sees a SetEnvironmentVariableW() (prependVulkanLayerDirectory()). POSIX: getenv(), a READ;
	 * the cascade writes the environment only before any thread (PlatformManager::prepareVulkanLoaderEnvironment()).
	 * @param name The variable name (ASCII).
	 * @return std::string The value in UTF-8, empty when the variable is unset or empty.
	 */
	[[nodiscard]]
	std::string readEnvironmentVariable (const char * name) noexcept;

#if IS_MACOS
	/**
	 * @brief Restricts the Vulkan loader to the driver manifest shipped inside the application bundle.
	 * @details The loader loads one driver per manifest it finds. A bundle ships MoltenVK with its own
	 * manifest (Contents/Resources/vulkan/icd.d/MoltenVK_icd.json), and a machine with the LunarG SDK
	 * installed exposes a second one (/usr/local/share/vulkan/icd.d) plus KosmicKrisp. The loader then
	 * dlopens MoltenVK twice by two absolute paths, and the Objective-C runtime holds two copies of every
	 * MoltenVK class (the "Class MVKBlockObserver is implemented in both" warning). Setting
	 * VK_DRIVER_FILES to the bundle manifest makes the bundle driver the only one.
	 * VK_LUNARG_direct_driver_loading cannot do this: it requires the Loader-Driver interface version 7,
	 * and MoltenVK only advertises version 5 (checked 2026-09-30).
	 * @note Must run before the first loader call (glfwInit()/glfwVulkanSupported() already scan the
	 * drivers), and a macOS dylib holding Objective-C classes is never unloaded afterwards.
	 * @note No-op when VK_DRIVER_FILES or VK_ICD_FILENAMES is already set (an explicit choice wins), or
	 * when the executable carries no such manifest (not bundled, or a bundle without its own driver).
	 * The variable is inherited by child processes, which is harmless for the CEF helpers: they create no
	 * Vulkan instance.
	 * @param resourcesDirectory The resources directory of the RESOLVED executable (FileSystem::resourcesDirectory() of
	 * SystemInfo::getRealApplicationDir()): the bundle's Contents/Resources, or the binary directory outside a bundle —
	 * never from CFBundleGetMainBundle(), which keeps a symbolic link unresolved.
	 * @return std::string The manifest path VK_DRIVER_FILES now points at, or an empty string when
	 * nothing was changed.
	 */
	[[nodiscard]]
	std::string pinVulkanLoaderToBundledDriver (const std::filesystem::path & resourcesDirectory) noexcept;

	/**
	 * @brief Opts the application out of AppKit's window state restoration (ApplePersistenceIgnoreState = YES in the
	 * registration domain of the user defaults).
	 * @note Must run before glfwInit() (NSApplication starts there). After a crash, AppKit otherwise asks "reopen the
	 * windows?" in a modal that blocks the next launch until a human answers — every unattended run hung on it
	 * (macOS peer, 2026-10-11). Owner decision 2026-10-11.
	 */
	void disableWindowStateRestoration () noexcept;

	/** @brief The outcome of wakeDisplays(). */
	enum class DisplayWakeResult : uint8_t
	{
		AlreadyAwake, /**< At least one online display was awake: nothing was done. */
		Woken,        /**< Every display was asleep; one woke up within the time limit. */
		StillAsleep,  /**< Every display was asleep and none woke up within the time limit. */
		Failed        /**< The display list or the user-activity assertion could not be obtained. */
	};

	/**
	 * @brief Wakes the displays when every online display is asleep, and waits (bounded) until one is awake.
	 * @details GLFW skips a sleeping display when it lists the monitors (cocoa_monitor.m, CGDisplayIsAsleep()), so a
	 * launch while the display sleeps found "no monitor" and the window service failed (macOS peer, 2026-10-11). A
	 * local user-activity assertion (IOPMAssertionDeclareUserActivity(kIOPMUserActiveLocal), what `caffeinate -u` does)
	 * wakes the display like a key press; it is released before returning, the display then follows the user's idle
	 * timer again. Owner decision 2026-10-11: the engine wakes the display to start a run that opens a window; a
	 * window-less run never calls it (owner decision 2026-12-19: an unattended run must not light the screens up).
	 * @note Must run before glfwInit() (the monitors are listed there). Polls every 50 ms up to the time limit.
	 * @param timeoutMilliseconds The longest wait for a display to wake, in milliseconds.
	 * @return DisplayWakeResult
	 */
	[[nodiscard]]
	DisplayWakeResult wakeDisplays (uint32_t timeoutMilliseconds) noexcept;

	/** @brief The outcome of requestMicrophoneAccess(). */
	enum class MicrophoneAccess : uint8_t
	{
		Granted,   /**< The user gave the application the microphone: it can be opened now. */
		Requested, /**< Never asked before: the system's dialog was requested, asynchronously; open it again once answered. */
		Denied     /**< Denied by the user or restricted by a policy (System Settings > Privacy & Security > Microphone). */
	};

	/**
	 * @brief Reads whether the application may open the microphone (TCC), and asks the user when it was never asked.
	 * @details Opening a capture device without the user's answer blocks in CoreAudio until someone answers the system's
	 * dialog: a start-up waited 404 s on it (macOS peer, 2026-12-01). Owner decision 2026-12-19, the camera's rule
	 * (VideoCaptureDevice::open(), 2026-10-01): an undetermined access is requested asynchronously and this attempt is
	 * refused; a denied or restricted one is refused. Never blocks.
	 * @note The application's Info.plist must carry NSMicrophoneUsageDescription. Any thread.
	 * @return MicrophoneAccess
	 */
	[[nodiscard]]
	MicrophoneAccess requestMicrophoneAccess () noexcept;
#endif

#if IS_MACOS || IS_WINDOWS
	/**
	 * @brief Keeps the display awake while held (what SDL does by default while a window is open). Owner decision
	 * 2026-10-11: the display stays awake while the engine window exists (setting Core/Video/Window/PreventDisplaySleep);
	 * a sleeping display made GLFW lose its monitor.
	 * @details macOS: an IOKit power assertion PreventUserIdleDisplaySleep. Windows: a power request object
	 * (PowerCreateRequest() + PowerSetRequest(PowerRequestDisplayRequired)), owned by this object rather than by the
	 * calling thread as SetThreadExecutionState() would be, so it does not depend on which thread releases it.
	 * @note Two-phase: acquire() takes the assertion, release() or the destructor gives it back. Not copyable nor
	 * movable. Main thread (the window's).
	 */
	class DisplaySleepInhibitor final
	{
		public:

			/** @brief Constructs an inactive inhibitor. */
			DisplaySleepInhibitor () noexcept = default;

			/** @brief Copy constructor. */
			DisplaySleepInhibitor (const DisplaySleepInhibitor & copy) noexcept = delete;

			/** @brief Move constructor. */
			DisplaySleepInhibitor (DisplaySleepInhibitor && copy) noexcept = delete;

			/** @brief Copy assignment. @return DisplaySleepInhibitor & */
			DisplaySleepInhibitor & operator= (const DisplaySleepInhibitor & copy) noexcept = delete;

			/** @brief Move assignment. @return DisplaySleepInhibitor & */
			DisplaySleepInhibitor & operator= (DisplaySleepInhibitor && copy) noexcept = delete;

			/** @brief Destructs the inhibitor, releasing the assertion if held. */
			~DisplaySleepInhibitor ();

			/**
			 * @brief Takes the assertion. Idempotent.
			 * @return bool False when the system refused it (IOKit, or the Windows power request API).
			 */
			[[nodiscard]]
			bool acquire () noexcept;

			/**
			 * @brief Gives the assertion back. Idempotent.
			 */
			void release () noexcept;

			/**
			 * @brief Returns whether the assertion is held.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isActive () const noexcept
			{
				return m_active;
			}

		private:

#if IS_MACOS
			uint32_t m_assertion{0}; /**< The IOPMAssertionID (an uint32_t, checked in Helpers.mac.cpp). */
#else
			HANDLE m_powerRequest{nullptr}; /**< The power request object, owned while active. */
#endif
			bool m_active{false};
	};
#endif

#if IS_MACOS
	/**
	 * @brief Declares the process ACTIVE to macOS while held, so that App Nap never demotes it. Owner decision
	 * 2026-11-22: held for every run, with a window or without one.
	 * @details macOS puts an application that shows no window and holds no power assertion into App Nap 30 s after its
	 * check-in: the whole process is capped at priority 4, which withdraws the Mach time-constraint policy of the logic
	 * thread (setCurrentThreadTimeConstraint()) and coalesces its timers. A window-less run fell from 60 to about 15
	 * logic cycles a second (measured 2026-11-22). The activity is NSProcessInfo's (beginActivityWithOptions:reason:)
	 * with NSActivityUserInitiatedAllowingIdleSystemSleep | NSActivityLatencyCritical: no App Nap, the highest timer
	 * precision, no sudden nor automatic termination. The display and the system still sleep on the user's idle timers
	 * (the display is DisplaySleepInhibitor's business).
	 * Reference: Apple, NSProcessInfo § Managing Activities; "Energy Efficiency Guide for Mac Apps" § Extend App Nap.
	 * @note Two-phase, in the mould of DisplaySleepInhibitor: begin() declares the activity, end() or the destructor
	 * ends it. Not copyable nor movable. NSProcessInfo is thread-safe; one object is driven by one thread at a time.
	 */
	class ProcessActivity final
	{
		public:

			/** @brief Constructs an inactive token. */
			ProcessActivity () noexcept = default;

			/** @brief Copy constructor. */
			ProcessActivity (const ProcessActivity & copy) noexcept = delete;

			/** @brief Move constructor. */
			ProcessActivity (ProcessActivity && copy) noexcept = delete;

			/** @brief Copy assignment. @return ProcessActivity & */
			ProcessActivity & operator= (const ProcessActivity & copy) noexcept = delete;

			/** @brief Move assignment. @return ProcessActivity & */
			ProcessActivity & operator= (ProcessActivity && copy) noexcept = delete;

			/** @brief Destructs the token, ending the activity if declared. */
			~ProcessActivity ();

			/**
			 * @brief Declares the activity. Idempotent.
			 * @return bool False when the system returned no activity object.
			 */
			[[nodiscard]]
			bool begin () noexcept;

			/**
			 * @brief Ends the activity. Idempotent.
			 */
			void end () noexcept;

			/**
			 * @brief Returns whether the activity is declared.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isActive () const noexcept
			{
				return m_token != nullptr;
			}

		private:

			void * m_token{nullptr}; /**< The activity object (an id< NSObject >, retained while declared: ProcessActivity.mac.mm). */
	};

	/**
	 * @brief Puts the CALLING thread under the Mach time-constraint (real-time) policy, so that its timed waits wake on
	 * time.
	 * @note Every other wait of a macOS thread (nanosleep, std::this_thread::sleep_until, mach_wait_until), whatever its
	 * QoS class, is coalesced: measured on an Apple M6 (macOS 27), a 16.7 ms wait overshoots by 5 to 8 ms; under this
	 * policy, by 0.012 ms. The kernel demotes a thread that keeps running longer than its computation budget
	 * (fail-safe), so a mis-declared budget costs precision, never the system.
	 * Reference: Apple, "Mach Scheduling and Thread Interfaces" (Kernel Programming Guide) and <mach/thread_policy.h>.
	 * @param period The interval between the starts of two computations. Strictly positive, at most one second.
	 * @param computation The CPU time needed in each period. Strictly positive, not above period.
	 * @return bool False when the arguments are refused (period above one second included) or the kernel refused the policy.
	 */
	[[nodiscard]]
	EMEN_API bool setCurrentThreadTimeConstraint (std::chrono::nanoseconds period, std::chrono::nanoseconds computation) noexcept;

	/**
	 * @brief Gives the CALLING thread the QoS class "user interactive", the highest one: the fast cores first, for a
	 * computation of any duration.
	 * @note It does not make a timed wait precise (CyclePacer does both).
	 * @warning Refused (EPERM) on a thread that left the QoS classes, setCurrentThreadTimeConstraint() included: that is
	 * permanent (Apple, Tech Talk 110147; measured 2026-12-26).
	 * @return bool False when the system refused the class.
	 */
	[[nodiscard]]
	EMEN_API bool setCurrentThreadUserInteractive () noexcept;
#endif

	/**
	 * @brief Catches the termination signals (SIGTERM, SIGHUP, SIGINT) while it exists, so the engine stops cleanly
	 * instead of dying with the user session (owner decision 2026-10-11).
	 * @details Linux / macOS: the handlers are installed by the constructor and the previous ones (Chromium's, when
	 * CEF is used: they end the process at once on SIGTERM and lose SIGHUP / SIGINT, measured) restored by the
	 * destructor. A handler only stores the signal number in a lock-free atomic — the one async-signal-safe
	 * operation; the main loop takes it with takePendingSignalName(). That atomic is a process-wide static: a signal
	 * handler cannot reach an object (the sanctioned exception to the no-global-state rule, like the libjpeg error
	 * callback). Windows: no POSIX termination signal reaches a GUI application; the end of the session arrives as
	 * window messages (Window: WM_QUERYENDSESSION / WM_ENDSESSION) — this object does nothing there.
	 * @note Construct it once, on the main thread, after CefInitialize() (whose handlers it overrides). A library started
	 * later may put its own handlers in place of these: reinstall() takes the signals back.
	 */
	class TerminationSignalCatcher final
	{
		public:

			/** @brief Installs the handlers. */
			TerminationSignalCatcher () noexcept;

			/** @brief Deleted copy constructor. */
			TerminationSignalCatcher (const TerminationSignalCatcher &) = delete;

			/** @brief Deleted move constructor. */
			TerminationSignalCatcher (TerminationSignalCatcher &&) = delete;

			/** @brief Deleted copy assignment. @return TerminationSignalCatcher & */
			TerminationSignalCatcher & operator= (const TerminationSignalCatcher &) = delete;

			/** @brief Deleted move assignment. @return TerminationSignalCatcher & */
			TerminationSignalCatcher & operator= (TerminationSignalCatcher &&) = delete;

			/** @brief Restores the previous handlers. */
			~TerminationSignalCatcher ();

			/**
			 * @brief Installs the handlers again, over those a library may have put in their place since.
			 * @details A handler found there becomes the one the destructor restores. No signal can fall between the two:
			 * each handler is exchanged at once, and a signal already caught stays pending.
			 * @note Main thread.
			 */
			void reinstall () noexcept;

			/**
			 * @brief Takes the termination signal caught since the last call, if any.
			 * @return const char * The signal name ("SIGTERM", "SIGHUP", "SIGINT"), nullptr when none.
			 */
			[[nodiscard]]
			static const char * takePendingSignalName () noexcept;

		private:

#if IS_LINUX || IS_MACOS
			/** @brief One caught signal: its number, whether the handler is installed, the previous action to restore. */
			struct CaughtSignal
			{
				int number{0};
				struct sigaction previousAction{};
				bool installed{false};
			};

			std::array< CaughtSignal, 3 > m_signals{{{SIGTERM}, {SIGHUP}, {SIGINT}}};
#endif
	};

	/**
	 * @brief Makes this CHILD process leave the termination signals (SIGTERM, SIGHUP, SIGINT) to its parent: from this
	 * call on, one of them ends it only when the parent process sent it; from anyone else it is ignored.
	 * @details The end of a user session, systemd or a task runner signals the WHOLE process tree at once. The
	 * application catches its own signal (TerminationSignalCatcher) and stops in order; it still needs its helper
	 * processes meanwhile (a web page that answers before the stop). With Chromium on Linux it is worse (measured
	 * 2026-12-22): its zygote dies too, no helper can be launched any more, and after nine failed launches of its GPU
	 * process it ends the application with a fatal error in the middle of the stop. Chromium makes its helpers ignore
	 * SIGINT for that very reason, not the two others.
	 * Linux / macOS: a handler compares the sender of the signal with the parent's identifier, read by this call. The
	 * parent's own signal ends the process through the default action, so the parent still sees a process ended by that
	 * signal. SIGKILL is not concerned. A program started by this process gets the default actions back, which an
	 * ignored signal would not give. Windows: no POSIX termination signal, nothing to do.
	 * @note Call it once in the child, on its main thread, AFTER the libraries that write their own signal handlers. A CEF
	 * helper calls it in CefApp::OnBeforeCommandLineProcessing(): CefExecuteProcess() resets every handler just before,
	 * and the processes forked by Chromium's zygote inherit both the handler and the parent's identifier.
	 * @note It holds until the process ends: the child must end by itself when its parent disappears (a Chromium helper
	 * does, its channel closes). In a PID namespace of its own (a Chromium sandbox) every outside process reads as 0,
	 * the parent included: any outside sender is then obeyed, as without this call. The first process of that namespace
	 * ends with the exit code 128 + the signal's number: the kernel gives it no default action.
	 * @note macOS does not name the sender of a signal that had to wait (it was blocked, or the process was stopped): it
	 * may be the parent's, so it is obeyed. Linux names it.
	 * @warning The parent's signal can be lost: the system merges two identical signals that wait together, so one sent
	 * right after a stranger's goes with it (within about 0.1 ms on Linux; it happens on macOS too). A parent that must be
	 * sure sends SIGKILL after a delay, as Chromium does 2 s after it releases a helper.
	 */
	EMEN_API void acceptTerminationFromParentOnly () noexcept;

#if IS_LINUX || IS_MACOS
	/**
	 * @brief Runs a program (looked up in PATH) with its arguments and waits for its end.
	 * @details posix_spawnp() then waitpid(), resumed when a signal interrupts it (EINTR) — the child inherits the
	 * environment and the standard streams. Replaces reproc::run() for the desktop commands: reproc resumed neither
	 * its poll() nor its waitpid() on EINTR, and reported "Interrupted system call" for a command that had run.
	 * @param arguments The program then its arguments.
	 * @return std::optional< int > The exit code, std::nullopt when the program could not be started or did not end
	 * normally (logged).
	 */
	[[nodiscard]]
	std::optional< int > runProcessAndWait (const std::vector< std::string > & arguments) noexcept;

	/**
	 * @brief Runs a program (looked up in PATH), captures its standard output and waits for its end.
	 * @details posix_spawnp() with stdout on a pipe, read to the end, then the EINTR-safe wait. Replaces popen(): the
	 * child keeps its three standard streams and NOTHING ELSE of this process (no socket, no other pipe), so a dialog
	 * started from here never holds the engine's server ports (2026-11-11). For a shell command, pass
	 * {"/bin/sh", "-c", command}.
	 * @param arguments The program then its arguments.
	 * @param output Receives the standard output (at most 1 MiB kept; the rest is read and dropped).
	 * @return std::optional< int > The exit code, std::nullopt when the program could not be started or did not end
	 * normally (logged).
	 */
	[[nodiscard]]
	std::optional< int > runProcessCapturingOutput (const std::vector< std::string > & arguments, std::string & output) noexcept;
#endif
}
