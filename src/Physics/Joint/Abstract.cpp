/*
 * src/Physics/Joint/Abstract.cpp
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

#include "Abstract.hpp"

/* STL inclusions. */
#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>
#include <utility>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Math/Quaternion.hpp" // IWYU pragma: keep (the rest of an attachment)
#include "Math/Vector.hpp"
#include "Tracer.hpp"

namespace EmEn::Physics::Joint
{
	using namespace Base::Math;

	namespace
	{
		/** @brief Returns whether the three numbers of a vector are finite. */
		[[nodiscard]]
		bool
		isFinite (const Vector< 3, float > & vector) noexcept
		{
			return std::isfinite(vector[X]) && std::isfinite(vector[Y]) && std::isfinite(vector[Z]);
		}

		/** @brief Returns whether a load can be the one a joint gives way under. */
		[[nodiscard]]
		bool
		isValid (const Breaking & breaking) noexcept
		{
			return std::isfinite(breaking.force) && std::isfinite(breaking.torque) && breaking.force >= 0.0F && breaking.torque >= 0.0F;
		}

		constexpr std::string_view BreakingFault{"the load it gives way under is finite and not negative"};
	}

	Abstract::Abstract (std::string name, const Attachment & attachment) noexcept
		: m_name{std::move(name)},
		m_attachment{attachment}
	{

	}

	std::string
	Abstract::fault () const noexcept
	{
		if ( m_name.empty() )
		{
			return "it has no name";
		}

		if ( !isFinite(m_attachment.anchor) || !isFinite(m_attachment.axis) || !(m_attachment.axis.lengthSquared() > 0.0F) )
		{
			return "its point and its axis are finite, the axis not null";
		}

		/* NOTE: Written so that a number that is not one is refused too. */
		if ( m_attachment.rest.has_value() && !(std::abs(m_attachment.rest->squaredLength() - 1.0F) < 1.0e-3F) )
		{
			return "the rest of the node, seen from what it is joined to, is an orientation";
		}

		if ( !isValid(m_attachment.breaking) )
		{
			return std::string{BreakingFault};
		}

		return std::string{this->ownFault()};
	}

	bool
	Abstract::accept (std::string_view fault) noexcept
	{
		if ( !fault.empty() )
		{
			TraceError{this->kind()} << "A setting of the joint '" << m_name << "' is refused: " << fault << " !";

			return false;
		}

		m_isChanged = true;

		return true;
	}

	bool
	Abstract::setBreaking (const Breaking & breaking) noexcept
	{
		if ( !this->accept(isValid(breaking) ? std::string_view{} : BreakingFault) )
		{
			return false;
		}

		m_attachment.breaking = breaking;

		return true;
	}

	void
	Abstract::beginStep (const Start & start) noexcept
	{
		m_force = 0.0F;
		m_torque = 0.0F;

		this->begin(start);
	}

	void
	Abstract::endSubStep (float seconds) noexcept
	{
		const auto given = this->load();

		m_force = std::max(m_force, given.impulse / seconds);
		m_torque = std::max(m_torque, given.turn / seconds);
	}

	void
	Abstract::describe (Json::Value & object) const noexcept
	{
		object["name"] = m_name;
		object["kind"] = this->kind();
		object["force"] = static_cast< double >(m_force);
		object["torque"] = static_cast< double >(m_torque);
		object["colliding"] = m_attachment.isColliding;

		if ( m_attachment.breaking.force > 0.0F )
		{
			object["breakingForce"] = static_cast< double >(m_attachment.breaking.force);
		}

		if ( m_attachment.breaking.torque > 0.0F )
		{
			object["breakingTorque"] = static_cast< double >(m_attachment.breaking.torque);
		}

		this->describeOwn(object);
	}
}
