/*
 * src/Physics/BoxColumns.hpp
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
#include <array>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <span>
#include <vector>

/* Local inclusions for usages. */
#include "Math/SIMD.hpp"
#include "Math/Space3D/AACuboid.hpp"

namespace EmEn::Physics
{
	/**
	 * @brief World boxes stored by groups of eight, each coordinate in its own column, so that one box is compared with eight others at a time.
	 *
	 * A broad phase compares one box with thousands and rejects nearly all of them. Compared one by one, each rejection is a branch the
	 * processor guesses; here eight boxes are compared by the same instructions (Base::Math::SIMD::Float8). A plain loop left to the
	 * vectorization of the compiler was not enough: MSVC refuses it without a word (2026-12-27, run
	 * `2026-12-27-multi-broad-phase-trial-compilers`).
	 *
	 * @note This is a FILTER: it never misses two boxes nearer than the margin, and it may keep two boxes a rounding farther. A caller whose
	 * result depends on the last bit runs its own test on what is kept.
	 * @note Not synchronized: owned and used by one thread at a time.
	 */
	class BoxColumns final
	{
		public:

			/** @brief How many boxes are compared at a time. */
			static constexpr size_t LaneCount{Base::Math::SIMD::LaneCount};

			/**
			 * @brief Changes the number of boxes. The boxes below the new count keep their value, the new ones have none until set().
			 * @note The storage is reused: no allocation once it has reached its largest size.
			 * @param count The number of boxes.
			 */
			void
			resize (size_t count) noexcept
			{
				const auto groupCount = (count + LaneCount - 1) / LaneCount;

				if ( m_groups.size() < groupCount )
				{
					m_groups.resize(groupCount);
				}

				m_count = count;
			}

			/**
			 * @brief Returns the number of boxes.
			 * @return size_t
			 */
			[[nodiscard]]
			size_t
			size () const noexcept
			{
				return m_count;
			}

			/**
			 * @brief Sets a box.
			 * @pre index < size().
			 * @param index The place of the box.
			 * @param box The box. An empty one (its default construction) meets nothing.
			 */
			void
			set (size_t index, const Base::Math::Space3D::AACuboid< float > & box) noexcept
			{
				assert(index < m_count);

				auto & group = m_groups[index / LaneCount];
				const auto lane = static_cast< std::ptrdiff_t >(index % LaneCount);

				*std::next(group.minimumX.begin(), lane) = box.minimum(0);
				*std::next(group.minimumY.begin(), lane) = box.minimum(1);
				*std::next(group.minimumZ.begin(), lane) = box.minimum(2);
				*std::next(group.maximumX.begin(), lane) = box.maximum(0);
				*std::next(group.maximumY.begin(), lane) = box.maximum(1);
				*std::next(group.maximumZ.begin(), lane) = box.maximum(2);
			}

			/**
			 * @brief Calls a function for each box of a range nearer than a margin to a given box, in increasing order.
			 * @tparam function_t Called with the index of the box: void(size_t).
			 * @pre first <= last <= size(), and every box of the range was set.
			 * @note A box with a coordinate that is not a number is kept: a comparison never rejects it.
			 * @param box The box the others are compared with.
			 * @param margin The distance under which two boxes meet, on each axis.
			 * @param first The first box of the range.
			 * @param last The box after the last one of the range.
			 * @param function The function to call. It must not change the boxes.
			 */
			template< typename function_t >
			void
			forEachNear (const Base::Math::Space3D::AACuboid< float > & box, float margin, size_t first, size_t last, const function_t & function) const noexcept
			{
				assert(first <= last && last <= m_count);

				const Limits limits{
					.minimumX = Float8::broadcast(box.minimum(0) - margin),
					.minimumY = Float8::broadcast(box.minimum(1) - margin),
					.minimumZ = Float8::broadcast(box.minimum(2) - margin),
					.maximumX = Float8::broadcast(box.maximum(0) + margin),
					.maximumY = Float8::broadcast(box.maximum(1) + margin),
					.maximumZ = Float8::broadcast(box.maximum(2) + margin)
				};

				for ( auto groupStart = first - (first % LaneCount); groupStart < last; groupStart += LaneCount )
				{
					/* One bit per box, the lowest one first: the loop below runs once per box kept. */
					for ( auto kept = nearBits(m_groups[groupStart / LaneCount], limits); kept != 0; kept &= kept - 1U )
					{
						const auto index = groupStart + static_cast< size_t >(std::countr_zero(kept));

						if ( index >= first && index < last )
						{
							function(index);
						}
					}
				}
			}

		private:

			using Float8 = Base::Math::SIMD::Float8;

			/** @brief Eight boxes, one coordinate after the other. */
			struct Group final
			{
				std::array< float, LaneCount > minimumX{};
				std::array< float, LaneCount > minimumY{};
				std::array< float, LaneCount > minimumZ{};
				std::array< float, LaneCount > maximumX{};
				std::array< float, LaneCount > maximumY{};
				std::array< float, LaneCount > maximumZ{};
			};

			/** @brief The box compared with the others, grown by the margin: each coordinate in the eight lanes. */
			struct Limits final
			{
				Float8 minimumX;
				Float8 minimumY;
				Float8 minimumZ;
				Float8 maximumX;
				Float8 maximumY;
				Float8 maximumZ;
			};

			/**
			 * @brief Compares eight boxes with one.
			 * @param group The eight boxes.
			 * @param limits The box they are compared with.
			 * @return uint32_t. The bit k is 1 when the box k is nearer than the margin.
			 */
			[[nodiscard]]
			static
			uint32_t
			nearBits (const Group & group, const Limits & limits) noexcept
			{
				const auto isApart =
					limits.minimumX.isGreaterThan(Float8::load(group.maximumX)) |
					limits.minimumY.isGreaterThan(Float8::load(group.maximumY)) |
					limits.minimumZ.isGreaterThan(Float8::load(group.maximumZ)) |
					Float8::load(group.minimumX).isGreaterThan(limits.maximumX) |
					Float8::load(group.minimumY).isGreaterThan(limits.maximumY) |
					Float8::load(group.minimumZ).isGreaterThan(limits.maximumZ);

				return ~isApart.bits() & AllLanes;
			}

			/** @brief One bit for each of the eight boxes. */
			static constexpr uint32_t AllLanes{(1U << LaneCount) - 1U};

			std::vector< Group > m_groups;
			size_t m_count{0};
	};
}
