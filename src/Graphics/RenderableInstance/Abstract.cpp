/*
 * src/Graphics/RenderableInstance/Abstract.cpp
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

#include "Abstract.hpp"

/* Project configuration. */
#include "emeraude_config.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <bit>
#include <optional>
#include <ranges>
#include <sstream>
#include <utility>

/* Local inclusions. */
#include "Animation/Skin.hpp"
#include "BlobTrait.hpp"
#include "Graphics/BindlessTextureManager.hpp"
#include "Graphics/Frustum.hpp"
#include "Graphics/Geometry/LODView.hpp"
#include "Graphics/Geometry/MeshShadingSurface.hpp"
#include "Graphics/Material/ShaderReloader.hpp"
#include "Graphics/PerceptualQualityFactor.hpp"
#include "Graphics/Renderable/SkeletalDataTrait.hpp"
#include "Graphics/RenderableInstance/PathPoints.hpp"
#include "Graphics/RenderableInstance/RenderContext.hpp"
#include "Graphics/RenderableInstance/RenderStateTracker.hpp"
#include "Graphics/Renderer.hpp"
#include "Graphics/RenderTarget/Abstract.hpp"
#include "Graphics/ViewMatricesInterface.hpp"
#include "Math/Base.hpp"
#include "PrimaryServices.hpp"
#include "Resources/ResourceTrait.hpp"
#include "Saphir/Generator/SceneRendering.hpp"
#include "Saphir/Generator/ShadowCasting.hpp"
#include "Saphir/Generator/SkinningLayoutHelper.hpp"
#include "Saphir/Generator/TBNSpaceRendering.hpp"
#include "Saphir/Keys.hpp"
#include "Saphir/Program.hpp"
#include "Saphir/SetIndexes.hpp"
#include "Scenes/Component/AbstractLightEmitter.hpp"
#include "Scenes/SceneInstanceTransforms.hpp"
#include "Tracer.hpp"
#include "Vulkan/AccelerationStructureBuilder.hpp"
#include "Vulkan/Buffer.hpp"
#include "Vulkan/CommandBuffer.hpp"
#include "Vulkan/DeferredDestructor.hpp"
#include "Vulkan/DescriptorPool.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/DescriptorSetLayout.hpp"
#include "Vulkan/Device.hpp"
#include "Vulkan/Framebuffer.hpp"
#include "Vulkan/GraphicsPipeline.hpp"
#include "Vulkan/MemoryFamily.hpp"
#include "Vulkan/MemoryRegion.hpp"
#include "Vulkan/PhysicalDevice.hpp"
#include "Vulkan/PipelineLayout.hpp"
#include "Vulkan/RenderPass.hpp"
#include "Vulkan/ShaderStorageBufferObject.hpp"

namespace EmEn::Graphics::RenderableInstance
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Vulkan;
	using namespace Saphir;
	using namespace Saphir::Keys;

	constexpr auto TracerTag{"RenderableInstance"};

	namespace
	{
		/**
		 * @brief Returns the shader stages a program's per-vertex push constants are visible to.
		 * @param program A reference to the program.
		 * @return VkShaderStageFlags
		 */
		[[nodiscard]]
		VkShaderStageFlags
		perVertexPushConstantStages (const Saphir::Program & program) noexcept
		{
			if ( program.hasMeshShader() )
			{
				return program.perVertexStageFlags();
			}

			if ( program.hasGeometryShader() )
			{
				return VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_GEOMETRY_BIT;
			}

			return VK_SHADER_STAGE_VERTEX_BIT;
		}

		/**
		 * @brief Draws a MESH-SHADING surface (Geometry::MeshShadingSurface): pushes its tiling and the camera its
		 * tiles are subdivided for, then launches one task workgroup per tile.
		 * @note The camera is world-space and the surface's object space is taken as the world (the ground sits at
		 * the origin), as for a heightfield. The InstanceTransforms slot rides in the view vec4's w, as raw bits:
		 * a mesh workgroup has no gl_InstanceIndex (Saphir::Generator::meshSurfaceInstanceIndexExpression()).
		 */
		void
		drawMeshShadingSurface (const Geometry::Interface & geometry, const CommandBuffer & commandBuffer, const PushConstantContext & pushContext, const Saphir::Program & program, const Geometry::LODView & view, uint32_t instanceSlot, bool shadowPass) noexcept
		{
			/* A detail window follows the view of the pass: its tiling is asked for that view. */
			const auto surface = geometry.meshShadingSurfaceFor(view);

			if ( !surface.has_value() || surface->tileCountX == 0 || surface->tileCountZ == 0 || pushContext.pipelineLayout == nullptr )
			{
				return;
			}

			/* A shadow map keeps the relief band of the main view (a caster flat where its receiver is dug would shade it
			 * whole) but never its zoom: every tile around the camera is drawn there, not the few a long lens sees, and a
			 * coarser quad reads the mean height of what it covers. */
			const auto quadPerMetre = shadowPass ? std::max(surface->quadPerMetre, Geometry::MeshShadingSurface::DefaultQuadPerMetre) : surface->quadPerMetre;

			const std::array< float, 12 > surfaceConstants{
				surface->originX, surface->originZ, surface->tileSize, surface->uvPerMeter,
				view.position[X], view.position[Y], view.position[Z], std::bit_cast< float >(instanceSlot),
				surface->reliefStart, surface->reliefEnd, quadPerMetre, distanceHardening(view.perceptualQualityFactor)
			};

			vkCmdPushConstants(commandBuffer.handle(), pushContext.pipelineLayout->handle(), pushContext.stageFlags, program.meshSurfacePushConstantOffset(), static_cast< uint32_t >(sizeof(surfaceConstants)), surfaceConstants.data());

			commandBuffer.drawMeshTasks(surface->tileCountX, surface->tileCountZ, 1);
		}

		/**
		 * @brief Records the draws of an adaptive geometry for one pass: its parts at the level the LOD
		 * camera dictates, culled by the pass's own frustum, then the stitching between levels.
		 * @note ⚠️ The LOD camera is not always the pass's camera. For a shadow map it is the MAIN
		 * camera — the receiver's — so the caster is the same mesh as the surface it shadows, while
		 * the light's frustum still decides what the map contains. A multi-view target (cubemap,
		 * cascades) draws every part: one draw covers every view, so no single frustum applies.
		 * @note ⚠️ Never the whole index buffer for such a geometry: it holds every level of every part,
		 * one strip range per level over the SAME quads plus the stitching, so a plain draw stacked
		 * eight surfaces into the shadow map — 45 974 784 indices per pass on a 4096-division terrain
		 * (2026-09-22).
		 */
		void
		drawAdaptiveGeometry (const Geometry::Interface & geometry, const Frustum * cullingVolume, const Geometry::LODView & lodView, const CartesianFrame< float > * worldCoordinates, const CommandBuffer & commandBuffer, uint32_t instanceCount, uint32_t firstInstance, const PushConstantContext & pushContext, const Saphir::Program & program) noexcept
		{
			geometry.prepareAdaptiveRendering(lodView, cullingVolume, worldCoordinates);

			const auto drawCallCount = geometry.getAdaptiveDrawCallCount();

			/* A heightfield draws ONE patch per node: the node's placement and the camera its level was
			 * selected for are pushed right before its draw (Saphir::Generator::Abstract::declareMatrixPushConstantBlock()).
			 * The camera is the SAME one the selection used, so the vertex stage morphs exactly where the
			 * selection put the boundaries. */
			const bool pushesNodes = program.wasHeightfieldSurfaceEnabled() && pushContext.pipelineLayout != nullptr;
			std::array< float, 8 > nodeConstants{0.0F, 0.0F, 0.0F, 0.0F, lodView.position[X], lodView.position[Y], lodView.position[Z], 0.0F};

			for ( uint32_t drawCallIndex = 0; drawCallIndex < drawCallCount; ++drawCallIndex )
			{
				const auto range = geometry.getAdaptiveDrawCallRange(drawCallIndex);

				if ( pushesNodes )
				{
					const auto node = geometry.getAdaptiveDrawCallConstants(drawCallIndex);

					std::ranges::copy(node, nodeConstants.begin());

					vkCmdPushConstants(commandBuffer.handle(), pushContext.pipelineLayout->handle(), pushContext.stageFlags, program.heightfieldPushConstantOffset(), static_cast< uint32_t >(sizeof(nodeConstants)), nodeConstants.data());
				}

				commandBuffer.drawIndexed(range[0], range[1], instanceCount, firstInstance);
			}

			const auto stitchingCount = geometry.getStitchingDrawCallCount();

			for ( uint32_t stitchIndex = 0; stitchIndex < stitchingCount; ++stitchIndex )
			{
				const auto range = geometry.getStitchingDrawCallRange(stitchIndex);

				commandBuffer.drawIndexed(range[0], range[1], instanceCount, firstInstance);
			}
		}
	}

	/* Rendered-frame cursor for the skinning per-frame upload (render thread only). */
	uint64_t Abstract::s_skinningFrameCursor{0};

	bool
	Abstract::bindPerModelSet (const CommandBuffer & commandBuffer, const PipelineLayout & pipelineLayout, uint32_t setIndex, uint32_t LODLevel, const RenderTarget::Abstract & renderTarget) const noexcept
	{
		/* A heightfield's surface is the GEOMETRY's (one clipmap, whatever the instance), selected
		 * for the frame being recorded by Geometry::Interface::updateSurfaceVideoMemory(). */
		if ( const auto * geometry = m_renderable->geometry(LODLevel); geometry != nullptr && geometry->heightfieldSurfaceEnabled() )
		{
			/* Marked even when the set is not ready yet: that is how a surface drawn for the first time gets its first
			 * update (Renderer::updateSurfaceGeometries() only updates the surfaces drawn in the previous frame). */
			geometry->markSurfaceDrawn(s_skinningFrameCursor);

			const auto * surfaceDS = geometry->surfaceDescriptorSet();

			if ( surfaceDS == nullptr )
			{
				/* NOTE: A surface this frame did not update (drawn for the first time) skips this draw on purpose; one
				 * that WAS updated and still has no set breaks the contract. */
				if ( geometry->surfaceUpdatedFrame() == s_skinningFrameCursor )
				{
					this->traceMissingDescriptorSet("PerModel (heightfield surface)", renderTarget);
				}

				return false;
			}

			commandBuffer.bind(*surfaceDS, pipelineLayout, VK_PIPELINE_BIND_POINT_GRAPHICS, setIndex);

			return true;
		}

		if ( !this->hasSkinningResources() )
		{
			this->traceMissingDescriptorSet("PerModel (skinning)", renderTarget);

			return false;
		}

		/* Upload the staged pose ONCE per frame; every pass then binds the same section. */
		commandBuffer.bind(*this->flushSkinningMatrices(), pipelineLayout, VK_PIPELINE_BIND_POINT_GRAPHICS, setIndex);

		return true;
	}

	Abstract::~Abstract ()
	{
		/* NOTE: An instance can be destroyed at runtime (actor death) while command
		 * buffers referencing its GPU resources are still in flight (per-frame BLAS
		 * refit, skinning compute, draws): retire them instead of destroying in place.
		 * Retirement order matters within a tick (FIFO destruction): the acceleration
		 * structure goes first, then the buffers it references, then the descriptor
		 * sets before their pool. */
		if ( m_deferredDestructor != nullptr )
		{
			m_deferredDestructor->retireObject(std::move(m_rtSkinnedBLAS));
			m_deferredDestructor->retireObject(std::move(m_rtSkinnedMirrorBuffer));
			m_deferredDestructor->retireObject(std::move(m_rtRefitScratchBuffer));
			m_deferredDestructor->retireObject(std::move(m_skinningSSBO));

			for ( auto & descriptorSet : m_skinningDescriptorSets )
			{
				m_deferredDestructor->retireObject(std::move(descriptorSet));
			}

			m_skinningDescriptorSets.clear();

			m_deferredDestructor->retireObject(std::move(m_skinningDescriptorPool));
		}
	}

	Matrix< 4, float >
	Abstract::worldModelMatrix (const CartesianFrame< float > & worldCoordinates, const Vector< 3, float > & cameraPosition) const noexcept
	{
		if ( !m_renderable->isSprite() )
		{
			return worldCoordinates.getModelMatrix();
		}

		return m_renderable->isUprightSprite() ?
			worldCoordinates.getUprightSpriteModelMatrix(cameraPosition) :
			worldCoordinates.getSpriteModelMatrix(cameraPosition);
	}

	void
	Abstract::applyLocalTransformation (Matrix< 4, float > & modelMatrix, uint32_t readStateIndex) const noexcept
	{
		if ( m_transformationMatrixApplies.load(std::memory_order_acquire) )
		{
			modelMatrix *= this->transformationMatrix(readStateIndex);
		}

		if ( m_renderable->isSprite() )
		{
			return;
		}

		if ( const auto scale = m_renderable->uniformScale(); scale != 1.0F )
		{
			modelMatrix *= Matrix< 4, float >::scaling(scale);
		}
	}

	void
	Abstract::stageInstanceTransforms (Scenes::SceneInstanceTransforms & instanceTransforms, const CartesianFrame< float > * worldCoordinates, const Vector< 3, float > & cameraPosition, uint32_t readStateIndex, bool advanceHistory) noexcept
	{
		/* Prepare the model matrix (M).
		 * NOTE: Mirror of Unique::pushMatricesForRendering() — the staged matrix must be
		 * exactly what the push constant path would have computed for this instance. */
		Matrix< 4, float > modelMatrix;

		/* NOTE: If world coordinates are a nullptr, we assume to render the object at the origin. */
		if ( worldCoordinates != nullptr )
		{
			modelMatrix = this->worldModelMatrix(*worldCoordinates, cameraPosition);
		}

		this->applyLocalTransformation(modelMatrix, readStateIndex);

		/* Previous model matrix: the matrix staged at the previous rendered frame by the
		 * primary view. Before the first primary staging (or after a long culling gap, an
		 * accepted approximation), fall back to the current matrix — zero object velocity
		 * beats a bogus one on the first visible frame. */
		m_instanceTransformsSlot = instanceTransforms.stageEntry(modelMatrix, m_hasModelHistory ? m_lastModelMatrix : modelMatrix);
		m_instanceTransformsFrameSerial = instanceTransforms.frameSerial();

		/* A pulled-vertex instance (a path): its points go with the entry, under the same slot. */
		if ( m_pathPoints != nullptr )
		{
			m_pathPoints->stage(instanceTransforms, m_instanceTransformsSlot, readStateIndex, advanceHistory, modelMatrix);
		}

		/* NOTE: Only the primary view staging advances the history (once per rendered
		 * frame); render-to-texture stagings would otherwise zero the motion. */
		if ( advanceHistory )
		{
			m_lastModelMatrix = modelMatrix;
			m_hasModelHistory = true;
		}
	}

	bool
	Abstract::isDrawnInScene (uint32_t readStateIndex) const noexcept
	{
		return m_pathPoints == nullptr || m_pathPoints->isDrawnInScene(readStateIndex);
	}

	bool
	Abstract::createSkinningResources (const std::shared_ptr< Device > & device, const std::shared_ptr< DescriptorSetLayout > & descriptorSetLayout, uint32_t boneCount, uint32_t sectionCount) noexcept
	{
		if ( boneCount == 0 || sectionCount == 0 || device == nullptr || descriptorSetLayout == nullptr )
		{
			return false;
		}

		/* NOTE: Interleaved {current, previous} bone matrices (stride 2) for the
		 * motion-vectors double skinning — twice the bind-pose-only size. */
		m_skinningPoseSize = static_cast< VkDeviceSize >(boneCount * 2UL * 16UL * sizeof(float));

		/* One section per frame in flight, each aligned for a descriptor buffer offset. */
		const auto minAlignment = device->physicalDevice()->propertiesVK10().limits.minStorageBufferOffsetAlignment;
		m_skinningSectionSize = minAlignment * Math::alignCount(m_skinningPoseSize, minAlignment);

		const auto bufferSize = m_skinningSectionSize * sectionCount;

		/* Create the SSBO (host-visible; the render thread writes ONE section per frame). */
		m_skinningSSBO = std::make_unique< ShaderStorageBufferObject >(device, bufferSize, true);
		m_skinningSSBO->setIdentifier(TracerTag, "SkinningMatrices", "SSBO");

		/* ⚠️ MoltenVK (VK_KHR_portability_subset): this SSBO must own its device memory. A VMA block
		 * is ONE MTLBuffer shared by every sub-allocated VkBuffer, and MoltenVK tracks the Metal
		 * argument-buffer residency (useResource:stages:) PER MTLBuffer from the stage flags of
		 * whichever descriptor set referenced it last. Sharing a block with buffers bound through
		 * sets of other stage flags (instance transforms VERTEX-only, RT SSBOs FRAGMENT) left the
		 * block non-resident for the vertex stage on a random ~1/3 of the frames: every bone read
		 * zero and the whole skinned mesh collapsed (KhronosGroup/MoltenVK#1870). Measured Sep 2026
		 * on Apple M2: 0/4 launches with a dedicated allocation against ~2/3 of 22 launches without.
		 * Tested on the EXTENSION, never on the platform: other drivers need no residency. */
		if ( device->physicalDevice()->hasPortabilitySubset() )
		{
			m_skinningSSBO->setDedicatedMemory(true);
		}

		if ( !m_skinningSSBO->createOnHardware() )
		{
			Tracer::error(TracerTag, "Unable to create skinning SSBO !");

			m_skinningSSBO.reset();

			return false;
		}

		/* Create descriptor pool (one SSBO descriptor set per section, free-able). */
		m_skinningDescriptorPool = std::make_shared< DescriptorPool >(
			device,
			std::vector< VkDescriptorPoolSize >{{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, sectionCount}},
			sectionCount,
			VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT
		);

		if ( !m_skinningDescriptorPool->createOnHardware() )
		{
			Tracer::error(TracerTag, "Unable to create skinning descriptor pool !");

			m_skinningSSBO.reset();
			m_skinningDescriptorPool = nullptr;

			return false;
		}

		/* Allocate one descriptor set per section, each on its fixed offset/range. The shader
		 * still sees bones[] from index 0 — the section split is invisible to the pipeline. */
		m_skinningDescriptorSets.reserve(sectionCount);

		for ( uint32_t section = 0; section < sectionCount; ++section )
		{
			auto descriptorSet = std::make_unique< DescriptorSet >(m_skinningDescriptorPool, descriptorSetLayout);

			const VkDescriptorBufferInfo bufferInfo{
				.buffer = m_skinningSSBO->handle(),
				.offset = m_skinningSectionSize * section,
				.range = m_skinningPoseSize
			};

			if ( !descriptorSet->create() || !descriptorSet->writeStorageBuffer(0, bufferInfo) )
			{
				Tracer::error(TracerTag, "Unable to allocate/write a skinning descriptor set !");

				m_skinningSSBO.reset();
				m_skinningDescriptorPool = nullptr;
				m_skinningDescriptorSets.clear();

				return false;
			}

			m_skinningDescriptorSets.emplace_back(std::move(descriptorSet));
		}

		/* Initialize EVERY section with identity matrices (current AND previous slots) so the
		 * mesh renders in bind pose with zero pose velocity until the first animation
		 * frame uploads real skinning matrices. */
		{
			std::vector< Matrix< 4, float > > identityMatrices(static_cast< size_t >(boneCount) * 2UL);

			for ( uint32_t section = 0; section < sectionCount; ++section )
			{
				m_skinningSSBO->writeData(MemoryRegion{
					identityMatrices.data(),
					identityMatrices.size() * sizeof(Matrix< 4, float >),
					static_cast< size_t >(m_skinningSectionSize * section)
				});
			}
		}

		/* The publication, LAST: the logic thread stages its poses from here on (hasSkinningResources()). */
		m_skinningResourcesPublished.store(true, std::memory_order_release);

		return true;
	}

	bool
	Abstract::updateSkinningMatrices (const std::vector< Matrix< 4, float > > & matrices) noexcept
	{
		/* NOTE: The logic thread. The published flag, never the buffer pointer the rendering thread is writing. */
		if ( !this->hasSkinningResources() || matrices.empty() )
		{
			return false;
		}

		const Base::MutexLock lock{m_skinningStagingMutex};

		/* Interleaved {current, previous} (stride 2) — matches the vertex shader layout
		 * (double skinning for the motion vectors). The logic thread writes the CURRENT slots only:
		 * the previous pose is the one the PREVIOUS RENDERED FRAME skinned with, known only to the
		 * render thread (flushSkinningMatrices). Archiving it here, once per logic tick, reported the
		 * last tick's motion on every frame rendered between two ticks while the geometry stood
		 * still — the TAA reprojected along it and combed the Paladin's sword (2026-09-28). */
		m_skinningStaging.resize(matrices.size() * 2UL);

		for ( size_t index = 0; index < matrices.size(); ++index )
		{
			m_skinningStaging[index * 2UL] = matrices[index];
		}

		/* NOTE: No GPU write here — the logic thread only STAGES. The render thread uploads
		 * once per rendered frame into the section of the frame being recorded
		 * (flushSkinningMatrices), so every pass of a frame skins with the same pose. */
		return true;
	}

	const DescriptorSet *
	Abstract::flushSkinningMatrices () const noexcept
	{
		const auto frameCursor = s_skinningFrameCursor;

		/* Already flushed for this frame: every subsequent pass (shadow, ambient, lights, TBN)
		 * binds the SAME section — that invariant is the fix for the pose desynchronization. */
		if ( m_skinningUploadedFrame == frameCursor )
		{
			return m_skinningDescriptorSets[m_skinningBoundSection].get();
		}

		const auto section = static_cast< uint32_t >(frameCursor % m_skinningDescriptorSets.size());

		{
			const Base::MutexLock lock{m_skinningStagingMutex};

			/* Empty staging (no animation played yet): the sections hold the identity poses
			 * written at creation, binding the section as-is is correct. */
			if ( !m_skinningStaging.empty() )
			{
				const auto boneCount = m_skinningStaging.size() / 2UL;

				/* The previous pose is the one the previous rendered frame skinned with, so the motion
				 * vectors match what reached the screen: zero between two logic ticks, one tick when one
				 * landed, two when two did. An instance not uploaded on the immediately previous frame
				 * (culled, first frame, bone count change) has no such pose: zero pose velocity. */
				if ( m_skinningUploadedFrame + 1 != frameCursor || m_previousRenderedSkinningMatrices.size() != boneCount )
				{
					m_previousRenderedSkinningMatrices.resize(boneCount);

					for ( size_t index = 0; index < boneCount; ++index )
					{
						m_previousRenderedSkinningMatrices[index] = m_skinningStaging[index * 2UL];
					}
				}

				for ( size_t index = 0; index < boneCount; ++index )
				{
					m_skinningStaging[(index * 2UL) + 1UL] = m_previousRenderedSkinningMatrices[index];
					m_previousRenderedSkinningMatrices[index] = m_skinningStaging[index * 2UL];
				}

				m_skinningSSBO->writeData(MemoryRegion{
					m_skinningStaging.data(),
					m_skinningStaging.size() * sizeof(Matrix< 4, float >),
					static_cast< size_t >(m_skinningSectionSize * section)
				});
			}
		}

		m_skinningBoundSection = section;
		m_skinningUploadedFrame = frameCursor;

		return m_skinningDescriptorSets[section].get();
	}

	bool
	Abstract::createRTSkinnedGeometryResources (AccelerationStructureBuilder & builder, const Geometry::Interface & geometry) noexcept
	{
		/* Idempotent: resources already exist. */
		if ( m_rtSkinnedBLAS != nullptr )
		{
			return true;
		}

		/* The compute pass reads the bone matrices SSBO: without skinning resources there
		 * is no pose to mirror (the bind-pose statue problem this path exists to solve). */
		if ( !this->hasSkinningResources() )
		{
			return false;
		}

		/* Skinned geometry is always a TriangleList (the TriangleStrip CPU-indices
		 * conversion path is not supported by the refit). */
		if ( geometry.topology() != Topology::TriangleList )
		{
			return false;
		}

		const auto * vbo = geometry.vertexBufferObject();

		if ( vbo == nullptr || !vbo->isCreated() )
		{
			return false;
		}

		const auto * ibo = geometry.indexBufferObject();
		const bool hasIndices = ibo != nullptr && ibo->isCreated();
		const auto device = vbo->device();

		/* Mirror buffer: full vertex layout copy (same stride and attribute offsets), so
		 * GPUMeshMetaData offsets stay valid and the trace shaders need no special case. */
		const auto floatsPerVertex = vbo->vertexElementCount();
		const auto mirrorSize = static_cast< VkDeviceSize >(vbo->vertexCount()) * floatsPerVertex * sizeof(float);

		m_rtSkinnedMirrorBuffer = std::make_unique< Buffer >(
			device, 0, mirrorSize,
			VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR,
			false
		);
		m_rtSkinnedMirrorBuffer->setIdentifier(TracerTag, "RTSkinnedMirror", "Buffer");
		m_rtSkinnedMirrorBuffer->setMemoryFamily(Vulkan::MemoryFamily::RayTracing, TracerTag);

		if ( !m_rtSkinnedMirrorBuffer->createOnHardware() )
		{
			Tracer::error(TracerTag, "Unable to create the RT skinned mirror buffer !");

			m_rtSkinnedMirrorBuffer.reset();

			return false;
		}

		/* Refit inputs: same sub-geometry partition as the static BLAS path
		 * (Geometry::Interface::buildAccelerationStructure), vertex data = mirror. */
		BLASGeometryInput sharedHeader{};
		sharedHeader.vertexBuffer = m_rtSkinnedMirrorBuffer->handle();
		sharedHeader.vertexCount = vbo->vertexCount();
		sharedHeader.vertexStride = floatsPerVertex * static_cast< uint32_t >(sizeof(float));

		const auto totalIndexCount = hasIndices ? ibo->indexCount() : 0U;

		if ( hasIndices )
		{
			sharedHeader.indexBuffer = ibo->handle();
			sharedHeader.indexType = VK_INDEX_TYPE_UINT32;
		}

		m_rtRefitInputs.clear();

		if ( const auto subGeoCount = geometry.subGeometryCount(); subGeoCount <= 1 )
		{
			BLASGeometryInput single = sharedHeader;
			single.firstIndex = 0;
			single.indexCount = totalIndexCount;
			m_rtRefitInputs.emplace_back(single);
		}
		else
		{
			m_rtRefitInputs.reserve(subGeoCount);

			for ( uint32_t subGeoIndex = 0; subGeoIndex < subGeoCount; ++subGeoIndex )
			{
				const auto range = geometry.subGeometryRange(subGeoIndex); /* {firstIndex, indexCount} */
				BLASGeometryInput sub = sharedHeader;
				sub.firstIndex = range[0];
				sub.indexCount = range[1];
				m_rtRefitInputs.emplace_back(sub);
			}
		}

		/* Initial build from the SOURCE VBO: the bind pose is valid vertex data, while
		 * the mirror is garbage until the first compute dispatch — feeding garbage AABBs
		 * to the AS unit is exactly the class of fault behind Xid-style GPU stalls. */
		auto initialInputs = m_rtRefitInputs;

		for ( auto & input : initialInputs )
		{
			input.vertexBuffer = vbo->handle();
		}

		m_rtSkinnedBLAS = builder.buildBLAS(initialInputs, true);

		if ( m_rtSkinnedBLAS == nullptr )
		{
			Tracer::error(TracerTag, "Unable to build the refit-able BLAS for skinned geometry !");

			m_rtSkinnedMirrorBuffer.reset();
			m_rtRefitInputs.clear();

			return false;
		}

		/* Update scratch buffer (over-allocated for alignment, like the builder's own). */
		constexpr VkDeviceSize ScratchAlignment = 256;

		m_rtRefitScratchBuffer = std::make_unique< Buffer >(
			device, 0, m_rtSkinnedBLAS->updateScratchSize() + ScratchAlignment,
			VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT,
			false
		);
		m_rtRefitScratchBuffer->setIdentifier(TracerTag, "RTRefitScratch", "Buffer");
		m_rtRefitScratchBuffer->setMemoryFamily(Vulkan::MemoryFamily::RayTracing, TracerTag);

		if ( !m_rtRefitScratchBuffer->createOnHardware() )
		{
			Tracer::error(TracerTag, "Unable to create the BLAS refit scratch buffer !");

			m_rtSkinnedBLAS.reset();
			m_rtSkinnedMirrorBuffer.reset();
			m_rtRefitScratchBuffer.reset();
			m_rtRefitInputs.clear();

			return false;
		}

		m_rtRefitScratchAddress = (builder.getBufferDeviceAddress(m_rtRefitScratchBuffer->handle()) + ScratchAlignment - 1) & ~(ScratchAlignment - 1);

		/* Ready-made dispatch description. The influence vec4 and weight vec4 are always
		 * the LAST 8 floats of the vertex layout (see Geometry::getElementCountFromFlags). */
		m_rtSkinningPushConstants.srcAddress = builder.getBufferDeviceAddress(vbo->handle());
		m_rtSkinningPushConstants.dstAddress = builder.getBufferDeviceAddress(m_rtSkinnedMirrorBuffer->handle());
		m_rtSkinningPushConstants.vertexCount = vbo->vertexCount();
		m_rtSkinningPushConstants.floatsPerVertex = floatsPerVertex;
		/* 2 = a full tangent space, 1 = normals only, 0 = positions only. */
		m_rtSkinningPushConstants.tbnMode = 0U;

		if ( geometry.tangentSpaceEnabled() )
		{
			m_rtSkinningPushConstants.tbnMode = 2U;
		}
		else if ( geometry.normalEnabled() )
		{
			m_rtSkinningPushConstants.tbnMode = 1U;
		}
		m_rtSkinningPushConstants.influenceOffset = floatsPerVertex - 8U;

		TraceDebug{TracerTag} <<
			"RT skinned geometry resources created for '" << geometry.name() << "': " <<
			vbo->vertexCount() << " vertices, " << m_rtRefitInputs.size() << " sub-geometries, "
			"mirror " << mirrorSize << " bytes, update scratch " << m_rtSkinnedBLAS->updateScratchSize() << " bytes.";

		return true;
	}

	const Renderable::SkeletalDataTrait *
	Abstract::skeletalSide (const Renderable::Abstract * renderable) noexcept
	{
		return renderable != nullptr ? renderable->skeletalData() : nullptr;
	}

	bool
	Abstract::isFloatingOverlay (uint32_t layerIndex) const noexcept
	{
		const auto * material = m_renderable != nullptr ? m_renderable->material(layerIndex) : nullptr;

		if ( material == nullptr )
		{
			return false;
		}

		if ( !material->writesGeometryBuffer() )
		{
			return true;
		}

		return m_renderable->isSprite() && material->blendingMode() != BlendingMode::None && this->isDepthWriteDisabled();
	}

	Renderable::ProgramCacheKey
	Abstract::buildProgramCacheKey (Renderable::ProgramType programType, RenderPassType renderPassType, uint64_t renderPassIdentity, uint32_t layerIndex) const noexcept
	{
		size_t materialLayoutHash = 0;
		uint32_t materialFlags = 0;
		size_t materialCodegenIdentity = 0;
		bool isBindlessEnabled = false;

		if ( m_renderable != nullptr )
		{
			if ( const auto * material = m_renderable->material(layerIndex); material != nullptr )
			{
				if ( const auto layout = material->descriptorSetLayout(); layout != nullptr )
				{
					materialLayoutHash = layout->getHash();
				}

				/* Codegen-driving flag bits: same layout, structurally different GLSL
				 * (e.g. the alpha-test discard) must not share a cached program. */
				materialFlags = material->flags();
				materialCodegenIdentity = material->codegenIdentity();

				/* Bindless is required by the automatic environment reflections AND by every
				 * lit program: the ambient pass reads the IBL reserved slots (irradiance,
				 * prefiltered environment, BRDF LUT). Keep this condition in sync with the
				 * generation site and the render-time set binding. */
				if ( programType == Renderable::ProgramType::Rendering && (material->useEnvironmentCubemap() || this->isLightingEnabled()) )
				{
					if ( material->serviceProvider().graphicsRenderer().bindlessTextureManager().usable() )
					{
						isBindlessEnabled = true;
					}
				}
			}
		}

		const bool isSkeletalAnimationEnabled = m_skeletalData != nullptr && m_skeletalData->hasSkeletalData();

		return Renderable::ProgramCacheKey{
			.programType = programType,
			.renderPassType = renderPassType,
			.renderPassIdentity = renderPassIdentity,
			.layerIndex = layerIndex,
			.materialLayoutHash = materialLayoutHash,
			.materialFlags = materialFlags,
			.materialCodegenIdentity = materialCodegenIdentity,
			.isInstancing = this->useModelVertexBufferObject(),
			.isLightingEnabled = this->isLightingEnabled(),
			.isDepthTestDisabled = this->isDepthTestDisabled(),
			.isDepthWriteDisabled = this->isDepthWriteDisabled(),
			.isBindlessEnabled = isBindlessEnabled,
			.isSkeletalAnimationEnabled = isSkeletalAnimationEnabled,
			.isInstanceMotionHistory = this->isFlagEnabled(EnableInstanceMotionHistory),
			.isUsingInfinityView = this->isUsingInfinityView()
		};
	}

	bool
	Abstract::isReadyToCastShadows (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, const Renderer & renderer) const noexcept
	{
		if ( m_renderable == nullptr || !m_renderable->isReadyForInstantiation() )
		{
			return false;
		}

		/* NOTE: The program cache lives on the RENDERABLE, shared by every instance of the same
		 * mesh, while the skinning descriptor sets live on the INSTANCE. Without this test, a
		 * second instance of a skeletal mesh would find the cached program, be declared ready,
		 * and never get the PerModel set the sealed pipeline layout demands. */
		if ( this->isMissingSkinningResources() )
		{
			return false;
		}

		static_assert(sizeof(VkRenderPass) == sizeof(uint64_t), "A render pass handle is the 64-bit key of the program cache.");

		const auto renderPassIdentity = renderTarget->framebuffer()->renderPass()->cacheIdentity();
		const auto generation = m_renderable->programCacheGeneration();
		const auto fileGeneration = renderer.shaderMaterialReloader().generation();

		/* Found ready before, for this target, its render pass, the cache and the material files as they are: nothing
		 * removed since. */
		if ( std::ranges::any_of(m_shadowReadyTargets, [&renderTarget, renderPassIdentity, generation, fileGeneration] (const ReadyTarget & readyTarget) {
			return readyTarget.renderTarget == renderTarget.get() && readyTarget.renderPassIdentity == renderPassIdentity && readyTarget.programCacheGeneration == generation && readyTarget.materialFileGeneration == fileGeneration;
		}) )
		{
			return true;
		}

		/* Check if all shadow casting programs exist for all layers. */
		const auto layerCount = m_renderable->layerCount();

		for ( uint32_t layerIndex = 0; layerIndex < layerCount; ++layerIndex )
		{
			const auto cacheKey = this->buildProgramCacheKey(Renderable::ProgramType::ShadowCasting, RenderPassType::SimplePass, renderPassIdentity, layerIndex);

			if ( m_renderable->findCachedProgram(renderTarget, cacheKey) == nullptr )
			{
				return false;
			}
		}

		/* Remembered with the generation read BEFORE the lookups: a removal during them is caught next time. */
		if ( const auto readyIt = std::ranges::find_if(m_shadowReadyTargets, [&renderTarget] (const ReadyTarget & readyTarget) {
			return readyTarget.renderTarget == renderTarget.get();
		}); readyIt != m_shadowReadyTargets.end() )
		{
			readyIt->renderPassIdentity = renderPassIdentity;
			readyIt->programCacheGeneration = generation;
			readyIt->materialFileGeneration = fileGeneration;
		}
		else
		{
			m_shadowReadyTargets.push_back({.renderTarget = renderTarget.get(), .renderPassIdentity = renderPassIdentity, .programCacheGeneration = generation, .materialFileGeneration = fileGeneration});
		}

		return true;
	}

	bool
	Abstract::isRefused (const std::vector< RefusedTarget > & refusals, const std::shared_ptr< RenderTarget::Abstract > & renderTarget, const Renderer & renderer) noexcept
	{
		/* NOTE: The common case, for every instance of every frame: nothing was ever refused. */
		if ( refusals.empty() )
		{
			return false;
		}

		const auto renderPassIdentity = renderTarget->framebuffer()->renderPass()->cacheIdentity();
		const auto retryCount = renderer.failedProgramsRetryCount();
		const auto fileGeneration = renderer.shaderMaterialReloader().generation();

		return std::ranges::any_of(refusals, [&renderTarget, renderPassIdentity, retryCount, fileGeneration] (const RefusedTarget & refusedTarget) {
			return refusedTarget.renderTarget == renderTarget.get() && refusedTarget.renderPassIdentity == renderPassIdentity && refusedTarget.retryCount == retryCount && refusedTarget.materialFileGeneration == fileGeneration;
		});
	}

	void
	Abstract::refuse (std::vector< RefusedTarget > & refusals, const std::shared_ptr< RenderTarget::Abstract > & renderTarget, const Renderer & renderer) noexcept
	{
		const RefusedTarget refusal{
			.renderTarget = renderTarget.get(),
			.renderPassIdentity = renderTarget->framebuffer()->renderPass()->cacheIdentity(),
			.retryCount = renderer.failedProgramsRetryCount(),
			.materialFileGeneration = renderer.shaderMaterialReloader().generation()
		};

		if ( const auto refusedIt = std::ranges::find_if(refusals, [&renderTarget] (const RefusedTarget & refusedTarget) {
			return refusedTarget.renderTarget == renderTarget.get();
		}); refusedIt != refusals.end() )
		{
			*refusedIt = refusal;
		}
		else
		{
			refusals.push_back(refusal);
		}
	}

	bool
	Abstract::isRefusedForRendering (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, const Renderer & renderer) const noexcept
	{
		return isRefused(m_refusedTargets, renderTarget, renderer);
	}

	bool
	Abstract::isRefusedForShadowCasting (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, const Renderer & renderer) const noexcept
	{
		return isRefused(m_shadowRefusedTargets, renderTarget, renderer);
	}

	bool
	Abstract::isReadyToRender (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, const Renderer & renderer, bool shadowMapsEnabled) const noexcept
	{
		if ( m_renderable == nullptr || !m_renderable->isReadyForInstantiation() )
		{
			return false;
		}

		/* NOTE: The program cache lives on the RENDERABLE, shared by every instance of the same
		 * mesh, while the skinning descriptor sets live on the INSTANCE. Without this test, a
		 * second instance of a skeletal mesh would find the cached program, be declared ready,
		 * and never get the PerModel set the sealed pipeline layout demands. */
		if ( this->isMissingSkinningResources() )
		{
			return false;
		}

		/* NOTE: THIS instance's programs were made ready for this target and its CURRENT render pass (a resize recreates
		 * it with a new handle: the programs are stale, the instance is prepared again). Not "the renderable has a
		 * program": its cache is shared by instances whose keys differ (see the declaration). */
		const auto renderPassIdentity = renderTarget->framebuffer()->renderPass()->cacheIdentity();

		/* NOTE: And nothing was removed from the renderable's cache since (a cleared cache makes the instance prepare again
		 * rather than draw with nothing): its generation, a lock-free read — the cache lookup under its lock it replaced ran
		 * for every instance of every frame. */
		const auto generation = m_renderable->programCacheGeneration();
		/* NOTE: A material written in a file gets other programs when its file is edited. */
		const auto fileGeneration = renderer.shaderMaterialReloader().generation();

		return std::ranges::any_of(m_readyTargets, [&renderTarget, renderPassIdentity, generation, fileGeneration, shadowMapsEnabled] (const ReadyTarget & readyTarget) {
			return readyTarget.renderTarget == renderTarget.get() && readyTarget.renderPassIdentity == renderPassIdentity && readyTarget.programCacheGeneration == generation && readyTarget.materialFileGeneration == fileGeneration &&
				/* The programs of the shadowed lights are prepared only while the shadow maps are on. */
				( readyTarget.shadowMapsEnabled || !shadowMapsEnabled );
		});
	}

	bool
	Abstract::isMissingSkinningResources () const noexcept
	{
		if ( this->hasSkinningResources() )
		{
			return false;
		}

		if ( m_skeletalData == nullptr || !m_skeletalData->hasSkeletalData() )
		{
			return false;
		}

		return m_skeletalData->skin().jointCount() > 0;
	}

	bool
	Abstract::prepareSkinningResources (Renderer & renderer) noexcept
	{
		/* NOTE: An instance can be destroyed at runtime (actor death) while frames are
		 * still in flight: keep the deferred destructor at hand for the destructor. */
		m_deferredDestructor = &renderer.deferredDestructor();

		if ( !this->isMissingSkinningResources() )
		{
			return true;
		}

		/* isMissingSkinningResources() answered true: m_skeletalData is not null. */
		const auto boneCount = static_cast< uint32_t >(m_skeletalData->skin().jointCount());
		const auto descriptorSetLayout = Generator::getSkinningDescriptorSetLayout(renderer.layoutManager());

		if ( !this->createSkinningResources(renderer.device(), descriptorSetLayout, boneCount, renderer.framesInFlight()) )
		{
			this->setBroken("Unable to create the skinning resources of a skeletal renderable instance !");

			return false;
		}

		return true;
	}

	bool
	Abstract::getReadyForShadowCasting (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, Renderer & renderer) noexcept
	{
		if ( m_renderable == nullptr )
		{
			return false;
		}

		/* NOTE: The underlying renderable resource is not loaded yet. This is NOT an error:
		 * returning true simply defers the instance. The per-frame render-list build
		 * (Scenes::Scene::checkRenderableInstanceForRendering) re-invokes this method on
		 * subsequent frames until the renderable becomes ready. There is NO event that
		 * relaunches program generation: the resource LoadFinished event only refreshes
		 * entity-level properties (AABB, mass), and Vulkan program/pipeline creation must
		 * run on the render thread, never on the resource loader thread. */
		if ( !m_renderable->isReadyForInstantiation() )
		{
			return true;
		}

		/* Skinning GPU resources, created BEFORE the first program generation (see the method).
		 * The shadow map of a skeletal mesh is generated from the same skinned pose: this entry
		 * point can perfectly run before getReadyForRender(). */
		if ( !this->prepareSkinningResources(renderer) )
		{
			return false;
		}

		const auto layerCount = m_renderable->layerCount();

		if constexpr ( IsDebug )
		{
			if ( layerCount == 0 )
			{
				std::stringstream errorMessage;
				errorMessage <<
					"The renderable interface has no layer ! It must have at least one. "
					"Unable to setup the renderable instance '" << m_renderable->name() << "' for shadow casting.";

				return false;
			}
		}

		const auto renderPassIdentity = renderTarget->framebuffer()->renderPass()->cacheIdentity();

		for ( uint32_t layerIndex = 0; layerIndex < layerCount; ++layerIndex )
		{
			const auto cacheKey = this->buildProgramCacheKey(Renderable::ProgramType::ShadowCasting, RenderPassType::SimplePass, renderPassIdentity, layerIndex);

			/* Try to find a cached program from the Renderable. */
			if ( m_renderable->findCachedProgram(renderTarget, cacheKey) != nullptr )
			{
				continue;
			}

			/* Generate a new program. */
			Generator::ShadowCasting generator{renderTarget, this->shared_from_this(), layerIndex};

			if ( !generator.generateShaderProgram(renderer) )
			{
				/* NOTE: The instance casts no shadow in this target and is not prepared for it again
				 * (isRefusedForShadowCasting()); it is NOT broken: its rendering is untouched, nothing is removed. */
				refuse(m_shadowRefusedTargets, renderTarget, renderer);

				TraceError{TracerTag} <<
					"Unable to generate the shadow-casting program: the instance casts no shadow in this render target.\n"
					"  Renderable  : " << m_renderable->name() << "\n"
					"  RenderTarget: " << renderTarget->id() << " (" << renderTarget->extent().width << "x" << renderTarget->extent().height << ")\n"
					"  Layer	   : " << layerIndex;

				return false;
			}

			/* Cache the program on the Renderable for future instances. */
			m_renderable->cacheProgram(renderTarget, cacheKey, generator.shaderProgram());
		}

		return true;
	}

	bool
	Abstract::prepareRenderingProgram (const Scenes::Scene & scene, const std::shared_ptr< RenderTarget::Abstract > & renderTarget, RenderPassType renderPassType, uint32_t layerIndex, Renderer & renderer) noexcept
	{
		/* If the render target provides a post-process framebuffer (e.g. SwapChain),
		 * grab-pass layers must create pipelines matching that single-sample render pass. */
		const auto * postProcessFB = renderTarget->postProcessFramebuffer();
		const bool isGrabPassLayer = postProcessFB != nullptr && m_renderable->requiresGrabPass(layerIndex);
		const auto renderPassIdentity = (isGrabPassLayer ? postProcessFB : renderTarget->framebuffer())->renderPass()->cacheIdentity();

		const auto cacheKey = this->buildProgramCacheKey(Renderable::ProgramType::Rendering, renderPassType, renderPassIdentity, layerIndex);

		/* Try to find a cached program from the Renderable. */
		if ( m_renderable->findCachedProgram(renderTarget, cacheKey) != nullptr )
		{
			return true;
		}

		/* Generate a new program. */
		std::stringstream shaderProgramName;
		shaderProgramName << "RenderableInstance" << to_string(renderPassType);

		Generator::SceneRendering generator{shaderProgramName.str(), renderTarget, this->shared_from_this(), layerIndex, scene, renderPassType, renderer.primaryServices().settings()};

		/* For grab-pass layers, override the pipeline framebuffer to the post-process
		 * single-sample framebuffer so the pipeline sample count matches. */
		if ( isGrabPassLayer )
		{
			generator.setPipelineFramebuffer(postProcessFB);
		}

		const auto * material = m_renderable->material(layerIndex);

		/* Enable bindless textures flag if:
		 * 1. The material uses automatic reflection, OR the instance is lit (the
		 *	ambient pass reads the IBL reserved slots — irradiance, prefiltered,
		 *	BRDF LUT). Keep in sync with buildProgramCacheKey and the set binding.
		 *	OR it reads the air in front of it there (takesAir(): the render pass, the material and the depth writes, already in the key).
		 * 2. The bindless textures manager is initialized and available */
		if ( material != nullptr && (material->useEnvironmentCubemap() || this->isLightingEnabled() || generator.takesAir()) && renderer.bindlessTextureManager().usable() )
		{
			generator.enableBindlessTextures(true);
		}

		if ( !generator.generateShaderProgram(renderer) )
		{
			std::stringstream errorMessage;
			errorMessage <<
				"Unable to generate the shader program !\n"
				"  Renderable  : " << m_renderable->name() << "\n"
				"  Material	: " << (material != nullptr ? material->name() : "null") << "\n"
				"  RenderTarget: " << to_string(renderTarget->renderType()) << " (" << renderTarget->extent().width << "x" << renderTarget->extent().height << ")\n"
				"  RenderPass  : " << to_string(renderPassType) << "\n"
				"  Layer	   : " << layerIndex << "\n"
				"The instance is not drawn in this render target; the others keep it.";

			/* NOTE: Refused for THIS target and not prepared for it again (isRefusedForRendering()); it is NOT
			 * broken: the other targets keep it, its shadow too, and its component is not removed. */
			refuse(m_refusedTargets, renderTarget, renderer);

			Tracer::error(TracerTag, errorMessage.str());

			return false;
		}

		/* Cache the program on the Renderable for future instances. */
		m_renderable->cacheProgram(renderTarget, cacheKey, generator.shaderProgram());

		return true;
	}

	bool
	Abstract::getReadyForRender (const Scenes::Scene & scene, const std::shared_ptr< RenderTarget::Abstract > & renderTarget, const StaticVector< RenderPassType, MaxPassCount > & renderPassTypes, Renderer & renderer, bool shadowMapsEnabled) noexcept
	{
		if ( m_renderable == nullptr )
		{
			this->setBroken("The renderable instance has no renderable associated !");

			return false;
		}

		/* NOTE: The underlying renderable resource is not loaded yet. This is NOT an error:
		 * returning true simply defers the instance. The per-frame render-list build
		 * (Scenes::Scene::checkRenderableInstanceForRendering) re-invokes this method on
		 * subsequent frames until the renderable becomes ready. There is NO event that
		 * relaunches program generation: the resource LoadFinished event only refreshes
		 * entity-level properties (AABB, mass), and Vulkan program/pipeline creation must
		 * run on the render thread, never on the resource loader thread. */
		if ( !m_renderable->isReadyForInstantiation() )
		{
			return true;
		}

		/* The program cache's generation BEFORE any lookup or generation below: a removal while this runs makes the
		 * instance prepare again (isReadyToRender()). */
		const auto programCacheGeneration = m_renderable->programCacheGeneration();

		/* Skinning GPU resources, created BEFORE the first program generation (see the method). */
		if ( !this->prepareSkinningResources(renderer) )
		{
			return false;
		}

		const auto layerCount = m_renderable->layerCount();

		/* NOTE: These tests only exist in debug mode because they are already performed beyond
		 * isReadyForInstantiation(). */
		if constexpr ( IsDebug )
		{
			if ( layerCount == 0 )
			{
				std::stringstream errorMessage;

				errorMessage <<
					"The renderable interface has no layer ! It must have at least one. "
					"Unable to setup the renderable instance '" << m_renderable->name() << "' for rendering.";

				this->setBroken(errorMessage.str());

				return false;
			}

			/* NOTE: The geometry interface is the same for every layer of the renderable interface. */
			if ( const auto * geometry = m_renderable->geometry(0); geometry == nullptr )
			{
				std::stringstream errorMessage;

				errorMessage <<
					"The renderable interface has no geometry interface ! "
					"Unable to setup the renderable instance '" << m_renderable->name() << "' for rendering.";

				this->setBroken(errorMessage.str());

				return false;
			}
		}

		const auto mainRenderPassIdentity = renderTarget->framebuffer()->renderPass()->cacheIdentity();

		for ( const auto renderPassType : renderPassTypes )
		{
			for ( uint32_t layerIndex = 0; layerIndex < layerCount; layerIndex++ )
			{
				if ( !this->prepareRenderingProgram(scene, renderTarget, renderPassType, layerIndex, renderer) )
				{
					return false;
				}
			}
		}

		/* Every rendering program of THIS instance exists for this target and its render pass: ready (isReadyToRender()). */
		if ( const auto readyIt = std::ranges::find_if(m_readyTargets, [&renderTarget] (const ReadyTarget & readyTarget) {
			return readyTarget.renderTarget == renderTarget.get();
		}); readyIt != m_readyTargets.end() )
		{
			readyIt->renderPassIdentity = mainRenderPassIdentity;
			readyIt->programCacheGeneration = programCacheGeneration;
			readyIt->materialFileGeneration = renderer.shaderMaterialReloader().generation();
			readyIt->shadowMapsEnabled = shadowMapsEnabled;
		}
		else
		{
			m_readyTargets.push_back({.renderTarget = renderTarget.get(), .renderPassIdentity = mainRenderPassIdentity, .programCacheGeneration = programCacheGeneration, .materialFileGeneration = renderer.shaderMaterialReloader().generation(), .shadowMapsEnabled = shadowMapsEnabled});
		}

		/* NOTE: A device without the geometry stage (MoltenVK) cannot build the TBN space program: never attempted. */
		if ( this->isDisplayTBNSpaceEnabled() && renderer.isTBNSpaceRenderingAvailable() )
		{
			/* NOTE: A refusal concerns this display only, which reports it: the instance is ready. */
			static_cast< void >(this->getReadyForTBNSpace(renderTarget, renderer));
		}

		return true;
	}

	bool
	Abstract::getReadyForTBNSpace (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, Renderer & renderer) noexcept
	{
		if ( !renderer.isTBNSpaceRenderingAvailable() || m_renderable == nullptr || !m_renderable->isReadyForInstantiation() )
		{
			return false;
		}

		if ( this->geometryLacksTangentSpace() )
		{
			this->refuseTBNSpace("its geometry has no tangent space in its vertex buffer", false);

			return false;
		}

		const auto layerCount = m_renderable->layerCount();
		const auto renderPassIdentity = renderTarget->framebuffer()->renderPass()->cacheIdentity();

		for ( uint32_t layerIndex = 0; layerIndex < layerCount; layerIndex++ )
		{
			const auto cacheKey = this->buildProgramCacheKey(Renderable::ProgramType::TBNSpace, RenderPassType::SimplePass, renderPassIdentity, layerIndex);

			/* Try to find a cached program from the Renderable. */
			if ( m_renderable->findCachedProgram(renderTarget, cacheKey) != nullptr )
			{
				continue;
			}

			/* Generate a new program. */
			Generator::TBNSpaceRendering generator{renderTarget, this->shared_from_this(), layerIndex};

			if ( !generator.generateShaderProgram(renderer) )
			{
				this->refuseTBNSpace("the TBN space program generation failed", true);

				return false;
			}

			/* Cache the program on the Renderable for future instances. */
			m_renderable->cacheProgram(renderTarget, cacheKey, generator.shaderProgram());
		}

		return true;
	}

	void
	Abstract::setBroken (const std::string & errorMessage, const std::source_location & location) noexcept
	{
		/* NOTE: Traced when the instance BECOMES broken. The scene's per-frame checks call this again for an instance
		 * already broken, for each render target: one error line per instance, per target and per frame. */
		if ( m_broken.exchange(true, std::memory_order_relaxed) )
		{
			return;
		}

		Tracer::error(TracerTag, errorMessage, location);
	}

	bool
	Abstract::geometryLacksTangentSpace () const noexcept
	{
		if ( m_renderable == nullptr || !m_renderable->isReadyForInstantiation() )
		{
			return false;
		}

		const auto * geometry = m_renderable->geometry(0);

		return geometry != nullptr && !geometry->tangentSpaceEnabled();
	}

	void
	Abstract::refuseTBNSpace (const char * reason, bool isFailure) noexcept
	{
		/* NOTE: Reported once per refusal; enableDisplayTBNSpace(true) re-arms the instance. */
		if ( m_TBNSpaceRefused.exchange(true) )
		{
			return;
		}

		const auto & name = m_renderable != nullptr ? m_renderable->name() : std::string{"(none)"};

		if ( isFailure )
		{
			TraceError{TracerTag} << "The TBN space display of renderable '" << name << "' is refused: " << reason << ". It is not retried until it is enabled again.";
		}
		else
		{
			TraceWarning{TracerTag} << "The TBN space display of renderable '" << name << "' is refused: " << reason << ". It is not retried until it is enabled again.";
		}
	}

	std::shared_ptr< Saphir::Program >
	Abstract::resolveProgram (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, const Renderable::ProgramCacheKey & cacheKey) const noexcept
	{
		const auto renderTargetId = reinterpret_cast< uint64_t >(renderTarget.get());

		/* Fast path: linear scan on the small instance-local cache. */
		for ( auto & entry : m_resolvedPrograms )
		{
			if ( entry.renderTargetId == renderTargetId &&
				entry.renderPassIdentity == cacheKey.renderPassIdentity &&
				entry.programType == cacheKey.programType &&
				entry.renderPassType == cacheKey.renderPassType &&
				entry.layerIndex == cacheKey.layerIndex )
			{
				/* The file of the material was edited: this program draws its previous version. */
				if ( entry.materialCodegenIdentity != cacheKey.materialCodegenIdentity )
				{
					auto program = m_renderable->findCachedProgram(renderTarget, cacheKey);

					/* NOTE: Not kept: the program may be prepared later (the shadow maps switched on). */
					if ( program == nullptr )
					{
						return nullptr;
					}

					entry.program = std::move(program);
					entry.materialCodegenIdentity = cacheKey.materialCodegenIdentity;
				}

				return entry.program;
			}
		}

		/* Slow path: fall back to the Renderable's hashtable cache. */
		auto program = m_renderable->findCachedProgram(renderTarget, cacheKey);

		if ( program != nullptr && !m_resolvedPrograms.full() )
		{
			m_resolvedPrograms.emplace_back(ResolvedProgram{
				.renderTargetId = renderTargetId,
				.renderPassIdentity = cacheKey.renderPassIdentity,
				.programType = cacheKey.programType,
				.renderPassType = cacheKey.renderPassType,
				.layerIndex = cacheKey.layerIndex,
				.materialCodegenIdentity = cacheKey.materialCodegenIdentity,
				.program = program
			});
		}

		return program;
	}

	void
	Abstract::traceMissingDescriptorSet (const char * setName, const RenderTarget::Abstract & renderTarget) const noexcept
	{
		if ( m_missingDescriptorSetReported )
		{
			return;
		}

		m_missingDescriptorSetReported = true;

		TraceError{TracerTag} <<
			"Descriptor set contract violation: the sealed pipeline layout declares the '" << setName << "' set, "
			"but the renderable instance cannot provide it. The draw call is skipped.\n"
			"  Renderable  : " << (m_renderable != nullptr ? m_renderable->name() : "null") << "\n"
			"  RenderTarget: " << to_string(renderTarget.renderType()) << " (" << renderTarget.extent().width << "x" << renderTarget.extent().height << ")\n"
			"  NOTE        : the generation-time condition (Saphir::Generator) and the binding-time "
			"condition of that set have diverged. Fix the pair, never the binding alone.";
	}

	void
	Abstract::castShadows (uint32_t readStateIndex, const std::shared_ptr< RenderTarget::Abstract > & renderTarget, uint32_t frameIndex, const Geometry::LODView & lodView, uint32_t layerIndex, const CartesianFrame< float > * worldCoordinates, uint32_t LODLevel, const CommandBuffer & commandBuffer, uint32_t cascadeIndex, const DescriptorSet * sceneTransformsDS) const noexcept
	{
		/* NOTE: Read ONCE: a multiple instance's count is the logic's live value (not published per render state); an
		 * emitter whose last particles just died has nothing to draw (a draw of 0 instances, the Debug "No instance
		 * count" — 4 seen on Windows in the frame a smoke died out, after the scene's own cull). */
		const auto drawnInstances = this->instanceCount();

		if ( drawnInstances == 0 )
		{
			return;
		}

		const auto renderPassIdentity = renderTarget->framebuffer()->renderPass()->cacheIdentity();
		const auto cacheKey = this->buildProgramCacheKey(Renderable::ProgramType::ShadowCasting, RenderPassType::SimplePass, renderPassIdentity, layerIndex);
		const auto program = this->resolveProgram(renderTarget, cacheKey);

		if ( program == nullptr )
		{
			TraceError{TracerTag} <<
				"There is no suitable shadow program for the renderable instance !\n"
				"  Renderable  : " << m_renderable->name() << "\n"
				"  RenderTarget: " << to_string(renderTarget->renderType()) << " (" << renderTarget->extent().width << "x" << renderTarget->extent().height << ")\n"
				"  Layer	   : " << layerIndex << "\n"
				"  CacheKey	: ProgramType=ShadowCasting, RenderPass=" << renderPassIdentity << "\n"
				"  BrokenState : " << (this->isBroken() ? "YES (shader generation failed earlier)" : "no");

			return;
		}

		const auto pipelineLayout = program->pipelineLayout();

		commandBuffer.bind(*program->graphicsPipeline());

		/* NOTE: Set the dynamic viewport and scissor. */
		renderTarget->setViewport(commandBuffer);

		/* Build render pass context (created once per pass, reused for all objects). */
		const RenderPassContext passContext{
			.commandBuffer = &commandBuffer,
			.viewMatrices = &renderTarget->viewMatrices(),
			.readStateIndex = readStateIndex,
			.frameIndex = frameIndex,
			.isCubemap = renderTarget->isCubemap(),
			.isCSM = renderTarget->isCascadedShadowMap()
		};

		/* Build push constant context (pre-computed values for this program). */
		const PushConstantContext pushContext{
			.pipelineLayout = pipelineLayout.get(),
			.layerIndex = layerIndex,
			.stageFlags = perVertexPushConstantStages(*program),
			.useAdvancedMatrices = program->wasAdvancedMatricesEnabled(),
			.useBillboarding = program->wasBillBoardingEnabled(),
			/* A pulled-vertex geometry (a path, drawn by the selection depth pass): its model matrix and its points are
			 * the instance's entry in the instance-transforms SSBO (Saphir::Generator::ShadowCasting). */
			.useInstanceTransforms = program->wasInstanceTransformsEnabled(),
			/* A cutout whose surface reads the world space, or a material that moves the vertices, in a classic 2D target: the model matrix alone. */
			.useViewBlockViewProjection = program->wasViewProjectionFromViewBlockEnabled()
		};

		/* NOTE: Every set goes to the index DECLARED by the sealed pipeline layout, never to a
		 * running counter — a set left unbound can then no longer shift the ones after it.
		 * See the "Descriptor set binding" contract in src/Saphir/AGENTS.md. */
		const auto & setIndexes = program->setIndexes();

		/* NOTE: The view UBO is bound when the sealed layout holds it. Saphir::Generator::ShadowCasting::prepareUniformSets()
		 * decides, and is the list to read:
		 * - Renderable instance uses GPU instancing (needs view matrix from UBO), or its geometry pulls its vertices
		 * - OR render target is a cubemap (multiview needs 6 view matrices from UBO indexed by gl_ViewIndex)
		 * - OR render target is a CSM (N cascade view matrices from UBO, selected by the pushed cascade index)
		 * - OR, in a classic 2D or a selection depth target, the material is a cutout whose surface reads the time
		 *   (Material::Interface::shadowPassReadsView()) or the world space (the view-projection matrix of the block,
		 *   ShadowCasting::readsViewProjectionFromViewBlock())
		 * - OR, in the same targets, the material moves the vertices (ShadowCasting::materialDisplacesVertices()). */
		bindViewSet(passContext, pushContext, setIndexes, nullptr);

		/* Bind the scene instance transforms SSBO. On THIS pass it carries nothing but the wind
		 * state, and only a vegetation renderable has the set in its layout — the sealed layout of
		 * every other shadow caster is untouched. */
		if ( !this->bindSceneTransformsSet(passContext, pushContext, setIndexes, *renderTarget, sceneTransformsDS, nullptr) )
		{
			return;
		}

		/* Bind the PerModel set: skinning SSBO of a skeletal mesh, or surface of a heightfield. */
		if ( setIndexes.isSetEnabled(Saphir::SetType::PerModel) && !this->bindPerModelSet(commandBuffer, *pipelineLayout, setIndexes.set(Saphir::SetType::PerModel), LODLevel, *renderTarget) )
		{
			return;
		}

		/* Bind the material descriptor set: an alpha-tested shadow, or a material that moves the vertices. */
		if ( !this->bindMaterialSet(passContext, pushContext, setIndexes, *renderTarget, nullptr) )
		{
			return;
		}

		this->bindInstanceModelLayer(commandBuffer, layerIndex, LODLevel);

		this->pushMatricesForShadowCasting(passContext, pushContext, worldCoordinates);

		/* A cascaded shadow map renders one cascade per pass: the program selects the cascade matrix with this
		 * index (Saphir::Generator::Abstract::declareMatrixPushConstantBlock()). Unpushed, it reads 0 and draws
		 * every cascade's casters into cascade 0's projection. */
		if ( passContext.isCSM )
		{
			vkCmdPushConstants(commandBuffer.handle(), pipelineLayout->handle(), pushContext.stageFlags, program->cascadeIndexPushConstantOffset(), sizeof(uint32_t), &cascadeIndex);
		}

		this->drawShadowCaster(m_renderable->geometry(LODLevel), *program, *renderTarget, passContext, pushContext, drawnInstances, lodView, worldCoordinates, cascadeIndex);
	}

	void
	Abstract::render (uint32_t readStateIndex, const std::shared_ptr< RenderTarget::Abstract > & renderTarget, uint32_t frameIndex, const Scenes::Component::AbstractLightEmitter * lightEmitter, RenderPassType renderPassType, uint32_t layerIndex, const CartesianFrame< float > * worldCoordinates, const CommandBuffer & commandBuffer, uint32_t LODLevel, const BindlessTextureManager * bindlessTexturesManager, const DescriptorSet * sceneTransformsDS) const noexcept
	{
		/* NOTE: Read ONCE: a multiple instance's count is the logic's live value (not published per render state); an
		 * emitter whose last particles just died has nothing to draw (a draw of 0 instances, the Debug "No instance
		 * count" — 4 seen on Windows in the frame a smoke died out, after the scene's own cull). */
		const auto drawnInstances = this->instanceCount();

		if ( drawnInstances == 0 )
		{
			return;
		}

		const auto program = this->resolveRenderingProgram(renderTarget, renderPassType, layerIndex, true);

		if ( program == nullptr )
		{
			return;
		}

		const auto * geometry = m_renderable->geometry(LODLevel);
		const auto pipelineLayout = program->pipelineLayout();

		/* Bind the graphics pipeline. */
		commandBuffer.bind(*program->graphicsPipeline());

		/* NOTE: Set the dynamic viewport and scissor. */
		renderTarget->setViewport(commandBuffer);

		/* Bind a renderable instance VBO / IBO. */
		this->bindInstanceModelLayer(commandBuffer, layerIndex, LODLevel);

		/* Build render pass context (created once per pass, reused for all objects). */
		const RenderPassContext passContext{
			.commandBuffer = &commandBuffer,
			.viewMatrices = &renderTarget->viewMatrices(),
			.readStateIndex = readStateIndex,
			.frameIndex = frameIndex,
			.isCubemap = renderTarget->isCubemap()
		};

		/* Build push constant context (pre-computed values for this program). */
		const PushConstantContext pushContext{
			.pipelineLayout = pipelineLayout.get(),
			.layerIndex = layerIndex,
			.stageFlags = perVertexPushConstantStages(*program),
			.useAdvancedMatrices = program->wasAdvancedMatricesEnabled(),
			.useBillboarding = program->wasBillBoardingEnabled(),
			.useInstanceTransforms = program->wasInstanceTransformsEnabled()
		};

		/* Configure the push constants. */
		this->pushMatricesForRendering(passContext, pushContext, worldCoordinates);

		/* NOTE: Every set goes to the index DECLARED by the sealed pipeline layout, never to a
		 * running counter — a set left unbound can then no longer shift the ones after it.
		 * See the "Descriptor set binding" contract in src/Saphir/AGENTS.md. */
		const auto & setIndexes = program->setIndexes();

		/* Bind view UBO. */
		bindViewSet(passContext, pushContext, setIndexes, nullptr);

		/* Bind the scene instance transforms SSBO set and the light UBO: each when the SEALED layout declares it; a
		 * missing one skips the draw. */
		if ( !this->bindSceneTransformsSet(passContext, pushContext, setIndexes, *renderTarget, sceneTransformsDS, nullptr) ||
			 !this->bindLightSet(passContext, pushContext, setIndexes, *renderTarget, lightEmitter, renderPassType, nullptr) )
		{
			return;
		}

		/* Bind the PerModel set: skinning SSBO of a skeletal mesh, or surface of a heightfield. */
		if ( setIndexes.isSetEnabled(Saphir::SetType::PerModel) && !this->bindPerModelSet(commandBuffer, *pipelineLayout, setIndexes.set(Saphir::SetType::PerModel), LODLevel, *renderTarget) )
		{
			return;
		}

		/* Bind the material UBO and samplers, and the bindless textures. */
		if ( !this->bindMaterialSet(passContext, pushContext, setIndexes, *renderTarget, nullptr) ||
			 !this->bindBindlessSet(passContext, pushContext, setIndexes, *renderTarget, bindlessTexturesManager, nullptr) )
		{
			return;
		}

		this->drawRenderedGeometry(*geometry, *program, *renderTarget, passContext, pushContext, drawnInstances, worldCoordinates);
	}

	void
	Abstract::render (uint32_t readStateIndex, const std::shared_ptr< RenderTarget::Abstract > & renderTarget, uint32_t frameIndex, const Scenes::Component::AbstractLightEmitter * lightEmitter, RenderPassType renderPassType, uint32_t layerIndex, const CartesianFrame< float > * worldCoordinates, const CommandBuffer & commandBuffer, RenderStateTracker & tracker, uint32_t LODLevel, const BindlessTextureManager * bindlessTexturesManager, const DescriptorSet * sceneTransformsDS) const noexcept
	{
		/* NOTE: Read ONCE: a multiple instance's count is the logic's live value (not published per render state); an
		 * emitter whose last particles just died has nothing to draw (a draw of 0 instances, the Debug "No instance
		 * count" — 4 seen on Windows in the frame a smoke died out, after the scene's own cull). */
		const auto drawnInstances = this->instanceCount();

		if ( drawnInstances == 0 )
		{
			return;
		}

		const auto program = this->resolveRenderingProgram(renderTarget, renderPassType, layerIndex, true);

		if ( program == nullptr )
		{
			return;
		}

		const auto * geometry = m_renderable->geometry(LODLevel);

		/* Build render pass context. */
		const RenderPassContext passContext{
			.commandBuffer = &commandBuffer,
			.viewMatrices = &renderTarget->viewMatrices(),
			.readStateIndex = readStateIndex,
			.frameIndex = frameIndex,
			.isCubemap = renderTarget->isCubemap()
		};

		PushConstantContext pushContext{};

		if ( !this->bindTrackedDrawState(passContext, *program, geometry, renderTarget, lightEmitter, renderPassType, layerIndex, LODLevel, worldCoordinates, tracker, bindlessTexturesManager, sceneTransformsDS, pushContext) )
		{
			return;
		}

#ifdef DEBUG
		tracker.totalDrawCalls++;
#endif

		/* Issue the draw command (same logic as non-tracked render). */
		this->drawRenderedGeometry(*geometry, *program, *renderTarget, passContext, pushContext, drawnInstances, worldCoordinates);
	}

	std::shared_ptr< Saphir::Program >
	Abstract::resolveRenderingProgram (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, RenderPassType renderPassType, uint32_t layerIndex, bool traceMissing) const noexcept
	{
		/* For grab-pass layers on render targets with a post-process framebuffer,
		 * use the post-process render pass handle (pipelines were created for it). */
		const auto * postProcessFB = renderTarget->postProcessFramebuffer();
		const bool isGrabPassLayer = postProcessFB != nullptr && m_renderable->requiresGrabPass(layerIndex);
		const auto renderPassIdentity = isGrabPassLayer
			? postProcessFB->renderPass()->cacheIdentity()
			: renderTarget->framebuffer()->renderPass()->cacheIdentity();
		const auto cacheKey = this->buildProgramCacheKey(Renderable::ProgramType::Rendering, renderPassType, renderPassIdentity, layerIndex);
		const auto program = this->resolveProgram(renderTarget, cacheKey);

		if ( program == nullptr && traceMissing )
		{
			const auto * material = m_renderable->material(layerIndex);

			TraceWarning{TracerTag} <<
				"There is no suitable render program for the renderable instance (Maybe in loading stage)!\n"
				"  Renderable  : " << m_renderable->name() << "\n"
				"  Material	: " << (material != nullptr ? material->name() : "null") << "\n"
				"  RenderTarget: " << to_string(renderTarget->renderType()) << " (" << renderTarget->extent().width << "x" << renderTarget->extent().height << ")\n"
				"  RenderPass  : " << to_string(renderPassType) << "\n"
				"  Layer	   : " << layerIndex << "\n"
				"  CacheKey	: ProgramType=Rendering, RenderPass=" << renderPassIdentity << ", Lighting=" << (cacheKey.isLightingEnabled ? "yes" : "no") << ", Bindless=" << (cacheKey.isBindlessEnabled ? "yes" : "no") << "\n"
				"  BrokenState : " << (this->isBroken() ? "YES (shader generation failed earlier)" : "no");
		}

		return program;
	}

	bool
	Abstract::bindTrackedDrawState (const RenderPassContext & passContext, const Saphir::Program & program, const Geometry::Interface * geometry, const std::shared_ptr< RenderTarget::Abstract > & renderTarget, const Scenes::Component::AbstractLightEmitter * lightEmitter, RenderPassType renderPassType, uint32_t layerIndex, uint32_t LODLevel, const CartesianFrame< float > * worldCoordinates, RenderStateTracker & tracker, const BindlessTextureManager * bindlessTexturesManager, const DescriptorSet * sceneTransformsDS, PushConstantContext & pushContext) const noexcept
	{
		const auto & commandBuffer = *passContext.commandBuffer;
		const auto pipelineLayout = program.pipelineLayout();
		const auto pipelineHandle = program.graphicsPipeline()->handle();

		/* Bind the graphics pipeline only if it changed. */
		if ( tracker.lastPipeline != pipelineHandle )
		{
			commandBuffer.bind(*program.graphicsPipeline());
			tracker.lastPipeline = pipelineHandle;

			/* Pipeline change invalidates descriptor set compatibility. */
			tracker.invalidateDescriptorSets();
		}
#ifdef DEBUG
		else
		{
			tracker.savedPipelineBinds++;
		}
#endif

		/* Set the dynamic viewport and scissor only once per pass. */
		if ( !tracker.viewportSet )
		{
			renderTarget->setViewport(commandBuffer);
			tracker.viewportSet = true;
		}
#ifdef DEBUG
		else
		{
			tracker.savedViewportSets++;
		}
#endif

		/* Bind geometry (VBO/IBO) only if it changed.
		 * ⚠⚠ The per-instance model buffer is part of the comparison because bindInstanceModelLayer()
		 * binds it in the SAME call for an instanced renderable: the geometry is shared between every
		 * instance of a renderable, that buffer is not, and the lighted list is state-sorted so those
		 * instances arrive adjacent. Compared on the geometry alone, every one after the first drew
		 * with the first one's matrices. It is VK_NULL_HANDLE on the non-instanced path, which binds
		 * no such buffer, so nothing is rebound there that was not rebound before. */
		if ( const auto instanceModelBuffer = this->instanceModelBufferHandle();
			tracker.lastGeometry != static_cast< const void * >(geometry) ||
			tracker.lastLayerIndex != layerIndex ||
			tracker.lastInstanceModelBuffer != instanceModelBuffer )
		{
			this->bindInstanceModelLayer(commandBuffer, layerIndex, LODLevel);
			tracker.lastGeometry = geometry;
			tracker.lastLayerIndex = layerIndex;
			tracker.lastInstanceModelBuffer = instanceModelBuffer;
		}
#ifdef DEBUG
		else
		{
			tracker.savedGeometryBinds++;
		}
#endif

		/* Build push constant context. */
		pushContext = PushConstantContext{
			.pipelineLayout = pipelineLayout.get(),
			.layerIndex = layerIndex,
			.stageFlags = perVertexPushConstantStages(program),
			.useAdvancedMatrices = program.wasAdvancedMatricesEnabled(),
			.useBillboarding = program.wasBillBoardingEnabled(),
			.useInstanceTransforms = program.wasInstanceTransformsEnabled()
		};

		/* Push constants are always required (unique model matrix per object). */
		this->pushMatricesForRendering(passContext, pushContext, worldCoordinates);

		/* NOTE: Every set goes to the index DECLARED by the sealed pipeline layout, never to a
		 * running counter — a set left unbound can then no longer shift the ones after it.
		 * See the "Descriptor set binding" contract in src/Saphir/AGENTS.md. */
		const auto & setIndexes = program.setIndexes();

		/* Bind view UBO (skip if already bound for this pipeline). */
		bindViewSet(passContext, pushContext, setIndexes, &tracker);

		/* The scene instance transforms SSBO set and the light UBO (each skipped if already bound). */
		if ( !this->bindSceneTransformsSet(passContext, pushContext, setIndexes, *renderTarget, sceneTransformsDS, &tracker) ||
			 !this->bindLightSet(passContext, pushContext, setIndexes, *renderTarget, lightEmitter, renderPassType, &tracker) )
		{
			return false;
		}

		/* Bind the PerModel set: skinning SSBO of a skeletal mesh, or surface of a heightfield. */
		if ( setIndexes.isSetEnabled(Saphir::SetType::PerModel) && !this->bindPerModelSet(commandBuffer, *pipelineLayout, setIndexes.set(Saphir::SetType::PerModel), LODLevel, *renderTarget) )
		{
			return false;
		}

		/* The material UBO and samplers, and the bindless textures (each skipped if already bound). */
		if ( !this->bindMaterialSet(passContext, pushContext, setIndexes, *renderTarget, &tracker) ||
			 !this->bindBindlessSet(passContext, pushContext, setIndexes, *renderTarget, bindlessTexturesManager, &tracker) )
		{
			return false;
		}

		return true;
	}

	const Saphir::Program *
	Abstract::indirectDrawProgram (const std::shared_ptr< RenderTarget::Abstract > & renderTarget, uint32_t layerIndex, uint32_t LODLevel) const noexcept
	{
		/* Per-instance state an indirect batch cannot change between its draws: an instance VBO, a sprite's camera-facing
		 * matrix (computed per view on the CPU, worldModelMatrix()), the infinity view's own matrix, the depth flags that
		 * key the render lists by distance. */
		if ( m_renderable == nullptr || this->useModelVertexBufferObject() || this->instanceCount() != 1 ||
			 m_renderable->isSprite() || this->isUsingInfinityView() || this->isDepthTestDisabled() || this->isDepthWriteDisabled() )
		{
			return nullptr;
		}

		/* The geometry: indexed (vkCmdDrawIndexedIndirect), drawn whole or by layer range — never the levels of an
		 * adaptive geometry (drawRenderedGeometry()). */
		const auto * geometry = m_renderable->geometry(LODLevel);

		if ( geometry == nullptr || !geometry->useIndexBuffer() || geometry->isAdaptiveLOD() )
		{
			return nullptr;
		}

		/* The program: its model matrix from the InstanceTransforms entry the command's firstInstance selects, no
		 * mesh shader, no billboard, no PerModel set (a skinning SSBO or a heightfield surface is per instance). */
		const auto program = this->resolveRenderingProgram(renderTarget, RenderPassType::SimplePass, layerIndex, false);

		if ( program == nullptr || !program->wasInstanceTransformsEnabled() || program->hasMeshShader() || program->wasBillBoardingEnabled() || program->setIndexes().isSetEnabled(Saphir::SetType::PerModel) )
		{
			return nullptr;
		}

		/* NOTE: The renderable's program cache keeps the program alive: the pointer stays valid for the frame. */
		return program.get();
	}

	VkDrawIndexedIndirectCommand
	Abstract::indirectCommand (uint32_t layerIndex, uint32_t LODLevel) const noexcept
	{
		VkDrawIndexedIndirectCommand command{};

		const auto * geometry = m_renderable != nullptr ? m_renderable->geometry(LODLevel) : nullptr;

		/* NOTE: indirectDrawProgram() refused these: a zero index count draws nothing. */
		if ( geometry == nullptr || !geometry->useIndexBuffer() || geometry->indexBufferObject() == nullptr )
		{
			return command;
		}

		/* NOTE: The indexed branches of drawRenderedGeometry() and CommandBuffer::drawWithFirstInstance(). */
		if ( m_renderable->layerCount() == 1 )
		{
			command.indexCount = geometry->indexBufferObject()->indexCount();
			command.firstIndex = 0;
		}
		else
		{
			const auto range = geometry->subGeometryRange(layerIndex);

			command.indexCount = range[1];
			command.firstIndex = range[0];
		}

		command.instanceCount = 1;
		command.vertexOffset = 0;
		command.firstInstance = this->instanceTransformsSlot();

		return command;
	}

	bool
	Abstract::renderIndirect (uint32_t readStateIndex, const std::shared_ptr< RenderTarget::Abstract > & renderTarget, uint32_t frameIndex, uint32_t layerIndex, uint32_t LODLevel, const CommandBuffer & commandBuffer, RenderStateTracker & tracker, const BindlessTextureManager * bindlessTexturesManager, const DescriptorSet * sceneTransformsDS, VkBuffer indirectBuffer, VkDeviceSize offset, uint32_t drawCount) const noexcept
	{
		if ( indirectBuffer == VK_NULL_HANDLE || drawCount == 0 )
		{
			TraceError{TracerTag} << "An indirect batch of '" << (m_renderable != nullptr ? m_renderable->name() : "null") << "' has no buffer or no draw !";

			return false;
		}

		const auto program = this->resolveRenderingProgram(renderTarget, RenderPassType::SimplePass, layerIndex, true);

		if ( program == nullptr )
		{
			return false;
		}

		/* NOTE: The model matrices come from the InstanceTransforms entries the commands select: a program reading
		 * them elsewhere would draw every command of the batch with this instance's matrix. */
		if ( !program->wasInstanceTransformsEnabled() )
		{
			TraceError{TracerTag} << "The program of '" << m_renderable->name() << "' does not read the instance transforms: its indirect batch is refused !";

			return false;
		}

		const auto * geometry = m_renderable->geometry(LODLevel);

		if ( geometry == nullptr )
		{
			return false;
		}

		const RenderPassContext passContext{
			.commandBuffer = &commandBuffer,
			.viewMatrices = &renderTarget->viewMatrices(),
			.readStateIndex = readStateIndex,
			.frameIndex = frameIndex,
			.isCubemap = renderTarget->isCubemap()
		};

		PushConstantContext pushContext{};

		if ( !this->bindTrackedDrawState(passContext, *program, geometry, renderTarget, nullptr, RenderPassType::SimplePass, layerIndex, LODLevel, nullptr, tracker, bindlessTexturesManager, sceneTransformsDS, pushContext) )
		{
			return false;
		}

#ifdef DEBUG
		tracker.totalDrawCalls++;
#endif

		commandBuffer.drawIndexedIndirect(indirectBuffer, offset, drawCount, sizeof(VkDrawIndexedIndirectCommand));

		return true;
	}

	void
	Abstract::drawRenderedGeometry (const Geometry::Interface & geometry, const Saphir::Program & program, const RenderTarget::Abstract & renderTarget, const RenderPassContext & passContext, const PushConstantContext & pushContext, uint32_t drawnInstances, const CartesianFrame< float > * worldCoordinates) const noexcept
	{
		const auto & commandBuffer = *passContext.commandBuffer;

		/* NOTE: The InstanceTransforms slot travels through the firstInstance draw
		 * parameter (read as gl_InstanceIndex in the vertex shader, instanceCount == 1). */
		const uint32_t firstInstance = pushContext.useInstanceTransforms ? this->instanceTransformsSlot() : 0;

		/* A mesh-shading surface is re-tessellated by its task + mesh program, not drawn from its buffer. */
		if ( program.hasMeshShader() )
		{
			drawMeshShadingSurface(geometry, commandBuffer, pushContext, program, renderTarget.lodView(passContext.readStateIndex), firstInstance, false);
		}
		/* Check for adaptive LOD rendering. */
		else if ( geometry.isAdaptiveLOD() )
		{
			/* Its own camera picks the levels here; the shadow pass borrows THIS camera for the same job. */
			const bool singleView = !renderTarget.isCubemap() && !renderTarget.isCascadedShadowMap();

			drawAdaptiveGeometry(geometry, singleView ? &renderTarget.viewMatrices().frustum(passContext.readStateIndex, 0) : nullptr, renderTarget.lodView(passContext.readStateIndex), worldCoordinates, commandBuffer, drawnInstances, firstInstance, pushContext, program);
		}
		/* ⚠️ See the note in drawShadowCaster(): the third argument of the last branch is the SUB-GEOMETRY index, the
		 * material LAYER — never an animation frame, which every flipbook reads in the frameIndex push constant. */
		else if ( m_renderable->layerCount() == 1 )
		{
			commandBuffer.drawWithFirstInstance(geometry, firstInstance, drawnInstances);
		}
		else
		{
			commandBuffer.drawWithFirstInstance(geometry, firstInstance, pushContext.layerIndex, drawnInstances);
		}
	}

	void
	Abstract::drawShadowCaster (const Geometry::Interface * geometry, const Saphir::Program & program, const RenderTarget::Abstract & renderTarget, const RenderPassContext & passContext, const PushConstantContext & pushContext, uint32_t drawnInstances, const Geometry::LODView & lodView, const CartesianFrame< float > * worldCoordinates, uint32_t cascadeIndex) const noexcept
	{
		const auto & commandBuffer = *passContext.commandBuffer;

		/* ⚠️ The third argument of a draw is the SUB-GEOMETRY index, the material LAYER — never an animation frame.
		 * Every animated renderable, a sprite included, drives its flipbook through the frameIndex PUSH CONSTANT on a
		 * Texture2DArray (pushMatricesForShadowCasting(), pushMatricesForRendering()).
		 * Discriminating on material->isAnimated() conflated the two and silently made every animated layer of a
		 * multi-layer mesh draw layer 0's triangles. Until 2026-12-24 a sprite was the one exception: it baked one
		 * quad group per frame slot and its sub-geometry WAS its frame — 120 coincident quads the ray-traced lane
		 * then traced one by one (SpriteResource::prepareGeometry()). */
		/* The shadow of a mesh-shading surface is its displaced geometry, subdivided for the MAIN camera (the
		 * receiver's), like a heightfield's levels. */
		if ( geometry != nullptr && program.hasMeshShader() )
		{
			drawMeshShadingSurface(*geometry, commandBuffer, pushContext, program, lodView, 0, true);
		}
		else if ( geometry != nullptr && geometry->isAdaptiveLOD() )
		{
			/* ⚠️ The CASTER volume of the pass (depth is clamped: see Graphics::Frustum::shadowCasterVolume()). A
			 * cascade culls the nodes to ITS cascade: with no volume at all — what a cascaded map used to pass,
			 * multiview forbidding one — the whole 16 km grid was drawn into every cascade. A cubemap has none. */
			std::optional< Frustum > casterVolume;

			if ( !renderTarget.isCubemap() )
			{
				casterVolume = renderTarget.viewMatrices().frustum(passContext.readStateIndex, renderTarget.isCascadedShadowMap() ? cascadeIndex : 0).shadowCasterVolume();
			}

			drawAdaptiveGeometry(*geometry, casterVolume.has_value() ? &casterVolume.value() : nullptr, lodView, worldCoordinates, commandBuffer, drawnInstances, 0, pushContext, program);
		}
		else if ( pushContext.useInstanceTransforms )
		{
			/* The entry slot travels through firstInstance (gl_InstanceIndex), as in render(). */
			if ( m_renderable->layerCount() == 1 )
			{
				commandBuffer.drawWithFirstInstance(*geometry, this->instanceTransformsSlot(), drawnInstances);
			}
			else
			{
				commandBuffer.drawWithFirstInstance(*geometry, this->instanceTransformsSlot(), pushContext.layerIndex, drawnInstances);
			}
		}
		else if ( m_renderable->layerCount() == 1 )
		{
			commandBuffer.draw(*geometry, drawnInstances);
		}
		else
		{
			commandBuffer.draw(*geometry, pushContext.layerIndex, drawnInstances);
		}
	}

	void
	Abstract::bindViewSet (const RenderPassContext & passContext, const PushConstantContext & pushContext, const Saphir::SetIndexes & setIndexes, RenderStateTracker * tracker) noexcept
	{
		if ( !setIndexes.isSetEnabled(Saphir::SetType::PerView) )
		{
			return;
		}

		const auto * viewDS = passContext.viewMatrices->descriptorSet();

		if ( tracker != nullptr && tracker->lastViewDS == viewDS->handle() )
		{
			return;
		}

		passContext.commandBuffer->bind(*viewDS, *pushContext.pipelineLayout, VK_PIPELINE_BIND_POINT_GRAPHICS, setIndexes.set(Saphir::SetType::PerView));

		if ( tracker != nullptr )
		{
			tracker->lastViewDS = viewDS->handle();
		}
	}

	bool
	Abstract::bindSceneTransformsSet (const RenderPassContext & passContext, const PushConstantContext & pushContext, const Saphir::SetIndexes & setIndexes, const RenderTarget::Abstract & renderTarget, const DescriptorSet * sceneTransformsDS, RenderStateTracker * tracker) const noexcept
	{
		/* NOTE: Driven by the SEALED pipeline layout (setIndexes), not by the shader flag —
		 * the set may be part of the layout yet unreferenced by the shader (advanced
		 * fallback). */
		if ( !setIndexes.isSetEnabled(Saphir::SetType::PerSceneTransforms) )
		{
			return true;
		}

		if ( sceneTransformsDS == nullptr )
		{
			this->traceMissingDescriptorSet("PerSceneTransforms", renderTarget);

			return false;
		}

		if ( tracker != nullptr && tracker->lastSceneTransformsDS == sceneTransformsDS->handle() )
		{
			return true;
		}

		passContext.commandBuffer->bind(*sceneTransformsDS, *pushContext.pipelineLayout, VK_PIPELINE_BIND_POINT_GRAPHICS, setIndexes.set(Saphir::SetType::PerSceneTransforms));

		if ( tracker != nullptr )
		{
			tracker->lastSceneTransformsDS = sceneTransformsDS->handle();
		}

		return true;
	}

	bool
	Abstract::bindLightSet (const RenderPassContext & passContext, const PushConstantContext & pushContext, const Saphir::SetIndexes & setIndexes, const RenderTarget::Abstract & renderTarget, const Scenes::Component::AbstractLightEmitter * lightEmitter, RenderPassType renderPassType, RenderStateTracker * tracker) const noexcept
	{
		/* The light UBO (and the shadow map sampler if applicable). */
		if ( !setIndexes.isSetEnabled(Saphir::SetType::PerLight) )
		{
			return true;
		}

		if ( lightEmitter == nullptr || !lightEmitter->isCreated() )
		{
			this->traceMissingDescriptorSet("PerLight", renderTarget);

			return false;
		}

		const bool useShadowMap = renderPassUsesShadowMap(renderPassType);
		const auto * lightDS = lightEmitter->descriptorSet(useShadowMap);
		const auto lightUBOOffset = lightEmitter->UBOOffset();

		/* NOTE: Every light of a scene shares ONE descriptor set (shared UBO) — only
		 * the dynamic offset tells them apart. The redundancy check MUST include the
		 * offset: deduplicating on the handle alone made every light pass reuse the
		 * first light's data (a single light lit the whole scene). */
		if ( tracker != nullptr && tracker->lastLightDS == lightDS->handle() && tracker->lastLightUBOOffset == lightUBOOffset )
		{
			return true;
		}

		passContext.commandBuffer->bind(*lightDS, *pushContext.pipelineLayout, VK_PIPELINE_BIND_POINT_GRAPHICS, setIndexes.set(Saphir::SetType::PerLight), lightUBOOffset);

		if ( tracker != nullptr )
		{
			tracker->lastLightDS = lightDS->handle();
			tracker->lastLightUBOOffset = lightUBOOffset;
		}

		return true;
	}

	bool
	Abstract::bindMaterialSet (const RenderPassContext & passContext, const PushConstantContext & pushContext, const Saphir::SetIndexes & setIndexes, const RenderTarget::Abstract & renderTarget, RenderStateTracker * tracker) const noexcept
	{
		if ( !setIndexes.isSetEnabled(Saphir::SetType::PerModelLayer) )
		{
			return true;
		}

		/* The set of the frame in flight being recorded: each reads its own region of the material's block
		 * (Material::Interface::updateVideoMemory()). */
		const auto * material = m_renderable->material(pushContext.layerIndex);
		const auto * materialDS = material != nullptr ? material->descriptorSet(passContext.frameIndex) : nullptr;

		if ( materialDS == nullptr )
		{
			this->traceMissingDescriptorSet("PerModelLayer (material)", renderTarget);

			return false;
		}

		if ( tracker != nullptr && tracker->lastMaterialDS == materialDS->handle() )
		{
#ifdef DEBUG
			tracker->savedMaterialBinds++;
#endif

			return true;
		}

		passContext.commandBuffer->bind(*materialDS, *pushContext.pipelineLayout, VK_PIPELINE_BIND_POINT_GRAPHICS, setIndexes.set(Saphir::SetType::PerModelLayer));

		if ( tracker != nullptr )
		{
			tracker->lastMaterialDS = materialDS->handle();
		}

		return true;
	}

	bool
	Abstract::bindBindlessSet (const RenderPassContext & passContext, const PushConstantContext & pushContext, const Saphir::SetIndexes & setIndexes, const RenderTarget::Abstract & renderTarget, const BindlessTextureManager * bindlessTexturesManager, RenderStateTracker * tracker) const noexcept
	{
		/* The layout declares it when the material uses automatic reflection, the instance is lit (ambient-pass IBL
		 * reserved slots), or the light uses bindless color projection — see the program-generation gating
		 * (buildProgramCacheKey / getReadyForRender). */
		if ( !setIndexes.isSetEnabled(Saphir::SetType::PerBindless) )
		{
			return true;
		}

		if ( bindlessTexturesManager == nullptr || bindlessTexturesManager->descriptorSet() == nullptr )
		{
			this->traceMissingDescriptorSet("PerBindless", renderTarget);

			return false;
		}

		const auto * bindlessDS = bindlessTexturesManager->descriptorSet();

		if ( tracker != nullptr && tracker->lastBindlessDS == bindlessDS->handle() )
		{
			return true;
		}

		passContext.commandBuffer->bind(*bindlessDS, *pushContext.pipelineLayout, VK_PIPELINE_BIND_POINT_GRAPHICS, setIndexes.set(Saphir::SetType::PerBindless));

		if ( tracker != nullptr )
		{
			tracker->lastBindlessDS = bindlessDS->handle();
		}

		return true;
	}

	void
	Abstract::renderTBNSpace (uint32_t readStateIndex, const std::shared_ptr< RenderTarget::Abstract > & renderTarget, uint32_t layerIndex, const CartesianFrame< float > * worldCoordinates, const CommandBuffer & commandBuffer) const noexcept
	{
		/* NOTE: Read ONCE: a multiple instance's count is the logic's live value (not published per render state); an
		 * emitter whose last particles just died has nothing to draw (a draw of 0 instances, the Debug "No instance
		 * count" — 4 seen on Windows in the frame a smoke died out, after the scene's own cull). */
		const auto drawnInstances = this->instanceCount();

		if ( drawnInstances == 0 )
		{
			return;
		}

		const auto renderPassIdentity = renderTarget->framebuffer()->renderPass()->cacheIdentity();
		const auto cacheKey = this->buildProgramCacheKey(Renderable::ProgramType::TBNSpace, RenderPassType::SimplePass, renderPassIdentity, layerIndex);
		const auto program = this->resolveProgram(renderTarget, cacheKey);

		if ( program == nullptr )
		{
			TraceError{TracerTag} << "There is no suitable TBN space program for the renderable instance (Renderable:" << m_renderable->name() << ") !";

			return;
		}

		const auto pipelineLayout = program->pipelineLayout();

		commandBuffer.bind(*program->graphicsPipeline());

		/* NOTE: Set the dynamic viewport and scissor. */
		renderTarget->setViewport(commandBuffer);

		/* NOTE: Bind the view UBO if renderable instance uses GPU instancing. */
		if ( this->useModelVertexBufferObject() )
		{
			commandBuffer.bind(*renderTarget->viewMatrices().descriptorSet(), *pipelineLayout, VK_PIPELINE_BIND_POINT_GRAPHICS, 0);
		}

		this->bindInstanceModelLayer(commandBuffer, layerIndex, 0);

		/* Build render pass context (created once per pass, reused for all objects). */
		const RenderPassContext passContext{
			.commandBuffer = &commandBuffer,
			.viewMatrices = &renderTarget->viewMatrices(),
			.readStateIndex = readStateIndex,
			.isCubemap = renderTarget->isCubemap()
		};

		/* Build push constant context (pre-computed values for this program). */
		const PushConstantContext pushContext{
			.pipelineLayout = pipelineLayout.get(),
			.layerIndex = layerIndex,
			.stageFlags = perVertexPushConstantStages(*program),
			.useAdvancedMatrices = program->wasAdvancedMatricesEnabled(),
			.useBillboarding = program->wasBillBoardingEnabled()
		};

		this->pushMatricesForRendering(passContext, pushContext, worldCoordinates);

		/* TBN debug always uses LOD 0 (full detail). */
		if ( m_renderable->layerCount() == 1 )
		{
			commandBuffer.draw(*m_renderable->geometry(0), drawnInstances);
		}
		else
		{
			commandBuffer.draw(*m_renderable->geometry(0), layerIndex, drawnInstances);
		}
	}
}
