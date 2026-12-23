/*
 * src/Vulkan/CacheIdentity.cpp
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

#include "CacheIdentity.hpp"

/* STL inclusions. */
#include <atomic>
#include <cstdint>

namespace EmEn::Vulkan
{
	namespace
	{
		/** @brief Gives the next number. In the engine's library only: a counter in a header would exist once per module
		 * (an application derives its own effects), and two modules would give the same number. */
		[[nodiscard]]
		uint64_t
		nextIdentity () noexcept
		{
			static std::atomic< uint64_t > counter{0};

			/* NOTE: Relaxed: only the uniqueness matters. 64 bits do not wrap within a run. */
			return counter.fetch_add(1, std::memory_order_relaxed) + 1;
		}
	}

	CacheIdentity::CacheIdentity () noexcept
		: m_value{nextIdentity()}
	{

	}

	CacheIdentity::CacheIdentity (const CacheIdentity & /*copy*/) noexcept
		: m_value{nextIdentity()}
	{

	}

	CacheIdentity::CacheIdentity (CacheIdentity && /*copy*/) noexcept
		: m_value{nextIdentity()}
	{

	}

	CacheIdentity &
	CacheIdentity::operator= (const CacheIdentity & copy) noexcept
	{
		if ( this != &copy )
		{
			this->renew();
		}

		return *this;
	}

	CacheIdentity &
	CacheIdentity::operator= (CacheIdentity && copy) noexcept
	{
		if ( this != &copy )
		{
			this->renew();
		}

		return *this;
	}

	void
	CacheIdentity::renew () noexcept
	{
		m_value = nextIdentity();
	}
}
