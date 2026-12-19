/*
 * src/Scenes/PhysicsDigest.cpp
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

#include "PhysicsDigest.hpp"

/* STL inclusions. */
#include <bit>
#include <string>
#include <string_view>
#include <utility>

/* Local inclusions. */
#include "AbstractEntity.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Vector.hpp"
#include "Physics/MovableTrait.hpp"

namespace EmEn::Scenes
{
	using namespace Base::Math;

	namespace
	{
		/** @brief FNV-1a, 64 bits, fed byte by byte (the same on every platform, whatever its size_t). */
		class Fnv1a64 final
		{
			public:

				void
				byte (uint8_t value) noexcept
				{
					m_hash ^= value;
					m_hash *= Prime;
				}

				void
				word (uint32_t value) noexcept
				{
					/* Little-endian order, written out: the digest does not depend on the platform's byte order. */
					this->byte(static_cast< uint8_t >(value & 0xFFU));
					this->byte(static_cast< uint8_t >((value >> 8U) & 0xFFU));
					this->byte(static_cast< uint8_t >((value >> 16U) & 0xFFU));
					this->byte(static_cast< uint8_t >((value >> 24U) & 0xFFU));
				}

				void
				text (std::string_view value) noexcept
				{
					for ( const auto character : value )
					{
						this->byte(static_cast< uint8_t >(character));
					}

					/* A terminator: "ab" + "c" never hashes like "a" + "bc". */
					this->byte(0U);
				}

				void
				vector (const Vector< 3, float > & value) noexcept
				{
					this->word(std::bit_cast< uint32_t >(value[X]));
					this->word(std::bit_cast< uint32_t >(value[Y]));
					this->word(std::bit_cast< uint32_t >(value[Z]));
				}

				[[nodiscard]]
				uint64_t
				value () const noexcept
				{
					return m_hash;
				}

			private:

				static constexpr uint64_t OffsetBasis{14695981039346656037ULL};
				static constexpr uint64_t Prime{1099511628211ULL};

				uint64_t m_hash{OffsetBasis};
		};

		/**
		 * @brief The splitmix64 finalizer: spreads a body's hash before the sum, so two bodies cannot cancel out.
		 * @note S. Vigna, splitmix64 (public domain), https://prng.di.unimi.it/splitmix64.c
		 */
		[[nodiscard]]
		constexpr
		uint64_t
		mix (uint64_t value) noexcept
		{
			value = (value ^ (value >> 30U)) * 0xBF58476D1CE4E5B9ULL;
			value = (value ^ (value >> 27U)) * 0x94D049BB133111EBULL;

			return value ^ (value >> 31U);
		}
	}

	void
	PhysicsDigest::start (uint64_t firstCycle) noexcept
	{
		const Base::MutexLock lock{m_access};

		m_recording = Recording{};
		/* Every digest is reserved here: sample() never allocates on the logic thread. */
		m_recording.digests.reserve(MaxCycles);
		m_fromCycle = firstCycle;
		m_armed.store(true, std::memory_order_release);
	}

	void
	PhysicsDigest::stop () noexcept
	{
		const Base::MutexLock lock{m_access};

		m_armed.store(false, std::memory_order_release);
	}

	PhysicsDigest::Recording
	PhysicsDigest::take () noexcept
	{
		const Base::MutexLock lock{m_access};

		m_armed.store(false, std::memory_order_release);

		return std::exchange(m_recording, Recording{});
	}

	void
	PhysicsDigest::sample (uint64_t cycle, std::span< const std::shared_ptr< AbstractEntity > > bodies) noexcept
	{
		if ( !m_armed.load(std::memory_order_acquire) )
		{
			return;
		}

		const Base::MutexLock lock{m_access};

		if ( !m_armed.load(std::memory_order_relaxed) || cycle < m_fromCycle )
		{
			return;
		}

		auto & digests = m_recording.digests;

		if ( digests.empty() )
		{
			m_recording.firstCycle = cycle;
		}

		/* Within the capacity reserved by start(): the recording stops when it is full. */
		if ( digests.size() >= MaxCycles )
		{
			m_recording.truncated = true;
			m_armed.store(false, std::memory_order_release);

			return;
		}

		digests.push_back(PhysicsDigest::digest(bodies));
	}

	uint64_t
	PhysicsDigest::digest (std::span< const std::shared_ptr< AbstractEntity > > bodies) noexcept
	{
		uint64_t sum = 0;

		for ( const auto & body : bodies )
		{
			if ( body == nullptr )
			{
				continue;
			}

			Fnv1a64 bodyHash;
			bodyHash.text(body->name());

			const auto frame = body->getWorldCoordinates();

			bodyHash.vector(frame.position());
			bodyHash.vector(frame.upwardVector());
			bodyHash.vector(frame.backwardVector());

			if ( const auto * movable = body->getMovableTrait(); movable != nullptr )
			{
				bodyHash.vector(movable->linearVelocity());
				bodyHash.vector(movable->angularVelocity());
			}

			bodyHash.byte(body->isSimulationPaused() ? 1U : 0U);

			/* NOTE: Unsigned: the sum wraps modulo 2^64, by definition. */
			sum += mix(bodyHash.value());
		}

		return sum;
	}
}
