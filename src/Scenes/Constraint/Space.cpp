/*
 * src/Scenes/Constraint/Space.cpp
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

#include "Space.hpp"

/* STL inclusions. */
#include <memory>
#include <optional>

/* Local inclusions. */
#include "Animation/JointPose.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Matrix.hpp"
#include "Math/Vector.hpp"
#include "Scenes/AbstractEntity.hpp"
#include "Scenes/Node.hpp"

namespace EmEn::Scenes::Constraint
{
	using namespace Base::Math;
	using Base::Animation::JointPose;

	std::optional< Space >
	Space::around (const Node & node, float seconds) noexcept
	{
		const auto parent = node.parent();

		if ( parent == nullptr )
		{
			return std::nullopt;
		}

		Space space;
		space.m_seconds = seconds;

		if ( parent->isRoot() )
		{
			return space;
		}

		const auto place = parent->getWorldCoordinates();
		const auto matrix = place.getModelMatrix();
		const auto inverse = matrix.tryInverse();

		if ( !inverse.has_value() )
		{
			return std::nullopt;
		}

		const auto scale = place.scalingFactor();

		space.m_parent = parent.get();
		space.m_parentInWorld = matrix;
		space.m_worldInParent = inverse.value();
		space.m_parentRotation = place.toQuaternion();
		space.m_up = space.m_parentRotation.conjugated().rotatedVector({0.0F, 1.0F, 0.0F}).normalized();
		space.m_perMetre = {
			scale[X] > 0.0F ? 1.0F / scale[X] : 1.0F,
			scale[Y] > 0.0F ? 1.0F / scale[Y] : 1.0F,
			scale[Z] > 0.0F ? 1.0F / scale[Z] : 1.0F
		};

		return space;
	}

	Matrix< 4, float >
	Space::matrixOf (const AbstractEntity & entity) const noexcept
	{
		/* NOTE: The parent itself: nothing to do, and nothing to lose in the digits. */
		if ( &entity == m_parent )
		{
			return {};
		}

		const auto matrix = entity.getWorldCoordinates().getModelMatrix();

		return m_parent != nullptr ? m_worldInParent * matrix : matrix;
	}

	JointPose< float >
	Space::toWorld (const JointPose< float > & place) const noexcept
	{
		if ( m_parent == nullptr )
		{
			return place;
		}

		return {.translation = (m_parentInWorld * Vector< 4, float >{place.translation, 1.0F}).toVector3(), .rotation = (m_parentRotation * place.rotation).normalized(), .scale = place.scale};
	}

	JointPose< float >
	Space::fromWorld (const JointPose< float > & place) const noexcept
	{
		if ( m_parent == nullptr )
		{
			return place;
		}

		return {.translation = (m_worldInParent * Vector< 4, float >{place.translation, 1.0F}).toVector3(), .rotation = (m_parentRotation.conjugated() * place.rotation).normalized(), .scale = place.scale};
	}
}
