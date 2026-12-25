/*
 * src/Scenes/Component/SpotLight.hpp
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
#include <cmath>
#include <cstdint>
#include <memory>
#include <sstream>
#include <string>

/* Local inclusions for usages. */
#include "Graphics/Photometry.hpp"
#include "Hash/FNV1a.hpp"
#include "Math/Base.hpp"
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
	 * @brief Defines a scene spotlight like an electrical light torch.
	 * @extends EmEn::Scenes::Component::AbstractLightEmitter The base class for each light type.
	 */
	class EMEN_API SpotLight final : public AbstractLightEmitter
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"SpotLight"};

			/**
			 * @brief Constructs a spotlight.
			 * @param componentName A reference to a string.
			 * @param parentEntity A reference to the parent entity.
			 */
			SpotLight (const std::string & componentName, const AbstractEntity & parentEntity) noexcept
				: AbstractLightEmitter{componentName, parentEntity, 0}
			{
				this->setConeAngles(30.0F, 35.0F);
			}

			/**
			 * @brief Constructs a spotlight.
			 * @param componentName A reference to a string.
			 * @param parentEntity A reference to the parent entity.
			 * @param shadowMapResolution Enable the shadow map by specifying the resolution. Default, no shadow map.
			 */
			SpotLight (const std::string & componentName, const AbstractEntity & parentEntity, uint32_t shadowMapResolution) noexcept
				: AbstractLightEmitter{componentName, parentEntity, shadowMapResolution}
			{
				this->setConeAngles(30.0F, 35.0F);
			}

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			SpotLight (const SpotLight & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			SpotLight (SpotLight && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return SpotLight &
			 */
			SpotLight & operator= (const SpotLight & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return SpotLight &
			 */
			SpotLight & operator= (SpotLight && copy) noexcept = delete;

			/**
			 * @brief Destructs a spotlight.
			 */
			~SpotLight () override = default;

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
			 * @brief Set the radius of the light area.
			 * @param radius The radius of the light area.
			 */
			void setRadius (float radius) noexcept;

			/**
			 * @brief Sets the inner and the outer angles of the light cone.
			 * @param innerAngle The inner angle in degree of the cone where light is 100%.
			 * @param outerAngle The outer angle in degree of the cone until the light is off.
			 */
			void setConeAngles (float innerAngle, float outerAngle = 0.0F) noexcept;

			/**
			 * @brief Sets the luminous power of the light, in lumens.
			 * @note THE authoring unit for a lamp. Converted to the luminous intensity the GPU
			 * needs by spreading the power over the CONE only (`lm / 2pi(1 - cos(outer))`), so a
			 * narrower beam is brighter for the same wattage: a 100 lm flashlight with a 20 degree
			 * beam yields ~1047 cd.
			 * @warning Depends on the OUTER cone angle: call setConeAngles() FIRST, or re-call this
			 * afterwards. Changing the cone later does not re-derive the intensity — a real lamp
			 * does not gain power when you narrow its reflector, but its beam does get brighter,
			 * and only the author can say which of the two they meant.
			 * @param lumens The luminous power, in lumens.
			 */
			void
			setLuminousPower (float lumens) noexcept
			{
				if ( !this->acceptsFinite("setLuminousPower", lumens) )
				{
					return;
				}

				this->setIntensity(Graphics::Photometry::candelaFromSpotLumens(lumens, m_outerAngle));
			}

			/**
			 * @brief Returns the radius of the light area.
			 * @return float
			 */
			[[nodiscard]]
			float
			radius () const noexcept
			{
				return m_radius;
			}

			/**
			 * @brief Returns the inner angle in degree of the cone where light is 100%.
			 * @return float
			 */
			[[nodiscard]]
			float
			innerAngle () const noexcept
			{
				return m_innerAngle;
			}

			/**
			 * @brief Returns the outer angle in degree of the cone until the light is off.
			 * @return float
			 */
			[[nodiscard]]
			float
			outerAngle () const noexcept
			{
				return m_outerAngle;
			}

			/** @brief Offsets (in floats) of the uniform block, published per render state (AbstractLightEmitter::publishedBlock()):
			 * public for the readers that consume the published block directly (Graphics::DeferredLightResolve). */
			static constexpr auto ColorOffset{0UL};
			static constexpr auto PositionOffset{4UL};
			static constexpr auto DirectionOffset{8UL};
			static constexpr auto IntensityOffset{12UL};
			static constexpr auto RadiusOffset{13UL};
			static constexpr auto InnerCosAngleOffset{14UL};
			static constexpr auto OuterCosAngleOffset{15UL};
			static constexpr auto LightMatrixOffset{16UL};
			static constexpr auto PCFRadiusOffset{32UL};
			static constexpr auto ShadowBiasOffset{33UL};
			static constexpr auto ColorProjectionIndexOffset{34UL};
			static constexpr auto ColorProjectionBoostOffset{35UL};

		private:

			/** @copydoc EmEn::Animations::AnimatableInterface::playAnimation() */
			bool playAnimation (uint8_t animationID, const Base::Variant & value, size_t cycle) noexcept override;

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::createShadowDescriptorSet() */
			bool createShadowDescriptorSet (Scene & scene) noexcept override;

			/**
			 * @brief Computes and writes the light space matrix into the UBO buffer.
			 */
			void updateLightSpaceMatrix () noexcept;

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::onColorProjectionChanged()
			 * @note The projection is addressed by the light-space matrix, which a light without a shadow nor a projection does not keep. */
			void onColorProjectionChanged () noexcept override;

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::getFovOrNear() */
			[[nodiscard]]
			float
			getFovOrNear () const noexcept override
			{
				/* NOTE: A spotlight returns the field of view in degrees. */
				return Base::Math::Degree(2.0F * Base::Math::Radian(m_outerAngle));
			}

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::getDistanceOrFar() */
			[[nodiscard]]
			float
			getDistanceOrFar () const noexcept override
			{
				/* NOTE: A spotlight returns the distance. */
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
			void
			onColorChange (const Base::Math::Vector< 3, float > & chromaticity) noexcept override
			{
				m_buffer[ColorOffset+0] = chromaticity[Base::Math::X];
				m_buffer[ColorOffset+1] = chromaticity[Base::Math::Y];
				m_buffer[ColorOffset+2] = chromaticity[Base::Math::Z];
			}

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::onIntensityChange() */
			void
			onIntensityChange (float intensity) noexcept override
			{
				m_buffer[IntensityOffset] = intensity;
			}

			/**
			 * @brief STL streams printable object.
			 * @param out A reference to the stream output.
			 * @param obj A reference to the object to print.
			 * @return std::ostream &
			 */
			friend EMEN_API std::ostream & operator<< (std::ostream & out, const SpotLight & obj);

			/* Uniform buffer object offset to write data (std140 layout).
			 * Layer 0 (base):
			 *   vec4 Color: floats 0-3
			 *   vec4 Position: floats 4-7
			 *   vec4 Direction: floats 8-11
			 *   float Intensity: float 12
			 *   float Radius: float 13
			 *   float InnerCosAngle: float 14
			 *   float OuterCosAngle: float 15
			 * Layer 1 (color projection / shadow):
			 *   mat4 ViewProjectionMatrix: floats 16-31
			 * Layer 2 (shadow):
			 *   float PCFRadius: float 32
			 *   float ShadowBias: float 33
			 *   float padding: floats 34-35
			 */

			std::shared_ptr< Graphics::RenderTarget::Abstract > m_shadowMap; /* NOTE: std::shared_ptr< Graphics::RenderTarget::ShadowMap< Graphics::ViewMatrices2DUBO > > */
			std::unique_ptr< Vulkan::DescriptorSet > m_shadowDescriptorSet;
			float m_radius{DefaultRadius};
			float m_innerAngle{DefaultInnerAngle};
			float m_outerAngle{DefaultOuterAngle};
			float m_PCFRadius{4.0F}; /**< PCF filter radius in normalized texture coordinates. */
			float m_shadowBias{0.005F}; /**< Shadow bias to prevent shadow acne. */
			std::array< float, 4 + 4 + 4 + 4 + 16 + 4 > m_buffer{
				/* Light color. */
				/* The emitted chromaticity (unit luminance), never the authored colour: AbstractLightEmitter::setColor(). */
				this->emissionChromaticity()[Base::Math::X], this->emissionChromaticity()[Base::Math::Y], this->emissionChromaticity()[Base::Math::Z], 1.0F,
				/* Light position (Spot) */
				0.0F, 0.0F, 0.0F, 1.0F, // NOTE: Put W to zero and the light will follows the camera.
				/* Light direction (Spot). */
				0.0F, 1.0F, 0.0F, 0.0F,
				/* Light properties. */
				this->intensity(), m_radius, std::cos(Base::Math::Radian(m_innerAngle)), std::cos(Base::Math::Radian(m_outerAngle)),
				/* Light matrix. */
				1.0F, 0.0F, 0.0F, 0.0F,
				0.0F, 1.0F, 0.0F, 0.0F,
				0.0F, 0.0F, 1.0F, 0.0F,
				0.0F, 0.0F, 0.0F, 1.0F,
				/* Shadow properties. */
				m_PCFRadius, m_shadowBias, 0.0F, 0.0F
			};
	};

	/**
	 * @brief Stringifies the object.
	 * @param obj A reference to the object to print.
	 * @return std::string
	 */
	inline
	std::string
	to_string (const SpotLight & obj) noexcept
	{
		std::stringstream output;

		output << obj;

		return output.str();
	}
}
