/*
 * src/Graphics/CombustionGrid.cpp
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

#include "CombustionGrid.hpp"

/* Local inclusions. */
#include "Math/Base.hpp"

namespace EmEn::Graphics
{
	using namespace Base;
	using namespace Base::Math;

	namespace
	{
		/** @brief One line of points among those of a grid. */
		struct Line
		{
			/** @brief How many points it holds. */
			size_t count{0};
			/** @brief How far apart they are. */
			size_t stride{1};
		};

		/**
		 * @brief Adds to the points of a line how much of their light leaves it by each end.
		 * @param points The points, from the first one of the line.
		 * @param line A reference to the line.
		 * @param depthPerDensity The optical depth of one step at full density.
		 */
		void
		addEscape (std::span< CombustionGrid::Point > points, const Line & line, float depthPerDensity) noexcept
		{
			auto total = 0.0F;

			for ( size_t index = 0; index < line.count; ++index )
			{
				total += points[index * line.stride].density * depthPerDensity;
			}

			auto before = 0.0F;

			for ( size_t index = 0; index < line.count; ++index )
			{
				auto & point = points[index * line.stride];
				const auto own = point.density * depthPerDensity;
				const auto middle = before + (own * 0.5F);

				point.escape += exponential(-middle) + exponential(middle - total);
				before += own;
			}
		}
	}

	Vector< 3, float >
	CombustionGrid::leavingLight (std::span< Point > points, const Size & size, const Steps & steps) noexcept
	{
		const auto slice = size.width * size.height;

		for ( size_t z = 0; z < size.depth; ++z )
		{
			for ( size_t y = 0; y < size.height; ++y )
			{
				addEscape(points.subspan((z * slice) + (y * size.width)), {.count = size.width, .stride = 1}, steps.x);
			}

			for ( size_t x = 0; x < size.width; ++x )
			{
				addEscape(points.subspan((z * slice) + x), {.count = size.height, .stride = size.width}, steps.y);
			}
		}

		for ( size_t start = 0; start < slice; ++start )
		{
			addEscape(points.subspan(start), {.count = size.depth, .stride = slice}, steps.z);
		}

		Vector< 3, float > sum;

		for ( const auto & point : points )
		{
			sum += point.light * (point.escape / 6.0F);
		}

		return sum / static_cast< float >(points.size());
	}
}
