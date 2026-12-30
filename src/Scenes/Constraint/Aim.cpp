/*
 * src/Scenes/Constraint/Aim.cpp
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

#include "Aim.hpp"

/* STL inclusions. */
#include <optional>
#include <string>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions. */
#include "Abstract.hpp"
#include "Animation/AimTurner.hpp"
#include "Animation/JointPose.hpp"
#include "Math/Base.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"
#include "Space.hpp"
#include "Target.hpp"

namespace EmEn::Scenes::Constraint
{
	using namespace Base::Math;

	Aim::Aim (std::string name, std::vector< Target > targets, const Base::Animation::AimSettings< float > & settings, AimRest rest) noexcept
		: Abstract{std::move(name), std::move(targets)},
		m_rest{rest},
		m_isUsable{Base::Animation::isValid(settings)}
	{
		if ( m_isUsable )
		{
			m_turner.setSettings(settings);
		}
	}

	std::string
	Aim::ownFault () const noexcept
	{
		return m_isUsable ? std::string{} : "it cannot aim that way: an axis is null or along the other one, a range is out of order or beyond the vertical, or a pace is negative";
	}

	void
	Aim::solve (const Space & space, Place & place) noexcept
	{
		std::optional< Vector< 3, float > > way;

		if ( const auto target = this->placeOfTargets(space); target.has_value() )
		{
			way = target->translation - place.translation;
		}

		const auto rest = m_rest == AimRest::Level ? m_turner.levelled(place.rotation, space.up()) : place.rotation;

		place.rotation = m_turner.aim(rest, way, space.seconds());
	}

	void
	Aim::describeOwn (Json::Value & object) const noexcept
	{
		object["turnDegrees"] = static_cast< double >(Degree(m_turner.turn()));
		object["liftDegrees"] = static_cast< double >(Degree(m_turner.lift()));
		object["missDegrees"] = static_cast< double >(Degree(m_turner.miss()));
		object["beyondReach"] = m_turner.isBeyondReach();
	}
}
