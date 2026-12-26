/*
 * src/Scenes/Component/FlameVolume.hpp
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
#include <string>

/* Local inclusions for inheritances. */
#include "AbstractCombustionVolume.hpp"

/* Local inclusions for usages. */
#include "Constants.hpp"
#include "Graphics/FlameField.hpp"
#include "Hash/FNV1a.hpp"
#include "Math/Vector.hpp"

/* Forward declarations. */
namespace EmEn
{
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
	 * @brief A flame which burns as long as it is there: a wood fire by default.
	 * @note The entity is the CENTRE of the box: the flame rises from the middle of the box's bottom face. The box is larger than the
	 * flame, it keeps room for its sway and its longest tongues: boxOf().
	 * @note Procedural (Graphics::FlameField): no texture and no resource of its own, so a fire costs a component and an entry of a
	 * block. The march (Graphics::Effects::Atmosphere::VolumetricMedia) draws it with every other medium the ray crosses.
	 * @note Every quantity of the look is a ratio: a scale of the entity keeps it, and keeps the luminous power too.
	 * @extends EmEn::Scenes::Component::AbstractCombustionVolume The common level of the media which burn.
	 */
	class EMEN_API FlameVolume final : public AbstractCombustionVolume
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"FlameVolume"};

			/** @brief Animatable Interface key. */
			enum AnimationID : uint8_t
			{
				LuminousPower
			};

			/** @brief The size of a fire, in metres. */
			struct EMEN_API Size
			{
				/** @brief The width of the fire at its foot. */
				float width{1.0F};
				/** @brief The height of the flames. */
				float height{1.6F};
			};

			/** @brief How the flame looks. */
			struct EMEN_API Look
			{
				/** @brief How far the curls carry the tip, in widths of the flame, in [0, 2]. */
				float turbulence{0.3F};
				/** @brief How many tongues cross the width, in (0, 16]. */
				float tongues{2.3F};
				/** @brief How many folds cross the width, in (0, 16]. */
				float folds{2.6F};
				/** @brief How deep the folds tear the flame, in [0, 4]. */
				float tearing{1.15F};
				/** @brief How empty the middle is, in [0, 1]. */
				float hollowness{0.8F};
				/** @brief The speed over the one its size gives it (Graphics::FlameField::naturalSpeed()), in [0, 16]. */
				float riseSpeed{1.0F};
				/** @brief The optical depth of one width of soot at full density, in [0, 64]: how much the flame hides what is behind it. */
				float opticalThickness{4.4F};
				/** @brief What tells two fires of the same look apart. */
				float seed{0.0F};
			};

			/** @brief What the render thread reads, published once per logic tick. */
			struct EMEN_API RenderState
			{
				Look look;
				/** @brief The artist's ramp, loaded; null for the black body. */
				std::shared_ptr< Graphics::EmissionRampResource > ramp;
				HeatRange heat;
				float luminousPower{0.0F};
				float contrast{1.0F};
				/** @brief Its companion light, if any: to tell it from the others, never read through. */
				const AbstractLightEmitter * light{nullptr};
				/** @brief The mean light of the box for an emission of 1 (Graphics::FlameField::meanLight()); 0 while unknown. */
				float meanLight{0.0F};
			};

			/**
			 * @brief Constructs a flame with the default look and emission: a wood fire of 3 000 lumens.
			 * @param componentName A reference to a string.
			 * @param parentEntity A reference to the parent entity.
			 * @param halfExtents The half extents of the unscaled box, in metres (boxOf()).
			 */
			FlameVolume (const std::string & componentName, const AbstractEntity & parentEntity, const Base::Math::Vector< 3, float > & halfExtents) noexcept;

			/**
			 * @brief Constructs a flame.
			 * @param componentName A reference to a string.
			 * @param parentEntity A reference to the parent entity.
			 * @param halfExtents The half extents of the unscaled box, in metres (boxOf()).
			 * @param look A reference to the look; a refused one (setLook()) leaves the default.
			 * @param emission A reference to the emission; a refused one leaves the default.
			 */
			FlameVolume (const std::string & componentName, const AbstractEntity & parentEntity, const Base::Math::Vector< 3, float > & halfExtents, const Look & look, const Emission & emission) noexcept;

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			FlameVolume (const FlameVolume & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			FlameVolume (FlameVolume && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return FlameVolume &
			 */
			FlameVolume & operator= (const FlameVolume & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return FlameVolume &
			 */
			FlameVolume & operator= (FlameVolume && copy) noexcept = delete;

			/**
			 * @brief Destructs the flame.
			 */
			~FlameVolume () override;

			/**
			 * @brief Returns the half extents of the box of a flame: its width at the foot plus its sway, and its height plus the
			 * longest tongues.
			 * @param size A reference to the size of the fire.
			 * @param turbulence Look::turbulence.
			 * @return Base::Math::Vector< 3, float >
			 */
			[[nodiscard]]
			static Base::Math::Vector< 3, float > boxOf (const Size & size, float turbulence) noexcept;

			/**
			 * @brief Returns the shape of a flame in its box.
			 * @param look A reference to the look.
			 * @param worldHalfExtents A reference to the half extents of the box in the world, in metres.
			 * @return Graphics::FlameField::Shape
			 */
			[[nodiscard]]
			static Graphics::FlameField::Shape shapeOf (const Look & look, const Base::Math::Vector< 3, float > & worldHalfExtents) noexcept;

			/**
			 * @brief Returns how far the flame has risen at a time. ONE function for the picture and for the companion light.
			 * @note ⚠️ The speed is the one of the UNSCALED box: the time multiplies it, so a fire which shrinks as it dies would
			 * race if its speed followed its size.
			 * @param look A reference to the look: the published one on the render thread.
			 * @param time The animation time (Graphics::Renderer::animationTime()).
			 * @return Graphics::FlameField::Phases
			 */
			[[nodiscard]]
			Graphics::FlameField::Phases phasesAt (const Look & look, std::chrono::nanoseconds time) const noexcept;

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
			 * @brief Changes the look [LOGIC THREAD].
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
			 * @copydoc EmEn::Scenes::Component::AbstractMediumVolume::createOnHardware()
			 * @note Nothing: a procedural flame has nothing of its own on the GPU.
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

			/** @copydoc EmEn::Animations::AnimatableInterface::playAnimation() */
			bool playAnimation (uint8_t animationID, const Base::Variant & value, size_t cycle) noexcept override;

			/**
			 * @brief Computes the mean light again if what it depends on changed: the look, the ramp, the contrast, the proportions.
			 * @param shape A reference to the current shape.
			 */
			void refreshMeanLight (const Graphics::FlameField::Shape & shape) noexcept;

			/**
			 * @brief Returns the light the flame gives off at a moment.
			 * @param shape A reference to the current shape.
			 * @param phases A reference to the phases.
			 * @return Base::Math::Vector< 3, float >
			 */
			[[nodiscard]]
			Base::Math::Vector< 3, float > lightAt (const Graphics::FlameField::Shape & shape, const Graphics::FlameField::Phases & phases) const noexcept;

			/**
			 * @brief Returns the power of a moment over the mean one.
			 * @note Computed 10 times a second, AHEAD: the flame is a function of the time, so the next value is known and the
			 * light goes straight to it, with no delay. Within 4 % of the light computed at every tick.
			 * @param shape A reference to the current shape.
			 * @param time The animation time.
			 * @return float
			 */
			[[nodiscard]]
			float flicker (const Graphics::FlameField::Shape & shape, std::chrono::nanoseconds time) noexcept;

			Look m_look;
			std::array< RenderState, RenderStateSlotCount > m_renderStates{};
			/* What the emission is derived from, LOGIC THREAD: the mean light over time. */
			std::shared_ptr< Graphics::EmissionRampResource > m_measuredRamp;
			Base::Math::Vector< 3, float > m_hue;
			float m_meanLight{0.0F};
			float m_measuredAspect{0.0F};
			/* The flicker, LOGIC THREAD: the shares of the key the time is past and of the next one. */
			std::chrono::nanoseconds::rep m_flickerKey{0};
			float m_flickerStart{1.0F};
			float m_flickerEnd{1.0F};
			uint32_t m_measuredRevision{0};
			bool m_isMeasured{false};
			bool m_hasFlicker{false};
	};
}
