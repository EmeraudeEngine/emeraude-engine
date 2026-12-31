/*
 * src/Graphics/Geometry/MaskStroke.hpp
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
#include <cstddef> // IWYU pragma: keep (std::size_t: <cstdint> provides it with libstdc++ only)
#include <cstdint>

namespace EmEn::Graphics::Geometry
{
	/**
	 * @brief A dab or a straight stroke of a round brush over the masks of a surface (Geometry::HeightfieldMasks).
	 * @note The brush pulls a mask toward 'value': inside 'hardness' of its radius by 'opacity', then less and less
	 * down to nothing at the radius (a smooth step). 'value' 1 paints, 0 erases. The places and the radius are in the
	 * unit of whoever takes the stroke: POINTS of the finest level counted from the corner of the surface at its
	 * minimum X and Z for HeightfieldMasks::paint(), METRES for a terrain and for the ground of a scene.
	 * @note Unity's terrain brush has the same numbers (size, opacity, target strength). The landscape paint tool of
	 * Unreal Engine 5 adds or removes by a strength at each pass, and cannot aim at a value.
	 */
	struct MaskStroke final
	{
		float fromX{0.0F}; ///< Where the stroke starts.
		float fromZ{0.0F};
		float toX{0.0F}; ///< Where the stroke ends; the same place for a dab.
		float toZ{0.0F};
		float radius{1.0F}; ///< The radius of the brush, above 0.
		float value{1.0F}; ///< What the mask is pulled toward, from 0 to 1.
		float hardness{0.5F}; ///< The share of the radius painted at full opacity, from 0 to 1.
		float opacity{1.0F}; ///< How far a point moves toward 'value' in one stroke, from 0 to 1.
		uint32_t mask{0}; ///< The mask painted, from 0 to 3.
	};

	/**
	 * @brief A rectangle of points of a level of masks, counted from the corner of the surface at its minimum X and Z,
	 * both ends included. Empty by default.
	 */
	struct MaskPointRect final
	{
		uint32_t x0{1};
		uint32_t z0{1};
		uint32_t x1{0};
		uint32_t z1{0};

		/**
		 * @brief Returns whether the rectangle holds no point.
		 * @return bool
		 */
		[[nodiscard]]
		constexpr
		bool
		isEmpty () const noexcept
		{
			return x1 < x0 || z1 < z0;
		}
	};

	/** @brief What a stroke changed on a surface, in metres. */
	struct MaskPaint final
	{
		size_t pointCount{0}; ///< How many points of the masks changed; 0 leaves the rectangle at zeros.
		float lowX{0.0F}; ///< The rectangle the changed points lie in.
		float lowZ{0.0F};
		float highX{0.0F};
		float highZ{0.0F};
	};
}
