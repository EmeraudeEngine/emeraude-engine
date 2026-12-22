/*
 * src/PlatformSpecific/Helpers.windows.cpp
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

#include "Helpers.hpp"

/* STL inclusions. */
#include <cerrno>
#include <cstdint>
#include <functional>
#include <iostream>
#include <limits>
#include <memory>
#include <optional>
#include <string>

/* Third-party inclusions. */
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>
#include <objbase.h>
#include <shellapi.h>
#include <process.h>
#include <psapi.h>
#include <tlhelp32.h>

/* Local inclusions. */
#include "Tracer.hpp"
#include "Window.hpp"

namespace EmEn::PlatformSpecific
{
	constexpr auto TracerTag{"Helpers"};

	std::optional< std::wstring >
	getStringValueFromHKLM (const std::wstring & regSubKey, const std::wstring & regValue) noexcept
	{
		size_t bufferSize = 0xFFF; // If too small, will be resized down below.
		std::wstring valueBuf;
		valueBuf.resize(bufferSize);

		auto cbData = static_cast< DWORD >(bufferSize * sizeof(wchar_t));
		auto rc = RegGetValueW(
			HKEY_LOCAL_MACHINE,
			regSubKey.c_str(),
			regValue.c_str(),
			RRF_RT_REG_SZ,
			nullptr,
			valueBuf.data(),
			&cbData
		);

		while ( rc == ERROR_MORE_DATA )
		{
			// Get a buffer that is big enough.
			cbData /= sizeof(wchar_t);

			if ( cbData > static_cast< DWORD >(bufferSize) )
			{
				bufferSize = static_cast<size_t>(cbData);
			}
			else
			{
				bufferSize *= 2;
				cbData = static_cast< DWORD >(bufferSize * sizeof(wchar_t));
			}

			valueBuf.resize(bufferSize);

			rc = RegGetValueW(
				HKEY_LOCAL_MACHINE,
				regSubKey.c_str(),
				regValue.c_str(),
				RRF_RT_REG_SZ,
				nullptr,
				static_cast<void*>(valueBuf.data()),
				&cbData
			);
		}

		if ( rc != ERROR_SUCCESS )
		{
			/* NOTE: std::cerr on purpose — this helper serves SystemInfo, whose diagnostics all go to the
			 * error stream (bootstrap service). */
			TraceError{TracerTag} << "RegGetValueW(HKLM\\" << convertWideToUTF8(regSubKey) << ", " << convertWideToUTF8(regValue) << ") failed : Windows system error code " << rc;

			return std::nullopt;
		}

		cbData /= sizeof(wchar_t);
		valueBuf.resize(static_cast< size_t >(cbData - 1)); // remove end null character

		return valueBuf;
	}

	namespace
	{
		/**
		 * @brief Converts a UTF-16 string to a multibyte code page.
		 * @note The query and the conversion use the SAME explicit length (the former conversion passed -1, which counts
		 * a terminator the query did not, so the call failed with ERROR_INSUFFICIENT_BUFFER), an input past INT_MAX is
		 * refused, and the result is cut to what was really written. An empty result on any failure.
		 * @param codePage The target code page (CP_ACP, CP_UTF8).
		 * @param input The wide string.
		 * @return std::string
		 */
		std::string
		wideToMultiByte (UINT codePage, const std::wstring & input) noexcept
		{
			if ( input.empty() || input.length() > static_cast< size_t >(std::numeric_limits< int >::max()) )
			{
				return {};
			}

			const auto length = static_cast< int >(input.length());
			const int count = WideCharToMultiByte(codePage, 0, input.data(), length, nullptr, 0, nullptr, nullptr);

			if ( count <= 0 )
			{
				return {};
			}

			std::string output(static_cast< size_t >(count), '\0');

			const int written = WideCharToMultiByte(codePage, 0, input.data(), length, output.data(), count, nullptr, nullptr);

			if ( written <= 0 )
			{
				return {};
			}

			output.resize(static_cast< size_t >(written));

			return output;
		}

		/**
		 * @brief Converts a multibyte code page string to UTF-16.
		 * @note Same checks as wideToMultiByte().
		 * @param codePage The source code page (CP_ACP, CP_UTF8).
		 * @param input The multibyte string.
		 * @return std::wstring
		 */
		std::wstring
		multiByteToWide (UINT codePage, const std::string & input) noexcept
		{
			if ( input.empty() || input.length() > static_cast< size_t >(std::numeric_limits< int >::max()) )
			{
				return {};
			}

			const auto length = static_cast< int >(input.length());
			const int count = MultiByteToWideChar(codePage, 0, input.data(), length, nullptr, 0);

			if ( count <= 0 )
			{
				return {};
			}

			std::wstring output(static_cast< size_t >(count), L'\0');

			const int written = MultiByteToWideChar(codePage, 0, input.data(), length, output.data(), count);

			if ( written <= 0 )
			{
				return {};
			}

			output.resize(static_cast< size_t >(written));

			return output;
		}
	}

	std::string
	convertWideToANSI (const std::wstring & input)
	{
		return wideToMultiByte(CP_ACP, input);
	}

	std::wstring
	convertANSIToWide (const std::string & input)
	{
		return multiByteToWide(CP_ACP, input);
	}

	std::string
	convertWideToUTF8 (const std::wstring & input)
	{
		return wideToMultiByte(CP_UTF8, input);
	}

	std::wstring
	convertUTF8ToWide (const std::string & input)
	{
		return multiByteToWide(CP_UTF8, input);
	}

	std::optional< std::vector< std::string > >
	getUTF8CommandLineArguments () noexcept
	{
		int count = 0;

		/* NOTE: CommandLineToArgvW() allocates one block, freed with LocalFree(). */
		const std::unique_ptr< LPWSTR, decltype(&LocalFree) > wideArguments{CommandLineToArgvW(GetCommandLineW(), &count), &LocalFree};

		if ( wideArguments == nullptr || count <= 0 )
		{
			return std::nullopt;
		}

		std::vector< std::string > arguments;
		arguments.reserve(static_cast< size_t >(count));

		for ( int index = 0; index < count; ++index )
		{
			arguments.emplace_back(convertWideToUTF8(wideArguments.get()[index]));
		}

		return arguments;
	}

	uint32_t
	getActiveCodePage () noexcept
	{
		return GetACP();
	}

	bool
	createConsole (const std::string & title)
	{
		if ( !AllocConsole() )
		{
			return false;
		}

		SetConsoleTitleA(title.c_str());

		// std::cout, std::clog, std::cerr, std::cin
		FILE * fDummy = nullptr;

		/* NOTE: A console whose standard streams cannot be redirected to it is not usable: reported. */
		if ( freopen_s(&fDummy, "CONOUT$", "w", stdout) != 0 || freopen_s(&fDummy, "CONOUT$", "w", stderr) != 0 || freopen_s(&fDummy, "CONIN$", "r", stdin) != 0 )
		{
			return false;
		}

		std::cout.clear();
		std::clog.clear();
		std::cerr.clear();
		std::cin.clear();

		auto hOutput = GetStdHandle(STD_OUTPUT_HANDLE);
		SetConsoleMode(hOutput, ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING);

		auto hError = GetStdHandle(STD_ERROR_HANDLE);
		SetConsoleMode(hError, ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING);

		return true;
	}

	bool
	attachToParentConsole ()
	{
		/* Try to attach to parent process console (e.g., Visual Studio terminal). */
		if ( !AttachConsole(ATTACH_PARENT_PROCESS) )
		{
			return false;
		}

		/* Redirect std streams to the attached console (a console they cannot reach is not usable: reported). */
		FILE * fDummy = nullptr;

		if ( freopen_s(&fDummy, "CONOUT$", "w", stdout) != 0 || freopen_s(&fDummy, "CONOUT$", "w", stderr) != 0 || freopen_s(&fDummy, "CONIN$", "r", stdin) != 0 )
		{
			return false;
		}

		std::cout.clear();
		std::clog.clear();
		std::cerr.clear();
		std::cin.clear();

		enableConsoleANSI();

		return true;
	}

	void
	enableConsoleANSI ()
	{
		auto hOutput = GetStdHandle(STD_OUTPUT_HANDLE);
		SetConsoleMode(hOutput, ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING);

		auto hError = GetStdHandle(STD_ERROR_HANDLE);
		SetConsoleMode(hError, ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
	}

	void
	waitBeforeConsoleClose ()
	{
		std::cout << "\nPress any key to close this window..." << std::flush;

		HANDLE hInput = GetStdHandle(STD_INPUT_HANDLE);

		/* Clear any pending input. */
		FlushConsoleInputBuffer(hInput);

		/* Wait for a key press using Windows API. */
		INPUT_RECORD inputRecord{};
		DWORD eventsRead = 0;

		while ( true )
		{
			ReadConsoleInput(hInput, &inputRecord, 1, &eventsRead);

			if ( inputRecord.EventType == KEY_EVENT && inputRecord.Event.KeyEvent.bKeyDown )
			{
				break;
			}
		}
	}

	int
	getParentProcessId (DWORD pid) noexcept
	{
		DWORD ppid = 0;

		HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);

		PROCESSENTRY32 pe{0};
		pe.dwSize = sizeof(PROCESSENTRY32);

		if ( Process32First(h, &pe) )
		{
			do
			{
				if ( pe.th32ProcessID == pid )
				{
					ppid = pe.th32ParentProcessID;
					break;
				}

			} while ( Process32Next(h, &pe) );
		}

		CloseHandle(h);

		return static_cast< int >(ppid);
	}

	std::vector< COMDLG_FILTERSPEC >
	createExtensionFilter (const std::vector< std::pair< std::string, std::vector< std::string > > > & filters, std::map< std::wstring, std::wstring > & dataHolder)
	{
		std::vector< COMDLG_FILTERSPEC > filterPointers;
		filterPointers.reserve(filters.size());

		for ( const auto &[name, extensions] : filters )
		{
			std::wstringstream extensionsRule;

			for ( const auto & extension : extensions )
			{
				extensionsRule << "*." << convertUTF8ToWide(extension) << ";";
			}

			auto [item, success] = dataHolder.emplace(convertUTF8ToWide(name), extensionsRule.str());

			COMDLG_FILTERSPEC type;
			type.pszName = item->first.data();
			type.pszSpec = item->second.data();

			filterPointers.emplace_back(type);
		}

		return filterPointers;
	}

	namespace
	{
		constexpr auto FileDialogClassId{"FileDialog"};
	}

	bool
	runFileDialogOnDedicatedThread (Window & window, bool parentToWindow, const std::function< bool (HWND) > & dialogBody) noexcept
	{
		/* Reentrancy guard. While the dialog is up, the caller pumps its message queue (below), which
		 * re-enters the main window's WndProc; a dispatched message can call back into this function to
		 * open a SECOND native file dialog on the same thread. That is refused outright: two stacked
		 * native file choosers make no UX sense, and — more importantly — a nested dialog owned by the
		 * same main window would EnableWindow(owner, TRUE) on close (Win32 owner enable/disable is NOT
		 * ref-counted), re-enabling the main window while the outer dialog is still modal. Refusing at
		 * the top prevents the nested Show() entirely, which is the only robust fix. A refused call
		 * returns false — the caller treats it as a cancellation. The flag is thread_local (file dialogs
		 * are shown from the UI thread) and RAII-scoped over the whole operation, including the inline
		 * fallback path. */
		static thread_local bool s_fileDialogActive = false;

		if ( s_fileDialogActive )
		{
			TraceWarning{FileDialogClassId} << "Reentrant native file dialog ignored: one is already open on this thread.";

			return false;
		}

		struct ActiveGuard final
		{
			ActiveGuard () noexcept { s_fileDialogActive = true; }
			~ActiveGuard () { s_fileDialogActive = false; }
			ActiveGuard (const ActiveGuard &) = delete;
			ActiveGuard (ActiveGuard &&) = delete;
			ActiveGuard & operator= (const ActiveGuard &) = delete;
			ActiveGuard & operator= (ActiveGuard &&) = delete;
		} activeGuard;

		/* The dialog is OWNED by the real main window so the OS provides native modality (it disables
		 * the owner), native centering (on the owner), and native Z-order (the dialog stays above the
		 * owner and resurfaces with it on activation — e.g. after an alt-tab / taskbar click). Read
		 * the owner + its DPI context on the CALLER thread; the worker only receives handles/ids by
		 * value. When parentToWindow == false the owner is null: the dialog is shown ownerless —
		 * no modality, no centering. The DPI context is replicated whenever a main window exists
		 * (independent of parentToWindow) so even an ownerless dialog renders at the right scale. */
		const HWND mainWindow = window.getWin32Window();
		const HWND ownerWindow = parentToWindow ? mainWindow : nullptr;
		const DWORD ownerThreadId = ownerWindow != nullptr ? GetWindowThreadProcessId(ownerWindow, nullptr) : 0;
		const DPI_AWARENESS_CONTEXT dpiContext = mainWindow != nullptr ? GetWindowDpiAwarenessContext(mainWindow) : nullptr;

		/* The actual dialog run: STA COM init + body, on whichever thread invokes it (the dedicated
		 * worker normally, the caller thread on the fallback path).
		 *
		 * The owner is CROSS-THREAD (dialog on the worker, owner on the main thread). That is safe
		 * here because the caller pumps messages while waiting (below), so the owner's implicit
		 * enable/disable/activation sends complete. AttachThreadInput merges the two threads' input
		 * state for the dialog's lifetime so activation and focus return behave as if same-thread. */
		const auto runDialog = [&dialogBody, ownerWindow, ownerThreadId] () -> bool {
			const HRESULT comInit = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

			const bool inputAttached = ownerThreadId != 0 && AttachThreadInput(GetCurrentThreadId(), ownerThreadId, TRUE) != 0;

			const bool dialogResult = dialogBody(ownerWindow);

			if ( inputAttached )
			{
				AttachThreadInput(GetCurrentThreadId(), ownerThreadId, FALSE);
			}

			if ( SUCCEEDED(comInit) )
			{
				CoUninitialize();
			}

			return dialogResult;
		};

		bool result = false;

		/* The dialog runs on a DEDICATED STA thread (empty message queue) — see the header for the
		 * full perf rationale. The DPI awareness is replicated on the worker ONLY; setting it on the
		 * caller thread would permanently mutate the main thread's context.
		 *
		 * ⚠️ The engine is built without exceptions (/EHs- /EHc-), and the only realistic failure here
		 * is the thread creation itself (OS resource exhaustion) — which std::thread reports by
		 * THROWING std::system_error from inside the CRT. That throw would cross our frames without
		 * unwind semantics and terminate the process. _beginthreadex() reports the very same failure
		 * as a return value (0, errno set), while still initialising the CRT per-thread state the
		 * dialog body relies on. The worker context outlives the worker: this function never returns
		 * before the thread has been waited out (see below). */
		struct WorkerContext
		{
			const decltype(runDialog) * runDialog{nullptr};
			bool * result{nullptr};
			DPI_AWARENESS_CONTEXT dpiContext{nullptr};
		};

		WorkerContext workerContext{&runDialog, &result, dpiContext};

		const uintptr_t workerThread = _beginthreadex(nullptr, 0, [] (void * param) -> unsigned {
			auto * context = static_cast< WorkerContext * >(param);

			if ( context->dpiContext != nullptr )
			{
				SetThreadDpiAwarenessContext(context->dpiContext);
			}

			*context->result = (*context->runDialog)();

			return 0;
		}, &workerContext, 0, nullptr);

		if ( workerThread == 0 )
		{
			/* Spawning the dedicated thread failed. Fall back to running the dialog on the caller
			 * thread: slower on cloud-redirected-known-folder machines (the original symptom), but
			 * functional. No DPI mutation here — the caller thread already owns the window. */
			TraceWarning{FileDialogClassId} << "Unable to spawn the dedicated dialog thread (errno " << errno << "); running the dialog inline.";

			return runDialog();
		}

		/* Wait for the dialog WITHOUT hard-blocking the main thread — drain the caller's own message
		 * queue, then block, repeat. Pumping is required for two reasons:
		 *   1. The dialog owns the main window CROSS-THREAD, so the OS sends it WM_ENABLE / activation
		 *      messages originating from the worker; a bare join() would never service them, deadlocking
		 *      the native modal handshake.
		 *   2. A thread that stops pumping is marked "Not Responding" by Windows after ~5 s (DWM ghost:
		 *      greyed snapshot, spinning cursor), even though the dialog is alive on the worker.
		 * The main window is disabled by the native modal (it is the owner), so the pumped input is
		 * ignored — responsive but non-interactive, the correct modal behavior. A reentrant open from a
		 * dispatched message is refused by the guard at the top of this function.
		 *
		 * This does NOT reintroduce the shell-pane perf storm: that was the DIALOG's modal loop pumping
		 * heavy traffic. The dialog's loop runs on the worker; this pump only services the main thread's
		 * own messages (paint, CEF, DWM pings). */
		const HANDLE workerHandle = reinterpret_cast< HANDLE >(workerThread);

		for ( ;; )
		{
			/* Drain FIRST, then wait. Dispatch everything currently queued for THIS thread's own
			 * windows (paint, posted CEF work, timers, WM_QUIT), then block. Draining before the wait
			 * catches a WM_QUIT already sitting in the queue immediately, and removes the need for
			 * MWMO_INPUTAVAILABLE — which, combined with the shared input queue (see the wait below),
			 * is what caused the busy-spin. */
			MSG message;
			bool quitReceived = false;

			while ( PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE) != 0 )
			{
				if ( message.message == WM_QUIT )
				{
					/* App is quitting. Stop pumping, wait the dialog out with a plain block (brief,
					 * and only on this rare path), then re-post WM_QUIT so the engine's main loop
					 * sees it after we return — we never return while the dialog is still up. */
					WaitForSingleObject(workerHandle, INFINITE);
					PostQuitMessage(static_cast< int >(message.wParam));
					quitReceived = true;
					break;
				}

				TranslateMessage(&message);
				DispatchMessageW(&message);
			}

			if ( quitReceived )
			{
				break;
			}

			/* Wait for the worker to finish OR for work THIS thread must service. The wake mask
			 * deliberately EXCLUDES QS_INPUT: AttachThreadInput (in runDialog) shares the worker's
			 * input queue, so mouse-moves / keystrokes aimed at the DIALOG would otherwise wake this
			 * wait continuously while the PeekMessage drain above — which only retrieves messages for
			 * THIS thread's own windows — removes nothing, spinning at 100% CPU whenever the user
			 * moves the mouse over the dialog. The main window is disabled by the modal and has no
			 * input to process anyway; it only needs paint, posted (CEF), timer and sent messages.
			 * MWMO_INPUTAVAILABLE is intentionally omitted (we drained first), so already-seen shared
			 * input never forces an immediate return. Sent messages (the owner's WM_ENABLE /
			 * activation handshake) are serviced regardless of the mask. */
			const DWORD waitStatus = MsgWaitForMultipleObjectsEx(1, &workerHandle, INFINITE, QS_PAINT | QS_TIMER | QS_POSTMESSAGE | QS_SENDMESSAGE, 0);

			/* WAIT_OBJECT_0 → worker finished; anything other than "a message is available" (or an
			 * unexpected wait failure) → stop and let join() reap the worker. */
			if ( waitStatus != WAIT_OBJECT_0 + 1 )
			{
				break;
			}
		}

		/* Reap the worker (the equivalent of join(); a no-op wait when it already finished above),
		 * then release the handle _beginthreadex() handed us. */
		WaitForSingleObject(workerHandle, INFINITE);
		CloseHandle(workerHandle);

		return result;
	}

	bool
	prependVulkanLayerDirectory (const std::filesystem::path & directory) noexcept
	{
		/* NOTE: VK_LAYER_PATH replaces every layer search path: an explicit developer choice, left alone. The loader
		 * reads the process environment block (GetEnvironmentVariable), hence the Win32 calls, in UTF-16. */
		if ( GetEnvironmentVariableW(L"VK_LAYER_PATH", nullptr, 0) != 0 )
		{
			return false;
		}

		std::wstring value = directory.wstring();

		if ( const auto length = GetEnvironmentVariableW(L"VK_ADD_LAYER_PATH", nullptr, 0); length > 1 )
		{
			std::wstring current(length, L'\0');

			if ( const auto written = GetEnvironmentVariableW(L"VK_ADD_LAYER_PATH", current.data(), length); written > 0 && written < length )
			{
				current.resize(written);
				value += L';';
				value += current;
			}
		}

		return SetEnvironmentVariableW(L"VK_ADD_LAYER_PATH", value.c_str()) != FALSE;
	}

	std::string
	readEnvironmentVariable (const char * name) noexcept
	{
		/* NOTE: The process environment block, which SetEnvironmentVariableW() updates and the Vulkan loader reads. */
		std::wstring wideName;

		for ( const char * character = name; *character != '\0'; ++character )
		{
			wideName.push_back(static_cast< wchar_t >(static_cast< unsigned char >(*character)));
		}

		const auto length = GetEnvironmentVariableW(wideName.c_str(), nullptr, 0);

		if ( length <= 1 )
		{
			return {};
		}

		std::wstring value(length, L'\0');

		const auto written = GetEnvironmentVariableW(wideName.c_str(), value.data(), length);

		if ( written == 0 || written >= length )
		{
			return {};
		}

		value.resize(written);

		return convertWideToUTF8(value);
	}

	/* NOTE: No POSIX termination signal reaches a Windows GUI application: the end of the session arrives as window
	 * messages (Window: WM_QUERYENDSESSION / WM_ENDSESSION). Nothing to install. */
	TerminationSignalCatcher::TerminationSignalCatcher () noexcept = default;

	TerminationSignalCatcher::~TerminationSignalCatcher () = default;

	void
	TerminationSignalCatcher::reinstall () noexcept
	{

	}

	const char *
	TerminationSignalCatcher::takePendingSignalName () noexcept
	{
		return nullptr;
	}

	/* NOTE: Same reason: a child process receives no POSIX termination signal either. */
	void
	acceptTerminationFromParentOnly () noexcept
	{

	}

	DisplaySleepInhibitor::~DisplaySleepInhibitor ()
	{
		this->release();
	}

	bool
	DisplaySleepInhibitor::acquire () noexcept
	{
		if ( m_active )
		{
			return true;
		}

		/* NOTE: REASON_CONTEXT takes a non-const LPWSTR; the string is copied by PowerCreateRequest(). */
		wchar_t reason[] = L"Emeraude engine: a window is open";

		REASON_CONTEXT context{};
		context.Version = POWER_REQUEST_CONTEXT_VERSION;
		context.Flags = POWER_REQUEST_CONTEXT_SIMPLE_STRING;
		context.Reason.SimpleReasonString = reason;

		const HANDLE request = PowerCreateRequest(&context);

		if ( request == INVALID_HANDLE_VALUE )
		{
			TraceError{TracerTag} << "PowerCreateRequest() failed (error " << GetLastError() << ") !";

			return false;
		}

		if ( PowerSetRequest(request, PowerRequestDisplayRequired) == FALSE )
		{
			TraceError{TracerTag} << "PowerSetRequest(PowerRequestDisplayRequired) failed (error " << GetLastError() << ") !";

			static_cast< void >(CloseHandle(request));

			return false;
		}

		m_powerRequest = request;
		m_active = true;

		return true;
	}

	void
	DisplaySleepInhibitor::release () noexcept
	{
		if ( !m_active )
		{
			return;
		}

		static_cast< void >(PowerClearRequest(m_powerRequest, PowerRequestDisplayRequired));
		static_cast< void >(CloseHandle(m_powerRequest));

		m_powerRequest = nullptr;
		m_active = false;
	}
}
