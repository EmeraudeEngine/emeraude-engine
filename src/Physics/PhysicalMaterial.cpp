/*
 * src/Physics/PhysicalMaterial.cpp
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

#include "PhysicalMaterial.hpp"

/* STL inclusions. */
#include <sstream>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "FastJSON.hpp"
#include "Tracer.hpp"

namespace EmEn::Physics
{
	using namespace Base;

	bool
	PhysicalMaterial::setDensity (float density) noexcept
	{
		if ( !std::isfinite(density) || density <= 0.0F )
		{
			TraceWarning{ClassId} << "The density must be finite and positive (" << density << " refused) !";

			return false;
		}

		m_density = density;

		return true;
	}

	bool
	PhysicalMaterial::setContact (const ContactProperties & contact) noexcept
	{
		if ( !contact.isValid() )
		{
			TraceWarning{ClassId} <<
				"A contact needs a finite friction >= 0, a restitution in [0, 1], a finite rolling resistance >= 0 and a finite tyre grip >= 0 "
				"(friction " << contact.friction << ", restitution " << contact.restitution << ", rolling resistance " << contact.rollingResistance << ", tyre grip " << contact.tyreGrip << " refused) !";

			return false;
		}

		m_contact = contact;

		return true;
	}

	bool
	PhysicalMaterial::load (const Json::Value & data) noexcept
	{
		/* NOTE: jsoncpp's member access aborts on anything but an object (or null). */
		if ( !data.isObject() || !data.isMember(JKPhysicalMaterial) )
		{
			return true;
		}

		const auto & block = data[JKPhysicalMaterial];

		if ( !block.isObject() )
		{
			TraceError{ClassId} << "'" << JKPhysicalMaterial << "' must be a JSON object !";

			return false;
		}

		/* Reads an optional float member: nullopt when absent, false when present but not a finite float. */
		const auto readMember = [&block] (const char * key, std::optional< float > & value) {
			if ( !block.isMember(key) )
			{
				return true;
			}

			value = FastJSON::asValue< float >(block[key]);

			if ( !value.has_value() )
			{
				TraceError{ClassId} << "'" << JKPhysicalMaterial << "." << key << "' must be a finite number !";

				return false;
			}

			return true;
		};

		std::optional< float > density;
		std::optional< float > friction;
		std::optional< float > restitution;
		std::optional< float > rollingResistance;
		std::optional< float > tyreGrip;

		if ( !readMember(JKDensity, density) || !readMember(JKFriction, friction) || !readMember(JKRestitution, restitution) || !readMember(JKRollingResistance, rollingResistance) || !readMember(JKTyreGrip, tyreGrip) )
		{
			return false;
		}

		if ( density.has_value() && (!std::isfinite(density.value()) || density.value() <= 0.0F) )
		{
			TraceError{ClassId} << "'" << JKPhysicalMaterial << "." << JKDensity << "' must be positive (" << density.value() << " refused) !";

			return false;
		}

		std::optional< ContactProperties > contact;

		if ( friction.has_value() || restitution.has_value() || rollingResistance.has_value() || tyreGrip.has_value() )
		{
			contact = ContactProperties{
				.friction = friction.value_or(DefaultBodyContact.friction),
				.restitution = restitution.value_or(DefaultBodyContact.restitution),
				.rollingResistance = rollingResistance.value_or(DefaultBodyContact.rollingResistance),
				.tyreGrip = tyreGrip.value_or(DefaultBodyContact.tyreGrip)
			};

			if ( !contact->isValid() )
			{
				TraceError{ClassId} << "'" << JKPhysicalMaterial << "' needs a friction >= 0, a restitution in [0, 1], a rolling resistance >= 0 and a tyre grip >= 0 !";

				return false;
			}
		}

		/* Everything was checked: apply. */
		if ( density.has_value() )
		{
			m_density = density.value();
		}

		if ( contact.has_value() )
		{
			m_contact = contact;
		}

		return true;
	}

	std::ostream &
	operator<< (std::ostream & out, const PhysicalMaterial & obj)
	{
		out << "Physical material :" "\n" "Density : " << obj.m_density << " kg/m³" "\n";

		if ( obj.m_contact.has_value() )
		{
			out <<
				"Friction : " << obj.m_contact->friction << "\n"
				"Restitution : " << obj.m_contact->restitution << "\n"
				"Rolling resistance : " << obj.m_contact->rollingResistance << "\n"
				"Tyre grip : " << obj.m_contact->tyreGrip << "\n";
		}
		else
		{
			out << "Contact : not declared" "\n";
		}

		return out;
	}

	std::string
	to_string (const PhysicalMaterial & obj) noexcept
	{
		std::stringstream output;

		output << obj;

		return output.str();
	}
}
