/*
 * src/Scenes/PhysicsDigest.hpp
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
#include "emeraude_export.hpp"

/* STL inclusions. */
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

/* Local inclusions for usages. */
#include "Mutex.hpp"
#include "ThreadSafety.hpp"

namespace EmEn::Scenes
{
	class AbstractEntity;

	/**
	 * @brief Records one 64-bit DIGEST of the physics state per scene cycle: two runs that hold the same digests simulated
	 * the same bits, cycle by cycle (a replay, the same simulation on another OS or compiler).
	 * @note The digest of a cycle covers every body of that cycle's physics step (the entities with a collision model):
	 * its name, its world position, upward and backward vectors, its linear and angular velocities and whether it sleeps,
	 * each float by its BITS. The bodies are combined by a SUM of their mixed hashes, so the digest does not depend on the
	 * order the step met them in.
	 * @note Threads: start(), stop() and take() run on any thread; sample() on the logic thread, after the collisions.
	 * One mutex guards the state; the memory is reserved by start(), so sample() never allocates.
	 */
	class EMEN_API PhysicsDigest final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"PhysicsDigest"};

			/** @brief The longest recording: one hour at 60 Hz. */
			static constexpr size_t MaxCycles{216000};

			/** @brief What a recording gives back (take()). */
			struct Recording final
			{
				/** @brief One digest per cycle, from firstCycle on. */
				std::vector< uint64_t > digests;
				/** @brief The cycle of the first digest. */
				uint64_t firstCycle{0};
				/** @brief MaxCycles was reached: the recording stopped there. */
				bool truncated{false};
			};

			/**
			 * @brief Constructs an idle recorder.
			 */
			PhysicsDigest () noexcept = default;

			/**
			 * @brief Starts a recording from a scene cycle on, replacing any previous one. A cycle already past starts it at
			 * the next sample().
			 * @param firstCycle The first scene cycle to record.
			 */
			void start (uint64_t firstCycle) noexcept;

			/**
			 * @brief Stops the recording; what was recorded stays for take().
			 */
			void stop () noexcept;

			/**
			 * @brief Stops the recording and gives it back (the recorder no longer holds it).
			 * @return Recording Empty digests when nothing was recorded.
			 */
			[[nodiscard]]
			Recording take () noexcept;

			/**
			 * @brief Records the digest of one cycle when a recording runs. Called by Scene::processLogics() after the
			 * collisions are resolved.
			 * @pre The logic thread.
			 * @param cycle The scene cycle just stepped.
			 * @param bodies The bodies of that cycle's physics step.
			 */
			void sample (uint64_t cycle, std::span< const std::shared_ptr< AbstractEntity > > bodies) noexcept;

			/**
			 * @brief Computes the digest of a set of bodies (the function sample() records).
			 * @param bodies The bodies.
			 * @return uint64_t
			 */
			[[nodiscard]]
			static uint64_t digest (std::span< const std::shared_ptr< AbstractEntity > > bodies) noexcept;

		private:

			mutable Base::Mutex m_access;
			Recording m_recording EMEN_GUARDED_BY(m_access);
			/** The cycle start() asked for: the recording begins on the first sample() at or after it. */
			uint64_t m_fromCycle EMEN_GUARDED_BY(m_access){0};
			/** Set while a recording runs: an idle sample() returns without taking the lock. */
			std::atomic< bool > m_armed{false};
	};
}
