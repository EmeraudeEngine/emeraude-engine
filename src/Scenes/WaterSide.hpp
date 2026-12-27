/*
 * src/Scenes/WaterSide.hpp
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
#include <algorithm>
#include <cstdint>

namespace EmEn::Scenes
{
	/**
	 * @brief Where a blended object stands from the eye, against the water of the scene: what decides when it is drawn
	 * (Scene::renderTranslucent(), Scene::renderWater()).
	 * @note A smoke writes no depth: a water drawn after it covers it. A water shows what is behind it from a copy of the
	 * picture: what is behind must be in that copy.
	 */
	enum class WaterSide : uint8_t
	{
		/** @brief Behind the surface, seen through it: drawn before the water. Everything, in a scene without water. */
		Beyond,
		/** @brief The water itself. */
		Surface,
		/** @brief On the side of the eye: drawn after the water, over it. */
		InFront
	};

	/** @brief The share of its height an object must have on the far side of the water to be drawn before it. */
	constexpr auto WaterBeyondShare{0.75F};

	/**
	 * @brief Returns on which side of the water an object stands.
	 * @note It is drawn whole, once. Past the share, the rest is what a wave or the edge of a particle brings over the
	 * surface: bubbles which rise must not jump from one side to the other. Under it, an object which crosses the surface is
	 * drawn over the water, and the surface hides what it has on the far side.
	 * @note The water is taken at rest, as everywhere on the CPU (SeaLevelInterface::getLevelAt()).
	 * @pre The heights are finite (hot path: once per object drawn).
	 * @param eyeHeight The height of the eye.
	 * @param waterLevel The height of the water.
	 * @param lowest The lowest height of the object.
	 * @param highest The highest height of the object, not under the lowest.
	 * @return WaterSide Beyond or InFront.
	 */
	[[nodiscard]]
	constexpr
	WaterSide
	waterSideOf (float eyeHeight, float waterLevel, float lowest, float highest) noexcept
	{
		const auto height = highest - lowest;
		const auto isEyeOver = eyeHeight >= waterLevel;

		/* A flat object is on one side or the other. */
		if ( height <= 0.0F )
		{
			return (lowest >= waterLevel) == isEyeOver ? WaterSide::InFront : WaterSide::Beyond;
		}

		const auto shareUnder = std::clamp((waterLevel - lowest) / height, 0.0F, 1.0F);
		const auto shareBeyond = isEyeOver ? shareUnder : 1.0F - shareUnder;

		return shareBeyond > WaterBeyondShare ? WaterSide::Beyond : WaterSide::InFront;
	}

	static_assert(waterSideOf(10.0F, 0.0F, 2.0F, 5.0F) == WaterSide::InFront, "The eye and the object over the water.");
	static_assert(waterSideOf(10.0F, 0.0F, -5.0F, -2.0F) == WaterSide::Beyond, "The eye over the water, the object under it.");
	static_assert(waterSideOf(-3.0F, 0.0F, -5.0F, -2.0F) == WaterSide::InFront, "The eye and the object under the water.");
	static_assert(waterSideOf(-3.0F, 0.0F, 2.0F, 5.0F) == WaterSide::Beyond, "The eye under the water, the object over it.");
	static_assert(waterSideOf(10.0F, 0.0F, -9.0F, 1.0F) == WaterSide::Beyond, "Bubbles which reach the surface are seen through it.");
	static_assert(waterSideOf(10.0F, 0.0F, -5.0F, 5.0F) == WaterSide::InFront, "What crosses the surface is drawn over it.");
	static_assert(waterSideOf(10.0F, 0.0F, 3.0F, 3.0F) == WaterSide::InFront && waterSideOf(10.0F, 0.0F, -3.0F, -3.0F) == WaterSide::Beyond, "A flat object.");
}
