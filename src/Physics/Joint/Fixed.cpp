/*
 * src/Physics/Joint/Fixed.cpp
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

#include "Fixed.hpp"

/* STL inclusions. */
#include <string>
#include <utility>

/* Local inclusions. */
#include "Math/Joints/Load.hpp"
#include "Physics/Joint/Abstract.hpp"

namespace EmEn::Physics::Joint
{
	using namespace Base::Math;

	Fixed::Fixed (std::string name, const Attachment & attachment) noexcept
		: Abstract{std::move(name), attachment}
	{

	}

	void
	Fixed::begin (const Start & start) noexcept
	{
		m_joint.begin(start);
	}

	void
	Fixed::warmStart (Body & bodyA, Body & bodyB) const noexcept
	{
		m_joint.warmStart(bodyA, bodyB);
	}

	void
	Fixed::solve (Body & bodyA, Body & bodyB, const SubStep & subStep) noexcept
	{
		m_joint.solve(bodyA, bodyB, subStep);
	}

	Joints::Load< float >
	Fixed::load () const noexcept
	{
		return m_joint.load();
	}
}
