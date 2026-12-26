/*
 * src/PlatformSpecific/CyclePacer.hpp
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

/* STL inclusions. */
#include <chrono>
#include <condition_variable>
#include <optional>
#include <stop_token>

/* Local inclusions. */
#include "ConditionVariable.hpp"
#include "Mutex.hpp"
#include "Thread.hpp"
#include "ThreadSafety.hpp"

namespace EmEn::PlatformSpecific
{
	/**
	 * @brief Makes one thread start its periodic work on time, without asking it to fit in its period.
	 * @details Linux and Windows wake a thread close to its deadline: there, waitUntil() is a plain sleep. macOS coalesces the
	 * timed waits of every thread that is not under the Mach time-constraint policy (5 to 8 ms late on an Apple M6), and
	 * that policy is not for a thread which may compute longer than its budget: with a saturated simulation the
	 * whole process left the fast cores and the logic ran five times slower (measured 2026-12-26). So the two needs are
	 * kept apart there: the paced thread takes the QoS class "user interactive" (the fast cores, any duration), and a small
	 * thread of this object, the metronome, takes the time constraint, computes nothing, and only wakes it at each deadline.
	 * Reference: Apple, Tech Talk 110147, "Tune CPU job scheduling for Apple silicon games".
	 * @note Constructed, used and destroyed by the paced thread: a local of its loop. The destructor stops and joins the
	 * metronome, which never waits for a deadline then: waitUntil() returned.
	 * @note Every refusal of the system is a warning, never a failure: the deadlines are absolute, so a late wake-up shortens
	 * the next wait and the average pace stays right.
	 */
	class CyclePacer final
	{
		public:

			/**
			 * @brief Prepares the CALLING thread to be paced.
			 * @param period The interval between two deadlines, for the metronome. Strictly positive, at most one second.
			 */
			explicit CyclePacer (std::chrono::nanoseconds period) noexcept;

			/** @brief Copy constructor. */
			CyclePacer (const CyclePacer & copy) noexcept = delete;

			/** @brief Move constructor. */
			CyclePacer (CyclePacer && copy) noexcept = delete;

			/** @brief Copy assignment. @return CyclePacer & */
			CyclePacer & operator= (const CyclePacer & copy) noexcept = delete;

			/** @brief Move assignment. @return CyclePacer & */
			CyclePacer & operator= (CyclePacer && copy) noexcept = delete;

			/** @brief Stops and joins the metronome, if one runs. */
			~CyclePacer () = default;

			/**
			 * @brief Blocks the paced thread until a deadline. Returns at once when it has passed.
			 * @pre Called by the thread that constructed this object.
			 * @param deadline The time to wait for.
			 */
			void waitUntil (std::chrono::steady_clock::time_point deadline) noexcept;

		private:

			/**
			 * @brief The body of the metronome: waits for a deadline to be handed over, sleeps until it, wakes the paced thread.
			 * @param stopToken A reference to the stop token of the metronome's thread.
			 * @param period The interval between two deadlines.
			 */
			void runMetronome (const std::stop_token & stopToken, std::chrono::nanoseconds period) noexcept;

			Base::Mutex m_deadlineAccess;
			/** @brief The deadline handed over to the metronome, none once it is reached. */
			std::optional< std::chrono::steady_clock::time_point > m_deadline EMEN_GUARDED_BY(m_deadlineAccess);
			/** @brief Wakes the metronome (_any: its wait takes the stop token). */
			std::condition_variable_any m_deadlineHandedOver;
			/** @brief Wakes the paced thread. */
			Base::ConditionVariable m_deadlineReached;
			/** @brief Declared last: stopped and joined before the state it uses is destroyed. */
			Base::Thread m_metronome;
	};
}
