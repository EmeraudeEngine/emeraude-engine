/*
 * src/Graphics/RenderableInstance/Multiple.hpp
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
#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for inheritances. */
#include "Abstract.hpp"

/* Local inclusions for usages. */
#include "Math/CartesianFrame.hpp"
#include "Math/Matrix.hpp"
#include "Mutex.hpp"
#include "ThreadSafety.hpp"
#include "Vulkan/VertexBufferObject.hpp"

/* Forward declarations. */
namespace EmEn::Graphics
{
	class Renderer;
}

namespace EmEn::Graphics::Renderable
{
	class Abstract;
}

namespace EmEn::Vulkan
{
	class Device;
}

namespace EmEn::Graphics::RenderableInstance
{
	/**
	 * @brief This is a renderable object that uses a VBO to determine multiple locations for the renderable object.
	 * @note This version uses its own VBO to store locations.
	 * @extends EmEn::Graphics::RenderableInstance::Abstract It needs the base of a renderable instance.
	 */
	class EMEN_API Multiple final : public Abstract
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"RenderableInstanceMultiple"};

			/**
			 * @brief Constructs a renderable instance.
			 * @param renderer A reference to the graphics renderer (its device; its deferred destructor retires the VBO).
			 * @param renderable A reference to a smart pointer of a renderable object.
			 * @param instanceLocations A reference to a vector of coordinates. The max location count will be extracted from size().
			 * @param flagBits The multiple renderable instance level flags. Default 0.
			 */
			Multiple (Renderer & renderer, const std::shared_ptr< Renderable::Abstract > & renderable, const std::vector< Base::Math::CartesianFrame< float > > & instanceLocations, uint32_t flagBits = 0) noexcept;

			/**
			 * @brief Constructs a renderable instance.
			 * @param renderer A reference to the graphics renderer (its device; its deferred destructor retires the VBO).
			 * @param renderable A reference to a smart pointer of a renderable object.
			 * @param instanceCount The maximum of number of locations holds by this instance.
			 * @note No instance-level flag (its only user, the particles emitter, passed none).
			 */
			Multiple (Renderer & renderer, const std::shared_ptr< Renderable::Abstract > & renderable, uint32_t instanceCount) noexcept;

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			Multiple (const Multiple & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			Multiple (Multiple && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return Multiple &
			 */
			Multiple & operator= (const Multiple & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return Multiple &
			 */
			Multiple & operator= (Multiple && copy) noexcept = delete;

			/**
			 * @brief Destructs the renderable instance: its per-instance VBO is RETIRED (deferredDestructor()), not
			 * destroyed in place — frames in flight may still draw it (VUID-vkDestroyBuffer-buffer-00922, then the same
			 * buffer leaked at vkDestroyDevice: a particles emitter going with its actor, projet-alpha's missile).
			 */
			~Multiple () override;

			/** @copydoc EmEn::Graphics::RenderableInstance::Abstract::isModelMatricesCreated() const */
			[[nodiscard]]
			bool
			isModelMatricesCreated () const noexcept override
			{
				if ( m_vertexBufferObject == nullptr )
				{
					return false;
				}

				return m_vertexBufferObject->isCreated();
			}

			/** @copydoc EmEn::Graphics::RenderableInstance::Abstract::useModelUniformBufferObject() */
			[[nodiscard]]
			bool
			useModelUniformBufferObject () const noexcept override
			{
				return false;
			}

			/** @copydoc EmEn::Graphics::RenderableInstance::Abstract::useModelVertexBufferObject() */
			[[nodiscard]]
			bool
			useModelVertexBufferObject () const noexcept override
			{
				return true;
			}

			/**
			 * @brief Returns the active instance count to draw (the logic's live value, not published per render state).
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			activeInstanceCount () const noexcept
			{
				return m_activeInstanceCount.load(std::memory_order_relaxed);
			}

			/**
			 * @brief Sets the active instance count to draw.
			 * @param count The number of instances.
			 */
			void
			setActiveInstanceCount (uint32_t count) noexcept
			{
				/* NOTE: Written by the logic thread (a particle emitter, every tick), read by the render thread. */
				m_activeInstanceCount.store(std::min(count, m_instanceCount), std::memory_order_relaxed);
			}

			/**
			 * @brief Updates a unique instance location.
			 * @param instanceLocation A reference to a cartesian frame.
			 * @param instanceIndex The instance index.
			 * @return bool
			 */
			[[nodiscard]]
			bool updateLocalData (const Base::Math::CartesianFrame< float > & instanceLocation, uint32_t instanceIndex) noexcept;

			/**
			 * @brief Updates instance locations from a batch.
			 * @param instanceLocations A reference to a cartesian frame vector.
			 * @param instanceOffset The instance index from which the update takes places.
			 * @return bool
			 */
			[[nodiscard]]
			bool updateLocalData (const std::vector< Base::Math::CartesianFrame< float > > & instanceLocations, uint32_t instanceOffset = 0) noexcept;

			/**
			 * @brief Copies local data to video memory.
			 * @return bool
			 */
			bool updateVideoMemory () noexcept;

			/**
			 * @brief Returns whether the video memory holds the last local data (updateVideoMemory() has nothing to do).
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isVideoMemoryUpToDate () const noexcept
			{
				const Base::MutexLock lock{m_localDataAccess};

				return m_positionsSynchronized;
			}

			/**
			 * @brief Reset the local data.
			 */
			void
			resetModelMatrices () noexcept
			{
				const Base::MutexLock lock{m_localDataAccess};

				/* NOTE: resetLocalData() marks the GPU data out of date, under this lock. */
				this->resetLocalData();
			}

		private:

			/**
			 * @brief Push constant strategy for Multiple (shadow casting).
			 *
			 * @par Matrix Distribution
			 * | Mode	  | Push Constants | VBO Content | UBO Content				   |
			 * |-----------|----------------|-------------|-------------------------------|
			 * | Cubemap   | frameIndex		 | M per inst. | VP[6] indexed by gl_ViewIndex |
			 * | Billboard | V + jitter + frameIndex | pos + scale | projection from the view block |
			 * | Simple	| VP + jitter + frameIndex | M per inst. | -							 |
			 *
			 * @par Key Difference from Unique
			 * Multiple stores Model matrices in a VBO (one per instance), so we never
			 * push M via push constants. For cubemap, this means no MATRIX at all.
			 *
			 * @par Frame index
			 * Every mode pushes the frame index of the layer's flipbook, the member that ends the matrices and the jitter
			 * (offset 72; a cascade's index follows it): the cutout of an
			 * animated material samples it in the depth-only pass too (pushFrameIndexAlone() for a cubemap).
			 *
			 * @par Billboard Mode
			 * Sprites get V alone (76 bytes with the jitter and the frame index); the shader takes the projection from the view block.
			 * The VBO contains position + scale, not full matrices.
			 */
			void pushMatricesForShadowCasting (const RenderPassContext & passContext, const PushConstantContext & pushContext, const Base::Math::CartesianFrame< float > * worldCoordinates) const noexcept override;

			/**
			 * @brief Push constant strategy for Multiple (scene rendering).
			 *
			 * @par Matrix Distribution
			 * | Mode			  | Push Constants | VBO Content | UBO Content				   |
			 * |-------------------|----------------|-------------|-------------------------------|
			 * | Cubemap		   | frameIndex		 | M per inst. | VP[6] indexed by gl_ViewIndex |
			 * | Advanced/Billboard| V + jitter + frameIndex | M per inst. | projection from the view block |
			 * | Simple			| VP + jitter + frameIndex | M per inst. | -							 |
			 *
			 * @par Key Difference from Unique
			 * Multiple stores Model matrices in a VBO (one per instance), so we never
			 * push M via push constants. For cubemap, this means no MATRIX at all
			 * - the most efficient path for GPU instancing.
			 *
			 * @par Mode Selection
			 * - **Cubemap**: the frame index alone (M in VBO, VP in UBO), pushFrameIndexAlone()
			 * - **Advanced**: Lighting needs V for world-space reconstruction
			 * - **Billboard**: V needed to compute camera-facing orientation
			 * - **Simple**: Just VP, shader computes final position as VP * M * vertex
			 */
			void pushMatricesForRendering (const RenderPassContext & passContext, const PushConstantContext & pushContext, const Base::Math::CartesianFrame< float > * worldCoordinates) const noexcept override;

			/**
			 * @brief Pushes the frame index of the layer's flipbook alone, at its place in the instanced block.
			 * @note RENDER thread, while a pass is recorded. For the targets that push no matrix (a cubemap): until
			 * 2026-12-24 they pushed nothing, and an animated material read a frame index nobody had written.
			 * @pre pushContext.pipelineLayout is the layout of the bound program, whose push-constant range covers the
			 * instanced block (V|VP + jitter + frameIndex, 76 bytes).
			 * @param passContext The pass being recorded.
			 * @param pushContext The draw being recorded.
			 */
			void pushFrameIndexAlone (const RenderPassContext & passContext, const PushConstantContext & pushContext) const noexcept;

			/** @copydoc EmEn::Graphics::RenderableInstance::Abstract::instanceCount() */
			[[nodiscard]]
			uint32_t
			instanceCount () const noexcept override
			{
				return m_activeInstanceCount.load(std::memory_order_relaxed);
			}

			/** @copydoc EmEn::Graphics::RenderableInstance::Abstract::bindInstanceModelLayer(const Vulkan::CommandBuffer &, uint32_t, uint32_t) const */
			void bindInstanceModelLayer (const Vulkan::CommandBuffer & commandBuffer, uint32_t layerIndex, uint32_t LODLevel) const noexcept override;

			/** @copydoc EmEn::Graphics::RenderableInstance::Abstract::instanceModelBufferHandle() const */
			[[nodiscard]]
			VkBuffer
			instanceModelBufferHandle () const noexcept override
			{
				return m_vertexBufferObject != nullptr ? m_vertexBufferObject->handle() : VK_NULL_HANDLE;
			}

			/**
			 * @brief Creates the model matrices.
			 * @param device A reference to the device smart-pointer.
			 * @return bool
			 */
			[[nodiscard]]
			bool createOnHardware (const std::shared_ptr< Vulkan::Device > & device) noexcept;

			/**
			 * @brief Resets local data to identity matrices.
			 */
			void resetLocalData () noexcept EMEN_REQUIRES(m_localDataAccess);

			/**
			 * @brief Converts a list of coordinates to a list of model matrices.
			 * @param coordinates A reference to a list of coordinates.
			 * @param modelMatrices A reference to a list of model matrices.
			 * @param strict Ensure the two vectors are the same size. Default no.
			 * @return bool
			 */
			static bool coordinatesToModelMatrices (const std::vector< Base::Math::CartesianFrame< float > > & coordinates, std::vector< Base::Math::Matrix< 4, float > > & modelMatrices, bool strict = false) noexcept;

			/* Position vector (vec3 aligned to a vec4) + scale vector (vec3 aligned to a vec4) */
			//static constexpr uint32_t SpriteVBOElementCount = 4UL + 4UL;
			//static constexpr uint32_t SpriteVBOElementBytes = 16UL + 16UL;
			/* Model matrix 4x4 (4 x vec4) + normal matrix 3x3 (3 x vec3 aligned to a vec4) */
			//static constexpr uint32_t MeshVBOElementCount = 16UL + 12UL;
			//static constexpr uint32_t MeshVBOElementBytes = 64UL + 48UL;

			/* Position vector + scale vector */
			static constexpr uint32_t SpriteVBOElementCount{3U + 3U};
			/* Model matrix 4x4 + normal matrix 3x3 */
			static constexpr uint32_t MeshVBOElementCount{16U + 9U};
			/* Model matrix 4x4 + normal matrix 3x3 + previous model matrix 4x4 (motion history) */
			static constexpr uint32_t MeshVBOWithHistoryElementCount{16U + 9U + 16U};

			/**
			 * @brief Returns the per-instance element count of the mesh VBO layout.
			 * @note Depends on the EnableInstanceMotionHistory creation flag.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			meshVBOElementCount () const noexcept
			{
				return this->isFlagEnabled(EnableInstanceMotionHistory) ? MeshVBOWithHistoryElementCount : MeshVBOElementCount;
			}

			/* NOTE: Created by the constructor (createOnHardware()), never replaced: only its content changes, under
			 * m_localDataAccess (updateVideoMemory()). */
			std::unique_ptr< Vulkan::VertexBufferObject > m_vertexBufferObject;
			/** @brief Guards the local data between the logic thread (updating it) and the render thread (uploading it). */
			mutable Base::Mutex m_localDataAccess;
			/* NOTE: Shared by the logic thread (updateLocalData()) and the render thread (updateVideoMemory()). */
			std::vector< float > m_localData EMEN_GUARDED_BY(m_localDataAccess);
			/** @brief Whether the GPU buffer holds the local data: cleared by whoever changes the local data, set by the
			 * upload, both under the mutex. It was bit 0 of the instance's flag word, written by the logic thread at
			 * every update while the rendering thread read the word's configuration bits. */
			bool m_positionsSynchronized EMEN_GUARDED_BY(m_localDataAccess){false};
			const uint32_t m_instanceCount{0};
			std::atomic< uint32_t > m_activeInstanceCount{0};
	};
}
