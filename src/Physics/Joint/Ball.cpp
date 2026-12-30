/*
 * src/Physics/Joint/Ball.cpp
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

#include "Ball.hpp"

/* STL inclusions. */
#include <optional>
#include <string>
#include <string_view>
#include <utility>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions. */
#include "Math/Base.hpp"
#include "Math/Joints/AxisSettings.hpp"
#include "Math/Joints/Ball.hpp"
#include "Math/Joints/Load.hpp"
#include "Physics/Joint/Abstract.hpp"

namespace EmEn::Physics::Joint
{
	using namespace Base::Math;

	Ball::Ball (std::string name, const Attachment & attachment, const Settings & settings) noexcept
		: Abstract{std::move(name), attachment},
		m_settings{settings}
	{

	}

	std::string_view
	Ball::ownFault () const noexcept
	{
		return Joints::faultOf(m_settings);
	}

	bool
	Ball::setSettings (const Settings & settings) noexcept
	{
		if ( !this->accept(Joints::faultOf(settings)) )
		{
			return false;
		}

		m_settings = settings;

		return true;
	}

	void
	Ball::begin (const Start & start) noexcept
	{
		m_joint.begin(start);
	}

	void
	Ball::warmStart (Body & bodyA, Body & bodyB) const noexcept
	{
		m_joint.warmStart(bodyA, bodyB);
	}

	void
	Ball::solve (Body & bodyA, Body & bodyB, const SubStep & subStep) noexcept
	{
		m_joint.solve(bodyA, bodyB, m_settings, subStep);
	}

	Joints::Load< float >
	Ball::load () const noexcept
	{
		return m_joint.load();
	}

	void
	Ball::describeOwn (Json::Value & object) const noexcept
	{
		object["swing"] = static_cast< double >(Degree(this->swing()));
		object["twist"] = static_cast< double >(Degree(this->twist()));

		if ( m_settings.cone.has_value() )
		{
			object["cone"] = static_cast< double >(Degree(*m_settings.cone));
		}

		if ( m_settings.twist.has_value() )
		{
			object["leastTwist"] = static_cast< double >(Degree(m_settings.twist->least));
			object["mostTwist"] = static_cast< double >(Degree(m_settings.twist->most));
		}
	}
}
