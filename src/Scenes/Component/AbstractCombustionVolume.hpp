/*
 * src/Scenes/Component/AbstractCombustionVolume.hpp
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
#include <cstdint>
#include <memory>
#include <string>

/* Local inclusions for inheritances. */
#include "AbstractMediumVolume.hpp"

/* Local inclusions for usages. */
#include "Math/Vector.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Base::PixelFactory
	{
		class EmissionRamp;
	}

	namespace Graphics
	{
		class EmissionRampResource;
	}

	namespace Scenes
	{
		class AbstractEntity;
		class Scene;

		namespace Component
		{
			class PointLight;
		}
	}
}

namespace EmEn::Scenes::Component
{
	/**
	 * @brief The common level of the media which burn: what they emit, and the light that goes with them.
	 * @note Owner decisions (2026-12-24 and 25): LUMENS FIRST — the author gives a luminous power, as for every light; it scales
	 * what the volume emits and drives the companion light, which gives off the same power, in the same colour, at the same
	 * moment. The temperatures set the colour only. The black body keeps its real contrast, with a knob; an artist's ramp is a
	 * named file.
	 * @note ⚠️ The companion light is the ONLY source of light of the volume for the rest of the scene: the volume is its visible
	 * face, and the indirect diffuse never reads it. Without a light, a fire shines and lights nothing.
	 * @extends EmEn::Scenes::Component::AbstractMediumVolume The common level of the media placed in the world.
	 */
	class EMEN_API AbstractCombustionVolume : public AbstractMediumVolume
	{
		public:

			/** @brief What the volume emits. */
			struct EMEN_API Emission
			{
				/** @brief The mean luminous power, in lumens: a candle 12, a hearth 3 000. */
				float luminousPower{3000.0F};
				/** @brief The contrast of the ramp: 1 is the real black body, below 1 brings its dark and its bright closer. */
				float contrast{1.0F};
				/** @brief The temperature of the coldest soot which glows, in kelvins. Read by the black body only. */
				float coldestTemperature{950.0F};
				/** @brief The temperature of the hottest soot, in kelvins. Read by the black body only: an artist's ramp is used whole. */
				float hottestTemperature{1750.0F};
			};

			/** @brief The range of the ramp a volume uses, in heats. */
			struct EMEN_API HeatRange
			{
				float coldest{0.0F};
				float hottest{1.0F};
			};

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			AbstractCombustionVolume (const AbstractCombustionVolume & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			AbstractCombustionVolume (AbstractCombustionVolume && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return AbstractCombustionVolume &
			 */
			AbstractCombustionVolume & operator= (const AbstractCombustionVolume & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return AbstractCombustionVolume &
			 */
			AbstractCombustionVolume & operator= (AbstractCombustionVolume && copy) noexcept = delete;

			/**
			 * @brief Destructs the combustion volume.
			 */
			~AbstractCombustionVolume () override;

			/** @copydoc EmEn::Scenes::Component::AbstractMediumVolume::family() const */
			[[nodiscard]]
			Family
			family () const noexcept final
			{
				return Family::Combustion;
			}

			/**
			 * @brief Returns whether a scene draws what burns: the setting `Core/Graphics/PostProcessing/Combustion/Enabled`.
			 * @note An application asks it to fall back on its sprites.
			 * @param scene A reference to the scene.
			 * @return bool
			 */
			[[nodiscard]]
			static bool isDrawn (const Scene & scene) noexcept;

			/**
			 * @brief Returns whether an emission can be given to a volume (setEmission()).
			 * @param emission A reference to the emission.
			 * @return bool
			 */
			[[nodiscard]]
			static bool isEmissionValid (const Emission & emission) noexcept;

			/**
			 * @brief Changes what the volume emits [LOGIC THREAD].
			 * @param emission A reference to the emission.
			 * @return bool False (traced), and nothing changed, on a value that is not finite, a negative power, a contrast out of
			 * [0, 4], or temperatures out of the black body's ramp or in the wrong order.
			 */
			bool setEmission (const Emission & emission) noexcept;

			/**
			 * @brief Changes the luminous power alone [LOGIC THREAD]: a fire which dies.
			 * @param lumens The mean luminous power, in lumens.
			 * @return bool False (traced), and nothing changed, on a value that is not finite or negative.
			 */
			bool setLuminousPower (float lumens) noexcept;

			/**
			 * @brief Returns what the volume emits [LOGIC THREAD].
			 * @return const Emission &
			 */
			[[nodiscard]]
			const Emission &
			emission () const noexcept
			{
				return m_emission;
			}

			/**
			 * @brief Gives the volume an artist's ramp [LOGIC THREAD]. It may still be loading: the black body burns meanwhile.
			 * @param ramp A reference to the ramp smart pointer, null for the black body.
			 */
			void setRamp (const std::shared_ptr< Graphics::EmissionRampResource > & ramp) noexcept;

			/**
			 * @brief Returns the artist's ramp [LOGIC THREAD].
			 * @return const std::shared_ptr< Graphics::EmissionRampResource > & Null for the black body.
			 */
			[[nodiscard]]
			const std::shared_ptr< Graphics::EmissionRampResource > &
			ramp () const noexcept
			{
				return m_ramp;
			}

			/**
			 * @brief Gives the volume its companion light [LOGIC THREAD]: from now on its power and its colour are the volume's.
			 * @param light A reference to the light smart pointer, null to let the current one go, as it is.
			 */
			void linkLight (const std::shared_ptr< PointLight > & light) noexcept;

			/**
			 * @brief Returns the companion light [LOGIC THREAD].
			 * @return std::shared_ptr< PointLight > Null when there is none, or when it is gone.
			 */
			[[nodiscard]]
			std::shared_ptr< PointLight >
			linkedLight () const noexcept
			{
				return m_light.lock();
			}

		protected:

			/**
			 * @brief Constructs the common part of a combustion volume.
			 * @param componentName A reference to a string.
			 * @param parentEntity A reference to the parent entity.
			 * @param halfExtents The half extents of the unscaled box, in metres.
			 * @param emission A reference to the initial emission; a refused one (setEmission()) leaves the default.
			 */
			AbstractCombustionVolume (const std::string & componentName, const AbstractEntity & parentEntity, const Base::Math::Vector< 3, float > & halfExtents, const Emission & emission) noexcept;

			/**
			 * @brief Returns the artist's ramp once it is loaded, null until then and for the black body.
			 * @return std::shared_ptr< Graphics::EmissionRampResource >
			 */
			[[nodiscard]]
			std::shared_ptr< Graphics::EmissionRampResource > loadedRamp () const noexcept;

			/**
			 * @brief Returns the ramp of a resource, the black body's for a null one.
			 * @param resource A pointer to the resource, loaded.
			 * @return const Base::PixelFactory::EmissionRamp &
			 */
			[[nodiscard]]
			static const Base::PixelFactory::EmissionRamp & rampOf (const Graphics::EmissionRampResource * resource) noexcept;

			/**
			 * @brief Returns the part of a ramp the volume uses.
			 * @param isBlackBody Whether the ramp is the black body.
			 * @return HeatRange
			 */
			[[nodiscard]]
			HeatRange heatRange (bool isBlackBody) const noexcept;

			/**
			 * @brief Gives the companion light what the volume gives off now.
			 * @param share The power of this moment over the mean one.
			 * @param hue The hue of the whole volume, in linear sRGB.
			 */
			void driveLight (float share, const Base::Math::Vector< 3, float > & hue) const noexcept;

			/**
			 * @brief Returns how many times what the volume emits was changed: what is derived from it is due again.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			emissionRevision () const noexcept
			{
				return m_emissionRevision;
			}

		private:

			Emission m_emission;
			std::shared_ptr< Graphics::EmissionRampResource > m_ramp;
			std::weak_ptr< PointLight > m_light;
			uint32_t m_emissionRevision{0};
	};
}
