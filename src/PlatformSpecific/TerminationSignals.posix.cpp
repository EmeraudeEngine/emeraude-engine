/*
 * src/PlatformSpecific/TerminationSignals.posix.cpp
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

/* Project configuration. */
#include "emeraude_platform.hpp"

/* STL inclusions. */
#include <array>
#include <atomic>
#include <csignal>

/* Third-party inclusions. */
#include <sys/types.h>
#include <unistd.h>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Tracer.hpp"

namespace
{
	/* NOTE: The only state a signal handler may touch: a lock-free atomic (async-signal-safe). 0 = none pending. */
	std::atomic< int > s_pendingSignal{0};

	/* NOTE: In a child process: the one process whose termination signals are obeyed. Written once, before the handler that
	 * reads it is installed. */
	std::atomic< pid_t > s_parentProcess{0};

	/* NOTE: The shell's convention for a process ended by a signal: this value plus the signal's number. */
	constexpr int SignalExitCodeBase{128};

	static_assert(std::atomic< int >::is_always_lock_free, "A signal handler may only use a lock-free atomic.");
	static_assert(std::atomic< pid_t >::is_always_lock_free, "A signal handler may only use a lock-free atomic.");
}

/* NOTE: C language linkage (a sigaction handler is a C function) with INTERNAL linkage (static): no exported symbol,
 * and no -Wmissing-prototypes under clang (an extern "C" function in an anonymous namespace still has an external C
 * name — Apple clang -Werror, macOS peer 2026-10-11). */
extern "C"
{
	/**
	 * @brief The signal handler: records the signal, nothing else.
	 * @param signalNumber The caught signal.
	 */
	static
	void
	onTerminationSignal (int signalNumber) noexcept
	{
		s_pendingSignal.store(signalNumber, std::memory_order_relaxed);
	}

	/**
	 * @brief The signal handler of a child process: obeys its parent, ignores every other sender.
	 * @param signalNumber The caught signal.
	 * @param information What the system knows of the signal, its sender included.
	 */
	static
	void
	onChildTerminationSignal (int signalNumber, siginfo_t * information, void * /*context*/) noexcept
	{
		/* NOTE: 0 = no sender given. macOS answers it for every signal that had to wait (blocked, or the process was
		 * stopped), the parent's included: obeyed, as without this filter. Linux keeps the sender of a signal that waited;
		 * its 0 is the kernel (a terminal closed) or a process outside the PID namespace (a container stopped from its
		 * host): ignored, unless the parent itself is outside (its identifier is then 0 too). */
		const bool senderUnknown = EmEn::IsMacOS && information->si_pid == 0;

		if ( !senderUnknown && information->si_pid != s_parentProcess.load() )
		{
			return;
		}

		/* NOTE: The first process of a PID namespace (Linux, a Chromium sandbox): the kernel drops there every signal left at
		 * its default action, the one raised below included. It ends with the shell's exit code for that signal instead, as
		 * with Chromium's own handler. */
		if ( getpid() == 1 )
		{
			_exit(SignalExitCodeBase + signalNumber);
		}

		/* NOTE: Ended by the signal's DEFAULT action, never by _exit(): the parent reads "ended by SIGTERM", not an exit code
		 * it would take for a failure. The signal raised here stays blocked until this handler returns. Both calls are
		 * async-signal-safe (POSIX). */
		static_cast< void >(signal(signalNumber, SIG_DFL));
		static_cast< void >(raise(signalNumber));
	}
}

namespace EmEn::PlatformSpecific
{
	namespace
	{
		constexpr auto ClassId{"TerminationSignalCatcher"};
	}

	TerminationSignalCatcher::TerminationSignalCatcher () noexcept
	{
		this->reinstall();
	}

	TerminationSignalCatcher::~TerminationSignalCatcher ()
	{
		for ( const auto & caughtSignal : m_signals )
		{
			if ( caughtSignal.installed )
			{
				static_cast< void >(sigaction(caughtSignal.number, &caughtSignal.previousAction, nullptr));
			}
		}
	}

	void
	TerminationSignalCatcher::reinstall () noexcept
	{
		struct sigaction action{};
		action.sa_handler = onTerminationSignal;
		action.sa_flags = SA_RESTART;
		sigemptyset(&action.sa_mask);

		for ( auto & caughtSignal : m_signals )
		{
			struct sigaction replacedAction{};

			if ( sigaction(caughtSignal.number, &action, &replacedAction) != 0 )
			{
				TraceWarning{ClassId} << "Unable to catch the signal #" << caughtSignal.number << " : the system may end the process without a clean stop.";

				continue;
			}

			/* NOTE: This object's own handler is never the one to restore: the destructor would leave it in place, and every
			 * later signal would be recorded for nobody. */
			if ( (replacedAction.sa_flags & SA_SIGINFO) != 0 || replacedAction.sa_handler != onTerminationSignal )
			{
				caughtSignal.previousAction = replacedAction;
			}

			caughtSignal.installed = true;
		}
	}

	const char *
	TerminationSignalCatcher::takePendingSignalName () noexcept
	{
		switch ( s_pendingSignal.exchange(0, std::memory_order_relaxed) )
		{
			case 0 :
				return nullptr;

			case SIGTERM :
				return "SIGTERM";

			case SIGHUP :
				return "SIGHUP";

			case SIGINT :
				return "SIGINT";

			default :
				return "a termination signal";
		}
	}

	void
	acceptTerminationFromParentOnly () noexcept
	{
		s_parentProcess.store(getppid());

		struct sigaction action{};
		action.sa_sigaction = onChildTerminationSignal;
		action.sa_flags = SA_SIGINFO | SA_RESTART;
		sigemptyset(&action.sa_mask);

		for ( const auto signalNumber : std::array{SIGTERM, SIGHUP, SIGINT} )
		{
			if ( sigaction(signalNumber, &action, nullptr) != 0 )
			{
				TraceWarning{ClassId} << "Unable to leave the signal #" << signalNumber << " to the parent process : anyone may end this child process with it.";
			}
		}
	}
}
