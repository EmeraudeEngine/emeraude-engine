/*
 * src/Graphics/EmissionRampResource.cpp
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

#include "EmissionRampResource.hpp"

/* STL inclusions. */
#include <fstream>
#include <optional>
#include <span>
#include <string>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "FastJSON.hpp"
#include "IO/IO.hpp"
#include "PixelFactory/Color.hpp"
#include "PixelFactory/EmissionRamp.hpp"
#include "StaticVector.hpp"
#include "Tracer.hpp"

namespace EmEn::Graphics
{
	using Base::PixelFactory::EmissionRamp;

	bool
	EmissionRampResource::load () noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		return this->setLoadSuccess(true);
	}

	bool
	EmissionRampResource::load (const std::filesystem::path & filepath) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		std::ifstream file;

		if ( !Base::IO::openInputFile(filepath, file, std::ios::in) )
		{
			TraceError{ClassId} << "Unable to open the emission ramp '" << filepath << "' !";

			return this->setLoadSuccess(false);
		}

		Json::Value root;
		const Json::CharReaderBuilder readerBuilder;
		std::string errors;

		if ( !Json::parseFromStream(readerBuilder, file, &root, &errors) )
		{
			TraceError{ClassId} << "Failed to parse the emission ramp '" << filepath << "': " << errors;

			return this->setLoadSuccess(false);
		}

		return this->setLoadSuccess(this->parse(root));
	}

	bool
	EmissionRampResource::load (const Json::Value & data) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		return this->setLoadSuccess(this->parse(data));
	}

	bool
	EmissionRampResource::parse (const Json::Value & data) noexcept
	{
		if ( !data.isObject() || !data.isMember(JKStops) || !data[JKStops].isArray() )
		{
			TraceError{ClassId} << "The emission ramp '" << this->name() << "' has no '" << JKStops << "' array !";

			return false;
		}

		const auto & entries = data[JKStops];

		if ( entries.size() > EmissionRamp::MaximumStopCount )
		{
			TraceError{ClassId} << "The emission ramp '" << this->name() << "' has " << entries.size() << " stops, " << EmissionRamp::MaximumStopCount << " at most !";

			return false;
		}

		Base::StaticVector< EmissionRamp::Stop, EmissionRamp::MaximumStopCount > stops;

		for ( const auto & entry : entries )
		{
			const auto heat = Base::FastJSON::getValue< float >(entry, JKHeat);
			const auto color = Base::FastJSON::getValue< Base::PixelFactory::Color< float > >(entry, JKColor);
			const auto luminance = Base::FastJSON::getValue< float >(entry, JKLuminance);

			if ( !heat.has_value() || !color.has_value() || !luminance.has_value() )
			{
				TraceError{ClassId} <<
					"The stop #" << stops.size() << " of the emission ramp '" << this->name() << "' needs a number '" << JKHeat << "', "
					"a '" << JKColor << "' of three numbers and a number '" << JKLuminance << "' !";

				return false;
			}

			/* NOTE: Never full: the number of entries was checked above. */
			stops.push_back({.heat = *heat, .color = *color, .luminance = *luminance});
		}

		const auto ramp = EmissionRamp::fromStops(stops);

		if ( !ramp.has_value() )
		{
			TraceError{ClassId} <<
				"The stops of the emission ramp '" << this->name() << "' describe no ramp: two of them at least, "
				"their '" << JKHeat << "' strictly increasing in [0, 1], their '" << JKLuminance << "' in [0, " << EmissionRamp::MaximumLuminance << "] cd/m² "
				"and above zero somewhere, a '" << JKColor << "' that is not black where it is !";

			return false;
		}

		m_ramp = *ramp;

		return true;
	}
}
