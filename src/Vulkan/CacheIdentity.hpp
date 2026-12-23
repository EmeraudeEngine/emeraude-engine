/*
 * src/Vulkan/CacheIdentity.hpp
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
#include <cstdint>

namespace EmEn::Vulkan
{
	/**
	 * @brief The identity of an object in a cache key: a number given once per run, never reused.
	 * @note An address or a Vulkan handle is not an identity for a cache that outlives the object: once freed, it comes
	 * back for another object, and the cache serves what it built for the first one. A name is not one either: two
	 * resources can carry the same.
	 * @note Held by value by the object it identifies. A copy is another object: it takes a new number, and so does the
	 * target of an assignment, whose content changed. A moved-from object keeps its number.
	 */
	class EMEN_API CacheIdentity final
	{
		public:

			/** @brief Takes a new number. Thread-safe. */
			CacheIdentity () noexcept;

			/** @brief Copy constructor: takes a new number. */
			CacheIdentity (const CacheIdentity & copy) noexcept;

			/** @brief Move constructor: takes a new number. */
			CacheIdentity (CacheIdentity && copy) noexcept;

			/**
			 * @brief Copy assignment: takes a new number.
			 * @return CacheIdentity &
			 */
			CacheIdentity & operator= (const CacheIdentity & copy) noexcept;

			/**
			 * @brief Move assignment: takes a new number.
			 * @return CacheIdentity &
			 */
			CacheIdentity & operator= (CacheIdentity && copy) noexcept;

			/** @brief Destructs the identity: its number is never given again. */
			~CacheIdentity () = default;

			/** @brief Takes a new number: what the object identifies was built again. */
			void renew () noexcept;

			/**
			 * @brief Returns the number, never 0.
			 * @return uint64_t
			 */
			[[nodiscard]]
			uint64_t
			value () const noexcept
			{
				return m_value;
			}

		private:

			uint64_t m_value;
	};
}
