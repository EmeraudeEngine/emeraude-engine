/*
 * src/Graphics/LiveValue.hpp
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
#include <atomic>
#include <cmath>
#include <type_traits>

/* Local inclusions for usages. */
#include "Tracer.hpp"

namespace EmEn::Graphics
{
	/**
	 * @brief A value one thread sets while the render thread reads it: an effect's parameter.
	 * @note Reads and writes are atomic and unordered: a value guards no other data. Two values set one after the other can be
	 * read by the frame drawn in between with only the first one changed: one frame shows it.
	 * @note A copy takes the value, not the link: two copies then live apart.
	 * @tparam data_t The type of the value. A type the machine reads and writes in one operation.
	 */
	template< typename data_t >
	requires (std::is_trivially_copyable_v< data_t > && std::atomic< data_t >::is_always_lock_free)
	class LiveValue final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"LiveValue"};

			/** @brief Constructs a value-initialized value. */
			LiveValue () noexcept = default;

			/**
			 * @brief Constructs the value.
			 * @param value The value. A non-finite one is refused with a warning, and the type's zero is kept.
			 */
			explicit
			LiveValue (data_t value) noexcept
			{
				this->set(value);
			}

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			LiveValue (const LiveValue & copy) noexcept
				: m_value{copy.get()}
			{

			}

			/**
			 * @brief Move constructor. A value has nothing to give away: this is a copy.
			 * @param copy A reference to the copied instance.
			 */
			LiveValue (LiveValue && copy) noexcept
				: m_value{copy.get()}
			{

			}

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return LiveValue &
			 */
			LiveValue &
			operator= (const LiveValue & copy) noexcept
			{
				if ( this != &copy )
				{
					m_value.store(copy.get(), std::memory_order_relaxed);
				}

				return *this;
			}

			/**
			 * @brief Move assignment. A value has nothing to give away: this is a copy.
			 * @param copy A reference to the copied instance.
			 * @return LiveValue &
			 */
			LiveValue &
			operator= (LiveValue && copy) noexcept
			{
				if ( this != &copy )
				{
					m_value.store(copy.get(), std::memory_order_relaxed);
				}

				return *this;
			}

			/** @brief Destructs the value. */
			~LiveValue () = default;

			/**
			 * @brief Sets the value.
			 * @param value The value. A non-finite one is refused with a warning, and the current value is kept.
			 * @return LiveValue &
			 */
			LiveValue &
			operator= (data_t value) noexcept
			{
				this->set(value);

				return *this;
			}

			/**
			 * @brief Returns the value.
			 * @return data_t
			 */
			[[nodiscard]]
			data_t
			get () const noexcept
			{
				return m_value.load(std::memory_order_relaxed);
			}

			/**
			 * @brief Returns the value.
			 * @return data_t
			 */
			operator data_t () const noexcept
			{
				return this->get();
			}

		private:

			/**
			 * @brief Sets the value unless it is not finite.
			 * @param value The value.
			 */
			void
			set (data_t value) noexcept
			{
				if constexpr ( std::is_floating_point_v< data_t > )
				{
					/* cppcheck-suppress invalidFunctionArgBool ; this branch is discarded for a bool (if constexpr), which cppcheck does not see. */
					if ( !std::isfinite(value) )
					{
						Tracer::warning(ClassId, "A value that is not finite is refused, the current one is kept !");

						return;
					}
				}

				m_value.store(value, std::memory_order_relaxed);
			}

			std::atomic< data_t > m_value;
	};
}
