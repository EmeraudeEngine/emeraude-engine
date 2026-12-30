/*
 * src/Graphics/ViewMatrices2DUBO.hpp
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
	enum class DepthConvention : uint8_t;
}

namespace EmEn::Graphics
{
	/**
	 * @brief Specialization of view matrices for 2D surface rendering.
	 * @extends EmEn::Graphics::ViewMatricesInterface
	 */
	class EMEN_API ViewMatrices2DUBO final : public ViewMatricesInterface
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"ViewMatrices2DUBO"};

			/**
			 * @brief Creates 2D view matrices.
			 * @param depthConvention ViewDepthConvention for a view, ShadowMapDepthConvention for a shadow map.
			 */
			explicit ViewMatrices2DUBO (DepthConvention depthConvention) noexcept;

			/**
			 * @brief Destructs the 2D view matrices.
			 */
			~ViewMatrices2DUBO () override;

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			ViewMatrices2DUBO (const ViewMatrices2DUBO & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			ViewMatrices2DUBO (ViewMatrices2DUBO && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return ViewMatrices2DUBO &
			 */
			ViewMatrices2DUBO & operator= (const ViewMatrices2DUBO & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return ViewMatrices2DUBO &
			 */
			ViewMatrices2DUBO & operator= (ViewMatrices2DUBO && copy) noexcept = delete;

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

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::unjitteredProjectionMatrix(uint32_t) const */
			[[nodiscard]]
			const Base::Math::Matrix< 4, float > & unjitteredProjectionMatrix (uint32_t readStateIndex) const noexcept override;

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::viewMatrix(bool, size_t) const */
			[[nodiscard]]
			const Base::Math::Matrix< 4, float > & viewMatrix (bool infinity, size_t index) const noexcept override;

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::viewMatrix(uint32_t, bool, size_t) const */
			[[nodiscard]]
			const Base::Math::Matrix< 4, float > & viewMatrix (uint32_t readStateIndex, bool infinity, size_t index) const noexcept override;

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::previousViewMatrix() const */
			[[nodiscard]]
			const Base::Math::Matrix< 4, float > &
			previousViewMatrix () const noexcept override
			{
				return m_previousState.view;
			}

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::previousInfinityViewMatrix() const */
			[[nodiscard]]
			const Base::Math::Matrix< 4, float > &
			previousInfinityViewMatrix () const noexcept override
			{
				return m_previousState.infinityView;
			}

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::previousProjectionMatrix() const */
			[[nodiscard]]
			const Base::Math::Matrix< 4, float > &
			previousProjectionMatrix () const noexcept override
			{
				return m_previousState.projection;
			}

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::breakFrameHistory() */
			void
			breakFrameHistory () noexcept override
			{
				/* NOTE: Unsigned on purpose: it only has to differ from the archived one, a wrap-around is harmless. */
				++m_logicState.viewEpoch;
			}

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::latchFrameHistory(uint32_t, bool) */
			void latchFrameHistory (uint32_t readStateIndex, bool broken) noexcept override;

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::frameHistoryContinues() const */
			[[nodiscard]]
			bool
			frameHistoryContinues () const noexcept override
			{
				return m_frameHistoryContinues;
			}

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::setProjectionJitter() */
			void
			setProjectionJitter (const Base::Math::Vector< 2, float > & ndcOffset) noexcept override
			{
				m_currentJitter = ndcOffset;
				m_projectionJitterEnabled = true;
			}

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::disableProjectionJitter() */
			void
			disableProjectionJitter () noexcept override
			{
				m_currentJitter = {};
				m_projectionJitterEnabled = false;
			}

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::projectionJitter() */
			[[nodiscard]]
			const Base::Math::Vector< 2, float > &
			projectionJitter () const noexcept override
			{
				return m_currentJitter;
			}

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

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::frustum(size_t) const */
			[[nodiscard]]
			const Frustum &
			frustum (size_t /*index*/) const noexcept override
			{
				return m_logicState.frustum;
			}

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::frustum(uint32_t, size_t) const */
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

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::archiveStateAfterRendering(uint32_t)
			 * @note It also remembers which view (the state's epoch) the frame rendered: latchFrameHistory() compares
			 * the next frame's with it. */
			void archiveStateAfterRendering (uint32_t readStateIndex) noexcept override;

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::updateVideoMemory() */
			bool updateVideoMemory (const ViewUploadContext & upload) const noexcept override;

			/** @copydoc EmEn::Graphics::ViewMatricesInterface::destroy() */
			void destroy () noexcept override;

		private:

			/**
			 * @brief STL streams printable object.
			 * @param out A reference to the stream output.
			 * @param obj A reference to the object to print.
			 * @return std::ostream &
			 */
			friend EMEN_API std::ostream & operator<< (std::ostream & out, const ViewMatrices2DUBO & obj);

			/** @brief Total number of elements in the UBO buffer. Counted in size_t from the first operand: the
			 * alignments are unsigned long, 32 bits wide with MSVC, and ViewSea::WaveWordCount a size_t. */
			static constexpr size_t ViewUBOElementCount = (size_t{2} * Matrix4Alignment) + ((size_t{9} + ViewSea::WaveWordCount) * VectorAlignment);
			/** @brief Total size in bytes of the UBO buffer. */
			static constexpr auto ViewUBOSize = ViewUBOElementCount * sizeof(float);

			/** @brief Offset of the projection matrix in the buffer. */
			static constexpr auto ProjectionMatrixOffset{0UL};
			/** @brief Offset of the world position in the buffer. */
			static constexpr auto WorldPositionOffset{16UL};
			/** @brief Offset of the velocity vector in the buffer. */
			static constexpr auto VelocityVectorOffset{20UL};
			/** @brief Offset of the view properties in the buffer. */
			static constexpr auto ViewPropertiesOffset{24UL};
			/** @brief Offset of the view width in the buffer. */
			static constexpr auto ViewWidthOffset{24UL};
			/** @brief Offset of the view height in the buffer. */
			static constexpr auto ViewHeightOffset{25UL};
			/** @brief Offset of the near plane distance in the buffer. */
			static constexpr auto NearPlaneOffset{26UL};
			/** @brief Offset of the far plane distance in the buffer. */
			static constexpr auto FarPlaneOffset{27UL};
			/** @brief Offset of the ambient light color in the buffer. */
			static constexpr auto AmbientLightColorOffset{28UL};
			/** @brief Offset of the ambient light intensity in the buffer. */
			static constexpr auto AmbientLightIntensityOffset{32UL};
			/** @brief Offset of the environment luminance (nits) in the buffer. */
			static constexpr auto EnvironmentLuminanceOffset{33UL};
			/** @brief Offset of the IBL diffuse weight in the buffer. */
			static constexpr auto IBLDiffuseWeightOffset{34UL};
			/** @brief Offset of the pre-exposure in the buffer (setPreExposure()): the last float of the vec4. */
			static constexpr auto PreExposureOffset{IBLDiffuseWeightOffset + 1UL};
			/** @brief Offset of the frame's first bindless IBL slot (a uint, BindlessTextureManager::iblSlotBase()), the first
			 * lane of its own vec4: render-thread state, written for the frame region at each upload. */
			static constexpr auto IBLSlotBaseOffset{PreExposureOffset + 1UL};
			/** @brief Offset of the animation time in the buffer (seconds, Renderer::shaderTime()), the second lane of that
			 * vec4: render-thread state, written at each upload. */
			static constexpr auto AnimationTimeOffset{IBLSlotBaseOffset + 1UL};
			/** @brief Offset of the view-projection matrix in the buffer, the LAST member of the block: the unjittered
			 * projection × the regular view, written at each upload. A depth pass that pushes its model matrix alone reads
			 * it (Saphir::AbstractVertexStage::enableViewProjectionFromViewBlock()). */
			static constexpr auto ViewProjectionMatrixOffset{Matrix4Alignment + ((9UL + ViewSea::WaveWordCount) * VectorAlignment)};
			static_assert(AnimationTimeOffset < ViewProjectionMatrixOffset, "The animation time must stay before the view-projection matrix.");
			/** @brief Offset of the previous frame's animation time, the third lane of that vec4 (ViewUploadContext::previousAnimationTime). */
			static constexpr auto PreviousAnimationTimeOffset{AnimationTimeOffset + 1UL};
			static_assert(PreviousAnimationTimeOffset < ViewProjectionMatrixOffset, "The previous animation time must stay before the view-projection matrix.");
			/** @brief Offset of the perceptual quality factor of the image, the last lane of that vec4 (ViewUploadContext::perceptualQualityFactor). */
			static constexpr auto PerceptualQualityFactorOffset{PreviousAnimationTimeOffset + 1UL};
			static_assert(PerceptualQualityFactorOffset < ViewProjectionMatrixOffset, "The perceptual quality factor must stay in the vec4 of the animation time.");
			/** @brief Offset of where the shadow of the smoke is read (three uints, ViewUploadContext::smokeShadow), its own vec4: render-thread state,
			 * written at each upload. */
			static constexpr auto SmokeShadowOffset{PerceptualQualityFactorOffset + 1UL};
			static_assert(SmokeShadowOffset % VectorAlignment == 0UL, "The shadow of the smoke is a vec4 of its own.");
			/** @brief Offset of where the air in front of a sprite is read (a uint, then a float in the bits of a uint, ViewUploadContext::airGrid), its own
			 * vec4: render-thread state, written at each upload. */
			static constexpr auto AirGridOffset{SmokeShadowOffset + VectorAlignment};
			/** @brief Offset of the sea of the scene (its level at rest, then 1 with a sea, ViewUploadContext::sea), its own vec4: written at each upload. */
			static constexpr auto SeaLevelOffset{AirGridOffset + VectorAlignment};
			/** @brief Offset of the waves of that sea (ViewSea::waveWords()), five vec4: written at each upload. */
			static constexpr auto SeaWavesOffset{SeaLevelOffset + VectorAlignment};
			static_assert(SeaWavesOffset + (ViewSea::WaveWordCount * VectorAlignment) == ViewProjectionMatrixOffset, "The waves of the sea are the vec4 before the view-projection matrix.");
			static_assert((ViewProjectionMatrixOffset * sizeof(float)) % 16UL == 0UL, "std140: a mat4 starts on a multiple of 16 bytes.");
			static_assert(ViewProjectionMatrixOffset + Matrix4Alignment == ViewUBOElementCount, "The view-projection matrix is the last member of the view block.");

			/**
			 * @brief Internal state structure holding view matrices and related data.
			 */
			struct DataState
			{
				Base::Math::Matrix< 4, float > projection; /**< Projection matrix for 2D view. */
				Base::Math::Matrix< 4, float > view; /**< View matrix. */
				Base::Math::Matrix< 4, float > infinityView; /**< View matrix for infinite distance (skybox). */
				Base::Math::Vector< 3, float > position; /**< Camera position in world space. */
				Frustum frustum; /**< Frustum for culling. */
				std::array< float, ViewUBOElementCount > bufferData{
					/* Projection matrix. */
					1.0F, 0.0F, 0.0F, 0.0F,
					0.0F, 1.0F, 0.0F, 0.0F,
					0.0F, 0.0F, 1.0F, 0.0F,
					0.0F, 0.0F, 0.0F, 1.0F,
					/* World position. */
					0.0F, 0.0F, 0.0F, 1.0F,
					/* Velocity vector. */
					0.0F, 0.0F, 0.0F, 0.0F,
					/* View properties. */
					1.0F, 1.0F, 1.0F, 1.0F,
					/* Light ambient color. */
					0.0F, 0.0F, 0.0F, 1.0F,
					/* Light ambient intensity, environment luminance, IBL diffuse weight, unused.
					 * ⚠️ The IBL diffuse weight defaults to 1 (the raster owns the diffuse IBL);
					 * a zero default would black out every ambient pass until a scene pushes one. */
					0.0F, 0.0F, 1.0F, 0.0F,
					/* The bindless IBL slot base, the animation time, the previous animation time, unused: render-thread state, written at each upload. */
					0.0F, 0.0F, 0.0F, 0.0F,
					/* The shadow of the smoke: render-thread state, written at each upload. */
					0.0F, 0.0F, 0.0F, 0.0F,
					/* The grid of the air: render-thread state, written at each upload. */
					0.0F, 0.0F, 0.0F, 0.0F,
					/* The sea of the scene: written at each upload. */
					0.0F, 0.0F, 0.0F, 0.0F,
					/* The waves of that sea, five vec4: written at each upload. */
					0.0F, 0.0F, 0.0F, 0.0F,
					0.0F, 0.0F, 0.0F, 0.0F,
					0.0F, 0.0F, 0.0F, 0.0F,
					0.0F, 0.0F, 0.0F, 0.0F,
					0.0F, 0.0F, 0.0F, 0.0F,
					/* The view-projection matrix: written at each upload from the projection and the view above. */
					1.0F, 0.0F, 0.0F, 0.0F,
					0.0F, 1.0F, 0.0F, 0.0F,
					0.0F, 0.0F, 1.0F, 0.0F,
					0.0F, 0.0F, 0.0F, 1.0F
				};
				uint32_t viewEpoch{0}; /**< Which view this is: stepped when another camera feeds it (breakFrameHistory()), published with the matrices. */
			};

			/**
			 * @brief Minimal view state of the previously RENDERED frame, for temporal effects.
			 * @note Written by archiveStateAfterRendering() and read by the previous*Matrix()
			 * getters, both on the render thread — no locking required. Distinct from the
			 * logic/render triple buffer: state indices track logic ticks, not rendered frames.
			 * Until a first frame is archived, and on the first frame of another view, latchFrameHistory()
			 * makes them the frame's own matrices.
			 */
			struct PreviousFrameState
			{
				Base::Math::Matrix< 4, float > view; /**< View matrix of the previous rendered frame. */
				Base::Math::Matrix< 4, float > infinityView; /**< Infinity (translation-free) view matrix of the previous rendered frame, for the renderables rendered with it (sky background). */
				Base::Math::Matrix< 4, float > projection; /**< Projection matrix of the previous rendered frame (NEVER jittered: the TAA jitter is a per-draw push constant, see archiveStateAfterRendering()). */
				uint32_t viewEpoch{0}; /**< Which view the previous rendered frame showed (DataState::viewEpoch). */
				bool archived{false}; /**< A frame was rendered and archived. */
			};

			/**
			 * @brief Returns a copy of a projection matrix translated by an NDC offset (sub-pixel jitter).
			 * @param projection A reference to the clean projection matrix.
			 * @param ndcOffset The jitter offset in normalized device coordinates.
			 * @return Base::Math::Matrix< 4, float >
			 */
			[[nodiscard]]
			static Base::Math::Matrix< 4, float > getJitteredProjection (const Base::Math::Matrix< 4, float > & projection, const Base::Math::Vector< 2, float > & ndcOffset) noexcept;

			DataState m_logicState; /**< Current logic state (write). */
			std::array< DataState, RenderStateSlotCount > m_renderState; /**< Published render states, one per state slot (triple buffer, see RenderStateSlotCount). */
			PreviousFrameState m_previousState; /**< View state of the previous rendered frame (render thread only). */
			bool m_frameHistoryContinues{false}; /**< Whether m_previousState is the past of the frame being recorded (latchFrameHistory(), render thread only). */
			Base::Math::Vector< 2, float > m_currentJitter; /**< NDC projection jitter of the frame being rendered (render thread only). */
			mutable Base::Math::Matrix< 4, float > m_jitteredProjection; /**< Jittered projection served by projectionMatrix(readStateIndex) while jitter is enabled (render thread only). */
			/**
			 * @brief One GPU region per frame-in-flight, and the descriptor set addressing it.
			 * @note ⚠️ The payload carries the camera WORLD POSITION and its VELOCITY, both of which
			 * change every frame while the camera moves — exactly what the [CAUTION] block in
			 * updateVideoMemory() forbids in a single-buffered UBO. They are read by reflection,
			 * refraction and parallax occlusion mapping, so a single region let the raster of one
			 * frame read what the host had already written for the next.
			 */
			/* NOTE: No lock (owner decision, 2026-10-17): the two vectors are filled by create() before the render target is
			 * published, then read and destroyed on the render thread only (updateVideoMemory(), descriptorSet(), destroy()
			 * from RenderTarget::Abstract::destroyRenderTarget()); the destructor runs once nothing uses the object. */
			std::vector< std::unique_ptr< Vulkan::UniformBufferObject > > m_uniformBufferObjects;
			std::vector< std::unique_ptr< Vulkan::DescriptorSet > > m_descriptorSets;
			/** @brief Region the descriptor set currently addresses. Set by updateVideoMemory(), which is const. */
			mutable uint32_t m_currentFrameRegion{0};
			/** @brief The pre-exposure every upload writes (setPreExposure()), render thread only. */
			float m_preExposure{1.0F};
			bool m_projectionJitterEnabled{false}; /**< Whether the sub-pixel projection jitter is active (TAA). */
	};

	/**
	 * @brief Stringifies the object.
	 * @param obj A reference to the object to print.
	 * @return std::string
	 */
	EMEN_API std::string to_string (const ViewMatrices2DUBO & obj) noexcept;
}
