/*
 * src/Scenes/BlastPresetResource.cpp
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

#include "BlastPresetResource.hpp"

/* STL inclusions. */
#include <array>
#include <fstream>
#include <functional>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>
#include <vector>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "FastJSON.hpp"
#include "Graphics/EmissionRampResource.hpp"
#include "IO/IO.hpp"
#include "Math/Vector.hpp"
#include "PixelFactory/Color.hpp"
#include "Resources/Container.hpp"
#include "Scenes/Component/BlastVolume.hpp"
#include "Tracer.hpp"

namespace EmEn::Scenes
{
	using Component::BlastVolume;

	namespace
	{
		using Color = Base::PixelFactory::Color< float >;

		constexpr auto JKRamp{"Ramp"};

		/** @brief A key of the document, and the number it holds. */
		struct NumberKey
		{
			const char * name;
			std::reference_wrapper< float > (* value) (BlastVolume::Preset & preset);
		};

		/** @brief A key of the document, and the colour it holds. */
		struct ColorKey
		{
			const char * name;
			std::reference_wrapper< Color > (* value) (BlastVolume::Preset & preset);
		};

		constexpr std::array< NumberKey, 17 > NumberKeys{{
			{.name = "Radius", .value = [] (BlastVolume::Preset & preset) { return std::ref(preset.radius); }},
			{.name = "Violence", .value = [] (BlastVolume::Preset & preset) { return std::ref(preset.look.violence); }},
			{.name = "JetCount", .value = [] (BlastVolume::Preset & preset) { return std::ref(preset.look.jetCount); }},
			{.name = "JetLength", .value = [] (BlastVolume::Preset & preset) { return std::ref(preset.look.jetLength); }},
			{.name = "FireDuration", .value = [] (BlastVolume::Preset & preset) { return std::ref(preset.look.fireDuration); }},
			{.name = "Flash", .value = [] (BlastVolume::Preset & preset) { return std::ref(preset.look.flash); }},
			{.name = "LuminousPower", .value = [] (BlastVolume::Preset & preset) { return std::ref(preset.emission.luminousPower); }},
			{.name = "Contrast", .value = [] (BlastVolume::Preset & preset) { return std::ref(preset.emission.contrast); }},
			{.name = "ColdestTemperature", .value = [] (BlastVolume::Preset & preset) { return std::ref(preset.emission.coldestTemperature); }},
			{.name = "HottestTemperature", .value = [] (BlastVolume::Preset & preset) { return std::ref(preset.emission.hottestTemperature); }},
			{.name = "SmokeAmount", .value = [] (BlastVolume::Preset & preset) { return std::ref(preset.look.smokeAmount); }},
			{.name = "SmokeDuration", .value = [] (BlastVolume::Preset & preset) { return std::ref(preset.look.smokeDuration); }},
			{.name = "Mushroom", .value = [] (BlastVolume::Preset & preset) { return std::ref(preset.look.mushroom); }},
			{.name = "Dust", .value = [] (BlastVolume::Preset & preset) { return std::ref(preset.look.dust); }},
			{.name = "GroundContact", .value = [] (BlastVolume::Preset & preset) { return std::ref(preset.look.groundContact); }},
			{.name = "Sparks", .value = [] (BlastVolume::Preset & preset) { return std::ref(preset.look.sparks); }},
			{.name = "Embers", .value = [] (BlastVolume::Preset & preset) { return std::ref(preset.look.embers); }}
		}};

		constexpr std::array< ColorKey, 2 > ColorKeys{{
			{.name = "SmokeColor", .value = [] (BlastVolume::Preset & preset) { return std::ref(preset.look.smokeColor); }},
			{.name = "DustColor", .value = [] (BlastVolume::Preset & preset) { return std::ref(preset.look.dustColor); }}
		}};

		/**
		 * @brief Returns the entry of a key.
		 * @param entries A reference to the known keys.
		 * @param name A reference to the key.
		 * @return const entry_t * Null when the key is not one of them.
		 */
		template< typename entry_t, size_t count_t >
		[[nodiscard]]
		const entry_t *
		entryNamed (const std::array< entry_t, count_t > & entries, const std::string & name) noexcept
		{
			for ( const auto & entry : entries )
			{
				if ( name == entry.name )
				{
					return &entry;
				}
			}

			return nullptr;
		}
	}

	bool
	BlastPresetResource::load () noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		return this->setLoadSuccess(true);
	}

	bool
	BlastPresetResource::load (const std::filesystem::path & filepath) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		std::ifstream file;

		if ( !Base::IO::openInputFile(filepath, file, std::ios::in) )
		{
			TraceError{ClassId} << "Unable to open the blast preset '" << filepath << "' !";

			return this->setLoadSuccess(false);
		}

		Json::Value root;
		const Json::CharReaderBuilder readerBuilder;
		std::string errors;

		if ( !Json::parseFromStream(readerBuilder, file, &root, &errors) )
		{
			TraceError{ClassId} << "Failed to parse the blast preset '" << filepath << "': " << errors;

			return this->setLoadSuccess(false);
		}

		return this->setLoadSuccess(this->parse(root));
	}

	bool
	BlastPresetResource::load (const Json::Value & data) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		return this->setLoadSuccess(this->parse(data));
	}

	bool
	BlastPresetResource::parse (const Json::Value & data) noexcept
	{
		if ( !data.isObject() )
		{
			TraceError{ClassId} << "The blast preset '" << this->name() << "' is not an object !";

			return false;
		}

		BlastVolume::Preset preset;

		for ( const auto & key : data.getMemberNames() )
		{
			if ( const auto * const number = entryNamed(NumberKeys, key); number != nullptr )
			{
				const auto value = Base::FastJSON::getValue< float >(data, number->name);

				if ( !value.has_value() )
				{
					TraceError{ClassId} << "The key '" << key << "' of the blast preset '" << this->name() << "' needs a number !";

					return false;
				}

				number->value(preset).get() = *value;
			}
			else if ( const auto * const colour = entryNamed(ColorKeys, key); colour != nullptr )
			{
				/* NOTE: Read as a vector: a Color clamps, and a channel out of range is refused, never bent. */
				const auto value = Base::FastJSON::getValue< Base::Math::Vector< 3, float > >(data, colour->name);
				const auto isShare = [] (float channel) {
					return channel >= 0.0F && channel <= 1.0F;
				};

				if ( !value.has_value() || !isShare((*value)[Base::Math::X]) || !isShare((*value)[Base::Math::Y]) || !isShare((*value)[Base::Math::Z]) )
				{
					TraceError{ClassId} << "The key '" << key << "' of the blast preset '" << this->name() << "' needs three numbers from 0 to 1 !";

					return false;
				}

				colour->value(preset).get() = Color{(*value)[Base::Math::X], (*value)[Base::Math::Y], (*value)[Base::Math::Z], 1.0F};
			}
			else if ( key != JKRamp )
			{
				TraceError{ClassId} << "The key '" << key << "' of the blast preset '" << this->name() << "' is unknown !";

				return false;
			}
		}

		if ( !preset.isValid() )
		{
			TraceError{ClassId} << "The blast preset '" << this->name() << "' is refused: a value is out of its range (BlastVolume::Look, Emission), or the radius is not above 0 !";

			return false;
		}

		if ( data.isMember(JKRamp) )
		{
			const auto rampName = Base::FastJSON::getValue< std::string >(data, JKRamp);
			auto * const ramps = this->serviceProvider().container< Graphics::EmissionRampResource >();

			if ( !rampName.has_value() || ramps == nullptr || !ramps->isResourceExists(*rampName) )
			{
				TraceError{ClassId} << "The key '" << JKRamp << "' of the blast preset '" << this->name() << "' names no emission ramp of the store !";

				return false;
			}

			preset.ramp = ramps->getResource(*rampName);

			if ( preset.ramp == nullptr || !this->addDependency(preset.ramp) )
			{
				return false;
			}
		}

		m_preset = preset;

		return true;
	}

	bool
	BlastPresetResource::onDependenciesLoaded (const std::stop_token & stopToken) noexcept
	{
		if ( stopToken.stop_requested() )
		{
			return false;
		}

		m_preset.measureLight();

		return true;
	}

	Json::Value
	BlastPresetResource::toJson (const BlastVolume::Preset & preset) noexcept
	{
		/* The keys give a reference to what they hold: a copy is read through them. */
		auto copy = preset;
		Json::Value document{Json::objectValue};

		for ( const auto & key : NumberKeys )
		{
			document[key.name] = static_cast< double >(key.value(copy).get());
		}

		for ( const auto & key : ColorKeys )
		{
			const auto & colour = key.value(copy).get();

			Json::Value array{Json::arrayValue};
			array.append(static_cast< double >(colour.red()));
			array.append(static_cast< double >(colour.green()));
			array.append(static_cast< double >(colour.blue()));

			document[key.name] = array;
		}

		if ( preset.ramp != nullptr )
		{
			document[JKRamp] = preset.ramp->name();
		}

		return document;
	}
}
