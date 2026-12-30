/*
 * src/Physics/Joint/OnAxis.cpp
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

#include "OnAxis.hpp"

/* STL inclusions. */
#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

/* Local inclusions. */
#include "Math/Joints/AxisSettings.hpp"
#include "Physics/Joint/Abstract.hpp"

namespace EmEn::Physics::Joint
{
	using namespace Base::Math;

	OnAxis::OnAxis (std::string name, const Attachment & attachment, const Settings & settings) noexcept
		: Abstract{std::move(name), attachment},
		m_settings{settings}
	{

	}

	std::string_view
	OnAxis::ownFault () const noexcept
	{
		return Joints::faultOf(m_settings);
	}

	bool
	OnAxis::setLimits (const std::optional< Limits > & limits) noexcept
	{
		if ( !this->accept(limits.has_value() ? Joints::faultOf(*limits) : std::string_view{}) )
		{
			return false;
		}

		m_settings.limits = limits;

		return true;
	}

	bool
	OnAxis::setSpring (const Spring & spring) noexcept
	{
		if ( !this->accept(Joints::faultOf(Settings{.spring = spring})) )
		{
			return false;
		}

		m_settings.spring = spring;

		return true;
	}

	bool
	OnAxis::setFriction (float friction) noexcept
	{
		if ( !this->accept(Joints::faultOf(Settings{.friction = friction})) )
		{
			return false;
		}

		m_settings.friction = friction;

		return true;
	}

	bool
	OnAxis::setMotor (const Motor & motor) noexcept
	{
		if ( !this->accept(Joints::faultOf(motor)) )
		{
			return false;
		}

		m_settings.motor = motor;

		return true;
	}

	bool
	OnAxis::isDriving () const noexcept
	{
		/* NOTE: Radians, or metres: what is this near is reached. */
		constexpr float Reached{2.0e-3F};

		const auto & motor = m_settings.motor;

		if ( !(motor.force > 0.0F) || !(std::abs(motor.speed) > 0.0F) )
		{
			return false;
		}

		const auto & limits = m_settings.limits;
		const auto present = this->value();

		if ( motor.goal.has_value() )
		{
			const auto goal = limits.has_value() ? std::clamp(*motor.goal, limits->least, limits->most) : *motor.goal;

			return std::abs(goal - present) > Reached;
		}

		if ( !limits.has_value() )
		{
			return true;
		}

		/* It leans on its stop. */
		return motor.speed > 0.0F ? present < limits->most - Reached : present > limits->least + Reached;
	}
}
