/*
 * src/Graphics/CombustionGrid.hpp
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
#include <cstddef>
#include <span>

/* Local inclusions. */
#include "Math/Vector.hpp"

namespace EmEn::Graphics
{
	/**
	 * @brief The points a procedural fire is measured on: how much of the light it emits really leaves it.
	 * @details Soot hides the light of the soot behind it. Each point keeps the mean, over the six axes, of what the points between
	 * it and the outside let through. Shared by the flame (FlameField) and by the blast (BlastField).
	 */
	class EMEN_API CombustionGrid final
	{
		public:

			/** @brief How many points cut the box on each axis. X runs first in the memory, then Y, then Z. */
			struct Size
			{
				size_t width{0};
				size_t height{0};
				size_t depth{0};
			};

			/** @brief The optical depth of one step along each axis, at full density. */
			struct Steps
			{
				float x{0.0F};
				float y{0.0F};
				float z{0.0F};
			};

			/** @brief What a point holds. */
			struct Point
			{
				/** @brief The light it emits, in linear sRGB. */
				Base::Math::Vector< 3, float > light;
				/** @brief Its density. */
				float density{0.0F};
				/** @brief The share of its light which leaves the volume, summed over the six directions. */
				float escape{0.0F};
			};

			/**
			 * @brief Returns the mean light a point sends out of the volume.
			 * @param points The points, their light and their density filled, their escape at 0: it is written here.
			 * @param size A reference to the size of the grid. @pre Its three counts multiply to the number of points, above 0.
			 * @param steps A reference to the steps.
			 * @return Base::Math::Vector< 3, float > In linear sRGB.
			 */
			[[nodiscard]]
			static Base::Math::Vector< 3, float > leavingLight (std::span< Point > points, const Size & size, const Steps & steps) noexcept;
	};
}
