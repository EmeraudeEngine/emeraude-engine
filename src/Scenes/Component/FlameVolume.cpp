/*
 * src/Scenes/Component/FlameVolume.cpp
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

#include "FlameVolume.hpp"

/* STL inclusions. */
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <memory>
#include <numbers>
#include <ratio>
#include <string>
#include <utility>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/FlameField.hpp"
#include "Graphics/Renderer.hpp"
#include "Math/CartesianFrame.hpp"
#include "Scenes/AVConsole/Manager.hpp"
#include "Scenes/AbstractEntity.hpp"
#include "Scenes/Component/AbstractCombustionVolume.hpp"
#include "Scenes/Component/PointLight.hpp"
#include "Scenes/Scene.hpp"
#include "Tracer.hpp"
#include "Variant.hpp"

namespace EmEn::Scenes::Component
{
	using namespace Base;
	using namespace Base::Math;
	using Graphics::FlameField;

	constexpr auto TracerTag{"FlameVolume"};

	namespace
	{
		/** @brief The moments a flame is measured at: its power is a mean over time. */
		constexpr std::array< FlameField::Phases, 8 > MeasuredMoments{{
			{.rise = 0.0F, .folds = 0.0F},
			{.rise = 0.5F, .folds = 2.5F},
			{.rise = 1.0F, .folds = 1.0F},
			{.rise = 1.5F, .folds = 3.5F},
			{.rise = 2.0F, .folds = 0.5F},
			{.rise = 2.5F, .folds = 3.0F},
			{.rise = 3.0F, .folds = 1.5F},
			{.rise = 3.5F, .folds = 2.0F}
		}};

		/** @brief The time between two keys of the flicker. */
		constexpr std::chrono::nanoseconds FlickerPeriod{std::chrono::milliseconds{100}};

		/** @brief The change of the proportions the power is measured again for. */
		constexpr auto AspectTolerance{0.01F};

		/** @brief Returns whether a value lies in a range; a NaN does not. */
		[[nodiscard]]
		bool
		isWithin (float value, float minimum, float maximum) noexcept
		{
			return value >= minimum && value <= maximum;
		}

		/** @brief Returns whether a look can be given to a flame. */
		[[nodiscard]]
		bool
		isValid (const FlameVolume::Look & look) noexcept
		{
			constexpr auto Smallest{0.01F};

			return isWithin(look.turbulence, 0.0F, 2.0F) &&
				isWithin(look.tongues, Smallest, 16.0F) &&
				isWithin(look.folds, Smallest, 16.0F) &&
				isWithin(look.tearing, 0.0F, 4.0F) &&
				isWithin(look.hollowness, 0.0F, 1.0F) &&
				isWithin(look.riseSpeed, 0.0F, 16.0F) &&
				isWithin(look.opticalThickness, 0.0F, 64.0F) &&
				std::isfinite(look.seed);
		}

		/** @brief Returns the luminance of a light, in linear sRGB (Rec. 709). */
		[[nodiscard]]
		float
		luminanceOf (const Vector< 3, float > & light) noexcept
		{
			return (light[X] * 0.2126F) + (light[Y] * 0.7152F) + (light[Z] * 0.0722F);
		}
	}

	FlameVolume::FlameVolume (const std::string & componentName, const AbstractEntity & parentEntity, const Vector< 3, float > & halfExtents) noexcept
		: FlameVolume{componentName, parentEntity, halfExtents, Look{}, Emission{}}
	{

	}

	FlameVolume::FlameVolume (const std::string & componentName, const AbstractEntity & parentEntity, const Vector< 3, float > & halfExtents, const Look & look, const Emission & emission) noexcept
		: AbstractCombustionVolume{componentName, parentEntity, halfExtents, emission}
	{
		this->setLook(look);
	}

	FlameVolume::~FlameVolume () = default;

	Vector< 3, float >
	FlameVolume::boxOf (const Size & size, float turbulence) noexcept
	{
		const auto across = size.width * (0.5F + turbulence);

		return {across, size.height * 0.5F * FlameField::HeightMargin, across};
	}

	FlameField::Shape
	FlameVolume::shapeOf (const Look & look, const Vector< 3, float > & worldHalfExtents) noexcept
	{
		const auto width = worldHalfExtents[X] / (0.5F + look.turbulence);

		return {
			.aspect = 2.0F * worldHalfExtents[Y] / (FlameField::HeightMargin * width),
			.turbulence = look.turbulence,
			.tongues = look.tongues,
			.folds = look.folds,
			.tearing = look.tearing,
			.hollowness = look.hollowness
		};
	}

	FlameField::Phases
	FlameVolume::phasesAt (const Look & look, std::chrono::nanoseconds time) const noexcept
	{
		const auto & box = this->halfExtents();
		const auto width = box[X] / (0.5F + look.turbulence);
		const auto height = 2.0F * box[Y] / FlameField::HeightMargin;

		return FlameField::phasesAt(time, {.widthsPerSecond = width > 0.0F ? look.riseSpeed * FlameField::naturalSpeed(height) / width : 0.0F, .folds = look.folds, .seed = look.seed});
	}

	bool
	FlameVolume::setLook (const Look & look) noexcept
	{
		if ( !isValid(look) )
		{
			TraceError{TracerTag} << "The look of the flame '" << this->name() << "' is refused: a value is not finite or out of its range (FlameVolume::Look).";

			return false;
		}

		m_look = look;
		m_isMeasured = false;

		return true;
	}

	void
	FlameVolume::refreshMeanLight (const FlameField::Shape & shape) noexcept
	{
		auto ramp = this->loadedRamp();

		if ( m_isMeasured && ramp == m_measuredRamp && m_measuredRevision == this->emissionRevision() && std::abs(shape.aspect - m_measuredAspect) <= m_measuredAspect * AspectTolerance )
		{
			return;
		}

		m_measuredRamp = std::move(ramp);
		m_measuredAspect = shape.aspect;
		m_measuredRevision = this->emissionRevision();
		m_isMeasured = true;
		m_hasFlicker = false;

		Vector< 3, float > sum;

		for ( const auto & phases : MeasuredMoments )
		{
			sum += this->lightAt(shape, phases);
		}

		m_hue = sum;
		m_meanLight = luminanceOf(sum) / static_cast< float >(MeasuredMoments.size());

		if ( m_meanLight <= 0.0F )
		{
			TraceWarning{TracerTag} << "The flame '" << this->name() << "' shows nothing with this look: its luminous power goes nowhere.";
		}
	}

	Vector< 3, float >
	FlameVolume::lightAt (const FlameField::Shape & shape, const FlameField::Phases & phases) const noexcept
	{
		const auto heat = this->heatRange(m_measuredRamp == nullptr);

		return FlameField::meanLight(
			shape,
			phases,
			{.contrast = this->emission().contrast, .coldest = heat.coldest, .hottest = heat.hottest, .opticalThickness = m_look.opticalThickness},
			rampOf(m_measuredRamp.get())
		);
	}

	float
	FlameVolume::flicker (const FlameField::Shape & shape, std::chrono::nanoseconds time) noexcept
	{
		if ( m_meanLight <= 0.0F )
		{
			return 0.0F;
		}

		/* The keys of two fires do not fall on the same tick: the cost is spread. */
		const auto shift = std::chrono::nanoseconds{static_cast< std::chrono::nanoseconds::rep >(static_cast< double >(FlickerPeriod.count()) * std::abs(std::fmod(static_cast< double >(m_look.seed) * std::numbers::phi, 1.0)))};
		const auto shifted = time + shift;
		const auto key = shifted / FlickerPeriod;

		const auto shareAt = [&] (std::chrono::nanoseconds::rep index) {
			return luminanceOf(this->lightAt(shape, this->phasesAt(m_look, (FlickerPeriod * index) - shift))) / m_meanLight;
		};

		if ( !m_hasFlicker || key != m_flickerKey )
		{
			m_flickerStart = m_hasFlicker && key == m_flickerKey + 1 ? m_flickerEnd : shareAt(key);
			m_flickerEnd = shareAt(key + 1);
			m_flickerKey = key;
			m_hasFlicker = true;
		}

		const auto progress = static_cast< float >((shifted % FlickerPeriod).count()) / static_cast< float >(FlickerPeriod.count());

		return m_flickerStart + ((m_flickerEnd - m_flickerStart) * progress);
	}

	void
	FlameVolume::processLogics (const Scene & scene) noexcept
	{
		this->updateAnimations(scene.cycle());

		const auto frame = this->parentEntity().getWorldCoordinates();
		const auto & scale = frame.scalingFactor();
		const auto & halfExtents = this->halfExtents();
		const Vector< 3, float > worldHalfExtents{halfExtents[X] * std::abs(scale[X]), halfExtents[Y] * std::abs(scale[Y]), halfExtents[Z] * std::abs(scale[Z])};

		/* Scaled down to nothing: the march does not draw it, and it lights nothing. */
		if ( worldHalfExtents[X] <= 0.0F || worldHalfExtents[Y] <= 0.0F )
		{
			this->driveLight(0.0F, m_hue);

			return;
		}

		const auto shape = shapeOf(m_look, worldHalfExtents);

		this->refreshMeanLight(shape);

		if ( this->linkedLight() != nullptr )
		{
			/* At the time of the frames being drawn: the light flickers with the picture. */
			this->driveLight(this->flicker(shape, scene.AVConsoleManager().graphicsRenderer().animationTime()), m_hue);
		}
	}

	void
	FlameVolume::publishStateForRendering (uint32_t writeStateIndex) noexcept
	{
		*std::next(m_renderStates.begin(), static_cast< std::ptrdiff_t >(writeStateIndex)) = RenderState{
			.look = m_look,
			.ramp = m_measuredRamp,
			.heat = this->heatRange(m_measuredRamp == nullptr),
			.luminousPower = this->emission().luminousPower,
			.contrast = this->emission().contrast,
			.light = this->linkedLight().get(),
			.meanLight = m_isMeasured ? m_meanLight : 0.0F
		};
	}

	bool
	FlameVolume::playAnimation (uint8_t animationID, const Variant & value, size_t /*cycle*/) noexcept
	{
		if ( animationID == LuminousPower )
		{
			return this->setLuminousPower(value.asFloat());
		}

		return false;
	}
}
