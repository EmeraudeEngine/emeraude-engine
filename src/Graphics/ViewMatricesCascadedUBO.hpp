/*
 * src/Graphics/ViewMatricesCascadedUBO.hpp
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
#include <iosfwd>
#include <memory>
#include <string>
#include <vector>

/* Local inclusions for inheritances. */
#include "ViewMatricesInterface.hpp"
#include "Constants.hpp"

/* Local inclusions for usages. */
#include "Graphics/Frustum.hpp"
#include "Graphics/Types.hpp"
#include "Math/Matrix.hpp"
#include "Math/Vector.hpp"

/* Forward declarations. */
namespace EmEn::Vulkan
{
	class DescriptorSet;
	class UniformBufferObject;
}

namespace EmEn::Graphics
{
	/** @brief Maximum number of shadow map cascades supported. */
	static constexpr uint32_t MaxCascadeCount{4};
	/** @brief Default lambda value for cascade split calculation (0.5 = balanced log/linear). */
	static constexpr float DefaultCascadeLambda{0.5F};

	/**
	 * @brief Specialization of view matrices for cascaded shadow map rendering.
	 * @extends EmEn::Graphics::ViewMatricesInterface
	 * @note This class manages multiple view-projection matrices for Cascaded Shadow Maps (CSM).
	 *	   Each cascade covers a different depth range of the camera frustum, providing
	 *	   higher shadow resolution near the camera and lower resolution far away.
	 */
	class EMEN_API ViewMatricesCascadedUBO final : public ViewMatricesInterface
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"ViewMatricesCascadedUBO"};

			/**
			 * @brief Creates cascaded view matrices.
			 * @param cascadeCount The number of cascades (1-4). Default is 4.
			 * @param lambda The split factor (0 = linear, 1 = logarithmic, 0.5 = balanced). Default is 0.5.
			 */
			explicit ViewMatricesCascadedUBO (uint32_t cascadeCount = MaxCascadeCount, float lambda = DefaultCascadeLambda) noexcept;

			/**
			 * @brief Destructs the cascaded view matrices.
			 */
			~ViewMatricesCascadedUBO () override;

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::asCascaded() const */
			[[nodiscard]]
			const ViewMatricesCascadedUBO *
			asCascaded () const noexcept override
			{
				return this;
			}

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			ViewMatricesCascadedUBO (const ViewMatricesCascadedUBO & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			ViewMatricesCascadedUBO (ViewMatricesCascadedUBO && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return ViewMatricesCascadedUBO &
			 */
			ViewMatricesCascadedUBO & operator= (const ViewMatricesCascadedUBO & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return ViewMatricesCascadedUBO &
			 */
			ViewMatricesCascadedUBO & operator= (ViewMatricesCascadedUBO && copy) noexcept = delete;

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::projectionMatrix() const */
			[[nodiscard]]
			const Base::Math::Matrix< 4, float > &
			projectionMatrix () const noexcept override
			{
				return m_logicState.projection;
			}

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::projectionMatrix(uint32_t) const */
			[[nodiscard]]
			const Base::Math::Matrix< 4, float > & projectionMatrix (uint32_t readStateIndex) const noexcept override;

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::viewMatrix(bool, size_t) const */
			[[nodiscard]]
			const Base::Math::Matrix< 4, float > & viewMatrix (bool infinity, size_t index) const noexcept override;

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::viewMatrix(uint32_t, bool, size_t) const */
			[[nodiscard]]
			const Base::Math::Matrix< 4, float > & viewMatrix (uint32_t readStateIndex, bool infinity, size_t index) const noexcept override;

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::position() const */
			[[nodiscard]]
			const Base::Math::Vector< 3, float > &
			position () const noexcept override
			{
				return m_logicState.position;
			}

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::position(uint32_t) const */
			[[nodiscard]]
			const Base::Math::Vector< 3, float > & position (uint32_t readStateIndex) const noexcept override;

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::ambientChromaticity(uint32_t) const */
			[[nodiscard]]
			Base::Math::Vector< 3, float > ambientChromaticity (uint32_t readStateIndex) const noexcept override;

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::ambientIlluminance(uint32_t) const */
			[[nodiscard]]
			float ambientIlluminance (uint32_t readStateIndex) const noexcept override;

			/**
			 * @brief Returns the frustum for a specific cascade.
			 * @param index The cascade index (0 to cascadeCount-1).
			 * @return const Frustum &
			 */
			[[nodiscard]]
			const Frustum & frustum (size_t index) const noexcept override;

			/**
			 * @brief Returns the frustum for a specific cascade with render state.
			 * @param readStateIndex The render state index.
			 * @param index The cascade index (0 to cascadeCount-1).
			 * @return const Frustum &
			 */
			[[nodiscard]]
			const Frustum & frustum (uint32_t readStateIndex, size_t index) const noexcept override;

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::getAspectRatio() */
			[[nodiscard]]
			float getAspectRatio () const noexcept override;

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::fieldOfView() */
			[[nodiscard]]
			float fieldOfView () const noexcept override;

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::nearPlane() */
			[[nodiscard]]
			float
			nearPlane () const noexcept override
			{
				return m_logicState.bufferData[NearPlaneOffset];
			}

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::farPlane() */
			[[nodiscard]]
			float
			farPlane () const noexcept override
			{
				return m_logicState.bufferData[FarPlaneOffset];
			}

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::nearPlane(uint32_t) const */
			[[nodiscard]]
			float nearPlane (uint32_t readStateIndex) const noexcept override;

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::farPlane(uint32_t) const */
			[[nodiscard]]
			float farPlane (uint32_t readStateIndex) const noexcept override;

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::descriptorSet() */
			[[nodiscard]]
			const Vulkan::DescriptorSet *
			descriptorSet () const noexcept override
			{
				/* ⚠️ The set of the region this frame's updateVideoMemory() just wrote. Binding any
				 * other one would address memory another frame-in-flight is still reading, which is
				 * the whole reason these regions exist. */
				if ( m_currentFrameRegion >= m_descriptorSets.size() )
				{
					return nullptr;
				}

				return m_descriptorSets[m_currentFrameRegion].get();
			}

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::setPreExposure() */
			void setPreExposure (float preExposure) noexcept override;

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::preExposure() */
			[[nodiscard]]
			float
			preExposure () const noexcept override
			{
				return m_preExposure;
			}

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::updatePerspectiveViewProperties() */
			void updatePerspectiveViewProperties (float width, float height, float fov, float distance) noexcept override;

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::updateOrthographicViewProperties() */
			void updateOrthographicViewProperties (float width, float height, float nearDistance, float farDistance) noexcept override;

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::updateViewCoordinates() */
			void updateViewCoordinates (const Base::Math::CartesianFrame< float > & coordinates, const Base::Math::Vector< 3, float > & velocity) noexcept override;

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::updateAmbientLightProperties() */
			void updateAmbientLightProperties (const Base::Math::Vector< 3, float > & chromaticity, float intensity, float environmentLuminance, float IBLDiffuseWeight) noexcept override;

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::create() */
			bool create (Renderer & renderer, const std::string & instanceID, uint32_t frameCount) noexcept override;

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::publishStateForRendering(uint32_t) */
			void publishStateForRendering (uint32_t writeStateIndex) noexcept override;

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::updateVideoMemory() */
			bool updateVideoMemory (const ViewUploadContext & upload) const noexcept override;

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::destroy() */
			void destroy () noexcept override;

			/**
			 * @brief Sets the number of cascades.
			 * @param count The cascade count (1-4).
			 */
			void setCascadeCount (uint32_t count) noexcept;

			/**
			 * @brief Returns the main frustum for a specific cascade.
			 * @return const Frustum &
			 */
			[[nodiscard]]
			const Frustum & mainFrustum () const noexcept;

			/**
			 * @brief Returns the main frustum for a specific cascade with render state.
			 * @param readStateIndex The render state index.
			 * @return const Frustum &
			 */
			[[nodiscard]]
			const Frustum & mainFrustum (uint32_t readStateIndex) const noexcept;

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
			 * @brief Sets the lambda value for cascade split calculation.
			 * @param value The lambda value (0 = linear, 1 = logarithmic).
			 */
			void setLambda (float value) noexcept;

			/**
			 * @brief Returns the lambda value for cascade split calculation.
			 * @return float
			 */
			[[nodiscard]]
			float
			lambda () const noexcept
			{
				return m_lambda;
			}

			/**
			 * @brief Returns the split distance for a specific cascade, from the LOGIC state.
			 * @warning Logic thread only. A frame being recorded reads splitDistance(uint32_t, size_t).
			 * @param cascadeIndex The cascade index (0 to cascadeCount-1).
			 * @return float
			 */
			[[nodiscard]]
			float splitDistance (size_t cascadeIndex) const noexcept;

			/**
			 * @brief Returns the split distance for a specific cascade, from the PUBLISHED render state.
			 * @note The far end of the cascade's slice, in view depth of the main camera — what the receiving
			 * shader compares a fragment's view depth against. Render thread.
			 * @param readStateIndex The render state slot the frame latched.
			 * @param cascadeIndex The cascade index (0 to cascadeCount-1).
			 * @return float
			 */
			[[nodiscard]]
			float splitDistance (uint32_t readStateIndex, size_t cascadeIndex) const noexcept;

			/**
			 * @brief Returns the direction the light travels (from the light into the scene), from the PUBLISHED
			 * render state — the one the cascades were fitted with. Render thread.
			 * @param readStateIndex The render state slot the frame latched.
			 * @return const Base::Math::Vector< 3, float > &
			 */
			[[nodiscard]]
			const Base::Math::Vector< 3, float > & lightDirection (uint32_t readStateIndex) const noexcept;

			/**
			 * @brief Returns the view-projection matrix for a specific cascade, from the LOGIC state.
			 * @warning Logic thread only (the thread that refits the cascades, updateFromMainCameraFrustum()). A frame
			 * being recorded reads cascadeViewProjectionMatrix(uint32_t, size_t).
			 * @param cascadeIndex The cascade index (0 to cascadeCount-1).
			 * @return const Base::Math::Matrix< 4, float > &
			 */
			[[nodiscard]]
			const Base::Math::Matrix< 4, float > & cascadeViewProjectionMatrix (size_t cascadeIndex) const noexcept;

			/**
			 * @brief Returns the view-projection matrix for a specific cascade, from the PUBLISHED render state —
			 * the matrix the frame's shadow map was rendered with and its lit shaders sample with. Render thread.
			 * @param readStateIndex The render state slot the frame latched.
			 * @param cascadeIndex The cascade index (0 to cascadeCount-1).
			 * @return const Base::Math::Matrix< 4, float > &
			 */
			[[nodiscard]]
			const Base::Math::Matrix< 4, float > & cascadeViewProjectionMatrix (uint32_t readStateIndex, size_t cascadeIndex) const noexcept;

			/**
			 * @brief Updates the view matrices from the main camera frustum.
			 * @note This is used for Cascaded Shadow Maps (CSM) to compute tight-fit projections
			 *	   for each cascade based on the main camera's view frustum.
			 *	   Default implementation does nothing (for 2D and cubemap shadow maps).
			 * @param lightDirection The normalized light direction vector.
			 * @param cameraFrustumCorners Array of 8 corners of the camera frustum in world space.
			 * @param nearPlane The camera near plane distance.
			 * @param farPlane The camera far plane distance.
			 */
			void updateFromMainCameraFrustum (const Base::Math::Vector< 3, float > & lightDirection, const std::array< Base::Math::Vector< 3, float >, 8 > & cameraFrustumCorners, float nearPlane, float farPlane) noexcept;

			/**
			 * @brief Computes the split distances using the practical split scheme.
			 * @note Uses a blend of logarithmic and linear split based on lambda value.
			 * @param nearPlane The camera near plane distance.
			 * @param farPlane The camera far plane distance.
			 */
			void computeSplitDistances (float nearPlane, float farPlane) noexcept;

		private:

			/**
			 * @brief STL streams printable object.
			 * @param out A reference to the stream output.
			 * @param obj A reference to the object to print.
			 * @return std::ostream &
			 */
			friend EMEN_API std::ostream & operator<< (std::ostream & out, const ViewMatricesCascadedUBO & obj);

			/**
			 * @brief Computes a tight-fit orthographic projection for a cascade.
			 * @param cascadeIndex The cascade index.
			 * @param lightDirection The light direction.
			 * @param cascadeCorners The 8 corners of the cascade frustum portion.
			 * @return Base::Math::Matrix< 4, float >
			 */
			[[nodiscard]]
			/* NOTE: No longer static — it reads the shadow map resolution from the view properties to
			 * size a texel, which is what the snapping needs. */
			[[nodiscard]]
			Base::Math::Matrix< 4, float > computeCascadeProjection (size_t cascadeIndex, const Base::Math::Vector< 3, float > & lightDirection, const std::array< Base::Math::Vector< 3, float >, 8 > & cascadeCorners) const noexcept;

			/*
			 * UBO Layout (std140):
			 * Offset  Size	Content
			 * 0	   256	 mat4[4] cascadeViewProjectionMatrices
			 * 256	 16	  vec4 cascadeSplitDistances
			 * 272	 16	  vec4 (cascadeCount, reserved, reserved, reserved)
			 * 288	 16	  vec4 worldPosition
			 * 304	 16	  vec4 velocity
			 * 320	 16	  vec4 viewProperties (width, height, near, far)
			 * 336	 16	  vec4 ambientLightColor
			 * 352	 16	  vec4 (ambientLightIntensity, environmentLuminance, iblDiffuseWeight, preExposure)
			 * 368	 16	  (uint iblSlotBase, float animationTime at 372, float previousAnimationTime at 376, float perceptualQualityFactor at 380)
			 * 384	 16	  vec4 seaLevel (the level of the scene's sea at rest, 1 with a sea, unused, unused)
			 * 400	 80	  vec4 seaWaves[5] (the waves of that sea, ViewSea::waveWords())
			 * Total: 480 bytes (std140 aligned)
			 */

			/** @brief Total number of elements in the UBO buffer. Counted in size_t from the first operand: the
			 * alignments are unsigned long, 32 bits wide with MSVC, and ViewSea::WaveWordCount a size_t. */
			static constexpr size_t ViewUBOElementCount = (size_t{MaxCascadeCount} * Matrix4Alignment) + ((size_t{9} + ViewSea::WaveWordCount) * VectorAlignment);
			/** @brief Total size in bytes of the UBO buffer. */
			static constexpr auto ViewUBOSize = ViewUBOElementCount * sizeof(float);

			/* Cascade view-projection matrices offset (4 matrices * 16 floats each). */
			static constexpr auto CascadeMatricesJumpOffset{MaxCascadeCount * 16UL};

			/** @brief Offset of the cascade split distances in the buffer. */
			static constexpr auto CascadeSplitDistancesOffset{CascadeMatricesJumpOffset + 0UL};
			/**
			 * @brief Cascade count, lane .x of the cascadeProperties vec4.
			 * @note ⚠️ Lane .y used to be a shadowBias, removed Aug 2026: written by nobody, read by
			 * nobody, exposed to shaders all the same. The per-cascade bias lives on the LIGHT side
			 * (DirectionalLight::ShadowBiasOffset), because the light is what owns a user-facing
			 * setShadowBias(). Do not put a second one back here — two knobs on the same quantity is
			 * how a compensation stack starts, and this engine has already had to delete one.
			 * Lanes .y, .z and .w are RESERVED. Removing the vec4 itself is a different change: it
			 * would shift every offset below it, in a layout maintained by hand here AND in
			 * Saphir::Generator::Abstract, which is exactly how a silent truncation once shipped.
			 */
			static constexpr auto CascadeCountOffset{CascadeMatricesJumpOffset + 4UL};
			/** @brief Offset of the world position in the buffer. */
			static constexpr auto WorldPositionOffset{CascadeMatricesJumpOffset + 8UL};
			/** @brief Offset of the velocity vector in the buffer. */
			static constexpr auto VelocityVectorOffset{CascadeMatricesJumpOffset + 12UL};
			/** @brief Offset of the view properties in the buffer. */
			static constexpr auto ViewPropertiesOffset{CascadeMatricesJumpOffset + 16UL};
			/** @brief Offset of the view width in the buffer. */
			static constexpr auto ViewWidthOffset{CascadeMatricesJumpOffset + 16UL};
			/** @brief Offset of the view height in the buffer. */
			static constexpr auto ViewHeightOffset{CascadeMatricesJumpOffset + 17UL};
			/** @brief Offset of the near plane distance in the buffer. */
			static constexpr auto NearPlaneOffset{CascadeMatricesJumpOffset + 18UL};
			/** @brief Offset of the far plane distance in the buffer. */
			static constexpr auto FarPlaneOffset{CascadeMatricesJumpOffset + 19UL};
			/** @brief Offset of the ambient light color in the buffer. */
			static constexpr auto AmbientLightColorOffset{CascadeMatricesJumpOffset + 20UL};
			/** @brief Offset of the ambient light intensity in the buffer. */
			static constexpr auto AmbientLightIntensityOffset{CascadeMatricesJumpOffset + 24UL};
			/** @brief Offset of the environment luminance (nits) in the buffer. */
			static constexpr auto EnvironmentLuminanceOffset{CascadeMatricesJumpOffset + 25UL};
			/** @brief Offset of the IBL diffuse weight in the buffer. */
			static constexpr auto IBLDiffuseWeightOffset{CascadeMatricesJumpOffset + 26UL};
			/** @brief Offset of the pre-exposure in the buffer (setPreExposure()): the last float of the vec4. */
			static constexpr auto PreExposureOffset{IBLDiffuseWeightOffset + 1UL};
			/** @brief Offset of the frame's first bindless IBL slot (a uint, BindlessTextureManager::iblSlotBase()), the first
			 * lane of its own vec4: render-thread state, written for the frame region at each upload. */
			static constexpr auto IBLSlotBaseOffset{PreExposureOffset + 1UL};
			/** @brief Offset of the animation time in the buffer (seconds, Renderer::shaderTime()), the second lane of that
			 * vec4: render-thread state, written at each upload. */
			static constexpr auto AnimationTimeOffset{IBLSlotBaseOffset + 1UL};
			static_assert(AnimationTimeOffset < ViewUBOElementCount, "The animation time must stay inside the view block.");
			/** @brief Offset of the previous frame's animation time, the third lane of that vec4 (ViewUploadContext::previousAnimationTime). */
			static constexpr auto PreviousAnimationTimeOffset{AnimationTimeOffset + 1UL};
			static_assert(PreviousAnimationTimeOffset < ViewUBOElementCount, "The previous animation time must stay inside the view block.");
			/** @brief Offset of the perceptual quality factor of the image, the last lane of that vec4 (ViewUploadContext::perceptualQualityFactor). */
			static constexpr auto PerceptualQualityFactorOffset{PreviousAnimationTimeOffset + 1UL};
			static_assert(PerceptualQualityFactorOffset < ViewUBOElementCount, "The perceptual quality factor must stay inside the view block.");
			/** @brief Offset of the sea of the scene (its level at rest, then 1 with a sea, ViewUploadContext::sea), its own vec4: written at each upload. */
			static constexpr auto SeaLevelOffset{PerceptualQualityFactorOffset + 1UL};
			static_assert(SeaLevelOffset % VectorAlignment == 0UL, "The sea of the scene is a vec4 of its own.");
			/** @brief Offset of the waves of that sea (ViewSea::waveWords()), five vec4: written at each upload. */
			static constexpr auto SeaWavesOffset{SeaLevelOffset + VectorAlignment};
			static_assert(SeaWavesOffset + (ViewSea::WaveWordCount * VectorAlignment) == ViewUBOElementCount, "The waves of the sea are the last vec4 of the view block.");

			/**
			 * @brief Internal state structure holding view matrices and cascade data.
			 */
			struct DataState
			{
				Base::Math::Matrix< 4, float > projection; /**< Main projection matrix. */
				Base::Math::Matrix< 4, float > view; /**< Main view matrix. */
				Base::Math::Matrix< 4, float > infinityView; /**< View matrix for infinite distance. */
				std::array< Base::Math::Matrix< 4, float >, MaxCascadeCount > cascadeViewProjections{}; /**< View-projection matrices per cascade. */
				Base::Math::Vector< 3, float > position; /**< Camera/light position in world space. */
				Base::Math::Vector< 3, float > lightDirection{0.0F, -1.0F, 0.0F}; /**< Direction the light travels, as the cascades were fitted. */
				Frustum mainFrustum; /**< Main frustum for culling. */
				std::array< Frustum, MaxCascadeCount > cascadeFrustums{}; /**< Per-cascade frustums for culling. */
				std::array< float, ViewUBOElementCount > bufferData{
					/* Cascade view-projection matrix #0. */
					1.0F, 0.0F, 0.0F, 0.0F,
					0.0F, 1.0F, 0.0F, 0.0F,
					0.0F, 0.0F, 1.0F, 0.0F,
					0.0F, 0.0F, 0.0F, 1.0F,
					/* Cascade view-projection matrix #1. */
					1.0F, 0.0F, 0.0F, 0.0F,
					0.0F, 1.0F, 0.0F, 0.0F,
					0.0F, 0.0F, 1.0F, 0.0F,
					0.0F, 0.0F, 0.0F, 1.0F,
					/* Cascade view-projection matrix #2. */
					1.0F, 0.0F, 0.0F, 0.0F,
					0.0F, 1.0F, 0.0F, 0.0F,
					0.0F, 0.0F, 1.0F, 0.0F,
					0.0F, 0.0F, 0.0F, 1.0F,
					/* Cascade view-projection matrix #3. */
					1.0F, 0.0F, 0.0F, 0.0F,
					0.0F, 1.0F, 0.0F, 0.0F,
					0.0F, 0.0F, 1.0F, 0.0F,
					0.0F, 0.0F, 0.0F, 1.0F,
					/* Cascade split distances. */
					0.0F, 0.0F, 0.0F, 0.0F,
					/* Cascade count, shadow bias, reserved, reserved. */
					4.0F, 0.005F, 0.0F, 0.0F,
					/* World position. */
					0.0F, 0.0F, 0.0F, 1.0F,
					/* Velocity vector. */
					0.0F, 0.0F, 0.0F, 0.0F,
					/* View properties (width, height, near, far). */
					1.0F, 1.0F, 0.1F, 1000.0F,
					/* Ambient light color. */
					0.0F, 0.0F, 0.0F, 1.0F,
					/* Light ambient intensity, environment luminance, IBL diffuse weight, unused.
					 * ⚠️ The IBL diffuse weight defaults to 1 (the raster owns the diffuse IBL);
					 * a zero default would black out every ambient pass until a scene pushes one. */
					0.0F, 0.0F, 1.0F, 0.0F
				};
			};

			DataState m_logicState; /**< Current logic state (write). */
			std::array< DataState, RenderStateSlotCount > m_renderState; /**< Published render states, one per state slot (triple buffer, see RenderStateSlotCount). */
			/**
			 * @brief One GPU region per frame-in-flight, and the descriptor set that addresses it.
			 * @note ⚠️ This payload STARTS with the four cascade view-projection matrices, refit to the
			 * camera frustum on every logic tick — the definition of frame-varying. A single region
			 * meant the host overwrote, at frame begin, the bytes that up to framesInFlight() - 1
			 * submitted frames were still reading. Unlike the light UBO, this is not a dynamic-offset
			 * buffer, so the frame dimension is carried by separate buffers and sets rather than by
			 * an offset; a cascaded view exists only for a CSM directional light, so there are very
			 * few of them and the extra allocations are negligible.
			 */
			/* NOTE: No lock (owner decision, 2026-10-17): the two vectors are filled by create() before the render target is
			 * published, then read and destroyed on the render thread only (updateVideoMemory(), descriptorSet(), destroy()
			 * from RenderTarget::Abstract::destroyRenderTarget()); the destructor runs once nothing uses the object. */
			std::vector< std::unique_ptr< Vulkan::UniformBufferObject > > m_uniformBufferObjects;
			std::vector< std::unique_ptr< Vulkan::DescriptorSet > > m_descriptorSets;
			/**
			 * @brief Region the descriptor set currently addresses.
			 * @note Set by updateVideoMemory(), which is const on this interface — hence mutable, the
			 * same idiom ViewMatrices2DUBO uses for its jittered projection.
			 */
			mutable uint32_t m_currentFrameRegion{0};
			/** @brief The pre-exposure every upload writes (setPreExposure()), render thread only. */
			float m_preExposure{1.0F};
			uint32_t m_cascadeCount{MaxCascadeCount}; /**< Number of active cascades. */
			float m_lambda{DefaultCascadeLambda}; /**< Split calculation blend factor. */
	};

	/**
	 * @brief Stringifies the object.
	 * @param obj A reference to the object to print.
	 * @return std::string
	 */
	EMEN_API std::string to_string (const ViewMatricesCascadedUBO & obj) noexcept;
}
