/*
 * src/PlatformSpecific/CyclePacer.cpp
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

#include "CyclePacer.hpp"

/* Project configuration. */
#include "emeraude_platform.hpp"

/* STL inclusions. */
#include <chrono>
#include <compare>
#include <optional>
#include <stop_token>
#include <thread>

/* Local inclusions. */
#include "Mutex.hpp"
#include "ThreadSafety.hpp"
#if IS_MACOS
	#include "Helpers.hpp"
	#include "Tracer.hpp"
#endif

namespace EmEn::PlatformSpecific
{
#if IS_MACOS
	namespace
	{
		constexpr auto ClassId{"CyclePacer"};

		/** @brief What the metronome declares to compute in a period: far above its need (two locks and a notification). */
		constexpr std::chrono::microseconds MetronomeComputation{500};
	}
#endif

	CyclePacer::CyclePacer ([[maybe_unused]] std::chrono::nanoseconds period) noexcept
	{
#if IS_MACOS
		if ( !setCurrentThreadUserInteractive() )
		{
			Tracer::warning(ClassId, "The paced thread runs without the \"user interactive\" class: the system may give it slow cores.");
		}

		if ( !m_metronome.start([this, period] (const std::stop_token & stopToken) { this->runMetronome(stopToken, period); }) )
		{
			Tracer::warning(ClassId, "The metronome thread did not start: the cycles may start late (their average pace stays on the wall clock).");
		}
#endif
	}

	void
	CyclePacer::waitUntil (std::chrono::steady_clock::time_point deadline) noexcept
	{
		if ( !m_metronome.joinable() )
		{
			std::this_thread::sleep_until(deadline);

			return;
		}

		if ( deadline <= std::chrono::steady_clock::now() )
		{
			return;
		}

		Base::MutexLock lock{m_deadlineAccess};

		m_deadline = deadline;

		m_deadlineHandedOver.notify_one();

		m_deadlineReached.wait(lock, [this] () EMEN_REQUIRES(m_deadlineAccess) {
			return !m_deadline.has_value();
		});
	}

	void
	CyclePacer::runMetronome (const std::stop_token & stopToken, [[maybe_unused]] std::chrono::nanoseconds period) noexcept
	{
#if IS_MACOS
		if ( !setCurrentThreadTimeConstraint(period, MetronomeComputation) )
		{
			Tracer::warning(ClassId, "The metronome runs without the time-constraint policy: the cycles may start late (their average pace stays on the wall clock).");
		}
#endif

		while ( !stopToken.stop_requested() )
		{
			std::optional< std::chrono::steady_clock::time_point > deadline;

			{
				Base::MutexLock lock{m_deadlineAccess};

				/* NOTE: The stop request ends this wait too. */
				static_cast< void >(m_deadlineHandedOver.wait(lock, stopToken, [this] () EMEN_REQUIRES(m_deadlineAccess) {
					return m_deadline.has_value();
				}));

				deadline = m_deadline;
			}

			if ( !deadline )
			{
				return;
			}

			std::this_thread::sleep_until(*deadline);

			{
				const Base::MutexLock lock{m_deadlineAccess};

				m_deadline.reset();
			}

			m_deadlineReached.notifyOne();
		}
	}
}
