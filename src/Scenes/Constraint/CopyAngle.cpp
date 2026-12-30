/*
 * src/Scenes/Constraint/CopyAngle.cpp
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

#include "CopyAngle.hpp"

/* STL inclusions. */
#include <cstddef>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions. */
#include "Abstract.hpp"
#include "Animation/AngleCopier.hpp"
#include "Math/Base.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"
#include "Space.hpp"
#include "Target.hpp"

namespace EmEn::Scenes::Constraint
{
	using namespace Base::Math;

	CopyAngle::CopyAngle (std::string name, const Target & source, size_t axis, const Base::Animation::AngleCopySettings< float > & settings) noexcept
		: Abstract{std::move(name), std::vector< Target >{source}},
		m_axis{axis}
	{
		m_copier.setSettings(settings);
	}

	std::string
	CopyAngle::ownFault () const noexcept
	{
		if ( m_axis > Z || !Base::Animation::isValid(m_copier.settings()) )
		{
			return "an axis is not X, Y or Z, or a number of its settings means nothing";
		}

		return {};
	}

	void
	CopyAngle::solve (const Space & space, Place & place) noexcept
	{
		if ( const auto source = this->targets().front().ownRotation(); source.has_value() )
		{
			if ( !m_sourceRest.has_value() )
			{
				m_sourceRest = source;
			}

			m_angle = m_copier.copy((m_sourceRest->conjugated() * source.value()).normalized(), space.seconds());
		}

		Vector< 3, float > axis;
		axis[m_axis] = 1.0F;

		Quaternion< float > turn;

		place.rotation = (place.rotation * turn.fromAngleAxis(m_angle, axis)).normalized();
	}

	void
	CopyAngle::describeOwn (Json::Value & object) const noexcept
	{
		object["angleDegrees"] = static_cast< double >(Degree(m_angle));
		object["sourceTurns"] = m_copier.total() / (2.0 * std::numbers::pi);
	}
}
