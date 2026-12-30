/*
 * src/Scenes/Constraint/Follow.cpp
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

#include "Follow.hpp"

/* STL inclusions. */
#include <optional>
#include <string>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions. */
#include "Abstract.hpp"
#include "Animation/Follower.hpp"
#include "Animation/JointPose.hpp"
#include "FollowScale.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Matrix.hpp"
#include "Math/Quaternion.hpp"
#include "Math/TransformUtils.hpp"
#include "Math/Vector.hpp"
#include "Space.hpp"
#include "Target.hpp"

namespace EmEn::Scenes::Constraint
{
	using namespace Base::Math;

	Follow::Follow (std::string name, std::vector< Target > targets, const FollowSettings & settings) noexcept
		: Abstract{std::move(name), std::move(targets)},
		m_settings{settings}
	{

	}

	std::string
	Follow::ownFault () const noexcept
	{
		if ( !this->isCarrying() && !m_settings.turning )
		{
			return "it follows neither the position nor the orientation";
		}

		if ( !Base::Animation::isValid(m_settings.paces.position) || !Base::Animation::isValid(m_settings.paces.rotation) )
		{
			return "its lag or its speed is negative, or not finite";
		}

		if ( this->targets().size() > 1 && (m_settings.scaling == FollowScale::Target || m_settings.levelled) )
		{
			return "it takes the scale or the heading of its target: it can have only one";
		}

		if ( m_settings.scaling == FollowScale::Target && m_settings.levelled )
		{
			return "it cannot take both the scale and the heading alone of its target";
		}

		return {};
	}

	bool
	Follow::isExact () const noexcept
	{
		const auto isAtOnce = [] (const Base::Animation::FollowPace< float > & pace) {
			return pace.lag <= 0.0F && pace.fastest <= 0.0F;
		};

		return m_settings.alongX && m_settings.alongY && m_settings.alongZ && isAtOnce(m_settings.paces.position) && isAtOnce(m_settings.paces.rotation);
	}

	std::optional< Follow::Place >
	Follow::placeAtScale (const Space & space) noexcept
	{
		auto & target = this->targets().front();

		const auto matrix = target.matrixIn(space);

		if ( !matrix.has_value() )
		{
			return std::nullopt;
		}

		const auto parts = decomposeTRS(matrix.value() * target.offset().getModelMatrix());

		return Place{.translation = parts.translation, .rotation = parts.rotation, .scale = parts.scale};
	}

	std::optional< Follow::Place >
	Follow::placeLevel (const Space & space) noexcept
	{
		auto & target = this->targets().front();

		const auto matrix = target.matrixIn(space);

		if ( !matrix.has_value() )
		{
			return std::nullopt;
		}

		const auto parts = decomposeTRS(matrix.value());
		const auto level = m_heading.follow(parts.rotation, space.up());

		return Place{
			.translation = parts.translation + (level.rotatedVector(target.offset().position()) * space.perMetre()),
			.rotation = level * target.offset().toQuaternion()
		};
	}

	std::optional< Follow::Place >
	Follow::goalIn (const Space & space) noexcept
	{
		if ( m_settings.scaling == FollowScale::Target )
		{
			return this->placeAtScale(space);
		}

		return m_settings.levelled ? this->placeLevel(space) : this->placeOfTargets(space);
	}

	void
	Follow::solve (const Space & space, Place & place) noexcept
	{
		const auto found = this->goalIn(space);

		if ( !found.has_value() )
		{
			place = m_solved.value_or(place);

			return;
		}

		auto goal = found.value();

		if ( m_settings.scaling == FollowScale::Own )
		{
			goal.scale = place.scale;
		}

		if ( !m_settings.turning )
		{
			goal.rotation = place.rotation;
		}

		if ( this->isExact() )
		{
			place = goal;
			m_solved = place;

			return;
		}

		/* NOTE: The axes and the paces are those of the world: a parent that turns does not carry it along. */
		auto inWorld = space.toWorld(goal);
		const auto before = space.toWorld(place).translation;

		if ( !m_settings.alongX )
		{
			inWorld.translation[X] = before[X];
		}

		if ( !m_settings.alongY )
		{
			inWorld.translation[Y] = before[Y];
		}

		if ( !m_settings.alongZ )
		{
			inWorld.translation[Z] = before[Z];
		}

		place = space.fromWorld(m_follower.follow(inWorld, m_settings.paces, space.seconds()));
		m_solved = place;
	}

	void
	Follow::describeOwn (Json::Value & object) const noexcept
	{
		object["exact"] = this->isExact();
		object["levelled"] = m_settings.levelled;
	}
}
