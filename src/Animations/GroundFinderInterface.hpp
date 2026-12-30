/*
 * src/Animations/GroundFinderInterface.hpp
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
#include <optional>
#include <span>

/* Local inclusions for usages. */
#include "Animation/GroundPoint.hpp"
#include "Math/Matrix.hpp"
#include "Math/Vector.hpp"

namespace EmEn::Animations
{
	/** @brief A place of the ground, in the world. */
	using GroundPoint = Base::Animation::GroundPoint< float >;

	/**
	 * @brief Finds the ground under the feet of a character: a SkeletalAnimator asks for it without knowing what the world is made of.
	 */
	class GroundFinderInterface
	{
		public:

			GroundFinderInterface (const GroundFinderInterface & copy) noexcept = delete;
			GroundFinderInterface (GroundFinderInterface && copy) noexcept = delete;
			GroundFinderInterface & operator= (const GroundFinderInterface & copy) noexcept = delete;
			GroundFinderInterface & operator= (GroundFinderInterface && copy) noexcept = delete;

			/**
			 * @brief Destructs the finder.
			 */
			virtual ~GroundFinderInterface () = default;

			/**
			 * @brief Finds the ground above or under places of the world.
			 * @param places The places.
			 * @param reach How far above and under them the ground counts, in metres. Above 0.
			 * @param grounds Receives the ground of each one, in the same order: nothing where there is none. As many as the places.
			 */
			virtual void findGround (std::span< const Base::Math::Vector< 3, float > > places, float reach, std::span< std::optional< GroundPoint > > grounds) const noexcept = 0;

		protected:

			GroundFinderInterface () noexcept = default;
	};

	/**
	 * @brief Where a character is in the world, as its animator needs to know it to place its feet.
	 */
	struct GroundedBody final
	{
		/** @brief From the space of the mesh to the world. */
		Base::Math::Matrix< 4, float > place;
		/** @brief Whether the character stands. In the air, its feet are those of its clips. */
		bool isStanding{true};
	};
}
