/*
 * src/Scenes/Component/AbstractCombustionVolume.cpp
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

#include "AbstractCombustionVolume.hpp"

/* STL inclusions. */
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/EmissionRampResource.hpp"
#include "Graphics/Renderer.hpp"
#include "PixelFactory/Color.hpp"
#include "PixelFactory/EmissionRamp.hpp"
#include "PrimaryServices.hpp"
#include "Scenes/AVConsole/Manager.hpp"
#include "Scenes/Component/AbstractMediumVolume.hpp"
#include "Scenes/Component/PointLight.hpp"
#include "Scenes/Scene.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"
#include "Tracer.hpp"

namespace EmEn::Scenes::Component
{
	using namespace Base;
	using namespace Base::Math;
	using Base::PixelFactory::EmissionRamp;

	constexpr auto TracerTag{"CombustionVolume"};

	namespace
	{
		/** @brief The highest contrast: beyond it the luminance of the hottest soot leaves the range of a float. */
		constexpr auto MaximumContrast{4.0F};

		/** @brief Returns whether a luminous power can be given to a volume. */
		[[nodiscard]]
		bool
		isPower (float lumens) noexcept
		{
			return std::isfinite(lumens) && lumens >= 0.0F;
		}

		/** @brief Returns whether an emission can be given to a volume. */
		[[nodiscard]]
		bool
		isValid (const AbstractCombustionVolume::Emission & emission) noexcept
		{
			/* NOTE: A NaN fails every comparison: it is refused too. */
			return isPower(emission.luminousPower) &&
				emission.contrast >= 0.0F && emission.contrast <= MaximumContrast &&
				emission.coldestTemperature >= EmissionRamp::MinimumTemperature &&
				emission.hottestTemperature >= emission.coldestTemperature &&
				emission.hottestTemperature <= EmissionRamp::MaximumTemperature;
		}
	}

	AbstractCombustionVolume::AbstractCombustionVolume (const std::string & componentName, const AbstractEntity & parentEntity, const Vector< 3, float > & halfExtents, const Emission & emission) noexcept
		: AbstractMediumVolume{componentName, parentEntity, halfExtents}
	{
		this->setEmission(emission);
	}

	AbstractCombustionVolume::~AbstractCombustionVolume () = default;

	bool
	AbstractCombustionVolume::isDrawn (const Scene & scene) noexcept
	{
		return scene.AVConsoleManager().graphicsRenderer().primaryServices().settings().getOrSetDefault< bool >(GraphicsPPCombustionEnabledKey, DefaultGraphicsPPCombustionEnabled);
	}

	bool
	AbstractCombustionVolume::setEmission (const Emission & emission) noexcept
	{
		if ( !isValid(emission) )
		{
			TraceError{TracerTag} <<
				"The emission of '" << this->name() << "' is refused (power " << emission.luminousPower << " lm, contrast " << emission.contrast << ", " <<
				emission.coldestTemperature << " to " << emission.hottestTemperature << " K): the power must be 0 or more, the contrast within [0, " << MaximumContrast <<
				"], the temperatures within [" << EmissionRamp::MinimumTemperature << ", " << EmissionRamp::MaximumTemperature << "], the coldest first.";

			return false;
		}

		m_emission = emission;
		++m_emissionRevision;

		return true;
	}

	bool
	AbstractCombustionVolume::setLuminousPower (float lumens) noexcept
	{
		if ( !isPower(lumens) )
		{
			TraceError{TracerTag} << "The luminous power of '" << this->name() << "' is refused (" << lumens << " lm): it must be 0 or more.";

			return false;
		}

		/* NOTE: No new revision: what is derived from the emission does not depend on the power. */
		m_emission.luminousPower = lumens;

		return true;
	}

	void
	AbstractCombustionVolume::setRamp (const std::shared_ptr< Graphics::EmissionRampResource > & ramp) noexcept
	{
		m_ramp = ramp;
		++m_emissionRevision;
	}

	void
	AbstractCombustionVolume::linkLight (const std::shared_ptr< PointLight > & light) noexcept
	{
		m_light = light;
	}

	std::shared_ptr< Graphics::EmissionRampResource >
	AbstractCombustionVolume::loadedRamp () const noexcept
	{
		return m_ramp != nullptr && m_ramp->isLoaded() ? m_ramp : nullptr;
	}

	const EmissionRamp &
	AbstractCombustionVolume::rampOf (const Graphics::EmissionRampResource * resource) noexcept
	{
		static const EmissionRamp BlackBody;

		return resource != nullptr ? resource->ramp() : BlackBody;
	}

	AbstractCombustionVolume::HeatRange
	AbstractCombustionVolume::heatRange (bool isBlackBody) const noexcept
	{
		if ( !isBlackBody )
		{
			return {};
		}

		return {
			.coldest = EmissionRamp::heatFromTemperature(m_emission.coldestTemperature),
			.hottest = EmissionRamp::heatFromTemperature(m_emission.hottestTemperature)
		};
	}

	void
	AbstractCombustionVolume::driveLight (float share, const Vector< 3, float > & hue) const noexcept
	{
		const auto light = m_light.lock();

		if ( light == nullptr )
		{
			return;
		}

		/* A Color holds [0, 1]: only the proportions of the channels count (Color::unitLuminanceChromaticity()). */
		if ( const auto brightest = std::max({hue[X], hue[Y], hue[Z]}); brightest > 0.0F )
		{
			light->setColor(PixelFactory::Color< float >{std::max(hue[X], 0.0F) / brightest, std::max(hue[Y], 0.0F) / brightest, std::max(hue[Z], 0.0F) / brightest, 1.0F});
		}

		light->setLuminousPower(m_emission.luminousPower * share);
	}
}
