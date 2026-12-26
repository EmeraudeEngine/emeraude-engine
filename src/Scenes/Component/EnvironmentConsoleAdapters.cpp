/*
 * src/Scenes/Component/EnvironmentConsoleAdapters.cpp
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

#include "ConsoleAdapter.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <memory>
#include <numbers>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions. */
#include "BlastVolume.hpp"
#include "CelestialClock.hpp"
#include "CloudVolume.hpp"
#include "Console/ControllableTrait.hpp"
#include "Console/Parameter.hpp"
#include "Console/Types.hpp"
#include "DirectionalLight.hpp"
#include "FastJSON.hpp"
#include "FlameVolume.hpp"
#include "Graphics/EmissionRampResource.hpp"
#include "Math/Astronomy.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/SolarSystem.hpp"
#include "Math/Vector.hpp"
#include "PixelFactory/Color.hpp"
#include "PlatformSpecific/SystemLocation.hpp"
#include "PointLight.hpp"
#include "Resources/Manager.hpp" // IWYU pragma: keep (resourceNamed< resource_t >(): a template body needs the complete type)
#include "Scenes/AbstractEntity.hpp"
#include "Scenes/BlastPresetResource.hpp"
#include "Scenes/Manager.hpp"
#include "Scenes/Node.hpp"
#include "Scenes/Scene.hpp"
#include "Scenes/SkyState.hpp"
#include "SkyFollowsSun.hpp"

namespace EmEn::Scenes::Component
{
	using namespace Base;

	namespace
	{
		/** @brief The range of colour temperatures the engine converts (Graphics::Photometry, Kang et al. 2002). */
		constexpr auto MinimumTemperature{1667.0F};
		constexpr auto MaximumTemperature{25000.0F};

		/**
		 * @brief Returns whether an optional value is absent, or finite and inside a closed range.
		 * @param value The optional value.
		 * @param minimum The lowest accepted value.
		 * @param maximum The highest accepted value.
		 * @return bool
		 */
		[[nodiscard]]
		bool
		absentOrWithin (const std::optional< float > & value, float minimum, float maximum) noexcept
		{
			return !value.has_value() || ( std::isfinite(*value) && *value >= minimum && *value <= maximum );
		}

		/**
		 * @brief Returns a world vector as a JSON array.
		 * @param vector The vector.
		 * @return Json::Value
		 */
		[[nodiscard]]
		Json::Value
		toJson (const Base::Math::Vector< 3, float > & vector) noexcept
		{
			Json::Value array{Json::arrayValue};
			array.append(static_cast< double >(vector.x()));
			array.append(static_cast< double >(vector.y()));
			array.append(static_cast< double >(vector.z()));

			return array;
		}

		/**
		 * @brief Returns a Julian day (UT) as an ISO 8601 UTC text, e.g. "2026-10-26T22:00:00.000Z".
		 * @param julianDay The Julian day.
		 * @return std::string "invalid" outside the Gregorian range.
		 */
		[[nodiscard]]
		std::string
		utcText (double julianDay) noexcept
		{
			/* Rounded to the millisecond BEFORE the split: 18:59:59.9999 prints 19:00:00.000, never 18:59:60.000. */
			const auto date = Base::Math::SolarSystem::calendarDate(julianDay + (0.0005 / Base::Math::Astronomy::SecondsPerDay));

			if ( !date.has_value() )
			{
				return "invalid";
			}

			std::ostringstream text;
			text << std::setfill('0') << std::setw(4) << date->year << '-' << std::setw(2) << date->month << '-' << std::setw(2) << date->day
				<< 'T' << std::setw(2) << date->hour << ':' << std::setw(2) << date->minute << ':'
				<< std::fixed << std::setprecision(3) << std::setw(6) << (std::floor(date->second * 1000.0) / 1000.0) << 'Z';

			return text.str();
		}

		/**
		 * @brief Moves a clock to a real instant, switching it to the calendar when it is on the planet model.
		 * @param clock A reference to the clock.
		 * @param julianDayUT The instant, a Julian day in UT (validated by the caller).
		 * @return bool False when the clock cannot be on the calendar (its planet is not Earth).
		 */
		[[nodiscard]]
		bool
		moveToInstant (CelestialClock & clock, double julianDayUT) noexcept
		{
			if ( clock.isCalendar() )
			{
				return clock.setInstant(julianDayUT);
			}

			auto options = clock.options();
			options.timeModel = CelestialClock::TimeModel::Calendar;
			options.julianDay = julianDayUT;

			clock.configure(options);

			return clock.isCalendar();
		}

		/**
		 * @brief Returns the full state of a celestial clock as JSON.
		 * @param clock The celestial clock.
		 * @return std::string
		 */
		[[nodiscard]]
		std::string
		stateOf (const CelestialClock & clock) noexcept
		{
			namespace Sky = Base::Math::Astronomy;

			const auto & options = clock.options();

			Json::Value state{Json::objectValue};
			state["name"] = clock.name();
			state["entity"] = clock.parentEntity().name();
			state["type"] = CelestialClock::ClassId;
			state["running"] = clock.isRunning();
			state["day"] = static_cast< Json::Int64 >(clock.day());
			state["timeOfDay"] = clock.timeOfDay();
			state["timeScale"] = static_cast< double >(options.timeScale);
			state["solarDaySeconds"] = clock.solarDay();
			state["latitudeDegrees"] = static_cast< double >(options.latitude);
			state["longitudeDegrees"] = static_cast< double >(options.longitude);
			state["timeModel"] = clock.isCalendar() ? "Calendar" : "Planet";

			/* The real instant: the Julian day (UT) and its calendar date, ISO 8601. */
			if ( clock.isCalendar() )
			{
				/* A string: the JSON writer keeps ~5 significant digits, a Julian day needs 13. */
				std::ostringstream julian;
				julian << std::fixed << std::setprecision(6) << clock.julianDay();

				state["julianDayUT"] = julian.str();

				state["utc"] = utcText(clock.julianDay());
			}
			state["siderealAngleDegrees"] = Sky::degrees(static_cast< double >(clock.siderealAngle()));
			state["celestialPole"] = toJson(clock.celestialPole());

			/* The stars' frame: the world vectors of the equatorial axes (right ascension 0 and 90°, the pole). */
			Json::Value equatorialFrame{Json::arrayValue};

			for ( const auto & axis : clock.equatorialFrame() )
			{
				equatorialFrame.append(toJson(axis));
			}

			state["equatorialFrame"] = equatorialFrame;

			Json::Value sun{Json::objectValue};
			sun["elevationDegrees"] = static_cast< double >(clock.sunElevation());
			sun["daytime"] = clock.isDaytime();
			sun["direction"] = toJson(clock.sunDirection());
			sun["illuminanceLux"] = static_cast< double >(clock.illuminance());
			sun["temperatureKelvin"] = static_cast< double >(clock.temperature());
			sun["zenithIlluminanceLux"] = static_cast< double >(options.sun.zenithIlluminance);
			sun["extinction"] = static_cast< double >(options.sun.extinction);
			sun["zenithTemperatureKelvin"] = static_cast< double >(options.sun.zenithTemperature);
			sun["horizonTemperatureKelvin"] = static_cast< double >(options.sun.horizonTemperature);
			sun["model"] = clock.followsAtmosphere() ? "atmosphere" : "empirical";
			sun["topOfAtmosphereLux"] = static_cast< double >(clock.topOfAtmosphereIlluminance());
			sun["unitDistanceIlluminanceLux"] = static_cast< double >(options.sun.unitDistanceIlluminance);
			sun["starTemperatureKelvin"] = static_cast< double >(options.sun.starTemperature);

			if ( clock.followsAtmosphere() )
			{
				sun["transmittance"] = toJson(clock.sunTransmittance());
				sun["color"] = toJson(clock.sunColor());
			}

			if ( const auto light = clock.sunLight(); light != nullptr )
			{
				sun["light"] = light->name();
			}

			state["sun"] = std::move(sun);

			Json::Value planet{Json::objectValue};
			planet["siderealDaySeconds"] = options.planet.siderealDay;
			planet["orbitalPeriodSeconds"] = options.planet.orbitalPeriod;
			planet["axialTiltDegrees"] = Sky::degrees(options.planet.axialTilt);
			planet["eccentricity"] = options.planet.eccentricity;
			planet["name"] = options.planet.name;
			planet["semiMajorAxisAU"] = options.planet.semiMajorAxis;
			planet["starDistanceAU"] = clock.starDistance();
			state["planet"] = std::move(planet);

			Json::Value moons{Json::arrayValue};

			for ( size_t index = 0; index < clock.moonCount(); ++index )
			{
				Json::Value moon{Json::objectValue};
				moon["elevationDegrees"] = static_cast< double >(clock.moonElevation(index));
				moon["direction"] = toJson(clock.moonDirection(index));
				moon["illuminatedFraction"] = static_cast< double >(clock.moonIlluminatedFraction(index));
				moon["phaseAngleDegrees"] = static_cast< double >(clock.moonPhaseAngle(index)) * (180.0 / std::numbers::pi);
				moon["angularDiameterDegrees"] = static_cast< double >(clock.moonAngularDiameter(index));
				moon["surfaceBrightness"] = static_cast< double >(clock.moonSurfaceBrightness(index));
				moon["illuminanceLux"] = static_cast< double >(clock.moonIlluminance(index));

				if ( const auto light = clock.moonLight(index); light != nullptr )
				{
					moon["light"] = light->name();
				}

				moons.append(std::move(moon));
			}

			state["moons"] = std::move(moons);

			/* The planets (a calendar clock): where they stand, how bright, how large. */
			Json::Value planets{Json::arrayValue};

			for ( size_t index = 0; index < clock.planetCount(); ++index )
			{
				const auto & body = clock.planet(index);

				Json::Value entry{Json::objectValue};
				entry["name"] = CelestialClock::planetName(index);
				entry["direction"] = toJson(body.direction);
				entry["elevationDegrees"] = Sky::degrees(std::asin(std::clamp(static_cast< double >(body.direction.y()), -1.0, 1.0)));
				entry["magnitude"] = static_cast< double >(clock.planetMagnitude(index));
				entry["angularDiameterArcseconds"] = static_cast< double >(body.angularDiameter) * 3600.0;
				entry["illuminatedFraction"] = static_cast< double >(body.illuminatedFraction);
				entry["pole"] = toJson(body.pole);
				entry["primeMeridian"] = toJson(body.primeMeridian);

				planets.append(std::move(entry));
			}

			state["planets"] = std::move(planets);

			return FastJSON::stringify(state);
		}

		/**
		 * @brief Reconfigures a clock, keeping its current date and time of day.
		 * @param clock The celestial clock.
		 * @param options The new options (their date is replaced by the clock's current one).
		 */
		void
		reconfigureKeepingTheDate (CelestialClock & clock, CelestialClock::Options options) noexcept
		{
			/* The calendar keeps its instant; the planet model its day and time of day. */
			options.julianDay = clock.julianDay();
			options.dayOfYear = static_cast< double >(clock.day());
			options.timeOfDay = clock.timeOfDay();

			clock.configure(options);
		}

		/**
		 * @brief Returns the full state of a sky follower as JSON.
		 * @param follower The sky follower.
		 * @return std::string
		 */
		[[nodiscard]]
		std::string
		stateOf (const SkyFollowsSun & follower) noexcept
		{
			const auto & options = follower.options();

			Json::Value state{Json::objectValue};
			state["name"] = follower.name();
			state["entity"] = follower.parentEntity().name();
			state["type"] = SkyFollowsSun::ClassId;
			state["factor"] = static_cast< double >(follower.factor());
			state["dayLuminanceNits"] = static_cast< double >(follower.dayLuminance());
			state["duskElevationDegrees"] = static_cast< double >(options.duskElevation);
			state["dayElevationDegrees"] = static_cast< double >(options.dayElevation);
			state["nightFactor"] = static_cast< double >(options.nightFactor);

			return FastJSON::stringify(state);
		}

		/**
		 * @brief Returns the full state of a flame as JSON.
		 * @param flame The flame.
		 * @return std::string
		 */
		[[nodiscard]]
		std::string
		stateOf (const FlameVolume & flame) noexcept
		{
			const auto & look = flame.look();
			const auto & emission = flame.emission();

			Json::Value state{Json::objectValue};
			state["name"] = flame.name();
			state["entity"] = flame.parentEntity().name();
			state["type"] = FlameVolume::ClassId;
			state["halfExtents"] = toJson(flame.halfExtents());

			Json::Value lookState{Json::objectValue};
			lookState["turbulence"] = static_cast< double >(look.turbulence);
			lookState["tongues"] = static_cast< double >(look.tongues);
			lookState["folds"] = static_cast< double >(look.folds);
			lookState["tearing"] = static_cast< double >(look.tearing);
			lookState["hollowness"] = static_cast< double >(look.hollowness);
			lookState["riseSpeed"] = static_cast< double >(look.riseSpeed);
			lookState["opticalThickness"] = static_cast< double >(look.opticalThickness);
			lookState["seed"] = static_cast< double >(look.seed);
			state["look"] = std::move(lookState);

			Json::Value emissionState{Json::objectValue};
			emissionState["luminousPower"] = static_cast< double >(emission.luminousPower);
			emissionState["contrast"] = static_cast< double >(emission.contrast);
			emissionState["coldestTemperature"] = static_cast< double >(emission.coldestTemperature);
			emissionState["hottestTemperature"] = static_cast< double >(emission.hottestTemperature);
			emissionState["ramp"] = flame.ramp() != nullptr ? flame.ramp()->name() : "BlackBody";
			emissionState["rampLoaded"] = flame.ramp() == nullptr || flame.ramp()->isLoaded();
			state["emission"] = std::move(emissionState);

			/* What the companion light gives off at this moment: it flickers. */
			if ( const auto light = flame.linkedLight(); light != nullptr )
			{
				Json::Value lightState{Json::objectValue};
				lightState["name"] = light->name();
				lightState["intensityCandela"] = static_cast< double >(light->intensity());
				state["light"] = std::move(lightState);
			}

			return FastJSON::stringify(state);
		}

		/**
		 * @brief Returns the full state of an explosion as JSON.
		 * @param blast The explosion.
		 * @return std::string
		 */
		[[nodiscard]]
		std::string
		stateOf (const BlastVolume & blast) noexcept
		{
			const auto preset = blast.currentPreset();

			Json::Value state{Json::objectValue};
			state["name"] = blast.name();
			state["entity"] = blast.parentEntity().name();
			state["type"] = BlastVolume::ClassId;
			state["ageMS"] = static_cast< Json::Int64 >(blast.age().count());
			state["durationMS"] = static_cast< Json::Int64 >(BlastVolume::durationOf(preset).count());
			state["held"] = blast.isHeld();
			state["repeatMS"] = static_cast< Json::Int64 >(blast.repeatPeriod().count());
			state["seed"] = static_cast< double >(blast.seed());
			/* As a file of the BlastPresets store holds it. */
			state["preset"] = BlastPresetResource::toJson(preset);

			if ( const auto & contact = blast.contact(); contact.has_value() )
			{
				Json::Value surfaceState{Json::objectValue};
				surfaceState["normalX"] = static_cast< double >(contact->normal[Math::X]);
				surfaceState["normalY"] = static_cast< double >(contact->normal[Math::Y]);
				surfaceState["normalZ"] = static_cast< double >(contact->normal[Math::Z]);
				surfaceState["wall"] = contact->isWall;
				state["surface"] = std::move(surfaceState);
			}

			if ( const auto light = blast.linkedLight(); light != nullptr )
			{
				Json::Value lightState{Json::objectValue};
				lightState["name"] = light->name();
				lightState["intensityCandela"] = static_cast< double >(light->intensity());
				state["light"] = std::move(lightState);
			}

			return FastJSON::stringify(state);
		}

		/**
		 * @brief Returns the full state of a volumetric cloud as JSON.
		 * @param cloud The cloud.
		 * @return std::string
		 */
		[[nodiscard]]
		std::string
		stateOf (const CloudVolume & cloud) noexcept
		{
			const auto & look = cloud.look();
			const auto & halfExtents = cloud.halfExtents();

			Json::Value state{Json::objectValue};
			state["name"] = cloud.name();
			state["entity"] = cloud.parentEntity().name();
			state["type"] = CloudVolume::ClassId;

			Json::Value extents{Json::arrayValue};
			extents.append(static_cast< double >(halfExtents.x()));
			extents.append(static_cast< double >(halfExtents.y()));
			extents.append(static_cast< double >(halfExtents.z()));
			state["halfExtents"] = std::move(extents);

			Json::Value lookState{Json::objectValue};
			lookState["opticalThickness"] = static_cast< double >(look.opticalThickness);
			lookState["erosion"] = static_cast< double >(look.erosion);
			lookState["detailFrequency"] = static_cast< double >(look.detailFrequency);
			lookState["boilingSpeed"] = static_cast< double >(look.boilingSpeed);
			lookState["skyTint"] = static_cast< double >(look.skyTint);

			Json::Value albedo{Json::arrayValue};
			albedo.append(static_cast< double >(look.scatteringAlbedo.red()));
			albedo.append(static_cast< double >(look.scatteringAlbedo.green()));
			albedo.append(static_cast< double >(look.scatteringAlbedo.blue()));
			lookState["scatteringAlbedo"] = std::move(albedo);
			state["look"] = std::move(lookState);

			return FastJSON::stringify(state);
		}

		/**
		 * @brief The answer of a setter: the confirmation, then the component's NEW state as JSON.
		 * @tparam component_t The component type.
		 * @param component The component, after the change.
		 * @param message The confirmation.
		 * @return Console::CommandResult
		 */
		template< typename component_t >
		[[nodiscard]]
		Console::CommandResult
		changed (const component_t & component, std::string message) noexcept
		{
			return changedState(std::move(message), stateOf(component));
		}

		/**
		 * @brief Changes what a volume which burns emits; what is omitted is kept.
		 * @tparam volume_t The type of the volume.
		 * @param volume The volume.
		 * @param what What it is, for the answer.
		 * @param luminousPower The power, in lumens.
		 * @param contrast The contrast of the ramp.
		 * @param coldestTemperature The coldest temperature, in kelvins.
		 * @param hottestTemperature The hottest temperature, in kelvins.
		 * @return Console::CommandResult
		 */
		template< typename volume_t >
		[[nodiscard]]
		Console::CommandResult
		changeEmission (volume_t & volume, const std::string & what, std::optional< float > luminousPower, std::optional< float > contrast, std::optional< float > coldestTemperature, std::optional< float > hottestTemperature) noexcept
		{
			if ( !luminousPower && !contrast && !coldestTemperature && !hottestTemperature )
			{
				return Console::CommandResult::error("Give at least one parameter to change.");
			}

			auto emission = volume.emission();
			emission.luminousPower = luminousPower.value_or(emission.luminousPower);
			emission.contrast = contrast.value_or(emission.contrast);
			emission.coldestTemperature = coldestTemperature.value_or(emission.coldestTemperature);
			emission.hottestTemperature = hottestTemperature.value_or(emission.hottestTemperature);

			if ( !volume.setEmission(emission) )
			{
				return Console::CommandResult::error("Out of range: luminousPower 0 or more, contrast [0, 4], temperatures within [800, 6500] K, the coldest first.");
			}

			return changed(volume, what + " '" + volume.name() + "' emission changed.");
		}

		/** @brief A resource a command names, or why it is refused (empty when it is not). */
		template< typename resource_t >
		struct NamedResource
		{
			std::shared_ptr< resource_t > resource;
			std::string refusal;
		};

		/**
		 * @brief Returns a resource of a store by its name. A trust boundary: an unknown name is refused, never the default silently.
		 * @tparam resource_t The type of the resource.
		 * @param sceneManager A reference to the scene manager.
		 * @param name The name.
		 * @param what What it is, for the refusal.
		 * @return NamedResource< resource_t >
		 */
		template< typename resource_t >
		[[nodiscard]]
		NamedResource< resource_t >
		resourceNamed (const Manager & sceneManager, const std::string & name, const std::string & what) noexcept
		{
			auto * container = sceneManager.resourceManager().container< resource_t >();

			if ( container == nullptr || !container->isResourceExists(name) )
			{
				return {.resource = nullptr, .refusal = "No " + what + " named '" + name + "' in the store."};
			}

			auto resource = container->getResource(name);

			if ( resource == nullptr )
			{
				return {.resource = nullptr, .refusal = "The " + what + " '" + name + "' cannot be taken from the store."};
			}

			return {.resource = std::move(resource), .refusal = {}};
		}

		/**
		 * @brief Returns an emission ramp by its name; none, and no refusal, for 'BlackBody'.
		 * @param sceneManager A reference to the scene manager.
		 * @param name The name.
		 * @return NamedResource< Graphics::EmissionRampResource >
		 */
		[[nodiscard]]
		NamedResource< Graphics::EmissionRampResource >
		rampNamed (const Manager & sceneManager, const std::string & name) noexcept
		{
			if ( name == "BlackBody" )
			{
				return {};
			}

			return resourceNamed< Graphics::EmissionRampResource >(sceneManager, name, "emission ramp");
		}

		/** @brief `Core.SceneManagerService.CelestialClock.*`. */
		class CelestialClockConsoleAdapter final : public ConsoleAdapter< CelestialClock >
		{
			public:

				explicit
				CelestialClockConsoleAdapter (const Manager & sceneManager) noexcept
					: ConsoleAdapter{sceneManager}
				{

				}

			private:

				void
				onRegisterToConsole () noexcept override
				{
					const Console::Parameter entity{entityParameter("the celestial clock")};
					const Console::Parameter component{componentParameter(CelestialClock::ClassId)};

					this->bindCommand("getState", "Returns the state of a celestial clock as JSON: running, the date (day since the vernal equinox, time of day 0 midnight / 0.5 noon), the time scale, the latitude, the sun (elevation, direction, lux and kelvins written to its light, photometry; with a dynamic sky the model atmosphere, the disc's transmittance and the linear colour written), the planet (its name and its distance to the star in AU), every moon (elevation, direction, illuminated fraction, lux), the celestial pole and the sidereal angle.",
						{entity, component},
						[this] (const std::string & entityName, const std::string & componentName) {
							return this->act(entityName, componentName, [] (CelestialClock & clock) {
								return Console::CommandResult::json(stateOf(clock));
							});
						}, Console::CommandHint::ReadOnly);

					this->bindCommand("start", "Starts (or resumes) a celestial clock.",
						{entity, component},
						[this] (const std::string & entityName, const std::string & componentName) {
							return this->act(entityName, componentName, [] (CelestialClock & clock) {
								clock.start();

								return changed(clock, "Celestial clock '" + clock.name() + "' running.");
							});
						}, Console::CommandHint::Idempotent);

					this->bindCommand("stop", "Pauses a celestial clock: every body stays where it is, lit as it is — the way to freeze the light for an A/B measurement.",
						{entity, component},
						[this] (const std::string & entityName, const std::string & componentName) {
							return this->act(entityName, componentName, [] (CelestialClock & clock) {
								clock.stop();

								return changed(clock, "Celestial clock '" + clock.name() + "' paused.");
							});
						}, Console::CommandHint::Idempotent);

					this->bindCommand("setTimeOfDay", "Moves a celestial clock to a time of day, keeping the day, and applies it at once (running or not).",
						{
							entity,
							component,
							{"timeOfDay", "The time of day, 0 to 1: 0 midnight, 0.25 morning, 0.5 noon, 0.75 evening."}
						},
						[this] (const std::string & entityName, const std::string & componentName, float timeOfDay) {
							if ( !std::isfinite(timeOfDay) || timeOfDay < 0.0F || timeOfDay > 1.0F )
							{
								return Console::CommandResult::error("The time of day must lie between 0 and 1.");
							}

							return this->act(entityName, componentName, [timeOfDay] (CelestialClock & clock) {
								clock.setTimeOfDay(static_cast< double >(timeOfDay));

								return changed(clock, "Celestial clock '" + clock.name() + "' moved to time of day " + std::to_string(clock.timeOfDay()) + " (sun at " + std::to_string(clock.sunElevation()) + "°).");
							});
						}, Console::CommandHint::Idempotent);

					this->bindCommand("setDate", "Moves a celestial clock to a date and a time of day and applies it at once.",
						{
							entity,
							component,
							{"day", "Days since the vernal equinox (Earth: 93 ≈ the June solstice, 186 the September equinox, 276 the December solstice)."},
							{"timeOfDay", "The time of day, 0 to 1: 0 midnight, 0.5 noon."}
						},
						[this] (const std::string & entityName, const std::string & componentName, float day, float timeOfDay) {
							if ( !std::isfinite(day) || !std::isfinite(timeOfDay) || timeOfDay < 0.0F || timeOfDay > 1.0F )
							{
								return Console::CommandResult::error("The day must be finite and the time of day between 0 and 1.");
							}

							return this->act(entityName, componentName, [day, timeOfDay] (CelestialClock & clock) {
								/* A day since the equinox is the planet model's: a calendar clock goes back to it. */
								if ( clock.isCalendar() )
								{
									auto options = clock.options();
									options.timeModel = CelestialClock::TimeModel::Planet;
									options.dayOfYear = static_cast< double >(day);
									options.timeOfDay = static_cast< double >(timeOfDay);

									clock.configure(options);
								}
								else
								{
									clock.setDate(static_cast< double >(day), static_cast< double >(timeOfDay));
								}

								return changed(clock, "Celestial clock '" + clock.name() + "' moved to day " + std::to_string(clock.day()) + ", time of day " + std::to_string(clock.timeOfDay()) + " (sun at " + std::to_string(clock.sunElevation()) + "°).");
							});
						}, Console::CommandHint::Idempotent);

					this->bindCommand("setCalendarDate", "Moves a celestial clock to a real UTC instant — our sky then: the Sun, the Moon and the precessed stars from the ephemerides, at the clock's latitude and longitude. A planet-model clock switches to the calendar (Earth only); setDate goes back.",
						{
							entity,
							component,
							{"year", "The year, 1583 to 9999 (Gregorian)."},
							{"month", "The month, 1 to 12."},
							{"day", "The day of the month."},
							{"hour", "The hour, 0 to 23, UTC."},
							{"minute", "The minute, 0 to 59."},
							{"second", "The second, 0 to 60."}
						},
						[this] (const std::string & entityName, const std::string & componentName, int32_t year, int32_t month, int32_t day, int32_t hour, int32_t minute, float second) {
							const auto instant = Base::Math::SolarSystem::julianDay({.year = year, .month = month, .day = day, .hour = hour, .minute = minute, .second = static_cast< double >(second)});

							if ( !instant.has_value() )
							{
								return Console::CommandResult::error("Not a Gregorian UTC instant (1583 to 9999, a real day of the month, 0-23 h, 0-59 min, 0-60 s).");
							}

							return this->act(entityName, componentName, [julianDayUT = instant.value()] (CelestialClock & clock) {
								if ( !moveToInstant(clock, julianDayUT) )
								{
									return Console::CommandResult::error("Celestial clock '" + clock.name() + "' cannot be on the calendar: its planet is '" + clock.options().planet.name + "', the calendar is Earth's.");
								}

								return changed(clock, "Celestial clock '" + clock.name() + "' at " + utcText(clock.julianDay()) + " (sun at " + std::to_string(clock.sunElevation()) + "°).");
							});
						}, Console::CommandHint::Idempotent);

					this->bindCommand("setNow", "Moves a celestial clock to the system's current UTC time (switching it to the calendar, Earth only): the real sky of this instant at the clock's place.",
						{
							entity,
							component
						},
						[this] (const std::string & entityName, const std::string & componentName) {
							const auto unixSeconds = std::chrono::duration< double >(std::chrono::system_clock::now().time_since_epoch()).count();

							return this->act(entityName, componentName, [julianDayUT = Base::Math::SolarSystem::julianDayFromUnixTime(unixSeconds)] (CelestialClock & clock) {
								if ( !moveToInstant(clock, julianDayUT) )
								{
									return Console::CommandResult::error("Celestial clock '" + clock.name() + "' cannot be on the calendar: its planet is '" + clock.options().planet.name + "', the calendar is Earth's.");
								}

								return changed(clock, "Celestial clock '" + clock.name() + "' at " + utcText(clock.julianDay()) + " (sun at " + std::to_string(clock.sunElevation()) + "°).");
							});
						});

					this->bindCommand("useSystemLocation", "Places the observer of a celestial clock at the machine's approximate place — its time zone's city — else at the engine's birthplace (Liège), keeping the instant.",
						{
							entity,
							component
						},
						[this] (const std::string & entityName, const std::string & componentName) {
							const auto place = CelestialClock::observerPlace();

							return this->act(entityName, componentName, [place] (CelestialClock & clock) {
								auto options = clock.options();
								options.latitude = static_cast< float >(place.latitude);
								options.longitude = static_cast< float >(place.longitude);

								reconfigureKeepingTheDate(clock, options);

								return changed(clock, "Celestial clock '" + clock.name() + "' observed from " + std::to_string(place.latitude) + "°, " + std::to_string(place.longitude) + "° (" + place.source + "; sun at " + std::to_string(clock.sunElevation()) + "°).");
							});
						}, Console::CommandHint::Idempotent);

					this->bindCommand("findObservations,findObservationWindows", "Searches when a planet can be seen from a calendar clock's place, from its current instant: the sun 12° below the horizon or more, the planet 10° above it or more. JSON, the best windows first (the largest disc, then the highest), each with its UTC start, end and best instant, its elevation, diameter and magnitude then.",
						{
							entity,
							component,
							{"planet", "Mercury, Venus, Mars, Jupiter, Saturn, Uranus, Neptune or Pluto."},
							{"days", "How many days to search, 1 to 400."}
						},
						[this] (const std::string & entityName, const std::string & componentName, const std::string & planetName, float days) {
							const auto index = CelestialClock::planetIndex(planetName);

							if ( !index.has_value() || !std::isfinite(days) || days < 1.0F || days > static_cast< float >(CelestialClock::MaxObservationSearchDays) )
							{
								return Console::CommandResult::error("A planet name (Mercury … Pluto) and 1 to 400 days.");
							}

							return this->act(entityName, componentName, [index, days] (CelestialClock & clock) {
								if ( !clock.isCalendar() )
								{
									return Console::CommandResult::error("Celestial clock '" + clock.name() + "' is not on the calendar (setCalendarDate or setNow first).");
								}

								auto windows = clock.findObservationWindows(index.value(), clock.julianDay(), static_cast< double >(days));

								std::ranges::sort(windows, [] (const auto & lhs, const auto & rhs) {
									return lhs.angularDiameter != rhs.angularDiameter ? lhs.angularDiameter > rhs.angularDiameter : lhs.bestElevation > rhs.bestElevation;
								});

								Json::Value result{Json::arrayValue};

								for ( const auto & window : windows )
								{
									Json::Value entry{Json::objectValue};
									entry["start"] = utcText(window.start);
									entry["end"] = utcText(window.end);
									entry["best"] = utcText(window.best);
									entry["bestElevationDegrees"] = static_cast< double >(window.bestElevation);
									entry["angularDiameterArcseconds"] = static_cast< double >(window.angularDiameter);
									entry["magnitude"] = static_cast< double >(window.magnitude);

									result.append(std::move(entry));
								}

								return Console::CommandResult::json(FastJSON::stringify(result));
							});
						}, Console::CommandHint::ReadOnly);

					this->bindCommand("setLongitude", "Moves the observer of a celestial clock to a longitude, keeping the instant (the calendar's local sidereal time; the planet model ignores it).",
						{
							entity,
							component,
							{"longitude", "The longitude, in degrees, EAST positive, −180 to 180 (Liège: 5.568)."}
						},
						[this] (const std::string & entityName, const std::string & componentName, float longitude) {
							if ( !std::isfinite(longitude) || longitude < -180.0F || longitude > 180.0F )
							{
								return Console::CommandResult::error("The longitude must lie between −180 and 180 degrees.");
							}

							return this->act(entityName, componentName, [longitude] (CelestialClock & clock) {
								auto options = clock.options();
								options.longitude = longitude;

								reconfigureKeepingTheDate(clock, options);

								return changed(clock, "Celestial clock '" + clock.name() + "' observed from " + std::to_string(longitude) + "° of longitude (sun at " + std::to_string(clock.sunElevation()) + "°).");
							});
						}, Console::CommandHint::Idempotent);

					this->bindCommand("setTimeScale", "Changes how many simulated seconds pass per real second, from now on (1 = real time, 720 = a day in two minutes, 0 freezes the sky, negative runs it backwards).",
						{
							entity,
							component,
							{"timeScale", "Simulated seconds per real second, negative to run backwards."}
						},
						[this] (const std::string & entityName, const std::string & componentName, float timeScale) {
							if ( !std::isfinite(timeScale) )
							{
								return Console::CommandResult::error("The time scale must be a finite number.");
							}

							return this->act(entityName, componentName, [timeScale] (CelestialClock & clock) {
								clock.setTimeScale(timeScale);

								return changed(clock, "Celestial clock '" + clock.name() + "' at " + std::to_string(timeScale) + "× real time.");
							});
						}, Console::CommandHint::Idempotent);

					this->bindCommand("setLatitude", "Moves the observer of a celestial clock to a latitude, keeping the date.",
						{
							entity,
							component,
							{"latitude", "The latitude, in degrees, −90 (south pole) to 90 (north pole)."}
						},
						[this] (const std::string & entityName, const std::string & componentName, float latitude) {
							if ( !std::isfinite(latitude) || latitude < -90.0F || latitude > 90.0F )
							{
								return Console::CommandResult::error("The latitude must lie between −90 and 90 degrees.");
							}

							return this->act(entityName, componentName, [latitude] (CelestialClock & clock) {
								auto options = clock.options();
								options.latitude = latitude;

								reconfigureKeepingTheDate(clock, options);

								return changed(clock, "Celestial clock '" + clock.name() + "' observed from " + std::to_string(latitude) + "° of latitude (sun at " + std::to_string(clock.sunElevation()) + "°).");
							});
						}, Console::CommandHint::Idempotent);

					this->bindCommand("setSunPhotometry", "Changes the sun's photometry of a celestial clock; an omitted value is kept, and so is the date.",
						{
							entity,
							component,
							{"zenithIlluminance", "Direct normal illuminance with the sun at the zenith, in lux, 0 or more (100 000 = a clear sky)."},
							{"extinction", "Broadband optical depth of the atmosphere at air mass 1, 0 or more (0.22 = clear, 0.5 = hazy)."},
							{"zenithTemperature", "Colour temperature of the high sun, in kelvins, 1667 to 25000 (default 5800)."},
							{"horizonTemperature", "Colour temperature of the sun on the horizon, in kelvins, 1667 to 25000 (default 2000)."}
						},
						[this] (const std::string & entityName, const std::string & componentName, std::optional< float > zenithIlluminance, std::optional< float > extinction, std::optional< float > zenithTemperature, std::optional< float > horizonTemperature) {
							if ( !zenithIlluminance && !extinction && !zenithTemperature && !horizonTemperature )
							{
								return Console::CommandResult::error("Give at least one value to change.");
							}

							if ( !absentOrWithin(zenithIlluminance, 0.0F, std::numeric_limits< float >::max()) || !absentOrWithin(extinction, 0.0F, std::numeric_limits< float >::max()) )
							{
								return Console::CommandResult::error("The zenith illuminance and the extinction must be finite numbers, 0 or more.");
							}

							if ( !absentOrWithin(zenithTemperature, MinimumTemperature, MaximumTemperature) || !absentOrWithin(horizonTemperature, MinimumTemperature, MaximumTemperature) )
							{
								return Console::CommandResult::error("The colour temperatures must lie between 1667 K and 25000 K (the range the engine converts).");
							}

							return this->act(entityName, componentName, [&] (CelestialClock & clock) {
								auto options = clock.options();
								options.sun.zenithIlluminance = zenithIlluminance.value_or(options.sun.zenithIlluminance);
								options.sun.extinction = extinction.value_or(options.sun.extinction);
								options.sun.zenithTemperature = zenithTemperature.value_or(options.sun.zenithTemperature);
								options.sun.horizonTemperature = horizonTemperature.value_or(options.sun.horizonTemperature);

								reconfigureKeepingTheDate(clock, options);

								return changed(clock, "Celestial clock '" + clock.name() + "' sun photometry changed.");
							});
						}, Console::CommandHint::Idempotent);
				}
		};

		/** @brief `Core.SceneManagerService.SkyFollowsSun.*` (read-only: the twilight curve is authored with the scene). */
		class SkyFollowsSunConsoleAdapter final : public ConsoleAdapter< SkyFollowsSun >
		{
			public:

				explicit
				SkyFollowsSunConsoleAdapter (const Manager & sceneManager) noexcept
					: ConsoleAdapter{sceneManager}
				{

				}

			private:

				void
				onRegisterToConsole () noexcept override
				{
					this->bindCommand("getState", "Returns the state of a sky follower as JSON: the factor last written to the sky background (0 night to 1 day), the day luminance of that background (nits), and its twilight curve (sun elevations in degrees, night factor).",
						{entityParameter("the sky follower"), componentParameter(SkyFollowsSun::ClassId)},
						[this] (const std::string & entityName, const std::string & componentName) {
							return this->act(entityName, componentName, [] (SkyFollowsSun & follower) {
								return Console::CommandResult::json(stateOf(follower));
							});
						}, Console::CommandHint::ReadOnly);
				}
		};

		/** @brief `Core.SceneManagerService.CloudVolume.*`. */
		class CloudVolumeConsoleAdapter final : public ConsoleAdapter< CloudVolume >
		{
			public:

				explicit
				CloudVolumeConsoleAdapter (const Manager & sceneManager) noexcept
					: ConsoleAdapter{sceneManager}
				{

				}

			private:

				void
				onRegisterToConsole () noexcept override
				{
					const Console::Parameter entity{entityParameter("the cloud")};
					const Console::Parameter component{componentParameter(CloudVolume::ClassId)};

					this->bindCommand("getState", "Returns the state of a volumetric cloud as JSON: its box half extents (metres) and its look (optical thickness, erosion, detail frequency, boiling speed, sky tint, scattering albedo).",
						{entity, component},
						[this] (const std::string & entityName, const std::string & componentName) {
							return this->act(entityName, componentName, [] (CloudVolume & cloud) {
								return Console::CommandResult::json(stateOf(cloud));
							});
						}, Console::CommandHint::ReadOnly);

					this->bindCommand("setLook", "Changes the look of a volumetric cloud; an omitted parameter is kept. The scattering albedo is given as its three components together.",
						{
							entity,
							component,
							{"opticalThickness", "Vertical optical depth across the cloud's height at full density, 0 or more (~10 is a thin cumulus, default 30)."},
							{"erosion", "How deeply the detail noise erodes the shell, 0 to 1 (default 0.55)."},
							{"detailFrequency", "Detail noise cells across the cloud's width, more than 0 (default 4)."},
							{"boilingSpeed", "Drift of the detail noise, in cells per second, 0 or more (default 0.04)."},
							{"skyTint", "How much the cloud takes the hue of the sky's irradiance, 0 (physical, white) to 1 (default 0)."},
							{"albedoRed", "Red single-scattering albedo, 0 to 1 (water droplets: 1)."},
							{"albedoGreen", "Green single-scattering albedo, 0 to 1."},
							{"albedoBlue", "Blue single-scattering albedo, 0 to 1."}
						},
						[this] (const std::string & entityName, const std::string & componentName, std::optional< float > opticalThickness, std::optional< float > erosion, std::optional< float > detailFrequency, std::optional< float > boilingSpeed, std::optional< float > skyTint, std::optional< float > albedoRed, std::optional< float > albedoGreen, std::optional< float > albedoBlue) {
							const auto albedoCount = static_cast< int >(albedoRed.has_value()) + static_cast< int >(albedoGreen.has_value()) + static_cast< int >(albedoBlue.has_value());

							if ( !opticalThickness && !erosion && !detailFrequency && !boilingSpeed && !skyTint && albedoCount == 0 )
							{
								return Console::CommandResult::error("Give at least one parameter to change.");
							}

							if ( albedoCount != 0 && albedoCount != 3 )
							{
								return Console::CommandResult::error("The scattering albedo is a colour: give albedoRed, albedoGreen and albedoBlue together.");
							}

							constexpr auto Unbounded = std::numeric_limits< float >::max();

							if ( !absentOrWithin(opticalThickness, 0.0F, Unbounded) || !absentOrWithin(erosion, 0.0F, 1.0F) || !absentOrWithin(boilingSpeed, 0.0F, Unbounded) || !absentOrWithin(skyTint, 0.0F, 1.0F) )
							{
								return Console::CommandResult::error("Out of range: opticalThickness and boilingSpeed must be 0 or more, erosion and skyTint within [0, 1].");
							}

							if ( detailFrequency.has_value() && ( !std::isfinite(*detailFrequency) || *detailFrequency <= 0.0F ) )
							{
								return Console::CommandResult::error("The detail frequency must be a finite number, more than 0.");
							}

							if ( !absentOrWithin(albedoRed, 0.0F, 1.0F) || !absentOrWithin(albedoGreen, 0.0F, 1.0F) || !absentOrWithin(albedoBlue, 0.0F, 1.0F) )
							{
								return Console::CommandResult::error("Each scattering albedo component must lie within [0, 1].");
							}

							return this->act(entityName, componentName, [&] (CloudVolume & cloud) {
								auto look = cloud.look();
								look.opticalThickness = opticalThickness.value_or(look.opticalThickness);
								look.erosion = erosion.value_or(look.erosion);
								look.detailFrequency = detailFrequency.value_or(look.detailFrequency);
								look.boilingSpeed = boilingSpeed.value_or(look.boilingSpeed);
								look.skyTint = skyTint.value_or(look.skyTint);

								if ( albedoCount == 3 )
								{
									look.scatteringAlbedo = PixelFactory::Color< float >{*albedoRed, *albedoGreen, *albedoBlue};
								}

								cloud.setLook(look);

								return changed(cloud, "Cloud '" + cloud.name() + "' look changed.");
							});
						}, Console::CommandHint::Idempotent);
				}
		};

		/** @brief `Core.SceneManagerService.FlameVolume.*`. */
		class FlameVolumeConsoleAdapter final : public ConsoleAdapter< FlameVolume >
		{
			public:

				explicit
				FlameVolumeConsoleAdapter (const Manager & sceneManager) noexcept
					: ConsoleAdapter{sceneManager}
				{

				}

			private:

				void
				onRegisterToConsole () noexcept override
				{
					const Console::Parameter entity{entityParameter("the flame")};
					const Console::Parameter component{componentParameter(FlameVolume::ClassId)};

					this->bindCommand("getState", "Returns the state of a volumetric flame as JSON: its box half extents (metres), its look, what it emits (lumens, contrast, temperatures, ramp) and the current intensity of its companion light.",
						{entity, component},
						[this] (const std::string & entityName, const std::string & componentName) {
							return this->act(entityName, componentName, [] (FlameVolume & flame) {
								return Console::CommandResult::json(stateOf(flame));
							});
						}, Console::CommandHint::ReadOnly);

					this->bindCommand("setLook", "Changes the look of a volumetric flame; an omitted parameter is kept.",
						{
							entity,
							component,
							{"turbulence", "How far the curls carry the tip, in widths of the flame, 0 to 2 (default 0.3). The box is fixed: more sway makes a narrower flame."},
							{"tongues", "How many tongues cross the width, 0.01 to 16 (default 2.3)."},
							{"folds", "How many folds cross the width, 0.01 to 16 (default 2.6)."},
							{"tearing", "How deep the folds tear the flame, 0 to 4 (default 1.15)."},
							{"hollowness", "How empty the middle is, 0 to 1 (default 0.8)."},
							{"riseSpeed", "Speed over the one its size gives it, 0 to 16 (default 1)."},
							{"opticalThickness", "Optical depth of one width of soot, 0 to 64 (default 4.4): how much the flame hides what is behind it."},
							{"seed", "What tells two fires of the same look apart."}
						},
						[this] (const std::string & entityName, const std::string & componentName, std::optional< float > turbulence, std::optional< float > tongues, std::optional< float > folds, std::optional< float > tearing, std::optional< float > hollowness, std::optional< float > riseSpeed, std::optional< float > opticalThickness, std::optional< float > seed) {
							if ( !turbulence && !tongues && !folds && !tearing && !hollowness && !riseSpeed && !opticalThickness && !seed )
							{
								return Console::CommandResult::error("Give at least one parameter to change.");
							}

							return this->act(entityName, componentName, [&] (FlameVolume & flame) {
								auto look = flame.look();
								look.turbulence = turbulence.value_or(look.turbulence);
								look.tongues = tongues.value_or(look.tongues);
								look.folds = folds.value_or(look.folds);
								look.tearing = tearing.value_or(look.tearing);
								look.hollowness = hollowness.value_or(look.hollowness);
								look.riseSpeed = riseSpeed.value_or(look.riseSpeed);
								look.opticalThickness = opticalThickness.value_or(look.opticalThickness);
								look.seed = seed.value_or(look.seed);

								if ( !flame.setLook(look) )
								{
									return Console::CommandResult::error("Out of range: turbulence [0, 2], tongues and folds [0.01, 16], tearing [0, 4], hollowness [0, 1], riseSpeed [0, 16], opticalThickness [0, 64], seed finite.");
								}

								return changed(flame, "Flame '" + flame.name() + "' look changed.");
							});
						}, Console::CommandHint::Idempotent);

					this->bindCommand("setEmission", "Changes what a volumetric flame emits; an omitted parameter is kept. Its companion light follows.",
						{
							entity,
							component,
							{"luminousPower", "Mean luminous power, in lumens, 0 or more (a candle 12, a hearth 3000)."},
							{"contrast", "Contrast of the ramp, 0 to 4: 1 is the real black body, below 1 brings its dark and its bright closer."},
							{"coldestTemperature", "Temperature of the coldest glowing soot, in kelvins, 800 to 6500. Black body only."},
							{"hottestTemperature", "Temperature of the hottest soot, in kelvins, 800 to 6500, not below the coldest. Black body only."}
						},
						[this] (const std::string & entityName, const std::string & componentName, std::optional< float > luminousPower, std::optional< float > contrast, std::optional< float > coldestTemperature, std::optional< float > hottestTemperature) {
							return this->act(entityName, componentName, [&] (FlameVolume & flame) {
								return changeEmission(flame, "Flame", luminousPower, contrast, coldestTemperature, hottestTemperature);
							});
						}, Console::CommandHint::Idempotent);

					this->bindCommand("setRamp", "Gives a volumetric flame an artist's emission ramp from the EmissionRamps store, or the black body back.",
						{
							entity,
							component,
							{"rampName", "The name of the ramp in the store, or 'BlackBody'."}
						},
						[this] (const std::string & entityName, const std::string & componentName, const std::string & rampName) {
							const auto named = rampNamed(this->sceneManager(), rampName);

							if ( !named.refusal.empty() )
							{
								return Console::CommandResult::error(named.refusal);
							}

							return this->act(entityName, componentName, [&named, &rampName] (FlameVolume & flame) {
								flame.setRamp(named.resource);

								return changed(flame, "Flame '" + flame.name() + "' burns with the ramp '" + rampName + "'.");
							});
						}, Console::CommandHint::Idempotent);
				}
		};

		/** @brief `Core.SceneManagerService.BlastVolume.*`. */
		class BlastVolumeConsoleAdapter final : public ConsoleAdapter< BlastVolume >
		{
			public:

				explicit
				BlastVolumeConsoleAdapter (const Manager & sceneManager) noexcept
					: ConsoleAdapter{sceneManager}
				{

				}

			private:

				/**
				 * @brief Returns a loaded preset of the store.
				 * @param name The name of the preset.
				 * @return NamedResource< BlastPresetResource >
				 */
				[[nodiscard]]
				NamedResource< BlastPresetResource >
				presetNamed (const std::string & name) const noexcept
				{
					auto named = resourceNamed< BlastPresetResource >(this->sceneManager(), name, "blast preset");

					if ( named.refusal.empty() && !named.resource->isLoaded() )
					{
						return {.resource = nullptr, .refusal = "The blast preset '" + name + "' is loading, or failed to: try again, or read the log."};
					}

					return named;
				}

				/** @brief What bursts, or why nothing does. */
				struct PresetToBurst
				{
					BlastVolume::Preset preset;
					std::string refusal;
				};

				/**
				 * @brief Returns the explosion to burst.
				 * @param presetName A reference to the name of a preset of the store; the default petrol barrel when absent.
				 * @param radius The radius of its ball, in metres; the preset's own when absent.
				 * @return PresetToBurst
				 */
				[[nodiscard]]
				PresetToBurst
				presetToBurst (const std::optional< std::string > & presetName, std::optional< float > radius) const noexcept
				{
					PresetToBurst burst;

					if ( presetName.has_value() )
					{
						const auto named = this->presetNamed(*presetName);

						if ( !named.refusal.empty() )
						{
							burst.refusal = named.refusal;

							return burst;
						}

						burst.preset = named.resource->preset();
					}

					if ( !radius.has_value() )
					{
						return burst;
					}

					if ( !std::isfinite(*radius) || *radius <= 0.0F )
					{
						burst.refusal = "The radius must be above 0.";

						return burst;
					}

					burst.preset = burst.preset.resizedTo(*radius);

					return burst;
				}

				/**
				 * @brief Changes one of the colours of an explosion.
				 * @param entityName A reference to the name of the entity.
				 * @param componentName A reference to the name of the component.
				 * @param color Which colour of the look.
				 * @param channels A reference to the share of the light it sends back, per channel.
				 * @return Console::CommandResult
				 */
				[[nodiscard]]
				Console::CommandResult
				changeColor (const std::string & entityName, const std::string & componentName, PixelFactory::Color< float > BlastVolume::Look::* color, const Math::Vector< 3, float > & channels) const noexcept
				{
					/* NOTE: A Color clamps: what is out of range is refused before it. */
					if ( !absentOrWithin(channels[Math::X], 0.0F, 1.0F) || !absentOrWithin(channels[Math::Y], 0.0F, 1.0F) || !absentOrWithin(channels[Math::Z], 0.0F, 1.0F) )
					{
						return Console::CommandResult::error("Out of range: each channel is a share of the light, 0 to 1.");
					}

					return this->act(entityName, componentName, [&] (BlastVolume & blast) {
						auto look = blast.look();
						look.*color = PixelFactory::Color< float >{channels[Math::X], channels[Math::Y], channels[Math::Z], 1.0F};

						return blast.setLook(look) ? changed(blast, "Explosion '" + blast.name() + "' colour changed.") : Console::CommandResult::error("The colour is refused.");
					});
				}

				/** @brief Binds what bursts an explosion. */
				void
				bindFiringCommand () noexcept
				{
					this->bindCommand("detonate", "Bursts an explosion in the ACTIVE scene, on a new root-level node: once, or again and again with 'repeatMS' to tune it live. The explosion removes itself once over; destroyNode() removes its node. Answers its state, with the entity and the component the other commands take.",
						{
							{"nodeName", "The name of the node to create."},
							{"x", "World X, in metres."},
							{"y", "World Y, in metres (UP is +Y). The explosion bursts against the nearest wide surface within one radius of that point (the ground, a wall, a slope, a ceiling), in the air without one."},
							{"z", "World Z, in metres."},
							{"presetName", "A preset of the BlastPresets store; the default petrol barrel when omitted."},
							{"radius", "Radius of the ball at its fullest, in metres; the preset's own when omitted. The luminous power follows its surface."},
							{"repeatMS", "Time from one burst to the next, in milliseconds, never shorter than the explosion; 0 or omitted: a single one."},
							{"seed", "What tells it from another one of the same preset (default 0)."}
						},
						[this] (const std::string & nodeName, float x, float y, float z, const std::optional< std::string > & presetName, std::optional< float > radius, std::optional< int32_t > repeatMS, std::optional< float > seed) {
							const auto burst = this->presetToBurst(presetName, radius);

							if ( !burst.refusal.empty() )
							{
								return Console::CommandResult::error(burst.refusal);
							}

							if ( !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) || !std::isfinite(seed.value_or(0.0F)) )
							{
								return Console::CommandResult::error("The position and the seed must be finite.");
							}

							if ( repeatMS.value_or(0) < 0 )
							{
								return Console::CommandResult::error("repeatMS must be 0 or more.");
							}

							auto result = Console::CommandResult::error("No active scene !");

							this->sceneManager().withExclusiveActiveScene([&] (const std::shared_ptr< Scene > & scene) {
								const auto node = scene->root()->createChild(nodeName, {}, scene->lifetimeMS());

								if ( node == nullptr )
								{
									result = Console::CommandResult::error("Failed to create the node '" + nodeName + "': is the name taken ?");

									return;
								}

								node->setCollidable(false);
								node->setPosition({x, y, z}, Math::TransformSpace::World);

								const auto blast = BlastVolume::build(*node, nodeName, burst.preset, {.seed = seed.value_or(0.0F)});

								if ( blast == nullptr )
								{
									result = Console::CommandResult::error("Failed to build the explosion on the node '" + nodeName + "' !");

									return;
								}

								blast->repeatEvery(std::chrono::milliseconds{repeatMS.value_or(0)});

								result = changed(*blast, "Explosion '" + nodeName + "' bursts.");
							}, true);

							return result;
						});
				}

				/** @brief Binds what moves the time of an explosion. */
				void
				bindTimeCommands () noexcept
				{
					const Console::Parameter entity{entityParameter("the explosion")};
					const Console::Parameter component{componentParameter(BlastVolume::ClassId)};

					this->bindCommand("replay", "Starts an explosion again, with another shape.",
						{
							entity,
							component,
							{"seed", "The seed of the shape; the next one when omitted."}
						},
						[this] (const std::string & entityName, const std::string & componentName, std::optional< float > seed) {
							return this->act(entityName, componentName, [&] (BlastVolume & blast) {
								return blast.replay(seed) ? changed(blast, "Explosion '" + blast.name() + "' bursts again.") : Console::CommandResult::error("The seed must be finite.");
							});
						});

					this->bindCommand("repeat", "Replays an explosion without an end, with another shape each time, or lets it end.",
						{
							entity,
							component,
							{"periodMS", "Time from one burst to the next, in milliseconds, never shorter than the explosion; 0 lets it end."}
						},
						[this] (const std::string & entityName, const std::string & componentName, int32_t periodMS) {
							if ( periodMS < 0 )
							{
								return Console::CommandResult::error("periodMS must be 0 or more.");
							}

							return this->act(entityName, componentName, [periodMS] (BlastVolume & blast) {
								blast.repeatEvery(std::chrono::milliseconds{periodMS});

								return changed(blast, "Explosion '" + blast.name() + "' repetition changed.");
							});
						}, Console::CommandHint::Idempotent);

					this->bindCommand("hold", "Holds an explosion at an age, to look at it or to compare two pictures; without an age, lets the time go again.",
						{
							entity,
							component,
							{"ageMS", "The age, in milliseconds."}
						},
						[this] (const std::string & entityName, const std::string & componentName, std::optional< int32_t > ageMS) {
							if ( ageMS.value_or(0) < 0 )
							{
								return Console::CommandResult::error("ageMS must be 0 or more.");
							}

							return this->act(entityName, componentName, [&] (BlastVolume & blast) {
								blast.holdAt(ageMS.has_value() ? std::optional{std::chrono::milliseconds{*ageMS}} : std::nullopt);

								return changed(blast, "Explosion '" + blast.name() + (ageMS.has_value() ? "' held." : "' goes on."));
							});
						}, Console::CommandHint::Idempotent);
				}

				/** @brief Binds what reads an explosion and changes what it looks like. */
				void
				bindLookCommands () noexcept
				{
					const Console::Parameter entity{entityParameter("the explosion")};
					const Console::Parameter component{componentParameter(BlastVolume::ClassId)};

					this->bindCommand("getState", "Returns the state of an explosion as JSON: its age and its duration (milliseconds), whether it is held, its repetition, its seed, the current intensity of its light, and its whole 'preset' as a file of the BlastPresets store holds it.",
						{entity, component},
						[this] (const std::string & entityName, const std::string & componentName) {
							return this->act(entityName, componentName, [] (BlastVolume & blast) {
								return Console::CommandResult::json(stateOf(blast));
							});
						}, Console::CommandHint::ReadOnly);

					this->bindCommand("setLook", "Changes the look of an explosion; an omitted parameter is kept. Its light is measured again (about 25 ms): to tune, on an explosion which repeats or is held.",
						{
							entity,
							component,
							{"violence", "How fast the ball bursts, 0.05 to 8 (default 1: about a tenth of a second for a radius of 4 m)."},
							{"jetCount", "How many jets, over the usual number, 0.1 to 4 (default 1)."},
							{"jetLength", "How far the jets go, 0 (a round ball) to 3 (default 1)."},
							{"fireDuration", "How long the fire burns, over the usual time of its size, 0.1 to 10 (default 1)."},
							{"flash", "How much brighter than the fire the first instant is, 0 to 1000 (default 45)."},
							{"smokeAmount", "Optical depth of one radius of smoke, 0 to 64 (default 10)."},
							{"smokeDuration", "How long the smoke stays, over the usual time of its size, 0.1 to 10 (default 1)."},
							{"mushroom", "How much the smoke rolls and rises, 0 (stays in place) to 3 (default 1)."},
							{"dust", "How much dust is blown along the ground, 0 to 4 (default 1)."},
							{"groundContact", "How much the surface it bursts against shapes it, 0 to 1: 0 is a whole ball, no foot, no dust."},
							{"sparks", "How many welding sparks fly out, over the usual number, 0 to 4 (default 1): white hot, they bounce and are out in a second."},
							{"embers", "How many embers, over the usual number, 0 to 4 (default 1): orange, they rise with the heat then fall slowly."}
						},
						[this] (const std::string & entityName, const std::string & componentName, std::optional< float > violence, std::optional< float > jetCount, std::optional< float > jetLength, std::optional< float > fireDuration, std::optional< float > flash, std::optional< float > smokeAmount, std::optional< float > smokeDuration, std::optional< float > mushroom, std::optional< float > dust, std::optional< float > groundContact, std::optional< float > sparks, std::optional< float > embers) {
							if ( !violence && !jetCount && !jetLength && !fireDuration && !flash && !smokeAmount && !smokeDuration && !mushroom && !dust && !groundContact && !sparks && !embers )
							{
								return Console::CommandResult::error("Give at least one parameter to change.");
							}

							return this->act(entityName, componentName, [&] (BlastVolume & blast) {
								auto look = blast.look();
								look.violence = violence.value_or(look.violence);
								look.jetCount = jetCount.value_or(look.jetCount);
								look.jetLength = jetLength.value_or(look.jetLength);
								look.fireDuration = fireDuration.value_or(look.fireDuration);
								look.flash = flash.value_or(look.flash);
								look.smokeAmount = smokeAmount.value_or(look.smokeAmount);
								look.smokeDuration = smokeDuration.value_or(look.smokeDuration);
								look.mushroom = mushroom.value_or(look.mushroom);
								look.dust = dust.value_or(look.dust);
								look.groundContact = groundContact.value_or(look.groundContact);
								look.sparks = sparks.value_or(look.sparks);
								look.embers = embers.value_or(look.embers);

								if ( !blast.setLook(look) )
								{
									return Console::CommandResult::error("Out of range: violence [0.05, 8], jetCount [0.1, 4], jetLength [0, 3], fireDuration and smokeDuration [0.1, 10], flash [0, 1000], smokeAmount [0, 64], mushroom [0, 3], dust [0, 4], groundContact [0, 1], sparks and embers [0, 4].");
								}

								return changed(blast, "Explosion '" + blast.name() + "' look changed.");
							});
						}, Console::CommandHint::Idempotent);

					this->bindCommand("setSmokeColor", "Sets the share of the light around the smoke of an explosion sends back, per channel.",
						{
							entity,
							component,
							{"red", "Linear reflectance, 0 to 1 (default 0.2)."},
							{"green", "Linear reflectance, 0 to 1 (default 0.19)."},
							{"blue", "Linear reflectance, 0 to 1 (default 0.2)."}
						},
						[this] (const std::string & entityName, const std::string & componentName, float red, float green, float blue) {
							return this->changeColor(entityName, componentName, &BlastVolume::Look::smokeColor, {red, green, blue});
						}, Console::CommandHint::Idempotent);

					this->bindCommand("setDustColor", "Sets the share of the light the dust of an explosion sends back, per channel.",
						{
							entity,
							component,
							{"red", "Linear reflectance, 0 to 1 (default 0.6)."},
							{"green", "Linear reflectance, 0 to 1 (default 0.52)."},
							{"blue", "Linear reflectance, 0 to 1 (default 0.42)."}
						},
						[this] (const std::string & entityName, const std::string & componentName, float red, float green, float blue) {
							return this->changeColor(entityName, componentName, &BlastVolume::Look::dustColor, {red, green, blue});
						}, Console::CommandHint::Idempotent);

					this->bindCommand("setPreset", "Gives an explosion a preset of the BlastPresets store, at its own size.",
						{
							entity,
							component,
							{"presetName", "The name of the preset in the store."}
						},
						[this] (const std::string & entityName, const std::string & componentName, const std::string & presetName) {
							const auto named = this->presetNamed(presetName);

							if ( !named.refusal.empty() )
							{
								return Console::CommandResult::error(named.refusal);
							}

							return this->act(entityName, componentName, [&named, &presetName] (BlastVolume & blast) {
								if ( !blast.applyPreset(named.resource->preset()) )
								{
									return Console::CommandResult::error("The preset '" + presetName + "' is refused: read the log.");
								}

								return changed(blast, "Explosion '" + blast.name() + "' took the preset '" + presetName + "'.");
							});
						}, Console::CommandHint::Idempotent);
				}

				/** @brief Binds what changes the light of an explosion. */
				void
				bindEmissionCommands () noexcept
				{
					const Console::Parameter entity{entityParameter("the explosion")};
					const Console::Parameter component{componentParameter(BlastVolume::ClassId)};

					this->bindCommand("setEmission", "Changes what an explosion emits; an omitted parameter is kept. Its light follows.",
						{
							entity,
							component,
							{"luminousPower", "Luminous power of the fire at its brightest, in lumens, 0 or more, the flash of the first instant not counted."},
							{"contrast", "Contrast of the ramp, 0 to 4: 1 is the real black body, below 1 brings its dark and its bright closer."},
							{"coldestTemperature", "Temperature of the coldest glowing soot, in kelvins, 800 to 6500. Black body only."},
							{"hottestTemperature", "Temperature of the hottest soot, in kelvins, 800 to 6500, not below the coldest. Black body only."}
						},
						[this] (const std::string & entityName, const std::string & componentName, std::optional< float > luminousPower, std::optional< float > contrast, std::optional< float > coldestTemperature, std::optional< float > hottestTemperature) {
							return this->act(entityName, componentName, [&] (BlastVolume & blast) {
								return changeEmission(blast, "Explosion", luminousPower, contrast, coldestTemperature, hottestTemperature);
							});
						}, Console::CommandHint::Idempotent);

					this->bindCommand("setRamp", "Gives an explosion an artist's emission ramp from the EmissionRamps store, or the black body back.",
						{
							entity,
							component,
							{"rampName", "The name of the ramp in the store, or 'BlackBody'."}
						},
						[this] (const std::string & entityName, const std::string & componentName, const std::string & rampName) {
							const auto named = rampNamed(this->sceneManager(), rampName);

							if ( !named.refusal.empty() )
							{
								return Console::CommandResult::error(named.refusal);
							}

							return this->act(entityName, componentName, [&named, &rampName] (BlastVolume & blast) {
								blast.setRamp(named.resource);

								return changed(blast, "Explosion '" + blast.name() + "' burns with the ramp '" + rampName + "'.");
							});
						}, Console::CommandHint::Idempotent);
				}

				void
				onRegisterToConsole () noexcept override
				{
					this->bindFiringCommand();
					this->bindTimeCommands();
					this->bindLookCommands();
					this->bindEmissionCommands();
				}
		};
	}

	void
	appendEnvironmentConsoleAdapters (const Manager & sceneManager, std::vector< std::unique_ptr< Console::ControllableTrait > > & adapters) noexcept
	{
		adapters.emplace_back(std::make_unique< CelestialClockConsoleAdapter >(sceneManager));
		adapters.emplace_back(std::make_unique< SkyFollowsSunConsoleAdapter >(sceneManager));
		adapters.emplace_back(std::make_unique< CloudVolumeConsoleAdapter >(sceneManager));
		adapters.emplace_back(std::make_unique< FlameVolumeConsoleAdapter >(sceneManager));
		adapters.emplace_back(std::make_unique< BlastVolumeConsoleAdapter >(sceneManager));
	}
}
