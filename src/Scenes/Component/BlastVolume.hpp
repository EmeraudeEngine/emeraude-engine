/*
 * src/Scenes/Component/BlastVolume.hpp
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

#pragma once

/* Project configuration. */
#include "emeraude_export.hpp"

/* STL inclusions. */
#include <array>
#include <chrono>
#include <cstdint>
#include <iterator>
#include <memory>
#include <optional>
#include <string>

/* Local inclusions for inheritances. */
#include "AbstractCombustionVolume.hpp"

/* Local inclusions for usages. */
#include "Constants.hpp"
#include "Graphics/BlastField.hpp"
#include "Hash/FNV1a.hpp"
#include "Math/Vector.hpp"
#include "PixelFactory/Color.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Base
	{
	}

	namespace Graphics
	{
		class EmissionRampResource;
	}

	namespace Scenes
	{
		class AbstractEntity;

		namespace Component
		{
			class AbstractLightEmitter;
		}
	}
}

namespace EmEn::Scenes::Component
{
	/**
	 * @brief An explosion: it bursts, burns, smokes and is gone. A petrol fireball and its dark smoke by default.
	 * @note It bursts against the surface it is next to: the ground, a wall, a slope, a ceiling. build() finds that surface by itself
	 * (Scene::surfaceNear()): the jets and the dust leave along it, the smoke rises all the same, and nothing shows behind a wall.
	 * @note The entity is the CENTRE of the ball once it has burst: it stands Graphics::BlastField::CentreHeight radii off the surface
	 * (build() moves it there). The companion light is there too, never in the surface. The orientation of the entity changes nothing,
	 * and the scale of the blast is the mean of the entity's.
	 * @note It starts at the first logic tick it lives, and asks for its own removal once it is over (shouldBeRemoved()), unless it is
	 * replayed (repeatEvery()) or held at an age (holdAt()).
	 * @note Procedural (Graphics::BlastField): no state, so it is drawn at the age of the FRAME, not of the tick. The march
	 * (Graphics::Effects::Atmosphere::VolumetricMedia) draws it with every other medium the ray crosses.
	 * @note Its luminous power is the one of its fire at the brightest, WITHOUT the flash of the first instant (Look::flash).
	 * @extends EmEn::Scenes::Component::AbstractCombustionVolume The common level of the media which burn.
	 */
	class EMEN_API BlastVolume final : public AbstractCombustionVolume
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"BlastVolume"};

			/** @brief How far the companion light reaches, in radii of the ball: its culling bound. */
			static constexpr float LightReach{12.0F};

			/** @brief How the explosion looks and ages. Every quantity is a ratio, or a colour: a scale never changes it. */
			struct EMEN_API Look
			{
				/** @brief How fast the ball bursts, in [0.05, 8]: 1 fills it in about a tenth of a second for a radius of 4 m. */
				float violence{1.0F};
				/** @brief How many jets there are, over the usual number, in [0.1, 4]. */
				float jetCount{1.0F};
				/** @brief How far the jets go, in [0, 3]: 0 is a round ball. */
				float jetLength{1.0F};
				/** @brief How long the fire burns, over the usual time of its size, in [0.1, 10]. */
				float fireDuration{1.0F};
				/** @brief How much brighter than the fire the first instant is, in [0, 1000]. */
				float flash{45.0F};
				/** @brief The optical depth of one radius of smoke, in [0, 64]: how much it hides. */
				float smokeAmount{10.0F};
				/** @brief How long the smoke stays, over the usual time of its size, in [0.1, 10]. */
				float smokeDuration{1.0F};
				/** @brief How much the smoke rolls and rises, in [0, 3]: 0 stays in place, 1 makes a mushroom. */
				float mushroom{1.0F};
				/** @brief How much dust is blown along the surface, in [0, 4]. */
				float dust{1.0F};
				/** @brief How much the surface it bursts against shapes it, in [0, 1]: 0 is a whole ball, without a foot nor dust, as in the air. */
				float groundContact{1.0F};
				/** @brief How many welding sparks fly out, over the usual number, in [0, 4]: white hot, they bounce and are out in a second. */
				float sparks{1.0F};
				/** @brief How many embers, over the usual number, in [0, 4]: orange, the heat carries them up, then they fall slowly. */
				float embers{1.0F};
				/** @brief The share of the light around the smoke sends back. */
				Base::PixelFactory::Color< float > smokeColor{0.20F, 0.19F, 0.20F, 1.0F};
				/** @brief The share of the light the dust sends back. */
				Base::PixelFactory::Color< float > dustColor{0.60F, 0.52F, 0.42F, 1.0F};
			};

			/** @brief Everything an explosion is made of, as a file holds it (Scenes::BlastPresetResource). */
			struct EMEN_API Preset
			{
				/** @brief The radius of the ball at its fullest, in metres. */
				float radius{4.0F};
				Look look;
				/** @brief A petrol fire, near a sixth of the light a real one gives, as the wood fire of the testbed. */
				Emission emission{.luminousPower = 12000000.0F, .contrast = 1.0F, .coldestTemperature = 800.0F, .hottestTemperature = 2300.0F};
				/** @brief The artist's ramp, null for the black body. */
				std::shared_ptr< Graphics::EmissionRampResource > ramp;
				/** @brief The light of the explosion against a surface, measured ahead (measureLight()); null: the first tick measures it. */
				std::shared_ptr< const Graphics::BlastField::LightCurve > lightCurve;
				/** @brief The same in the air, away from every surface. */
				std::shared_ptr< const Graphics::BlastField::LightCurve > airLightCurve;

				/**
				 * @brief Returns whether every value is in its range (Look, Emission) and the radius above 0.
				 * @return bool
				 */
				[[nodiscard]]
				bool isValid () const noexcept;

				/**
				 * @brief Returns the same explosion at another size.
				 * @note The luminous power follows the surface of the ball: it keeps its luminance.
				 * @param newRadius The radius, in metres. @pre Above 0, and so is the radius of this one.
				 * @return Preset
				 */
				[[nodiscard]]
				Preset resizedTo (float newRadius) const noexcept;

				/**
				 * @brief Measures the light of the explosion ahead, against a surface and in the air: about 50 ms, never in the middle of a fight.
				 * @pre The ramp, if any, is loaded.
				 */
				void measureLight () noexcept;
			};

			/** @brief The surface an explosion bursts against. */
			struct EMEN_API Contact
			{
				/** @brief Its unit normal, in the world. */
				Base::Math::Vector< 3, float > normal{0.0F, 1.0F, 0.0F};
				/** @brief Whether something stands behind it, which the fire must not reach: a wall, a floor. Not the ground: its hollows fill. */
				bool isWall{false};
			};

			/** @brief The ground under an explosion, where its sparks bounce: a plane. */
			struct EMEN_API Ground
			{
				/** @brief One of its points, in the world. */
				Base::Math::Vector< 3, float > point;

				/** @brief Its unit normal. */
				Base::Math::Vector< 3, float > normal{0.0F, 1.0F, 0.0F};
			};

			/** @brief What tells one explosion from another of the same preset. */
			struct EMEN_API Firing
			{
				/** @brief The shape changes with it. */
				float seed{0.0F};
				/** @brief How old it is already. */
				std::chrono::milliseconds age{0};
				/** @brief The surface it bursts against. Nothing: build() looks for it; without build(), it bursts in the air. */
				std::optional< Contact > contact{std::nullopt};
				/** @brief The ground under it, when it is not the surface it bursts against. Nothing: build() looks for it; without build(), its
				 * sparks bounce on the surface alone. */
				std::optional< Ground > ground{std::nullopt};
			};

			/** @brief What the render thread reads, published once per logic tick. */
			struct EMEN_API RenderState
			{
				Graphics::BlastField::Shape shape;
				Base::PixelFactory::Color< float > smokeColor;
				Base::PixelFactory::Color< float > dustColor;
				/** @brief The artist's ramp, loaded; null for the black body. */
				std::shared_ptr< Graphics::EmissionRampResource > ramp;
				/** @brief The light of the explosion; null while it is not measured, or before its first tick: nothing is drawn. */
				std::shared_ptr< const Graphics::BlastField::LightCurve > lightCurve;
				HeatRange heat;
				float luminousPower{0.0F};
				float contrast{1.0F};
				/** @brief Its companion light, if any: to tell it from the others, never read through. */
				const AbstractLightEmitter * light{nullptr};
				/** @brief How many sparks and embers, over the usual numbers. */
				float sparks{0.0F};
				float embers{0.0F};
				/** @brief The ground its sparks bounce on, besides the surface of the shape. */
				std::optional< Ground > ground;
				/** @brief The animation time it started at. */
				std::chrono::nanoseconds start{0};
				/** @brief The age it is held at, if any. */
				std::optional< std::chrono::nanoseconds > heldAge;
			};

			/**
			 * @brief Returns what the render thread would read of an explosion of a preset on a flat ground: its shape, its colours and its glow.
			 * @note Neither its light nor when it starts: it is not one of a scene.
			 * @pre The ramp of the preset, if any, is loaded.
			 * @param preset A reference to the preset.
			 * @return RenderState
			 */
			[[nodiscard]]
			static RenderState previewOf (const Preset & preset) noexcept;

			/**
			 * @brief Builds an explosion and its companion light on an entity: the usual way.
			 * @note The entity stands where the charge goes off. The nearest wide surface within one radius of it (Scene::surfaceNear()) is the
			 * one the explosion bursts against, and the entity is moved off it, to the centre of the ball. Without such a surface, or with a
			 * preset which wants none (Look::groundContact at 0), it bursts in the air, where the entity is.
			 * @note Thread: the one of the scene's logic, outside the physics step (Scene::surfaceNear()).
			 * @param entity A reference to the entity.
			 * @param name The name of the explosion; the light is named after it, with "Light" at the end.
			 * @param preset A reference to the preset.
			 * @param firing A reference to its seed, its age, and its surface when it is known: the entity already stands off it then.
			 * @return std::shared_ptr< BlastVolume > Null when the entity refuses it (a component with this name).
			 */
			static std::shared_ptr< BlastVolume > build (AbstractEntity & entity, const std::string & name, const Preset & preset, const Firing & firing) noexcept;

			/**
			 * @brief Constructs an explosion with the default preset.
			 * @param componentName A reference to a string.
			 * @param parentEntity A reference to the parent entity.
			 */
			BlastVolume (const std::string & componentName, const AbstractEntity & parentEntity) noexcept;

			/**
			 * @brief Constructs an explosion.
			 * @param componentName A reference to a string.
			 * @param parentEntity A reference to the parent entity.
			 * @param preset A reference to the preset; what is refused in it (setLook(), setEmission()) leaves the default.
			 * @param firing A reference to its seed and its age.
			 */
			BlastVolume (const std::string & componentName, const AbstractEntity & parentEntity, const Preset & preset, const Firing & firing) noexcept;

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			BlastVolume (const BlastVolume & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			BlastVolume (BlastVolume && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return BlastVolume &
			 */
			BlastVolume & operator= (const BlastVolume & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return BlastVolume &
			 */
			BlastVolume & operator= (BlastVolume && copy) noexcept = delete;

			/**
			 * @brief Destructs the explosion.
			 */
			~BlastVolume () override;

			/** @copydoc EmEn::Scenes::Component::Abstract::getComponentType() */
			[[nodiscard]]
			const char *
			getComponentType () const noexcept override
			{
				return ClassId;
			}

			/**
			 * @brief Returns the unique identifier for this class [Thread-safe].
			 * @return size_t
			 */
			[[nodiscard]]
			static
			size_t
			getClassUID () noexcept
			{
				return Base::Hash::FNV1a(ClassId);
			}

			/** @copydoc EmEn::Scenes::Component::Abstract::classUID() const */
			[[nodiscard]]
			size_t
			classUID () const noexcept override
			{
				return getClassUID();
			}

			/** @copydoc EmEn::Scenes::Component::Abstract::processLogics() */
			void processLogics (const Scene & scene) noexcept override;

			/** @copydoc EmEn::Scenes::Component::Abstract::publishStateForRendering() */
			void publishStateForRendering (uint32_t writeStateIndex) noexcept override;

			/** @copydoc EmEn::Scenes::Component::Abstract::shouldBeRemoved() */
			[[nodiscard]]
			bool
			shouldBeRemoved () const noexcept override
			{
				return m_isOver;
			}

			/**
			 * @brief Returns the state the render thread must use for a frame.
			 * @param readStateIndex The slot the frame latched (Scene::beginRenderFrame()).
			 * @return const RenderState &
			 */
			[[nodiscard]]
			const RenderState &
			renderState (uint32_t readStateIndex) const noexcept
			{
				return *std::next(m_renderStates.cbegin(), readStateIndex);
			}

			/**
			 * @brief Returns the radius of the ball at its fullest, before the scale of the entity, in metres [THREAD-SAFE: never changes].
			 * @return float
			 */
			[[nodiscard]]
			float
			radius () const noexcept
			{
				return m_radius;
			}

			/**
			 * @brief Returns the time an explosion of a preset lasts, smoke and embers included.
			 * @param preset A reference to the preset.
			 * @return std::chrono::milliseconds
			 */
			[[nodiscard]]
			static std::chrono::milliseconds durationOf (const Preset & preset) noexcept;

			/**
			 * @brief Changes the look [LOGIC THREAD].
			 * @note ⚠️ The light is measured again, about 25 ms at the next tick: to tune an explosion, not to fight with.
			 * @param look A reference to the look.
			 * @return bool False (traced), and nothing changed, on a value that is not finite or out of its range (Look).
			 */
			bool setLook (const Look & look) noexcept;

			/**
			 * @brief Returns the look [LOGIC THREAD].
			 * @return const Look &
			 */
			[[nodiscard]]
			const Look &
			look () const noexcept
			{
				return m_look;
			}

			/**
			 * @brief Takes a preset at the size of this explosion [LOGIC THREAD].
			 * @param preset A reference to the preset.
			 * @return bool False (traced) when a part of it is refused; the others are taken.
			 */
			bool applyPreset (const Preset & preset) noexcept;

			/**
			 * @brief Starts the explosion again, with another shape [LOGIC THREAD].
			 * @param seed The new seed; nothing for the next one.
			 * @return bool False (traced), and nothing changed, on a seed that is not finite.
			 */
			bool replay (std::optional< float > seed = std::nullopt) noexcept;

			/**
			 * @brief Replays the explosion without an end [LOGIC THREAD]: to tune it.
			 * @param period The time from one start to the next, never shorter than the explosion; 0 to let it end.
			 */
			void
			repeatEvery (std::chrono::milliseconds period) noexcept
			{
				m_repeatPeriod = period;
			}

			/**
			 * @brief Holds the explosion at an age [LOGIC THREAD]: to look at it, or to compare two pictures.
			 * @param age The age; nothing to let the time go again, from there.
			 */
			void holdAt (std::optional< std::chrono::milliseconds > age) noexcept;

			/**
			 * @brief Returns how old the explosion is [LOGIC THREAD]; as of the last tick.
			 * @return std::chrono::milliseconds
			 */
			[[nodiscard]]
			std::chrono::milliseconds
			age () const noexcept
			{
				return std::chrono::duration_cast< std::chrono::milliseconds >(m_age);
			}

			/**
			 * @brief Returns the period it is replayed with [LOGIC THREAD].
			 * @return std::chrono::milliseconds 0 when it is not.
			 */
			[[nodiscard]]
			std::chrono::milliseconds
			repeatPeriod () const noexcept
			{
				return m_repeatPeriod;
			}

			/**
			 * @brief Returns whether the explosion is held at an age [LOGIC THREAD].
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isHeld () const noexcept
			{
				return m_isHeld;
			}

			/**
			 * @brief Returns what the explosion is made of now, to write it in a file (BlastPresetResource::toJson()) [LOGIC THREAD].
			 * @return Preset
			 */
			[[nodiscard]]
			Preset currentPreset () const noexcept;

			/**
			 * @brief Returns the surface it bursts against [THREAD-SAFE: never changes].
			 * @return const std::optional< Contact > & Nothing in the air.
			 */
			[[nodiscard]]
			const std::optional< Contact > &
			contact () const noexcept
			{
				return m_contact;
			}

			/**
			 * @brief Returns the seed [LOGIC THREAD].
			 * @return float
			 */
			[[nodiscard]]
			float
			seed () const noexcept
			{
				return m_seed;
			}

			/**
			 * @copydoc EmEn::Scenes::Component::AbstractMediumVolume::createOnHardware()
			 * @note Nothing: a procedural explosion has nothing of its own on the GPU.
			 */
			void
			createOnHardware (Scene & /*scene*/) noexcept override
			{

			}

			/** @copydoc EmEn::Scenes::Component::AbstractMediumVolume::destroyFromHardware() */
			void
			destroyFromHardware () noexcept override
			{

			}

		private:

			/** @copydoc EmEn::Animations::AnimatableInterface::playAnimation()
			 * @note Nothing to animate: an explosion is a function of its age. */
			bool
			playAnimation (uint8_t /*animationID*/, const Base::Variant & /*value*/, size_t /*cycle*/) noexcept override
			{
				return false;
			}

			/**
			 * @brief Measures the light of a preset.
			 * @param preset A reference to the preset.
			 * @param contact A reference to the surface; nothing in the air. ⚠️ The way it faces counts for less than a
			 * fifth: one curve, of a flat ground, serves for all.
			 * @return std::shared_ptr< const Graphics::BlastField::LightCurve >
			 */
			[[nodiscard]]
			static std::shared_ptr< const Graphics::BlastField::LightCurve > lightCurveOf (const Preset & preset, const std::optional< Contact > & contact) noexcept;

			/**
			 * @brief Measures the light again if what it depends on changed: the look, the ramp, the contrast, the temperatures.
			 */
			void refreshLightCurve () noexcept;

			/**
			 * @brief Returns the shape: the look, against the surface, with the seed.
			 * @return Graphics::BlastField::Shape
			 */
			[[nodiscard]]
			Graphics::BlastField::Shape shape () const noexcept;

			/**
			 * @brief Moves the age to a time, and starts again or ends.
			 * @param time The animation time.
			 * @param radius The radius of the ball in the world, in metres.
			 */
			void advance (std::chrono::nanoseconds time, float radius) noexcept;

			/**
			 * @brief Declares the explosion over, or not any more: its light goes off and on with it.
			 * @param isOver True and its entity removes it at the next tick (shouldBeRemoved()).
			 */
			void setOver (bool isOver) noexcept;

			Look m_look;
			std::optional< Contact > m_contact;
			std::optional< Ground > m_ground;
			std::array< RenderState, RenderStateSlotCount > m_renderStates{};
			/* What the light was measured with, LOGIC THREAD. */
			std::shared_ptr< Graphics::EmissionRampResource > m_measuredRamp;
			std::shared_ptr< const Graphics::BlastField::LightCurve > m_lightCurve;
			/* The time, LOGIC THREAD: the renderer's animation time, a pause stops both. */
			std::chrono::nanoseconds m_start{0};
			std::chrono::nanoseconds m_age{0};
			std::chrono::milliseconds m_repeatPeriod{0};
			float m_radius{4.0F};
			float m_seed{0.0F};
			uint32_t m_measuredRevision{0};
			bool m_hasStarted{false};
			bool m_isHeld{false};
			bool m_isMeasured{false};
			bool m_isOver{false};
	};
}
