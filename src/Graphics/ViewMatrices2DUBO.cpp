/*
 * src/Graphics/ViewMatrices2DUBO.cpp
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

#include "ViewMatrices2DUBO.hpp"

#include <string>

#include <algorithm>
#include <bit>

/* Project configuration. */
#include "emeraude_config.hpp"

/* STL inclusions. */
#include <cmath>
#include <cstddef>
#include <cstring>
#include <iterator>
#include <numbers>
#include <span>
#include <sstream>
#include <utility>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/Air.hpp"
#include "Graphics/BindlessTextureManager.hpp"
#include "Graphics/DepthConvention.hpp"
#include "Graphics/Renderer.hpp"
#include "Graphics/RenderTarget/Abstract.hpp"
#include "Graphics/SmokeShadow.hpp"
#include "Graphics/ViewMatricesInterface.hpp"
#include "Math/Base.hpp"
#include "Math/CartesianFrame.hpp"
#include "Tracer.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/UniformBufferObject.hpp"

namespace EmEn::Graphics
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Vulkan;

	ViewMatrices2DUBO::ViewMatrices2DUBO (DepthConvention depthConvention) noexcept
		: ViewMatricesInterface{depthConvention}
	{

	}

	ViewMatrices2DUBO::~ViewMatrices2DUBO () = default;

	Matrix< 4, float >
	ViewMatrices2DUBO::getJitteredProjection (const Matrix< 4, float > & projection, const Vector< 2, float > & ndcOffset) noexcept
	{
		auto jittered = projection;

		/* NDC translation composed on the left (T(jx, jy) * P) : rows 0 and 1 receive
		 * the offset scaled by row 3 (clip W), column-major flat storage. Correct for
		 * both perspective and orthographic projections. */
		for ( size_t column = 0; column < 4; ++column )
		{
			jittered[(column * 4) + 0] += ndcOffset.x() * jittered[(column * 4) + 3];
			jittered[(column * 4) + 1] += ndcOffset.y() * jittered[(column * 4) + 3];
		}

		return jittered;
	}

	const Matrix< 4, float > &
	ViewMatrices2DUBO::projectionMatrix (uint32_t readStateIndex) const noexcept
	{
		if constexpr ( IsDebug )
		{
			if ( readStateIndex >= m_renderState.size() )
			{
				Tracer::error(ClassId, "Index overflow !");

				return m_logicState.projection;
			}
		}

		if ( m_projectionJitterEnabled )
		{
			/* NOTE: Serves the JITTERED projection, for the consumers that need the matrix the
			 * image was actually rasterized with: the post-process effects unprojecting the depth
			 * buffer, and the push-constant-only paths (the MVP fallbacks) whose CPU-computed
			 * matrix is their only way to jitter — none of them outputs a velocity. Everything
			 * feeding a velocity clip position MUST use unjitteredProjectionMatrix() instead.
			 * NOTE: Recomputed per call (8 FMA + a 4x4 copy) — negligible next to the
			 * MVP multiplications every caller performs right after, and immune to the
			 * logic thread republishing the render state mid-frame. */
			m_jitteredProjection = getJitteredProjection(m_renderState[readStateIndex].projection, m_currentJitter);

			return m_jitteredProjection;
		}

		return m_renderState[readStateIndex].projection;
	}

	const Matrix< 4, float > &
	ViewMatrices2DUBO::unjitteredProjectionMatrix (uint32_t readStateIndex) const noexcept
	{
		if constexpr ( IsDebug )
		{
			if ( readStateIndex >= m_renderState.size() )
			{
				Tracer::error(ClassId, "Index overflow !");

				return m_logicState.projection;
			}
		}

		return m_renderState[readStateIndex].projection;
	}

	const Matrix< 4, float > &
	ViewMatrices2DUBO::viewMatrix (bool infinity, size_t /*index*/) const noexcept
	{
		return infinity ? m_logicState.infinityView : m_logicState.view;
	}

	const Matrix< 4, float > &
	ViewMatrices2DUBO::viewMatrix (uint32_t readStateIndex, bool infinity, size_t /*index*/) const noexcept
	{
		if constexpr ( IsDebug )
		{
			if ( readStateIndex >= m_renderState.size() )
			{
				Tracer::error(ClassId, "Index overflow !");

				return infinity ? m_logicState.infinityView : m_logicState.view;
			}
		}

		return infinity ? m_renderState[readStateIndex].infinityView : m_renderState[readStateIndex].view;
	}

	const Vector< 3, float > &
	ViewMatrices2DUBO::position (uint32_t readStateIndex) const noexcept
	{
		if constexpr ( IsDebug )
		{
			if ( readStateIndex >= m_renderState.size() )
			{
				Tracer::error(ClassId, "Index overflow !");

				return m_logicState.position;
			}
		}

		return m_renderState[readStateIndex].position;
	}

	Vector< 3, float >
	ViewMatrices2DUBO::ambientChromaticity (uint32_t readStateIndex) const noexcept
	{
		if ( readStateIndex >= m_renderState.size() ) [[unlikely]]
		{
			Tracer::error(ClassId, "Index overflow !");

			return {};
		}

		const auto & data = std::next(m_renderState.cbegin(), static_cast< std::ptrdiff_t >(readStateIndex))->bufferData;

		return {data[AmbientLightColorOffset], data[AmbientLightColorOffset + 1], data[AmbientLightColorOffset + 2]};
	}

	float
	ViewMatrices2DUBO::ambientIlluminance (uint32_t readStateIndex) const noexcept
	{
		if ( readStateIndex >= m_renderState.size() ) [[unlikely]]
		{
			Tracer::error(ClassId, "Index overflow !");

			return 0.0F;
		}

		return std::next(m_renderState.cbegin(), static_cast< std::ptrdiff_t >(readStateIndex))->bufferData[AmbientLightIntensityOffset];
	}

	float
	ViewMatrices2DUBO::nearPlane (uint32_t readStateIndex) const noexcept
	{
		if ( readStateIndex >= m_renderState.size() ) [[unlikely]]
		{
			Tracer::error(ClassId, "Index overflow !");

			return 0.0F;
		}

		return std::next(m_renderState.cbegin(), static_cast< std::ptrdiff_t >(readStateIndex))->bufferData[NearPlaneOffset];
	}

	float
	ViewMatrices2DUBO::farPlane (uint32_t readStateIndex) const noexcept
	{
		if ( readStateIndex >= m_renderState.size() ) [[unlikely]]
		{
			Tracer::error(ClassId, "Index overflow !");

			return 0.0F;
		}

		return std::next(m_renderState.cbegin(), static_cast< std::ptrdiff_t >(readStateIndex))->bufferData[FarPlaneOffset];
	}

	const Frustum &
	ViewMatrices2DUBO::frustum (uint32_t readStateIndex, size_t /*index*/) const noexcept
	{
		if constexpr ( IsDebug )
		{
			if ( readStateIndex >= m_renderState.size() )
			{
				Tracer::error(ClassId, "Index overflow !");

				return m_logicState.frustum;
			}
		}

		return m_renderState[readStateIndex].frustum;
	}

	float
	ViewMatrices2DUBO::getAspectRatio () const noexcept
	{
		if ( m_logicState.bufferData[ViewWidthOffset] * m_logicState.bufferData[ViewHeightOffset] <= 0.0F )
		{
			Tracer::error(ClassId, "View properties for width and height are invalid ! Unable to compute the aspect ratio.");

			return 1.0F;
		}

		return m_logicState.bufferData[ViewWidthOffset] / m_logicState.bufferData[ViewHeightOffset];
	}

	float
	ViewMatrices2DUBO::fieldOfView () const noexcept
	{
		constexpr auto Rad2Deg = HalfRevolution< float > / std::numbers::pi_v< float >;

		/* ⚠️ std::abs() is a NO-OP today and load-bearing tomorrow. This recovers the FOV from the
		 * matrix and SceneRenderTarget::setViewDistance() feeds it straight back into
		 * perspectiveProjection(), which rebuilds that same matrix. The Y-up migration makes
		 * [Col1Row1] NEGATIVE; without abs() the recovered FOV is negative, cotan(fov/2) is
		 * negative, and -a comes out POSITIVE again — the flip would silently undo itself on the
		 * first view-distance change, on every resize path. Do not remove. */
		return std::atan(1.0F / std::abs(m_logicState.projection[M4x4Col1Row1])) * 2.0F * Rad2Deg;
	}

	void
	ViewMatrices2DUBO::updatePerspectiveViewProperties (float width, float height, float fov, float distance) noexcept
	{
		if ( width * height <= 0.0F )
		{
			TraceError{ClassId} << "The view size (" << width << " X " << height << ") is invalid!";

			return;
		}

		const auto aspectRatio = width / height;

		m_logicState.bufferData[ViewWidthOffset] = width;
		m_logicState.bufferData[ViewHeightOffset] = height;
		m_logicState.bufferData[FarPlaneOffset] = distance;

		/* ⚠️ The nearest-object distance used to be the literal 0.1F here, so every scene got a
		 * near plane sized for a decimetre subject. It is a property now — see
		 * ViewMatricesInterface::setNearestObjectDistance() for why that was wrong in BOTH
		 * directions. */
		m_logicState.bufferData[NearPlaneOffset] = ViewMatricesInterface::computeNearPlane(m_nearestObjectDistance, fov, aspectRatio);

		const auto range = depthRange(this->depthConvention(), m_logicState.bufferData[NearPlaneOffset], m_logicState.bufferData[FarPlaneOffset]);

		m_logicState.projection = Matrix< 4, float >::perspectiveProjection(fov, aspectRatio, range.atZero, range.atOne);

		/*TraceDebug{ClassId} <<
			"Perspective projection:" "\n"
			"Size: " << width << " X " << height << "\n"
			"Distance: " << distance << "\n"
			"Field of view: " << fov << "\n"
			"Matrix: " << m_logicState.projection;*/

		std::memcpy(&m_logicState.bufferData[ProjectionMatrixOffset], m_logicState.projection.data(), Matrix4Alignment * sizeof(float));
	}

	void
	ViewMatrices2DUBO::updateOrthographicViewProperties (float width, float height, float nearDistance, float farDistance) noexcept
	{
		if ( width * height <= 0.0F )
		{
			TraceError{ClassId} << "The view size (" << width << " X " << height << ") is invalid!";

			return;
		}

		m_logicState.bufferData[ViewWidthOffset] = width;
		m_logicState.bufferData[ViewHeightOffset] = height;
		m_logicState.bufferData[NearPlaneOffset] = nearDistance;
		m_logicState.bufferData[FarPlaneOffset] = farDistance;

		/* NOTE: farDistance is the FULL side of the box, so halving it gives the ortho half-extent.
		 * ⚠️ Do not read "coverageSize" into this parameter: a directional light reaches here through
		 * getDistanceOrFar() = coverageSize × 2, i.e. coverageSize is the HALF-extent and this
		 * farDistance is already the doubled value. A light built with coverageSize=60 lands here
		 * with farDistance=120 and covers 120 × 120 m — the comment previously claimed
		 * "coverageSize=100 means a 100x100 unit area", which was off by a factor of two and made
		 * every texel-density estimate wrong in the optimistic direction. */
		const auto halfSide = (m_logicState.bufferData[FarPlaneOffset] * 0.5F) * this->getAspectRatio();

		const auto range = depthRange(this->depthConvention(), m_logicState.bufferData[NearPlaneOffset], m_logicState.bufferData[FarPlaneOffset]);

		m_logicState.projection = Matrix< 4, float >::orthographicProjection(
			-halfSide, halfSide,
			-halfSide, halfSide,
			range.atZero, range.atOne
		);

		/*TraceDebug{ClassId} <<
			"Orthographic projection:" "\n"
			"Size: " << width << " X " << height << "\n"
			"Near distance: " << nearDistance << "\n"
			"Far distance: " << farDistance << "\n"
			"Matrix: " << m_logicState.projection;*/

		std::memcpy(&m_logicState.bufferData[ProjectionMatrixOffset], m_logicState.projection.data(), Matrix4Alignment * sizeof(float));
	}

	void
	ViewMatrices2DUBO::updateViewCoordinates (const CartesianFrame< float > & coordinates, const Vector< 3, float > & velocity) noexcept
	{
		m_logicState.view = coordinates.getViewMatrix();
		m_logicState.infinityView = coordinates.getInfinityViewMatrix();
		m_logicState.position = coordinates.position();
		m_logicState.frustum.update(m_logicState.projection * m_logicState.view, this->depthConvention());

		/* FIXME: These data are not constantly updated on GPU. */
		m_logicState.bufferData[WorldPositionOffset + 0] = m_logicState.position.x();
		m_logicState.bufferData[WorldPositionOffset + 1] = m_logicState.position.y();
		m_logicState.bufferData[WorldPositionOffset + 2] = m_logicState.position.z();

		m_logicState.bufferData[VelocityVectorOffset + 0] = velocity.x();
		m_logicState.bufferData[VelocityVectorOffset + 1] = velocity.y();
		m_logicState.bufferData[VelocityVectorOffset + 2] = velocity.z();
	}

	void
	ViewMatrices2DUBO::updateAmbientLightProperties (const Math::Vector< 3, float > & chromaticity, float intensity, float environmentLuminance, float IBLDiffuseWeight) noexcept
	{
		m_logicState.bufferData[AmbientLightColorOffset+0] = chromaticity[Math::X];
		m_logicState.bufferData[AmbientLightColorOffset+1] = chromaticity[Math::Y];
		m_logicState.bufferData[AmbientLightColorOffset+2] = chromaticity[Math::Z];

		m_logicState.bufferData[AmbientLightIntensityOffset] = intensity;
		m_logicState.bufferData[EnvironmentLuminanceOffset] = environmentLuminance;
		m_logicState.bufferData[IBLDiffuseWeightOffset] = IBLDiffuseWeight;
	}

	bool
	ViewMatrices2DUBO::create (Renderer & renderer, const std::string & instanceID, uint32_t frameCount) noexcept
	{
		auto descriptorSetLayout = RenderTarget::Abstract::getDescriptorSetLayout(renderer.layoutManager());

		if ( descriptorSetLayout == nullptr )
		{
			return false;
		}

		const auto regionCount = std::max(1U, frameCount);

		m_uniformBufferObjects.reserve(regionCount);
		m_descriptorSets.reserve(regionCount);

		for ( uint32_t frameIndex = 0; frameIndex < regionCount; ++frameIndex )
		{
			const auto regionID = instanceID + "Frame" + std::to_string(frameIndex);

			auto uniformBufferObject = std::make_unique< UniformBufferObject >(renderer.device(), ViewUBOSize);
			uniformBufferObject->setIdentifier(ClassId, regionID, "UniformBufferObject");

			if ( !uniformBufferObject->createOnHardware() )
			{
				TraceError{ClassId} << "Unable to get an uniform buffer object for the close view region #" << frameIndex << " !";

				m_uniformBufferObjects.clear();
				m_descriptorSets.clear();

				return false;
			}

			auto descriptorSet = std::make_unique< DescriptorSet >(renderer.descriptorPool(), descriptorSetLayout);
			descriptorSet->setIdentifier(ClassId, regionID, "DescriptorSet");

			if ( !descriptorSet->create() || !descriptorSet->writeUniformBufferObject(0, *uniformBufferObject) )
			{
				TraceError{ClassId} << "Unable to set up the close view descriptor set for region #" << frameIndex << " !";

				m_uniformBufferObjects.clear();
				m_descriptorSets.clear();

				return false;
			}

			m_uniformBufferObjects.emplace_back(std::move(uniformBufferObject));
			m_descriptorSets.emplace_back(std::move(descriptorSet));
		}

		return true;
	}

	void
	ViewMatrices2DUBO::publishStateForRendering (uint32_t writeStateIndex) noexcept
	{
		if constexpr ( IsDebug )
		{
			if ( writeStateIndex >= m_renderState.size() )
			{
				Tracer::error(ClassId, "Index overflow !");

				return;
			}
		}

		m_renderState[writeStateIndex] = m_logicState;
	}

	void
	ViewMatrices2DUBO::latchFrameHistory (uint32_t readStateIndex, bool broken) noexcept
	{
		if ( readStateIndex >= m_renderState.size() ) [[unlikely]]
		{
			Tracer::error(ClassId, "Index overflow !");

			m_frameHistoryContinues = false;

			return;
		}

		/* NOTE: The render state at this index is the frame's for its whole recording (see archiveStateAfterRendering()). */
		const auto & frameState = *std::next(m_renderState.cbegin(), static_cast< std::ptrdiff_t >(readStateIndex));

		m_frameHistoryContinues = !broken && m_previousState.archived && m_previousState.viewEpoch == frameState.viewEpoch;

		if ( m_frameHistoryContinues )
		{
			return;
		}

		/* Another view, or none before: the frame is its own past. A velocity built from these has no camera motion
		 * (the motion blur streaked the whole first frame of a camera cut across the previous camera's view), and a
		 * reprojection from them reads the same pixel — of a history its integrator drops (frameHistoryContinues()). */
		m_previousState.view = frameState.view;
		m_previousState.infinityView = frameState.infinityView;
		m_previousState.projection = frameState.projection;
	}

	void
	ViewMatrices2DUBO::archiveStateAfterRendering (uint32_t readStateIndex) noexcept
	{
		if constexpr ( IsDebug )
		{
			if ( readStateIndex >= m_renderState.size() )
			{
				Tracer::error(ClassId, "Index overflow !");

				return;
			}
		}

		/* NOTE: The render state at this index is stable for the whole frame: the frame owns
		 * that slot of the triple buffer until its next latch (see RenderStateSlotCount), so a
		 * plain copy on the render thread is safe. ⚠️ This used to rest on a two-slot design in
		 * which the claim was FALSE for any frame longer than a logic tick. */
		const auto & renderedState = m_renderState[readStateIndex];

		m_previousState.view = renderedState.view;
		m_previousState.infinityView = renderedState.infinityView;

		/* NOTE: The archive holds the UNJITTERED projection, whatever the TAA state. Velocity
		 * consumers rebuild the previous clip position from it and must get a jitter-free
		 * result: the TAA sub-pixel offset lives in a per-draw push constant applied to
		 * gl_Position only, never in a matrix. Archiving the jittered matrix here (and
		 * subtracting the offset back in the vertex shader) was the previous design — it
		 * required the current frame's jitter to be in the view UBO too, which is
		 * SINGLE-buffered, and the resulting CPU/GPU race produced a constant ~1-2 px
		 * bogus velocity on a static camera. */
		m_previousState.projection = renderedState.projection;
		m_previousState.viewEpoch = renderedState.viewEpoch;
		m_previousState.archived = true;
	}

	bool
	ViewMatrices2DUBO::updateVideoMemory (const ViewUploadContext & upload) const noexcept
	{
		const auto readStateIndex = upload.readStateIndex;
		const auto frameIndex = upload.frameIndex;

		if constexpr ( IsDebug )
		{
			if ( readStateIndex >= m_renderState.size() )
			{
				Tracer::error(ClassId, "Index overflow !");

				return false;
			}

		}

		if ( frameIndex >= m_uniformBufferObjects.size() )
		{
			TraceError{ClassId} << "Frame region overflow: asked for region #" << frameIndex << " but only " << m_uniformBufferObjects.size() << " exist !";

			return false;
		}

		/* ⚠️ Published BEFORE the mapping: every bind of this frame reads it. */
		m_currentFrameRegion = frameIndex;

		const auto & uniformBufferObject = m_uniformBufferObjects[frameIndex];

		auto * pointer = uniformBufferObject->mapMemoryAs< float >(0, VK_WHOLE_SIZE);

		if ( pointer == nullptr )
		{
			return false;
		}

		/* NOTE: In range: checked above in Debug, a contract of the caller otherwise (the scene's render-state index). */
		const auto & frameState = *std::next(m_renderState.begin(), static_cast< std::ptrdiff_t >(readStateIndex));

		std::memcpy(pointer, frameState.bufferData.data(), frameState.bufferData.size() * sizeof(float));

		/* The view-projection matrix of the frame, UNJITTERED like the projection above (see the caution below) and on the
		 * regular view: what a depth pass that pushes its model matrix alone multiplies it by. One product per view and
		 * per frame, here and not in the logic state: the projection and the view are set by separate calls. */
		const auto viewProjection = frameState.projection * frameState.view;

		std::memcpy(std::span{pointer, ViewUBOElementCount}.subspan(ViewProjectionMatrixOffset, Matrix4Alignment).data(), viewProjection.data(), Matrix4Alignment * sizeof(float));

		/* The pre-exposure is render-thread state, not logic state: it overrides the slot the copy above carried. */
		std::span{pointer, ViewUBOElementCount}[PreExposureOffset] = m_preExposure;
		/* The frame's IBL group in the bindless table (render-thread state too: the region IS the frame in flight). */
		std::span{pointer, ViewUBOElementCount}[IBLSlotBaseOffset] = std::bit_cast< float >(BindlessTextureManager::iblSlotBase(frameIndex));
		/* The time of the frame (render-thread state too): the same in every view, a shadow map follows the picture. */
		std::span{pointer, ViewUBOElementCount}[AnimationTimeOffset] = upload.animationTime;
		std::span{pointer, ViewUBOElementCount}[PreviousAnimationTimeOffset] = upload.previousAnimationTime;
		/* The perceptual quality factor of the image: any shader may read it, or ignore it. */
		std::span{pointer, ViewUBOElementCount}[PerceptualQualityFactorOffset] = upload.perceptualQualityFactor;
		/* The smoke which stands between the surfaces and the lights: three uints, the first one 0 when there is none. */
		std::span{pointer, ViewUBOElementCount}[SmokeShadowOffset] = std::bit_cast< float >(upload.smokeShadow.casters);
		std::span{pointer, ViewUBOElementCount}[SmokeShadowOffset + 1] = std::bit_cast< float >(upload.smokeShadow.densitySlot);
		std::span{pointer, ViewUBOElementCount}[SmokeShadowOffset + 2] = std::bit_cast< float >(upload.smokeShadow.boxesSlot);
		/* The air in front of the sprites: a uint, 0 when there is none, then how far it goes. */
		std::span{pointer, ViewUBOElementCount}[AirGridOffset] = std::bit_cast< float >(upload.airGrid.slotPlusOne);
		std::span{pointer, ViewUBOElementCount}[AirGridOffset + 1] = upload.airGrid.reach;
		/* The sea of the scene: its level at rest, then 1 when there is one. */
		std::span{pointer, ViewUBOElementCount}[SeaLevelOffset] = upload.sea.level;
		std::span{pointer, ViewUBOElementCount}[SeaLevelOffset + 1] = upload.sea.present ? 1.0F : 0.0F;
		{
			const auto waves = upload.sea.waveWords();

			std::ranges::copy(waves, std::span{pointer, ViewUBOElementCount}.subspan(SeaWavesOffset, waves.size()).begin());
		}

		/* [CAUTION] The TAA jitter NEVER goes in here. This buffer has one region per frame in flight since
		 * 2026-08-26, so a frame-varying value is safe in it (the world position, the velocity, the pre-exposure);
		 * the jitter is kept out for another reason. When this buffer was still single, a previous revision
		 * uploaded the TAA-jittered projection at this very spot: shaders recomposing VP from it rasterized with a
		 * different sub-pixel offset than the one the velocity pass assumed, yielding a constant ~1-2 px bogus
		 * velocity (uniform across all depths) that collapsed the TAA history and corrupted the RTGI reprojection.
		 * The jitter is a per-draw push constant applied to gl_Position only, which is what keeps every matrix —
		 * and so every velocity output — jitter-free by construction. */

		uniformBufferObject->unmapMemory(0, VK_WHOLE_SIZE);

		uniformBufferObject->noteHostWritten(frameState.bufferData.size() * sizeof(float));

		return true;
	}

	void
	ViewMatrices2DUBO::setPreExposure (float preExposure) noexcept
	{
		m_preExposure = preExposure;

		/* The region this frame already uploaded gets it too: the main view's upload runs before the frame latches
		 * its pre-exposure (Renderer::latchPreExposure()), and the frame must render with the value it latched. */
		if ( m_currentFrameRegion >= m_uniformBufferObjects.size() )
		{
			return;
		}

		const auto & uniformBufferObject = m_uniformBufferObjects[m_currentFrameRegion];

		auto * pointer = uniformBufferObject->mapMemoryAs< float >(0, VK_WHOLE_SIZE);

		if ( pointer == nullptr )
		{
			return;
		}

		std::span{pointer, ViewUBOElementCount}[PreExposureOffset] = m_preExposure;

		uniformBufferObject->unmapMemory(0, VK_WHOLE_SIZE);

		uniformBufferObject->noteHostWritten(sizeof(float));
	}

	void
	ViewMatrices2DUBO::destroy () noexcept
	{
		m_descriptorSets.clear();
		m_uniformBufferObjects.clear();
	}

	std::ostream &
	operator<< (std::ostream & out, const ViewMatrices2DUBO & obj)
	{
		out <<
			"2D View matrices data : " "\n"
			"World position " << obj.m_logicState.position << "\n"
			"Projection " << obj.m_logicState.projection <<
			"View " << obj.m_logicState.view <<
			"Infinity view " << obj.m_logicState.infinityView <<
			obj.m_logicState.frustum <<
			"Buffer data for GPU : " "\n";

		for ( size_t index = 0; index < obj.m_logicState.bufferData.size(); index += 4 )
		{
			out << '[' << obj.m_logicState.bufferData[index+0] << ", " << obj.m_logicState.bufferData[index+1] << ", " << obj.m_logicState.bufferData[index+2] << ", " << obj.m_logicState.bufferData[index+3] << "]" "\n";
		}

		return out;
	}

	std::string
	to_string (const ViewMatrices2DUBO & obj) noexcept
	{
		std::stringstream output;

		output << obj;

		return output.str();
	}
}
