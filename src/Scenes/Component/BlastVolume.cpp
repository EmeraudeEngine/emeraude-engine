/*
 * src/Scenes/Component/BlastVolume.cpp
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

#include "BlastVolume.hpp"

/* STL inclusions. */
#include <algorithm>
#include <chrono>
#include <cmath>
#include <compare>
#include <cstddef>
#include <iterator>
#include <memory>
#include <numbers>
#include <optional>
#include <ratio>
#include <string>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/BlastField.hpp"
#include "Graphics/Effects/Shared/SparkFieldGLSL.hpp"
#include "Graphics/Renderer.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Vector.hpp"
#include "PixelFactory/EmissionRamp.hpp"
#include "PointLight.hpp"
#include "Scenes/AbstractEntity.hpp"
#include "Scenes/AVConsole/Manager.hpp"
#include "Scenes/Component/AbstractCombustionVolume.hpp"
#include "Scenes/Scene.hpp"
#include "Tracer.hpp"

namespace EmEn::Scenes::Component
{
	using namespace Base;
	using namespace Base::Math;
	using Graphics::BlastField;
	using Base::PixelFactory::EmissionRamp;

	constexpr auto TracerTag{"BlastVolume"};

	namespace
	{
		/** @brief The seeds are folded on this period: the noise keeps its precision, and enough of them stay apart. */
		constexpr auto SeedPeriod{64.0F};

		/** @brief How wide and how high an explosion may reach, in radii: its render box. */
		constexpr auto RenderReach{4.0F};

		/** @brief Returns whether a value lies in a range; a NaN does not. */
		[[nodiscard]]
		bool
		isWithin (float value, float minimum, float maximum) noexcept
		{
			return value >= minimum && value <= maximum;
		}

		/** @brief Returns whether a look can be given to an explosion. */
		[[nodiscard]]
		bool
		isLookValid (const BlastVolume::Look & look) noexcept
		{
			return isWithin(look.violence, 0.05F, 8.0F) &&
				isWithin(look.jetCount, 0.1F, 4.0F) &&
				isWithin(look.jetLength, 0.0F, 3.0F) &&
				isWithin(look.fireDuration, 0.1F, 10.0F) &&
				isWithin(look.flash, 0.0F, 1000.0F) &&
				isWithin(look.smokeAmount, 0.0F, 64.0F) &&
				isWithin(look.smokeDuration, 0.1F, 10.0F) &&
				isWithin(look.mushroom, 0.0F, 3.0F) &&
				isWithin(look.dust, 0.0F, 4.0F) &&
				isWithin(look.groundContact, 0.0F, 1.0F) &&
				isWithin(look.sparks, 0.0F, 4.0F) &&
				isWithin(look.embers, 0.0F, 4.0F);
		}

		/** @brief How far behind a wall an explosion may show, in radii: what a wall which is not quite flat needs. */
		constexpr auto DepthInWall{0.02F};

		/** @brief How far from its foot a surface must still be there to count, in radii (Scene::surfaceNear()). */
		constexpr auto SurfaceWidth{0.5F};

		/**
		 * @brief Returns a contact that can be given to an explosion, nothing otherwise (traced).
		 * @param contact A reference to the contact.
		 * @param name A reference to the name of the explosion.
		 * @return std::optional< BlastVolume::Contact >
		 */
		[[nodiscard]]
		std::optional< BlastVolume::Contact >
		checkedContact (const std::optional< BlastVolume::Contact > & contact, const std::string & name) noexcept
		{
			if ( !contact.has_value() )
			{
				return std::nullopt;
			}

			/* A NaN is refused too. */
			if ( const auto length = contact->normal.length(); length > 0.5F && std::isfinite(length) )
			{
				return BlastVolume::Contact{.normal = contact->normal / length, .isWall = contact->isWall};
			}

			TraceError{TracerTag} << "The surface of the explosion '" << name << "' is refused: its normal is not a direction. It bursts in the air.";

			return std::nullopt;
		}

		/** @brief Returns a ground that can be given to an explosion, nothing otherwise (traced). */
		[[nodiscard]]
		std::optional< BlastVolume::Ground >
		checkedGround (const std::optional< BlastVolume::Ground > & ground, const std::string & name) noexcept
		{
			if ( !ground.has_value() )
			{
				return std::nullopt;
			}

			if ( const auto length = ground->normal.length(); length > 0.5F && std::isfinite(length) && std::isfinite(ground->point.length()) )
			{
				return BlastVolume::Ground{.point = ground->point, .normal = ground->normal / length};
			}

			TraceError{TracerTag} << "The ground of the explosion '" << name << "' is refused: it is not a plane. Its sparks bounce on the surface it bursts against alone.";

			return std::nullopt;
		}

		/** @brief Returns the shape of a look against a surface; without one, in the air. */
		[[nodiscard]]
		BlastField::Shape
		shapeOf (const BlastVolume::Look & look, const std::optional< BlastVolume::Contact > & contact, float seed) noexcept
		{
			const auto surface = contact.value_or(BlastVolume::Contact{});

			return {
				.violence = look.violence,
				.jetCount = look.jetCount,
				.jetLength = look.jetLength,
				.fireDuration = look.fireDuration,
				.flash = look.flash,
				.opticalThickness = look.smokeAmount,
				.smokeDuration = look.smokeDuration,
				.mushroom = look.mushroom,
				.dust = look.dust,
				.groundContact = contact.has_value() ? look.groundContact : 0.0F,
				.depth = surface.isWall ? DepthInWall : BlastField::Shape{}.depth,
				/* A whole ball has no side. */
				.normal = look.groundContact > 0.0F ? surface.normal : BlastField::Shape{}.normal,
				.seed = seed
			};
		}

		/** @brief Returns the part of its ramp the fire of a preset uses. */
		[[nodiscard]]
		BlastVolume::HeatRange
		heatOf (const BlastVolume::Preset & preset) noexcept
		{
			if ( preset.ramp != nullptr )
			{
				return {};
			}

			return {
				.coldest = EmissionRamp::heatFromTemperature(preset.emission.coldestTemperature),
				.hottest = EmissionRamp::heatFromTemperature(preset.emission.hottestTemperature)
			};
		}

		/** @brief Returns how long there is something to draw, in natural times: the last smoke, or the last ember. */
		[[nodiscard]]
		float
		naturalLifeOf (const BlastVolume::Look & look, const BlastField::Shape & shape) noexcept
		{
			const auto smoke = BlastField::duration(shape);
			const auto sparks = look.sparks > 0.0F ? Graphics::SparkField::WeldingEnd : 0.0F;
			const auto embers = look.embers > 0.0F ? Graphics::SparkField::EmberEnd : 0.0F;

			return std::max({smoke, sparks, embers});
		}

		/** @brief How upright a surface must be for the sparks to need no other ground: the cosine of its slope. */
		constexpr auto GroundSlope{0.5F};

		/** @brief How far under an explosion its ground is looked for, in radii: farther, its sparks are out before they reach it. */
		constexpr auto GroundReach{8.0F};

		/**
		 * @brief Finds the ground under an explosion: the first thing under it which does not move.
		 * @param entity A reference to the entity of the explosion.
		 * @param reach How far it is looked for, in metres.
		 * @return std::optional< BlastVolume::Ground >
		 */
		[[nodiscard]]
		std::optional< BlastVolume::Ground >
		groundUnder (const AbstractEntity & entity, float reach) noexcept
		{
			/* What moves is no ground: the ray goes on under it, a few times at most. */
			constexpr auto MostMovables{4};

			const Vector< 3, float > down{0.0F, -1.0F, 0.0F};
			auto origin = entity.getWorldCoordinates().position();
			auto left = reach;
			std::shared_ptr< AbstractEntity > passed;

			for ( auto attempt = 0; attempt < MostMovables && left > 0.0F; ++attempt )
			{
				const auto hit = entity.parentScene().castRay(origin, down, left, passed != nullptr ? passed.get() : &entity);

				if ( !hit.has_value() )
				{
					return std::nullopt;
				}

				if ( hit->entity == nullptr || !hit->entity->hasMovableAbility() )
				{
					return BlastVolume::Ground{.point = hit->point, .normal = hit->normal};
				}

				passed = hit->entity;
				origin = hit->point;
				left -= hit->distance;
			}

			return std::nullopt;
		}

		/** @brief Returns a natural age as a duration. */
		[[nodiscard]]
		std::chrono::nanoseconds
		toDuration (float naturalAge, float radius) noexcept
		{
			return std::chrono::duration_cast< std::chrono::nanoseconds >(std::chrono::duration< double >(static_cast< double >(naturalAge) * static_cast< double >(BlastField::naturalTime(radius))));
		}

		/** @brief Returns a radius that can be given to an explosion, the default one otherwise (traced). */
		[[nodiscard]]
		float
		checkedRadius (float radius, const std::string & name) noexcept
		{
			if ( std::isfinite(radius) && radius > 0.0F )
			{
				return radius;
			}

			TraceError{TracerTag} << "The radius of the explosion '" << name << "' is refused (" << radius << " m): it must be above 0. It takes " << BlastVolume::Preset{}.radius << " m.";

			return BlastVolume::Preset{}.radius;
		}

		/** @brief Returns the half extents of the render box of a radius. */
		[[nodiscard]]
		Vector< 3, float >
		renderBoxOf (float radius) noexcept
		{
			return {radius * RenderReach, radius * RenderReach, radius * RenderReach};
		}
	}

	bool
	BlastVolume::Preset::isValid () const noexcept
	{
		return std::isfinite(radius) && radius > 0.0F && isLookValid(look) && isEmissionValid(emission);
	}

	BlastVolume::Preset
	BlastVolume::Preset::resizedTo (float newRadius) const noexcept
	{
		auto resized = *this;
		resized.radius = newRadius;
		resized.emission.luminousPower *= (newRadius * newRadius) / (radius * radius);

		return resized;
	}

	void
	BlastVolume::Preset::measureLight () noexcept
	{
		lightCurve = lightCurveOf(*this, Contact{});
		airLightCurve = lightCurveOf(*this, std::nullopt);
	}

	std::shared_ptr< const BlastField::LightCurve >
	BlastVolume::lightCurveOf (const Preset & preset, const std::optional< Contact > & contact) noexcept
	{
		const auto heat = heatOf(preset);

		return std::make_shared< const BlastField::LightCurve >(
			shapeOf(preset.look, contact, 0.0F),
			BlastField::Glow{
				.contrast = preset.emission.contrast,
				.coldest = heat.coldest,
				.hottest = heat.hottest
			},
			rampOf(preset.ramp.get())
		);
	}

	BlastVolume::RenderState
	BlastVolume::previewOf (const Preset & preset) noexcept
	{
		return {
			.shape = shapeOf(preset.look, Contact{}, 0.0F),
			.smokeColor = preset.look.smokeColor,
			.dustColor = preset.look.dustColor,
			.ramp = preset.ramp,
			.lightCurve = nullptr,
			.heat = heatOf(preset),
			.luminousPower = preset.emission.luminousPower,
			.contrast = preset.emission.contrast,
			.light = nullptr,
			.sparks = preset.look.sparks,
			.embers = preset.look.embers,
			.ground = std::nullopt,
			.start = std::chrono::nanoseconds{0},
			.heldAge = std::nullopt
		};
	}

	BlastVolume::BlastVolume (const std::string & componentName, const AbstractEntity & parentEntity) noexcept
		: BlastVolume{componentName, parentEntity, Preset{}, Firing{}}
	{

	}

	BlastVolume::BlastVolume (const std::string & componentName, const AbstractEntity & parentEntity, const Preset & preset, const Firing & firing) noexcept
		: AbstractCombustionVolume{componentName, parentEntity, renderBoxOf(checkedRadius(preset.radius, componentName)), preset.emission},
		m_contact{checkedContact(firing.contact, componentName)},
		m_ground{checkedGround(firing.ground, componentName)},
		m_age{std::max(firing.age, std::chrono::milliseconds{0})},
		m_radius{checkedRadius(preset.radius, componentName)},
		m_seed{std::isfinite(firing.seed) ? std::fmod(firing.seed, SeedPeriod) : 0.0F}
	{
		this->applyPreset(preset);
	}

	BlastVolume::~BlastVolume () = default;

	std::shared_ptr< BlastVolume >
	BlastVolume::build (AbstractEntity & entity, const std::string & name, const Preset & preset, const Firing & firing) noexcept
	{
		auto placed = firing;

		if ( !placed.contact.has_value() && preset.look.groundContact > 0.0F && preset.radius > 0.0F )
		{
			if ( const auto surface = entity.parentScene().surfaceNear(entity.getWorldCoordinates().position(), preset.radius, preset.radius * SurfaceWidth); surface.has_value() )
			{
				placed.contact = Contact{.normal = surface->normal, .isWall = surface->entity != nullptr};

				entity.setPosition(surface->point + (surface->normal * (BlastField::CentreHeight * preset.radius)), TransformSpace::World);
			}
		}

		/* On the ground itself, the sparks have theirs. */
		if ( const auto isOnGround = placed.contact.has_value() && placed.contact->normal[Y] >= GroundSlope; !isOnGround && !placed.ground.has_value() && preset.radius > 0.0F && preset.look.sparks + preset.look.embers > 0.0F )
		{
			placed.ground = groundUnder(entity, preset.radius * GroundReach);
		}

		auto blast = entity.componentBuilder< BlastVolume >(name).build(preset, placed);

		if ( blast == nullptr )
		{
			return nullptr;
		}

		const auto light = entity.componentBuilder< PointLight >(name + "Light")
			.setup([&preset] (auto & pointLight) {
				pointLight.setRadius(preset.radius * LightReach);
				/* The first tick gives it its power. */
				pointLight.setLuminousPower(0.0F);
			}).build(0);

		blast->linkLight(light);

		return blast;
	}

	BlastVolume::Preset
	BlastVolume::currentPreset () const noexcept
	{
		Preset preset{.radius = m_radius, .look = m_look, .emission = this->emission(), .ramp = this->ramp(), .lightCurve = nullptr, .airLightCurve = nullptr};
		(m_contact.has_value() ? preset.lightCurve : preset.airLightCurve) = m_lightCurve;

		return preset;
	}

	std::chrono::milliseconds
	BlastVolume::durationOf (const Preset & preset) noexcept
	{
		return std::chrono::ceil< std::chrono::milliseconds >(toDuration(naturalLifeOf(preset.look, shapeOf(preset.look, std::nullopt, 0.0F)), preset.radius));
	}

	bool
	BlastVolume::setLook (const Look & look) noexcept
	{
		if ( !isLookValid(look) )
		{
			TraceError{TracerTag} << "The look of the explosion '" << this->name() << "' is refused: a value is not finite or out of its range (BlastVolume::Look).";

			return false;
		}

		m_look = look;
		m_isMeasured = false;

		return true;
	}

	bool
	BlastVolume::applyPreset (const Preset & preset) noexcept
	{
		const auto hasLook = this->setLook(preset.look);
		const auto hasEmission = this->setEmission(std::isfinite(preset.radius) && preset.radius > 0.0F ? preset.resizedTo(m_radius).emission : preset.emission);

		this->setRamp(preset.ramp);

		/* Measured ahead, for these very values. */
		if ( const auto & lightCurve = m_contact.has_value() ? preset.lightCurve : preset.airLightCurve; hasLook && hasEmission && lightCurve != nullptr )
		{
			m_lightCurve = lightCurve;
			m_measuredRamp = this->loadedRamp();
			m_measuredRevision = this->emissionRevision();
			m_isMeasured = m_measuredRamp == preset.ramp;
		}

		return hasLook && hasEmission;
	}

	bool
	BlastVolume::replay (std::optional< float > seed) noexcept
	{
		if ( seed.has_value() && !std::isfinite(*seed) )
		{
			TraceError{TracerTag} << "The explosion '" << this->name() << "' is not replayed: its seed is not finite.";

			return false;
		}

		m_seed = std::fmod(seed.value_or(m_seed + std::numbers::phi_v< float >), SeedPeriod);
		m_age = std::chrono::nanoseconds{0};
		m_hasStarted = false;
		m_isHeld = false;
		this->setOver(false);

		return true;
	}

	void
	BlastVolume::holdAt (std::optional< std::chrono::milliseconds > age) noexcept
	{
		m_isHeld = age.has_value();
		m_age = std::max(age.has_value() ? std::chrono::nanoseconds{*age} : m_age, std::chrono::nanoseconds{0});
		/* The next tick starts the clock at this age. */
		m_hasStarted = false;
		/* Its entity removes an explosion which is over at the tick after: held until then, it stays. */
		this->setOver(false);
	}

	void
	BlastVolume::setOver (bool isOver) noexcept
	{
		if ( m_isOver == isOver )
		{
			return;
		}

		m_isOver = isOver;

		/* The volume goes, its light stays with the entity: off, it costs nothing. */
		if ( const auto light = this->linkedLight(); light != nullptr )
		{
			light->enable(!isOver);
		}
	}

	BlastField::Shape
	BlastVolume::shape () const noexcept
	{
		return shapeOf(m_look, m_contact, m_seed);
	}

	void
	BlastVolume::refreshLightCurve () noexcept
	{
		const auto ramp = this->loadedRamp();

		if ( m_isMeasured && ramp == m_measuredRamp && m_measuredRevision == this->emissionRevision() )
		{
			return;
		}

		m_lightCurve = lightCurveOf({.radius = m_radius, .look = m_look, .emission = this->emission(), .ramp = ramp, .lightCurve = nullptr, .airLightCurve = nullptr}, m_contact);
		m_measuredRamp = ramp;
		m_measuredRevision = this->emissionRevision();
		m_isMeasured = true;

		if ( m_lightCurve->brightest() <= 0.0F )
		{
			TraceWarning{TracerTag} << "The explosion '" << this->name() << "' shows no fire with this look: its luminous power goes nowhere.";
		}
	}

	void
	BlastVolume::advance (std::chrono::nanoseconds time, float radius) noexcept
	{
		if ( !m_hasStarted )
		{
			m_start = time - m_age;
			m_hasStarted = true;
		}

		if ( m_isHeld )
		{
			return;
		}

		m_age = std::max(time - m_start, std::chrono::nanoseconds{0});

		const auto lifetime = toDuration(naturalLifeOf(m_look, this->shape()), radius);

		if ( m_age < lifetime )
		{
			return;
		}

		if ( m_repeatPeriod <= std::chrono::milliseconds{0} )
		{
			this->setOver(true);
		}
		else if ( m_age >= m_repeatPeriod )
		{
			this->replay();

			m_start = time;
			m_hasStarted = true;
		}
	}

	void
	BlastVolume::processLogics (const Scene & scene) noexcept
	{
		this->updateAnimations(scene.cycle());
		this->refreshLightCurve();

		const auto scale = this->parentEntity().getWorldCoordinates().scalingFactor();
		const auto radius = m_radius * (std::abs(scale[X]) + std::abs(scale[Y]) + std::abs(scale[Z])) / 3.0F;

		this->advance(scene.AVConsoleManager().graphicsRenderer().animationTime(), radius);

		if ( radius <= 0.0F )
		{
			this->driveLight(0.0F, {});

			return;
		}

		const auto naturalAge = std::chrono::duration< float >(m_age).count() / BlastField::naturalTime(radius);
		const auto light = m_lightCurve->at(naturalAge) * BlastField::momentAt(this->shape(), naturalAge).flash;

		this->driveLight((light[X] * 0.2126F) + (light[Y] * 0.7152F) + (light[Z] * 0.0722F), light);
	}

	void
	BlastVolume::publishStateForRendering (uint32_t writeStateIndex) noexcept
	{
		*std::next(m_renderStates.begin(), static_cast< std::ptrdiff_t >(writeStateIndex)) = RenderState{
			.shape = this->shape(),
			.smokeColor = m_look.smokeColor,
			.dustColor = m_look.dustColor,
			.ramp = m_measuredRamp,
			.lightCurve = m_hasStarted && m_isMeasured ? m_lightCurve : nullptr,
			.heat = this->heatRange(m_measuredRamp == nullptr),
			.luminousPower = this->emission().luminousPower,
			.contrast = this->emission().contrast,
			.light = this->linkedLight().get(),
			.sparks = m_look.sparks,
			.embers = m_look.embers,
			.ground = m_ground,
			.start = m_start,
			.heldAge = m_isHeld ? std::optional{m_age} : std::nullopt
		};
	}
}
