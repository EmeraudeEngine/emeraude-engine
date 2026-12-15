/*
 * src/Scenes/Component/PointLight.hpp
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
#include <cstdint>
#include <memory>
#include <sstream>
#include <string>

/* Local inclusions for usages. */
#include "Graphics/Photometry.hpp"
#include "Hash/FNV1a.hpp"
#include "Math/Vector.hpp"
#include "SettingKeys.hpp"
#include "Vulkan/DescriptorSet.hpp"

/* Local inclusions for inheritances. */
#include "AbstractLightEmitter.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Graphics::RenderTarget
	{
		class Abstract;
	}

	namespace Scenes
	{
		class AbstractEntity;
	}
}

namespace EmEn::Scenes::Component
{
	/**
	 * @brief Defines a scene point light like a lamp bulb.
	 * @extends EmEn::Scenes::Component::AbstractLightEmitter The base class for each light type.
	 */
	class EMEN_API PointLight final : public AbstractLightEmitter
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"PointLight"};

			/**
			 * @brief Constructs a point light.
			 * @param componentName A reference to a string.
			 * @param parentEntity A reference to the parent entity.
			 */
			PointLight (const std::string & componentName, const AbstractEntity & parentEntity) noexcept
				: AbstractLightEmitter{componentName, parentEntity, 0}
			{

			}

			/**
			 * @brief Constructs a point light.
			 * @param componentName A reference to a string.
			 * @param parentEntity A reference to the parent entity.
			 * @param shadowMapResolution Enable the shadow map by specifying the resolution.
			 */
			PointLight (const std::string & componentName, const AbstractEntity & parentEntity, uint32_t shadowMapResolution) noexcept
				: AbstractLightEmitter{componentName, parentEntity, shadowMapResolution}
			{

			}

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			PointLight (const PointLight & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			PointLight (PointLight && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return PointLight &
			 */
			PointLight & operator= (const PointLight & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return PointLight &
			 */
			PointLight & operator= (PointLight && copy) noexcept = delete;

			/**
			 * @brief Destructs a point light.
			 */
			~PointLight () override = default;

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

			/** @copydoc EmEn::Scenes::Component::Abstract::move() */
			void move (const Base::Math::CartesianFrame< float > & worldCoordinates) noexcept override;

			/** @copydoc EmEn::Scenes::Component::Abstract::shouldBeRemoved() */
			[[nodiscard]]
			bool
			shouldBeRemoved () const noexcept override
			{
				return false;
			}

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::touch() */
			[[nodiscard]]
			bool touch (const Base::Math::Vector< 3, float > & position) const noexcept override;

			/**
			 * @copydoc EmEn::Scenes::Component::AbstractLightEmitter::touch(const Base::Math::Space3D::Sphere< float > &, uint32_t) const
			 * @note Sphere-vs-sphere against the instance world bounding sphere — NOT just its
			 * center point — so a large instance (e.g. a ground) is correctly lit by any light
			 * whose range overlaps it. Position AND radius come from the published block.
			 */
			[[nodiscard]]
			bool touch (const Base::Math::Space3D::Sphere< float > & target, uint32_t readStateIndex) const noexcept override;

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::createOnHardware() */
			[[nodiscard]]
			bool createOnHardware (Scene & scene) noexcept override;

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::destroyFromHardware() */
			void destroyFromHardware (Scene & scene) noexcept override;

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::shadowMap() */
			[[nodiscard]]
			std::shared_ptr< Graphics::RenderTarget::Abstract >
			shadowMap () const noexcept override
			{
				return m_shadowMap;
			}

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::descriptorSet() */
			[[nodiscard]]
			const Vulkan::DescriptorSet *
			descriptorSet (bool useShadowMap) const noexcept override;

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::hasShadowDescriptorSet() */
			[[nodiscard]]
			bool
			hasShadowDescriptorSet () const noexcept override
			{
				return m_shadowDescriptorSet != nullptr;
			}

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::usesCubemapColorProjection() */
			[[nodiscard]]
			bool
			usesCubemapColorProjection () const noexcept override
			{
				return true;
			}

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::getUniformBlock() */
			[[nodiscard]]
			Saphir::Declaration::UniformBlock getUniformBlock (uint32_t set, uint32_t binding, bool useShadow, bool useColorProjection) const noexcept override;

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::setPCFRadius(float) */
			void setPCFRadius (float radius) noexcept override;

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::PCFRadius() */
			[[nodiscard]]
			float
			PCFRadius () const noexcept override
			{
				return m_PCFRadius;
			}

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::setShadowBias(float) */
			void setShadowBias (float bias) noexcept override;

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::shadowBias() */
			[[nodiscard]]
			float
			shadowBias () const noexcept override
			{
				return m_shadowBias;
			}

			/**
			 * @brief Sets the luminous power of the light, in lumens.
			 * @note THE authoring unit for a bulb — that is what one is sold as. Converted to the
			 * luminous intensity the GPU needs by spreading the power over the whole sphere
			 * (`lm / 4pi`): an 800 lm household bulb is 63.7 cd in every direction.
			 * @param lumens The luminous power, in lumens.
			 */
			void
			setLuminousPower (float lumens) noexcept
			{
				if ( !this->acceptsFinite("setLuminousPower", lumens) )
				{
					return;
				}

				this->setIntensity(Graphics::Photometry::candelaFromPointLumens(lumens));
			}

			/**
			 * @brief Set the radius of light area.
			 * @param radius The radius of the light area.
			 */
			void setRadius (float radius) noexcept;

			/**
			 * @brief Returns the radius of light area.
			 * @return float
			 */
			[[nodiscard]]
			float
			radius () const noexcept
			{
				return m_radius;
			}

			/** @brief Offsets (in floats) of the uniform block, published per render state (AbstractLightEmitter::publishedBlock()):
			 * public for the readers that consume the published block directly (Graphics::DeferredLightResolve). */
			static constexpr auto ColorOffset{0UL};
			static constexpr auto PositionOffset{4UL};
			static constexpr auto IntensityOffset{8UL};
			static constexpr auto RadiusOffset{9UL};
			static constexpr auto PCFRadiusOffset{10UL};
			static constexpr auto ShadowBiasOffset{11UL};
			static constexpr auto ColorProjectionIndexOffset{12UL};
			static constexpr auto ColorProjectionFrameIndexOffset{13UL};
			static constexpr auto ColorProjectionBoostOffset{14UL};

		private:

			/** @copydoc EmEn::Animations::AnimatableInterface::playAnimation() */
			bool playAnimation (uint8_t animationID, const Base::Variant & value, size_t cycle) noexcept override;

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::onProcessLightLogics()
			 * @note The point light's own step: the frame index of an ANIMATED colour projection (a cube array). */
			void onProcessLightLogics (const Scene & scene) noexcept override;

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::createShadowDescriptorSet() */
			bool createShadowDescriptorSet (Scene & scene) noexcept override;

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::getFovOrNear() */
			[[nodiscard]]
			float
			getFovOrNear () const noexcept override
			{
				/* NOTE: A point light returns the field of view in degrees. */
				return 90.0F;
			}

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::getDistanceOrFar() */
			[[nodiscard]]
			float
			getDistanceOrFar () const noexcept override
			{
				/* NOTE: A point light returns the distance. */
				return m_radius > 0.0F ? m_radius : DefaultGraphicsShadowMappingViewDistance;
			}

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::isOrthographicProjection() */
			[[nodiscard]]
			bool
			isOrthographicProjection () const noexcept override
			{
				return false;
			}

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::writeUniformBlock(float *) */
			void writeUniformBlock (float * destination) noexcept override;

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::onColorChange() */
			void onColorChange (const Base::Math::Vector< 3, float > & chromaticity) noexcept override;

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::onIntensityChange() */
			void onIntensityChange (float intensity) noexcept override;

			/**
			 * @brief STL streams printable object.
			 * @param out A reference to the stream output.
			 * @param obj A reference to the object to print.
			 * @return std::ostream &
			 */
			friend EMEN_API std::ostream & operator<< (std::ostream & out, const PointLight & obj);

			/* Uniform buffer object offset to write data (std140 layout).
			 * vec4 Color: floats 0-3
			 * vec4 Position: floats 4-7
			 * float Intensity: float 8
			 * float Radius: float 9
			 * float PCFRadius: float 10
			 * float ShadowBias: float 11
			 */

			std::shared_ptr< Graphics::RenderTarget::Abstract > m_shadowMap; /* NOTE: std::shared_ptr< Graphics::RenderTarget::ShadowMap< Graphics::ViewMatrices3DUBO > > */
			std::unique_ptr< Vulkan::DescriptorSet > m_shadowDescriptorSet;
			float m_radius{DefaultRadius};
			float m_PCFRadius{1.0F}; /**< PCF filter radius in normalized texture coordinates. */
			float m_shadowBias{0.005F}; /**< Shadow bias to prevent shadow acne. */
			std::array< float, 4 + 4 + 4 + 4 > m_buffer{
				/* Light color. */
				/* The emitted chromaticity (unit luminance), never the authored colour: AbstractLightEmitter::setColor(). */
				this->emissionChromaticity()[Base::Math::X], this->emissionChromaticity()[Base::Math::Y], this->emissionChromaticity()[Base::Math::Z], 1.0F,
				/* Light position (Point) */
				0.0F, 0.0F, 0.0F, 1.0F, // NOTE: Put W to zero and the light will follows the camera.
				/* Light properties. */
				this->intensity(), m_radius, m_PCFRadius, m_shadowBias,
				/* Color projection index and padding. */
				0.0F, 0.0F, 0.0F, 0.0F
			};
	};

	/**
	 * @brief Stringifies the object.
	 * @param obj A reference to the object to print.
	 * @return std::string
	 */
	inline
	std::string
	to_string (const PointLight & obj) noexcept
	{
		std::stringstream output;

		output << obj;

		return output.str();
	}
}
