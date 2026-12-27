/*
 * src/Scenes/Component/DirectionalLight.hpp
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
#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
#include <memory>
#include <optional>
#include <sstream>
#include <string>

/* Local inclusions for inheritances. */
#include "AbstractLightEmitter.hpp"

/* Local inclusions for usages. */
#include "Constants.hpp"
#include "Graphics/ViewMatricesCascadedUBO.hpp"
#include "Hash/FNV1a.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Matrix.hpp"
#include "Math/Vector.hpp"
#include "Scenes/SeaLight.hpp"
#include "Vulkan/DescriptorSet.hpp"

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
	 * @brief Defines a scene directional light like the sun.
	 * @extends EmEn::Scenes::Component::AbstractLightEmitter The base class for each light type.
	 */
	class EMEN_API DirectionalLight final : public AbstractLightEmitter
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"DirectionalLight"};

			/**
			 * @brief Constructs a directional light without shadow mapping.
			 * @param componentName A reference to a string.
			 * @param parentEntity A reference to the parent entity.
			 */
			DirectionalLight (const std::string & componentName, const AbstractEntity & parentEntity) noexcept
				: AbstractLightEmitter{componentName, parentEntity, 0}
			{

			}

			/**
			 * @brief Constructs a directional light with classic shadow mapping.
			 * @note Uses a fixed orthographic projection covering a square area centered on the light.
			 * @param componentName A reference to a string.
			 * @param parentEntity A reference to the parent entity.
			 * @param shadowMapResolution The shadow map resolution in pixels.
			 * @param coverageSize The coverage HALF-extent in world units: the shadow box spans
			 * [-coverageSize, +coverageSize] on both axes, so the covered area is
			 * (2 × coverageSize)² — a value of 60 covers 120 × 120 m, NOT 60 × 60. Texel density is
			 * therefore (2 × coverageSize) / resolution. The box is centered on the WORLD ORIGIN,
			 * not on the light and not on the camera; beyond it there is no shadow information at
			 * all (fragments read as lit, by design — see docs/shadow-mapping.md).
			 */
			DirectionalLight (const std::string & componentName, const AbstractEntity & parentEntity, uint32_t shadowMapResolution, float coverageSize) noexcept
				: AbstractLightEmitter{componentName, parentEntity, shadowMapResolution},
				m_coverageSize{coverageSize}
			{

			}

			/**
			 * @brief Constructs a directional light with Cascaded Shadow Mapping (CSM).
			 * @note A resolution of 0 gives a light without a shadow map, which lights like the one of the classic constructor.
			 * @note CSM automatically derives coverage from the main camera frustum.
			 *	   Each cascade covers a portion of the view frustum, providing higher
			 *	   shadow resolution near the camera and lower resolution far away.
			 * @param componentName A reference to a string.
			 * @param parentEntity A reference to the parent entity.
			 * @param shadowMapResolution The shadow map resolution in pixels (per cascade).
			 * @param cascadeCount The number of cascades (1-4).
			 * @param lambda The split factor (0 = linear, 1 = logarithmic, 0.5 = balanced). Default is 0.5.
			 * @param csmScale The zoom scale for CSM coverage (1.0 = full frustum, 2.0 = zoom x2, 4.0 = zoom x4). Default is 1.0.
			 */
			DirectionalLight (const std::string & componentName, const AbstractEntity & parentEntity, uint32_t shadowMapResolution, uint32_t cascadeCount, float lambda, float csmScale = 1.0F) noexcept
				: AbstractLightEmitter{componentName, parentEntity, shadowMapResolution},
				m_lambda{std::clamp(lambda, 0.0F, 1.0F)},
				m_cascadeCount{std::clamp(cascadeCount, 1U, Graphics::MaxCascadeCount)},
				m_CSMScale{std::max(csmScale, 0.01F)},
				m_usesCSM{true}
			{

			}

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			DirectionalLight (const DirectionalLight & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			DirectionalLight (DirectionalLight && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return DirectionalLight &
			 */
			DirectionalLight & operator= (const DirectionalLight & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return DirectionalLight &
			 */
			DirectionalLight & operator= (DirectionalLight && copy) noexcept = delete;

			/**
			 * @brief Destructs a directional light.
			 */
			~DirectionalLight () override = default;

			/** @copydoc EmEn::Scenes::Component::Abstract::getComponentType() */
			[[nodiscard]]
			const char *
			getComponentType () const noexcept override
			{
				return ClassId;
			}

			/**
			 * @brief Sets the illuminance the light casts on a surface facing it, in lux.
			 * @note THE authoring unit for a sun or a moon: the source is at a constant (infinite)
			 * distance, so there is no falloff to integrate and the illuminance IS the intensity.
			 * Reference values: direct sunlight 100 000 lx, overcast daylight 10 000 lx, full moon
			 * 0.25 lx (see Graphics::Photometry).
			 * @param lux The illuminance, in lux.
			 */
			void
			setIlluminance (float lux) noexcept
			{
				if ( !this->acceptsFinite("setIlluminance", lux) )
				{
					return;
				}

				this->setIntensity(lux);
			}

			/**
			 * @brief Returns the illuminance the light casts on a surface facing it, in lux.
			 * @return float
			 */
			[[nodiscard]]
			float
			illuminance () const noexcept
			{
				return this->intensity();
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
			bool
			touch (const Base::Math::Vector< 3, float > & /*position*/) const noexcept override
			{
				return true;
			}

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::touch(const Base::Math::Space3D::Sphere< float > &, uint32_t) const */
			[[nodiscard]]
			bool
			touch (const Base::Math::Space3D::Sphere< float > & /*target*/, uint32_t /*readStateIndex*/) const noexcept override
			{
				return true;
			}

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
			 * @brief Sets the light direction from the coordinate direction instead of the position to origin.
			 * @param state The state.
			 */
			void
			useDirectionVector (bool state) noexcept
			{
				m_useDirectionVector = state;
			}

			/**
			 * @brief Returns whether the light direction is using the coordinate direction instead of the position to origin.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isUsingDirectionVector () const noexcept
			{
				return m_useDirectionVector;
			}

			/**
			 * @brief Resolves the light emission direction from world coordinates, in world space.
			 * @note The frame's forward axis in direction-vector mode; the normalised vector from the
			 * position to the origin otherwise — falling back to the forward axis for a position AT the
			 * origin, which has no such direction (normalising it would write NaN into the light buffer).
			 * @param worldCoordinates A reference to the world coordinates of the light.
			 * @return Base::Math::Vector< 3, float >
			 */
			[[nodiscard]]
			Base::Math::Vector< 3, float > resolveDirection (const Base::Math::CartesianFrame< float > & worldCoordinates) const noexcept;

			/**
			 * @brief Returns the current light emission direction in world space.
			 * @note Resolved from the world coordinates of the entity (resolveDirection()), so it is right as soon as the light exists,
			 * before its first update. For the thread that owns the scene's logic state, like getWorldCoordinates().
			 * @return Base::Math::Vector< 3, float >
			 */
			[[nodiscard]]
			Base::Math::Vector< 3, float >
			direction () const noexcept
			{
				return this->resolveDirection(this->getWorldCoordinates());
			}

			/**
			 * @brief Returns whether this light uses Cascaded Shadow Maps.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			usesCSM () const noexcept
			{
				return m_usesCSM;
			}

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::shadowMapFollowsTheView() const noexcept */
			[[nodiscard]]
			bool
			shadowMapFollowsTheView () const noexcept override
			{
				return m_usesCSM;
			}

			/**
			 * @brief Returns the number of cascades.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			cascadeCount () const noexcept
			{
				return m_cascadeCount;
			}

			/**
			 * @brief Returns the lambda value for cascade split calculation.
			 * @return float
			 */
			[[nodiscard]]
			float
			cascadeLambda () const noexcept
			{
				return m_lambda;
			}

			/**
			 * @brief Returns the coverage size for classic shadow mapping.
			 * @return float The coverage size in world units (0 = CSM mode).
			 */
			[[nodiscard]]
			float
			coverageSize () const noexcept
			{
				return m_coverageSize;
			}

			/**
			 * @brief Sets the coverage size for classic shadow mapping.
			 * @note This has no effect when using CSM (coverage is derived from camera frustum).
			 * @param size The coverage size in world units.
			 */
			void
			setCoverageSize (float size) noexcept
			{
				if ( !this->acceptsFinite("setCoverageSize", size) )
				{
					return;
				}

				m_coverageSize = std::max(0.0F, size);
			}

			/**
			 * @brief Sets the cascade count (only effective when using CSM).
			 * @param count The number of cascades (1-4).
			 */
			void
			setCascadeCount (uint32_t count) noexcept
			{
				m_cascadeCount = std::clamp(count, 1U, Graphics::MaxCascadeCount);
			}

			/**
			 * @brief Sets the cascade lambda value (only effective when using CSM).
			 * @param lambda The lambda value (0 = linear, 1 = logarithmic).
			 */
			void
			setCascadeLambda (float lambda) noexcept
			{
				if ( !this->acceptsFinite("setCascadeLambda", lambda) )
				{
					return;
				}

				m_lambda = std::clamp(lambda, 0.0F, 1.0F);
			}

			/**
			 * @brief Updates the cascade matrices based on the camera frustum.
			 * @note This should be called every frame when CSM is enabled.
			 * @param cameraFrustumCorners Array of 8 corners of the camera frustum in world space.
			 * @param nearPlane The camera near plane distance.
			 * @param farPlane The camera far plane distance.
			 */
			void updateCascades (const std::array< Base::Math::Vector< 3, float >, 8 > & cameraFrustumCorners, float nearPlane, float farPlane) noexcept;

			/**
			 * @brief Points this light at the scene's cloud Beer shadow map, centred on the camera [LOGIC THREAD].
			 * @note The map is seen along THIS light: world → (u, v) over a square of `coverage` metres
			 * around the camera, snapped to its texels so it does not shimmer as the camera moves, and
			 * the depth along the light measured from the camera's plane (a small range, which is what
			 * lets a half float carry it). The same matrix reaches the lit shaders through the light
			 * block and the map's own render pass through cloudShadowMatrix() — one frame, one matrix.
			 * Called every tick by Scene::updateCloudShadows(); an unchanged frame publishes nothing.
			 * @param bindlessIndex The map's slot in the scene's bindless 2D array.
			 * @param cameraPosition The camera world position.
			 * @param coverage The side of the map, in metres.
			 * @param resolution The side of the map, in texels.
			 */
			void updateCloudShadow (uint32_t bindlessIndex, const Base::Math::Vector< 3, float > & cameraPosition, float coverage, uint32_t resolution) noexcept;

			/**
			 * @brief Stops this light from reading a cloud shadow map [LOGIC THREAD].
			 */
			void disableCloudShadow () noexcept;

			/**
			 * @brief Returns whether the light currently reads a cloud shadow map [LOGIC THREAD].
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasCloudShadow () const noexcept
			{
				return m_cloudShadowIndex != NoCloudShadow;
			}

			/**
			 * @brief Returns the cloud shadow matrix the frame was published with [RENDER THREAD].
			 * @param readStateIndex The render state slot latched by the frame.
			 * @return Base::Math::Matrix< 4, float >
			 */
			[[nodiscard]]
			Base::Math::Matrix< 4, float > cloudShadowMatrix (uint32_t readStateIndex) const noexcept;

			/**
			 * @brief Returns the cloud shadow bindless slot the frame was published with, or NoCloudShadow [RENDER THREAD].
			 * @param readStateIndex The render state slot latched by the frame.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t cloudShadowIndex (uint32_t readStateIndex) const noexcept;

			/** @brief The cloud shadow slot of a light that reads none. */
			static constexpr uint32_t NoCloudShadow{0xFFFFFFFFU};

			/**
			 * @brief Returns what the sea's water takes from this light, as the frame was published with it: the
			 * attenuation per metre of path per channel (1/m), then the sea level (m) [RENDER THREAD].
			 * @param readStateIndex The render state slot latched by the frame.
			 * @return std::optional< std::array< float, 4 > > Nothing for a light that carries no sea.
			 */
			[[nodiscard]]
			std::optional< std::array< float, 4 > > publishedSeaWater (uint32_t readStateIndex) const noexcept;

			/**
			 * @brief Makes this light carry how the scene's sea lets it through [LOGIC THREAD].
			 * @note Called every tick by Scene::updateSeaLight(); an unchanged value publishes nothing.
			 * @param seaLight The sea, as the light's block carries it. A disabled one is the light of a scene without a sea.
			 */
			void updateSeaLight (const SeaLight & seaLight) noexcept;

			/**
			 * @brief Returns how the scene's sea lets this light through [LOGIC THREAD].
			 * @return const SeaLight &
			 */
			[[nodiscard]]
			const SeaLight &
			seaLight () const noexcept
			{
				return m_seaLight;
			}

			/** @brief The emission of a directional light as one render state slot published it. */
			struct PublishedEmission
			{
				/** @brief The emitted chromaticity (unit luminance), as the block carries it. */
				Base::Math::Vector< 3, float > chromaticity;
				/** @brief The direction the light rays travel (resolveDirection()). */
				Base::Math::Vector< 3, float > direction;
				/** @brief The intensity. */
				float intensity{0.0F};
			};

			/**
			 * @brief Returns the emission the frame was published with [RENDER THREAD].
			 * @note Written at every publication, a light that is off included, while the published block follows the
			 * generation (AbstractLightEmitter::requestVideoMemoryUpdate(): nothing while the light is off). The RT light
			 * buffer reads it (LightSet::updateVideoMemory()).
			 * @pre readStateIndex < RenderStateSlotCount.
			 * @param readStateIndex The render state slot latched by the frame.
			 * @return const PublishedEmission &
			 */
			[[nodiscard]]
			const PublishedEmission &
			publishedEmission (uint32_t readStateIndex) const noexcept
			{
				return *std::next(m_publishedEmissions.begin(), readStateIndex);
			}

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::publishStateForRendering(uint32_t) */
			void publishStateForRendering (uint32_t writeStateIndex) noexcept override;

		private:

			/** @copydoc EmEn::Animations::AnimatableInterface::playAnimation() */
			bool playAnimation (uint8_t animationID, const Base::Variant & value, size_t cycle) noexcept override;

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::createShadowDescriptorSet() */
			bool createShadowDescriptorSet (Scene & scene) noexcept override;

			/**
			 * @brief Computes and writes the light space matrix into the UBO buffer: the classic shadow map's, which the colour
			 * projection uses too.
			 * @pre The light is not cascaded: it has no coverage, and its matrix would not be finite.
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
				/* NOTE: A directional light returns the near value. */
				return 0.0F;
			}

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::getDistanceOrFar() */
			[[nodiscard]]
			float
			getDistanceOrFar () const noexcept override
			{
				/* NOTE: For classic shadow map, we need the far plane at coverage * 2.
				 * The camera is positioned at coverage distance from origin, so
				 * far = coverage * 2 means the frustum extends coverage units past origin,
				 * creating a symmetric depth range around the scene center.
				 *
				 * For CSM, this value is not used since matrices are computed in updateCascades()
				 * from the camera frustum. Return 1.0 as a dummy value. */
				return m_usesCSM ? 1.0F : m_coverageSize * 2.0F;
			}

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::isOrthographicProjection() */
			[[nodiscard]]
			bool
			isOrthographicProjection () const noexcept override
			{
				return true;
			}

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::writeUniformBlock(float *) */
			void writeUniformBlock (float * destination) noexcept override;

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::onColorChange() */
			void onColorChange (const Base::Math::Vector< 3, float > & chromaticity) noexcept override;

			/** @copydoc EmEn::Scenes::Component::AbstractLightEmitter::onIntensityChange() */
			void onIntensityChange (float intensity) noexcept override;

			/**
			 * @brief Sets the light direction into the buffer.
			 * @param worldCoordinates A reference to a cartesian frame for the light location.
			 */
			void setDirection (const Base::Math::CartesianFrame< float > & worldCoordinates) noexcept;

			/**
			 * @brief STL streams printable object.
			 * @param out A reference to the stream output.
			 * @param obj A reference to the object to print.
			 * @return std::ostream &
			 */
			friend EMEN_API std::ostream & operator<< (std::ostream & out, const DirectionalLight & obj);

			/* The offsets of the uniform block, in floats (std140): ONE layout for every directional light, the one
			 * Saphir::LightGenerator::getUniformBlock() declares in every directional pass.
			 *   vec4 color: 0-3
			 *   vec4 direction: 4-7
			 *   float intensity: 8, colour projection index: 9 (bit pattern), colour projection boost: 10
			 *   mat4 viewProjectionMatrix: 12-27 (the classic shadow map and the colour projection)
			 *   float PCFRadius: 28, shadow bias: 29, cascade count: 30 (0 without cascades)
			 *   mat4 cloudShadowMatrix: 32-47
			 *   float cloudShadowIndex: 48 (bit pattern)
			 *   vec4[7] the sea's light: 52-79 (writeUniformBlock())
			 *   mat4[4] cascadeViewProjectionMatrices: 80-143
			 *   vec4 cascadeSplitDistances: 144-147 */
			static constexpr auto ColorOffset{0UL};
			static constexpr auto DirectionOffset{4UL};
			static constexpr auto IntensityOffset{8UL};
			static constexpr auto ColorProjectionIndexOffset{9UL};
			static constexpr auto ColorProjectionBoostOffset{10UL};
			static constexpr auto LightMatrixOffset{12UL};
			static constexpr auto PCFRadiusOffset{28UL};
			static constexpr auto ShadowBiasOffset{29UL};
			static constexpr auto CascadeCountOffset{30UL};
			static constexpr auto CloudShadowMatrixOffset{32UL};
			static constexpr auto CloudShadowIndexOffset{48UL};
			static constexpr auto SeaLightOffset{52UL};
			static constexpr auto SeaLightElementCount{28UL};
			static constexpr auto CascadeMatricesOffset{80UL};
			static constexpr auto CascadeSplitDistancesOffset{CascadeMatricesOffset + (Graphics::MaxCascadeCount * 16UL)};
			static constexpr auto BufferSize{CascadeSplitDistancesOffset + 4UL};

			static_assert(SeaLightOffset + SeaLightElementCount == CascadeMatricesOffset, "The cascades follow the sea's light.");
			static_assert(Graphics::MaxCascadeCount == 4, "The split distances are ONE vec4: more cascades need another member in the block.");
			static_assert(BufferSize == AbstractLightEmitter::MaxUniformBlockElementCount, "The directional block is the largest light block: keep MaxUniformBlockElementCount on it.");

			std::shared_ptr< Graphics::RenderTarget::Abstract > m_shadowMap; /* NOTE: std::shared_ptr< Graphics::RenderTarget::ShadowMap< Graphics::ViewMatrices2DUBO > > */
			std::unique_ptr< Vulkan::DescriptorSet > m_shadowDescriptorSet;
			float m_coverageSize{0.0F}; /**< Coverage size in world units for classic shadow map. Unused in CSM mode. */
			float m_PCFRadius{1.0F}; /**< PCF filter radius in normalized texture coordinates. */
			float m_shadowBias{0.005F}; /**< Shadow bias to prevent shadow acne. */
			float m_lambda{Graphics::DefaultCascadeLambda};
			uint32_t m_cascadeCount{Graphics::MaxCascadeCount};
			float m_CSMScale{1.0F};
			/** @brief The uniform block as the setters and updateCascades() leave it: the ONE copy the light publishes. LOGIC THREAD. */
			std::array< float, BufferSize > m_buffer{
				/* Light color. */
				/* The emitted chromaticity (unit luminance), never the authored colour: AbstractLightEmitter::setColor(). */
				this->emissionChromaticity()[Base::Math::X], this->emissionChromaticity()[Base::Math::Y], this->emissionChromaticity()[Base::Math::Z], 1.0F,
				/* Light direction (Directional). */
				0.0F, 1.0F, 0.0F, 0.0F,
				/* Light properties. */
				this->intensity(), 0.0F, 0.0F, 0.0F,
				/* Light matrix. */
				1.0F, 0.0F, 0.0F, 0.0F,
				0.0F, 1.0F, 0.0F, 0.0F,
				0.0F, 0.0F, 1.0F, 0.0F,
				0.0F, 0.0F, 0.0F, 1.0F,
				/* Shadow properties (the cascade count: updateCascades()). */
				m_PCFRadius, m_shadowBias, 0.0F, 0.0F,
				/* Cloud shadow matrix (identity) and slot (none) — written by writeUniformBlock(). */
				1.0F, 0.0F, 0.0F, 0.0F,
				0.0F, 1.0F, 0.0F, 0.0F,
				0.0F, 0.0F, 1.0F, 0.0F,
				0.0F, 0.0F, 0.0F, 1.0F,
				0.0F, 0.0F, 0.0F, 0.0F
				/* The sea's light (none), written by writeUniformBlock(), then the cascades (none), written by
				 * updateCascades(): the zeros that follow. */
			};
			/** @brief The cloud shadow matrix, world -> (u, v, depth along the light), column-major. LOGIC THREAD. */
			std::array< float, 16 > m_cloudShadowMatrix{1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F};
			/** @brief The emission published per render state slot: written by publishStateForRendering() (logic thread),
			 * read by publishedEmission() (render thread, the slot latched by the frame). */
			std::array< PublishedEmission, RenderStateSlotCount > m_publishedEmissions{};
			/** @brief How the scene's sea lets this light through. LOGIC THREAD. */
			SeaLight m_seaLight{};
			uint32_t m_cloudShadowIndex{NoCloudShadow};
			bool m_useDirectionVector{false};
			bool m_usesCSM{false};
	};

	/**
	 * @brief Stringifies the object.
	 * @param obj A reference to the object to print.
	 * @return std::string
	 */
	inline
	std::string
	to_string (const DirectionalLight & obj) noexcept
	{
		std::stringstream output;

		output << obj;

		return output.str();
	}
}
