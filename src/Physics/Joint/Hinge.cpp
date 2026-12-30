/*
 * src/Physics/Joint/Hinge.cpp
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

#include "Hinge.hpp"

/* STL inclusions. */
#include <optional>
#include <string>
#include <utility>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions. */
#include "Math/Base.hpp"
#include "Math/Joints/AxisSettings.hpp"
#include "Math/Joints/Load.hpp"
#include "Physics/Joint/OnAxis.hpp"

namespace EmEn::Physics::Joint
{
	using namespace Base::Math;

	Hinge::Hinge (std::string name, const Attachment & attachment, const Settings & settings) noexcept
		: OnAxis{std::move(name), attachment, settings}
	{

	}

	void
	Hinge::begin (const Start & start) noexcept
	{
		m_joint.begin(start);
	}

	void
	Hinge::warmStart (Body & bodyA, Body & bodyB) const noexcept
	{
		m_joint.warmStart(bodyA, bodyB);
	}

	void
	Hinge::solve (Body & bodyA, Body & bodyB, const SubStep & subStep) noexcept
	{
		m_joint.solve(bodyA, bodyB, this->settings(), subStep);
	}

	Joints::Load< float >
	Hinge::load () const noexcept
	{
		return m_joint.load();
	}

	void
	Hinge::describeOwn (Json::Value & object) const noexcept
	{
		object["angle"] = static_cast< double >(Degree(this->value()));

		if ( const auto & limits = this->settings().limits; limits.has_value() )
		{
			object["least"] = static_cast< double >(Degree(limits->least));
			object["most"] = static_cast< double >(Degree(limits->most));
		}

		if ( const auto & motor = this->settings().motor; motor.force > 0.0F )
		{
			object["motorSpeed"] = static_cast< double >(Degree(motor.speed));
			object["motorForce"] = static_cast< double >(motor.force);

			if ( motor.goal.has_value() )
			{
				object["goal"] = static_cast< double >(Degree(*motor.goal));
			}
		}

		object["driving"] = this->isDriving();
	}
}
