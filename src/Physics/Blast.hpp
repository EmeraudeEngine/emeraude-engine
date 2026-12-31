/*
 * src/Physics/Blast.hpp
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
#include <string_view>

/* Local inclusions for usages. */
#include "Math/CartesianFrame.hpp"
#include "Math/Vector.hpp"

namespace EmEn::Physics
{
	class CollisionModelInterface;

	/**
	 * @brief An explosion, as the bodies around it feel it: each one is thrown away from it, by the surface it shows to it.
	 * @note Unity: Rigidbody.AddExplosionForce(). Unreal Engine 5: the radial impulse. Both give every body the same whatever its size.
	 */
	struct EMEN_API Blast final
	{
		Base::Math::Vector< 3, float > position;
		/** @brief How far it is felt, in metres: nothing is left of it there. */
		float radius{0.0F};
		/** @brief What it gives at its centre to a square metre facing it, in newton seconds. It decreases in proportion to the distance. */
		float impulse{0.0F};
		/** @brief The fastest it throws anything, in metres per second: a light body goes with the wind of the blast, never faster than it. */
		float fastest{12.0F};

		/**
		 * @brief Returns what is wrong with the blast.
		 * @return std::string_view Empty when nothing is.
		 */
		[[nodiscard]]
		std::string_view fault () const noexcept;

		/**
		 * @brief Returns what a body receives, at its centre of mass.
		 * @pre fault() is empty.
		 * @param model The shape of the body.
		 * @param place Where the body is.
		 * @param centre Its centre of mass, in the world.
		 * @return Base::Math::Vector< 3, float > In newton seconds. Zero for a body out of reach. Straight up for one the blast is in the very middle of.
		 */
		[[nodiscard]]
		Base::Math::Vector< 3, float > impulseOn (const CollisionModelInterface & model, const Base::Math::CartesianFrame< float > & place, const Base::Math::Vector< 3, float > & centre) const noexcept;

		/**
		 * @brief Bounds what a body receives, for it not to leave faster than `fastest`.
		 * @pre fault() is empty.
		 * @param received The impulse, in newton seconds.
		 * @param mass What receives it, in kilograms.
		 * @return Base::Math::Vector< 3, float >
		 */
		[[nodiscard]]
		Base::Math::Vector< 3, float > bounded (const Base::Math::Vector< 3, float > & received, float mass) const noexcept;
	};
}
