/*
 * src/Graphics/Effects/Atmosphere/SmokeShadowGrid.cpp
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

#include "SmokeShadowGrid.hpp"

/* STL inclusions. */
#include <initializer_list>
#include <memory>
#include <string>
#include <utility>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/Effects/Shared/FlameFieldGLSL.hpp"
#include "Graphics/Effects/Shared/MediumVolumeGLSL.hpp"
#include "Graphics/Renderer.hpp"
#include "Graphics/StorageTexture3D.hpp"
#include "PrimaryServices.hpp"
#include "Saphir/ShaderManager.hpp"
#include "Saphir/Types.hpp"
#include "StaticVector.hpp"
#include "Tracer.hpp"
#include "Vulkan/CommandBuffer.hpp"
#include "Vulkan/ComputePipeline.hpp"
#include "Vulkan/DescriptorPool.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/DescriptorSetLayout.hpp"
#include "Vulkan/Image.hpp"
#include "Vulkan/LayoutManager.hpp"
#include "Vulkan/PipelineLayout.hpp"
#include "Vulkan/ShaderModule.hpp"
#include "Vulkan/Sync/ImageMemoryBarrier.hpp"
#include "Vulkan/UniformBufferObject.hpp"

namespace
{
	using namespace EmEn;
	using Graphics::Effects::Atmosphere::SmokeShadowGrid;

	constexpr auto TracerTag{SmokeShadowGrid::ClassId};

	/* The bindings of the shader. ⚠️ Written in ShadowShader. */
	constexpr uint32_t NoiseBinding{0};
	constexpr uint32_t CastersBinding{1};
	constexpr uint32_t DensityImageBinding{2};
	constexpr uint32_t BoxesImageBinding{3};

	/** @brief How many cells a side a group of the shader works on. ⚠️ Written in ShadowShader. */
	constexpr uint32_t GroupSize{4};

	static_assert(SmokeShadowGrid::GridSize == 32 && SmokeShadowGrid::ExplosionsPerTile == 4 && SmokeShadowGrid::TileCount == 2, "These sizes are written in SmokeShadowGLSL.hpp and in ShadowShader !");
	static_assert(SmokeShadowGrid::MaxCasters <= Graphics::MaxCombustionVolumes && SmokeShadowGrid::MaxCasters < 32, "The explosions which cast a shadow are the bits of one word !");

	/** @brief Writes the smoke of four explosions at every cell of a tile, and where the explosions stand. */
	constexpr auto ShadowShader = R"GLSL(#version 450

layout(local_size_x = 4, local_size_y = 4, local_size_z = 4) in;

layout(push_constant) uniform EmSmokeCasterCount
{
	int emCasterCount;
};

)GLSL" EMEN_MEDIUM_VOLUME_GLSL EMEN_FLAME_FIELD_GLSL(0) EMEN_BLAST_FIELD_GLSL R"GLSL(

layout(set = 0, binding = 1, std140) uniform EmSmokeCasters
{
	EmCloud boxes[8];
	EmBlast blasts[8];
	vec4 lights[8];		/* xyz = where the light it gives stands, w = 0: it gives none. */
	vec4 viewToWorld[3];
} emCasters;

layout(set = 0, binding = 2, rgba16f) uniform writeonly image3D emDensityImage;
layout(set = 0, binding = 3, rgba32f) uniform writeonly image3D emBoxesImage;

const int EmCells = 32;

/* What the cells of this group hold: their averages make the coarser level. */
shared vec4 emGroupCells[4][4][4];

/* The rows of the boxes: written by the first cells of the first tile, one texel each. */
void
writeBoxes (ivec3 texel)
{
	if ( texel.x >= 3 )
	{
		return;
	}

	if ( texel.z == 0 && texel.y < emCasterCount )
	{
		EmCloud volume = emCasters.boxes[texel.y];
		vec4 value = emCasters.lights[texel.y];

		if ( texel.x == 0 )
		{
			value = vec4(volume.centerAndExtinction.xyz, 0.0);
		}
		else if ( texel.x == 1 )
		{
			value = vec4(volume.axisX.w, volume.axisY.w, volume.axisZ.w, 0.0);
		}

		imageStore(emBoxesImage, ivec3(texel.xy, 0), value);
	}
	else if ( texel.z == 1 && texel.y == 0 )
	{
		/* The main view, after the explosions. */
		imageStore(emBoxesImage, ivec3(texel.x, 8, 0), emCasters.viewToWorld[texel.x]);
	}
}

void
main ()
{
	ivec3 texel = ivec3(gl_GlobalInvocationID);
	int tile = texel.x / EmCells;
	vec3 box = (vec3(texel - ivec3(tile * EmCells, 0, 0)) + 0.5) * (2.0 / float(EmCells)) - 1.0;
	vec4 stopped = vec4(0.0);

	writeBoxes(texel);

	for ( int channel = 0; channel < 4; ++channel )
	{
		int index = tile * 4 + channel;

		if ( index >= emCasterCount )
		{
			break;
		}

		EmCloud volume = emCasters.boxes[index];
		EmBlast blast = emCasters.blasts[index];
		float cellSize = 2.0 * max(volume.axisX.w, max(volume.axisY.w, volume.axisZ.w)) / float(EmCells);
		float empty;

		/* A point stands for the whole cell: the billows it cannot hold are already averaged in the noise. */
		EmBlastSample soot = emBlastField(volume, blast, box, cellSize, empty);

		stopped[channel] = soot.density * volume.centerAndExtinction.w + soot.dust * blast.ring.w;
	}

	imageStore(emDensityImage, texel, stopped);

	ivec3 rank = ivec3(gl_LocalInvocationID);

	emGroupCells[rank.z][rank.y][rank.x] = stopped;

	memoryBarrierShared();
	barrier();

	if ( all(lessThan(rank, ivec3(2))) )
	{
		vec4 sum = vec4(0.0);

		for ( int neighbour = 0; neighbour < 8; ++neighbour )
		{
			ivec3 cell = rank * 2 + ivec3(neighbour & 1, (neighbour >> 1) & 1, neighbour >> 2);

			sum += emGroupCells[cell.z][cell.y][cell.x];
		}

		imageStore(emDensityImage, ivec3(gl_WorkGroupID) * 2 + rank + ivec3(0, 0, EmCells), sum / 8.0);
	}
}
)GLSL";
}

namespace EmEn::Graphics::Effects::Atmosphere
{
	using namespace Base;
	using namespace Vulkan;

	SmokeShadowGrid::SmokeShadowGrid (Renderer & renderer) noexcept
		: m_renderer{renderer}
	{

	}

	SmokeShadowGrid::~SmokeShadowGrid ()
	{
		this->destroy();
	}

	bool
	SmokeShadowGrid::create () noexcept
	{
		/* The coarser level stands behind the finest one. */
		m_density = std::make_shared< StorageTexture3D >("SmokeShadowDensity", VkExtent3D{GridSize * TileCount, GridSize, GridSize + (GridSize / 2)}, VK_FORMAT_R16G16B16A16_SFLOAT);
		/* The explosions, then the main view. */
		m_boxes = std::make_shared< StorageTexture3D >("SmokeShadowBoxes", VkExtent3D{3, MaxCasters + 1, 1}, VK_FORMAT_R32G32B32A32_SFLOAT);

		if ( !m_density->create(m_renderer) || !m_boxes->create(m_renderer) || !this->createBindings() )
		{
			TraceError{TracerTag} << "The grid of the shadow of the smoke could not be created !";

			return false;
		}

		/* The layout the bindless set writes in its descriptors: nothing reads them before record() puts the images in it. */
		m_density->image()->setCurrentImageLayout(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
		m_boxes->image()->setCurrentImageLayout(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

		/* NOTE: `this` outlives the job: its handle, the last member, stops and waits for it. */
		auto work = [this] (const std::stop_token & stopToken) {
			this->buildPipeline(stopToken);
		};

		if ( const auto threadPool = m_renderer.primaryServices().threadPool(); threadPool != nullptr )
		{
			m_job = threadPool->submit(std::move(work));
		}
		else
		{
			work(std::stop_token{});
		}

		return true;
	}

	bool
	SmokeShadowGrid::createBindings () noexcept
	{
		constexpr auto LayoutId{"SmokeShadow"};
		auto & layoutManager = m_renderer.layoutManager();
		auto setLayout = layoutManager.getDescriptorSetLayout(LayoutId);

		if ( setLayout == nullptr )
		{
			setLayout = layoutManager.prepareNewDescriptorSetLayout(LayoutId);
			setLayout->setIdentifier(ClassId, LayoutId, "DescriptorSetLayout");
			setLayout->declareCombinedImageSampler(NoiseBinding, VK_SHADER_STAGE_COMPUTE_BIT);
			setLayout->declareUniformBuffer(CastersBinding, VK_SHADER_STAGE_COMPUTE_BIT);
			setLayout->declareStorageImage(DensityImageBinding, VK_SHADER_STAGE_COMPUTE_BIT);
			setLayout->declareStorageImage(BoxesImageBinding, VK_SHADER_STAGE_COMPUTE_BIT);

			if ( !layoutManager.createDescriptorSetLayout(setLayout) )
			{
				return false;
			}
		}

		StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > sets;
		sets.emplace_back(setLayout);

		m_layout = layoutManager.getPipelineLayout(sets, {VkPushConstantRange{.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT, .offset = 0, .size = sizeof(int32_t)}});

		if ( m_layout == nullptr )
		{
			return false;
		}

		/* A pool of its own: the shared one holds no storage image. */
		const auto frameCount = m_renderer.framesInFlight();
		const std::vector< VkDescriptorPoolSize > poolSizes{
			{.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = frameCount},
			{.type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .descriptorCount = frameCount},
			{.type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, .descriptorCount = frameCount * 2}
		};

		m_descriptorPool = std::make_shared< DescriptorPool >(m_renderer.device(), poolSizes, frameCount, VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT);
		m_descriptorPool->setIdentifier(ClassId, "Main", "DescriptorPool");

		if ( !m_descriptorPool->createOnHardware() )
		{
			return false;
		}

		m_descriptorSets.reserve(frameCount);
		m_casterUBOs.reserve(frameCount);

		for ( uint32_t frame = 0; frame < frameCount; ++frame )
		{
			const auto suffix = "-F" + std::to_string(frame);

			auto & casters = m_casterUBOs.emplace_back(std::make_unique< UniformBufferObject >(m_renderer.device(), sizeof(Casters)));
			casters->setIdentifier(ClassId, "Casters" + suffix, "UniformBufferObject");

			auto & set = m_descriptorSets.emplace_back(std::make_unique< DescriptorSet >(m_descriptorPool, setLayout));
			set->setIdentifier(ClassId, "Main" + suffix, "DescriptorSet");

			/* The textures never change; the noise is written once it is there (upload()). */
			const auto isReady =
				casters->createOnHardware() && set->create() &&
				set->writeUniformBufferObject(CastersBinding, *casters) &&
				set->writeStorageImage(DensityImageBinding, *m_density->storageView()) &&
				set->writeStorageImage(BoxesImageBinding, *m_boxes->storageView());

			if ( !isReady )
			{
				return false;
			}
		}

		return true;
	}

	void
	SmokeShadowGrid::buildPipeline (const std::stop_token & stopToken) noexcept
	{
		constexpr auto ShaderName{"SmokeShadowCS"};

		/* The driver's compilation cannot be cut short: at least it does not start. */
		if ( stopToken.stop_requested() )
		{
			return;
		}

		const auto module = m_renderer.shaderManager().getShaderModuleFromSourceCode(m_renderer.device(), ShaderName, Saphir::ShaderType::ComputeShader, ShadowShader);

		if ( module == nullptr )
		{
			TraceError{TracerTag} << "Failed to compile the shader '" << ShaderName << "' !";

			return;
		}

		auto pipeline = std::make_unique< ComputePipeline >(m_layout);
		pipeline->setIdentifier(ClassId, ShaderName, "ComputePipeline");
		pipeline->setShaderModule(module->handle());

		if ( !pipeline->createOnHardware() )
		{
			TraceError{TracerTag} << "Failed to create the pipeline '" << ShaderName << "' !";

			return;
		}

		m_pipeline = std::move(pipeline);
	}

	void
	SmokeShadowGrid::requestStop () noexcept
	{
		m_job.requestStop();
	}

	IndirectPostProcessEffect::Readiness
	SmokeShadowGrid::readiness () const noexcept
	{
		using Readiness = IndirectPostProcessEffect::Readiness;

		/* NOTE: The job first: until it is over, the pipeline is its own. */
		if ( !m_job.finished() )
		{
			return Readiness::Preparing;
		}

		return m_pipeline != nullptr ? Readiness::Ready : Readiness::Failed;
	}

	void
	SmokeShadowGrid::destroy () noexcept
	{
		/* The job first: it writes the pipeline. */
		m_job.reset();

		m_pipeline.reset();
		m_descriptorSets.clear();
		m_descriptorPool = nullptr;
		m_casterUBOs.clear();
		m_layout.reset();

		/* Let go, never emptied: the bindless set of the scene may still hold them for this frame. */
		m_density.reset();
		m_boxes.reset();

		m_pendingCount = 0;
	}

	bool
	SmokeShadowGrid::upload (const Casters & casters, uint32_t count, const Noise & noise) noexcept
	{
		m_pendingCount = 0;

		if ( count == 0 || count > MaxCasters || noise.image == nullptr || noise.view == nullptr || noise.sampler == nullptr )
		{
			return false;
		}

		const auto frameIndex = m_renderer.currentFrameIndex();

		if ( !m_descriptorSets[frameIndex]->writeCombinedImageSampler(NoiseBinding, *noise.image, *noise.view, *noise.sampler) )
		{
			return false;
		}

		const auto & buffer = *m_casterUBOs[frameIndex];
		auto * const target = buffer.mapMemoryAs< Casters >(0, VK_WHOLE_SIZE);

		if ( target == nullptr )
		{
			return false;
		}

		*target = casters;

		buffer.unmapMemory();
		buffer.noteHostWritten(sizeof(Casters));

		m_pendingCount = count;

		return true;
	}

	void
	SmokeShadowGrid::record (const CommandBuffer & commandBuffer) noexcept
	{
		if ( m_pendingCount == 0 )
		{
			return;
		}

		const auto count = static_cast< int32_t >(std::exchange(m_pendingCount, 0));
		const auto tiles = (static_cast< uint32_t >(count) + ExplosionsPerTile - 1) / ExplosionsPerTile;

		/* Every tile this frame reads is written below: what the images held is dropped. The frame before may still read them. */
		for ( const auto * const texture : {m_density.get(), m_boxes.get()} )
		{
			commandBuffer.pipelineBarrier(Sync::ImageMemoryBarrier{*texture->image(), 0, VK_ACCESS_SHADER_WRITE_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL}, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);
		}

		commandBuffer.bind(*m_pipeline);
		commandBuffer.bind(*m_descriptorSets[m_renderer.currentFrameIndex()], *m_layout, VK_PIPELINE_BIND_POINT_COMPUTE, 0);
		vkCmdPushConstants(commandBuffer.handle(), m_layout->handle(), VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(count), &count);
		commandBuffer.dispatch(tiles * (GridSize / GroupSize), GridSize / GroupSize, GridSize / GroupSize);

		for ( const auto * const texture : {m_density.get(), m_boxes.get()} )
		{
			commandBuffer.pipelineBarrier(Sync::ImageMemoryBarrier{*texture->image(), VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
		}
	}
}
