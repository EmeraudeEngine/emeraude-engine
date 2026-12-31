/*
 * src/Physics/Blast.cpp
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

#include "Blast.hpp"

/* STL inclusions. */
#include <cmath>
#include <string_view>

/* Local inclusions. */
#include "CollisionModelInterface.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Space3D/AACuboid.hpp"
#include "Math/Vector.hpp"

namespace EmEn::Physics
{
	using namespace Base::Math;

	std::string_view
	Blast::fault () const noexcept
	{
		if ( !std::isfinite(position[X]) || !std::isfinite(position[Y]) || !std::isfinite(position[Z]) )
		{
			return "its place is not finite";
		}

		if ( !std::isfinite(radius) || !(radius > 0.0F) )
		{
			return "its radius is a finite number above 0";
		}

		if ( !std::isfinite(impulse) || impulse < 0.0F )
		{
			return "its impulse is finite and not negative";
		}

		if ( !std::isfinite(fastest) || fastest < 0.0F )
		{
			return "the fastest it throws is finite and not negative";
		}

		return {};
	}

	Vector< 3, float >
	Blast::impulseOn (const CollisionModelInterface & model, const CartesianFrame< float > & place, const Vector< 3, float > & centre) const noexcept
	{
		const auto away = centre - position;
		const auto distance = away.length();

		if ( !(distance < radius) )
		{
			return {};
		}

		const auto direction = distance > 0.0F ? away / distance : Vector< 3, float >::positiveY();

		/* The surface it shows: the one of its own box, seen from the blast. */
		const auto box = model.getAABB(CartesianFrame< float >::fromQuaternion({}, {}, place.scalingFactor()));
		const auto size = box.maximum() - box.minimum();
		const auto seen = place.toQuaternion().conjugated().rotatedVector(direction);
		const auto area = (std::abs(seen[X]) * size[Y] * size[Z]) + (std::abs(seen[Y]) * size[X] * size[Z]) + (std::abs(seen[Z]) * size[X] * size[Y]);

		return direction * (impulse * area * (1.0F - (distance / radius)));
	}

	Vector< 3, float >
	Blast::bounded (const Vector< 3, float > & received, float mass) const noexcept
	{
		const auto most = fastest * mass;
		const auto length = received.length();

		return length > most ? received * (most / length) : received;
	}
}
