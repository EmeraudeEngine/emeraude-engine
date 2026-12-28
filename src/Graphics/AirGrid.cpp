/*
 * src/Graphics/AirGrid.cpp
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

#include "AirGrid.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <memory>
#include <string>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/Air.hpp"
#include "Graphics/Effects/Shared/AirGridGLSL.hpp"
#include "Graphics/Effects/Shared/CSMSamplingGLSL.hpp"
#include "Graphics/Effects/Shared/ViewDepthGLSL.hpp"
#include "Graphics/FrameView.hpp"
#include "Graphics/Renderer.hpp"
#include "Graphics/RenderTarget/Abstract.hpp"
#include "Graphics/SkyAtmosphere.hpp"
#include "Graphics/StorageTexture3D.hpp"
#include "Graphics/ViewMatricesCascadedUBO.hpp"
#include "Graphics/ViewMatricesInterface.hpp"
#include "Math/Matrix.hpp"
#include "Math/Vector.hpp"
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
#include "Vulkan/MemoryRegion.hpp"
#include "Vulkan/ShaderModule.hpp"
#include "Vulkan/Sync/ImageMemoryBarrier.hpp"
#include "Vulkan/UniformBufferObject.hpp"

namespace
{
	using namespace EmEn;
	using Graphics::AirDescription;

	/* The bindings of the shader. ⚠️ Written in GridShader and in EMEN_CSM_SAMPLING_GLSL below. */
	constexpr uint32_t GridBinding{0};
	constexpr uint32_t HazeLightBinding{1};
	constexpr uint32_t HazeTransmittanceBinding{2};
	constexpr uint32_t ShadowMapBinding{3};
	constexpr uint32_t AirBinding{4};
	constexpr uint32_t CascadeBinding{5};

	/** @brief How many columns a side a group of the shader works on. ⚠️ Written in GridShader. */
	constexpr uint32_t GroupSize{8};

	/** @brief The most cascades the shadow map of the main light has. */
	constexpr uint32_t MaxCascades{4};

	/** @brief The air of a frame as the shader reads it (std140). ⚠️ Mirrored in GridShader. */
	struct AirBlock final
	{
		/** @brief From the clip space back to a place seen from the camera, along the axes of the world. */
		std::array< float, 16 > inverseRelativeViewProjection{};
		/** @brief xyz = the place of the camera, w = how far the grid goes, in metres of depth. */
		std::array< float, 4 > camera{};
		/** @brief xyz = the way the camera looks, w = the scale of the scene colour, from nits. */
		std::array< float, 4 > forward{};
		/** @brief The medium: density, decay with the height, height of reference, reach. */
		std::array< float, 4 > medium{};
		/** @brief rgb = AirDescription::scattered, w = AirDescription::directionality. */
		std::array< float, 4 > scattered{};
		/** @brief rgb = AirDescription::scatteredTowardLight, w = the bias of the shadow map. */
		std::array< float, 4 > towardLight{};
		/** @brief xyz = the direction the light travels, w = how many cascades. */
		std::array< float, 4 > light{};
		/** @brief The volume of the haze: kilometres a slice, slices. */
		std::array< float, 4 > haze{};
	};

	static_assert(sizeof(AirBlock) == 64 + (7 * 16), "AirBlock must match the GLSL std140 block !");

	constexpr auto GridShader = EMEN_VIEW_DEPTH_GLSL R"GLSL(
layout(local_size_x = 8, local_size_y = 8) in;

layout(set = 0, binding = 0, rgba16f) uniform writeonly image3D grid;

layout(set = 0, binding = 4, std140) uniform AirBlock
{
	mat4 inverseRelativeViewProjection;
	vec4 camera;
	vec4 forward;
	vec4 medium;
	vec4 scattered;
	vec4 towardLight;
	vec4 light;
	vec4 haze;
} air;

#ifdef EMEN_AIR_HAZE
/* The haze of the sky from the camera to each slice: absolute radiance, and what is let through (Graphics::SkyAtmosphere). */
layout(set = 0, binding = 1) uniform sampler3D hazeLight;
layout(set = 0, binding = 2) uniform sampler3D hazeTransmittance;

/* The same reading as the pass which lays it over the surfaces (Effects/Atmosphere/AerialPerspective.cpp). */
void
readHaze (vec2 uv, float metres, out vec3 light, out vec3 transmittance)
{
	float slice = metres * 0.001 / air.haze.x;
	float weight = clamp(slice * 2.0, 0.0, 1.0);
	vec3 place = vec3(uv, sqrt(max(slice, 0.5) / air.haze.y));

	light = textureLod(hazeLight, place, 0.0).rgb * weight * air.forward.w;
	transmittance = 1.0 - weight * (1.0 - textureLod(hazeTransmittance, place, 0.0).rgb);
}
#endif

#ifdef EMEN_AIR_OPEN_FOG
/* The share of the light the fog takes over a length of the ray: the same closed form as Effects/Atmosphere/AtmosphericFog.cpp. */
float
fogAmountOver (vec3 from, vec3 direction, float metres)
{
	float k = -air.medium.y;
	float climb = direction.y * metres;
	float depth = air.medium.x * exp(k * (from.y - air.medium.z));

	depth *= abs(k * climb) > 0.001 ? (exp(k * climb) - 1.0) / (k * direction.y) : metres;

	return 1.0 - exp(-max(depth, 0.0));
}
#endif

void main()
{
	ivec3 size = imageSize(grid);
	ivec2 column = ivec2(gl_GlobalInvocationID.xy);

	if ( any(greaterThanEqual(column, size.xy)) )
	{
		return;
	}

	vec2 uv = (vec2(column) + 0.5) / vec2(size.xy);

	/* The ray of the column, by its two ends: where it stands at the eye, then what it travels for each metre of depth. Right for any projection. */
	vec4 first = air.inverseRelativeViewProjection * vec4(uv * 2.0 - 1.0, EmNearPlaneDepth, 1.0);
	vec4 last = air.inverseRelativeViewProjection * vec4(uv * 2.0 - 1.0, EmFarPlaneDepth, 1.0);

	first.xyz /= first.w;
	last.xyz /= last.w;

	float firstDepth = dot(first.xyz, air.forward.xyz);
	vec3 perDepth = (last.xyz - first.xyz) / (dot(last.xyz, air.forward.xyz) - firstDepth);
	vec3 from = air.camera.xyz + first.xyz - perDepth * firstDepth;
	float metresPerDepth = length(perDepth);
	vec3 direction = perDepth / metresPerDepth;

#ifdef EMEN_AIR_OPEN_FOG
	float toward = pow(clamp((dot(direction, -air.light.xyz) + 1.0) * 0.5, 0.0, 1.0), air.scattered.w);
	vec3 fogColor = mix(air.scattered.rgb, air.towardLight.rgb, toward);
#endif

#ifdef EMEN_AIR_SHADOWED_FOG
	/* Henyey-Greenstein, as Effects/Atmosphere/VolumetricScattering.cpp. */
	float g = clamp(air.scattered.w, -0.95, 0.95);
	float spread = max(1.0 + g * g + 2.0 * g * dot(air.light.xyz, direction), 1.0e-4);
	vec3 scattered = air.scattered.rgb * (1.0 - g * g) / (4.0 * 3.14159265358979323846 * pow(spread, 1.5));
	float before = 0.0;
#endif

	vec3 light = vec3(0.0);
	float transmittance = 1.0;

	for ( int slice = 0; slice < size.z; ++slice )
	{
		float place = (float(slice) + 0.5) / float(size.z);
		float depth = air.camera.w * place * place;
		float metres = depth * metresPerDepth;

#ifdef EMEN_AIR_OPEN_FOG
		float amount = fogAmountOver(from, direction, min(metres, air.medium.w));

		light = fogColor * amount;
		transmittance = 1.0 - amount;
#endif

#ifdef EMEN_AIR_SHADOWED_FOG
		/* The step from the slice before to this one, lit as its middle is. */
		float end = min(metres, air.medium.w);

		if ( end > before )
		{
			float middle = 0.5 * (before + end);
			vec3 position = from + direction * middle;
			float extinction = air.medium.x * exp(-air.medium.y * (position.y - air.medium.z));
			float visibility = emCSMVisibility(position, middle / metresPerDepth, int(air.light.w), air.towardLight.w);
			float through = exp(-extinction * (end - before));

			light += transmittance * scattered * visibility * (1.0 - through);
			transmittance *= through;
			before = end;
		}
#endif

		vec4 texel = vec4(light, transmittance);

#ifdef EMEN_AIR_HAZE
		/* The haze stands behind the fog, as in the chain. */
		vec3 behindLight;
		vec3 behindTransmittance;

		readHaze(uv, metres, behindLight, behindTransmittance);

		texel.rgb += behindLight * transmittance;
		texel.a *= dot(behindTransmittance, vec3(1.0 / 3.0));
#endif

		imageStore(grid, ivec3(column, slice), texel);
	}
}
)GLSL";

	/**
	 * @brief Returns the rank of the pipeline which writes an air.
	 * @param fog The fog.
	 * @param withHaze Whether the sky has a haze.
	 * @return size_t
	 */
	[[nodiscard]]
	constexpr
	size_t
	pipelineIndex (AirDescription::Fog fog, bool withHaze) noexcept
	{
		return (static_cast< size_t >(fog) * 2) + (withHaze ? 1 : 0);
	}
}

namespace EmEn::Graphics
{
	using namespace Base;
	using namespace Vulkan;

	AirGrid::AirGrid (Renderer & renderer) noexcept
		: m_renderer{renderer}
	{

	}

	AirGrid::~AirGrid ()
	{
		this->destroy();
	}

	std::shared_ptr< StorageTexture3D >
	AirGrid::request () noexcept
	{
		if ( m_failed )
		{
			return nullptr;
		}

		if ( m_grid == nullptr && !this->create() )
		{
			TraceError{ClassId} << "The grid of the air could not be created: the sprites take the air of what stands behind them !";

			this->destroy();

			m_failed = true;

			return nullptr;
		}

		/* NOTE: The job first: until it is over, the pipelines are its own. */
		if ( !m_job.finished() )
		{
			return nullptr;
		}

		if ( std::ranges::any_of(m_pipelines, [] (const auto & pipeline) { return pipeline == nullptr; }) )
		{
			/* NOTE: The reason was traced by the job. */
			m_failed = true;

			return nullptr;
		}

		return m_grid;
	}

	bool
	AirGrid::create () noexcept
	{
		m_grid = std::make_shared< StorageTexture3D >(ClassId, VkExtent3D{AirGridGLSL::Width, AirGridGLSL::Height, AirGridGLSL::Slices}, VK_FORMAT_R16G16B16A16_SFLOAT);

		if ( !m_grid->create(m_renderer) || !this->createBindings() )
		{
			return false;
		}

		/* The layout the bindless set writes in its descriptor: nothing reads the grid before record() puts it in it. */
		m_grid->image()->setCurrentImageLayout(VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);

		/* NOTE: `this` outlives the job: its handle, the last member, stops and waits for it. */
		auto work = [this] (const std::stop_token & stopToken) {
			this->buildPipelines(stopToken);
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
	AirGrid::createBindings () noexcept
	{
		auto & layoutManager = m_renderer.layoutManager();
		auto setLayout = layoutManager.getDescriptorSetLayout(ClassId);

		if ( setLayout == nullptr )
		{
			setLayout = layoutManager.prepareNewDescriptorSetLayout(ClassId);
			setLayout->setIdentifier(ClassId, "Main", "DescriptorSetLayout");
			setLayout->declareStorageImage(GridBinding, VK_SHADER_STAGE_COMPUTE_BIT);
			setLayout->declareCombinedImageSampler(HazeLightBinding, VK_SHADER_STAGE_COMPUTE_BIT);
			setLayout->declareCombinedImageSampler(HazeTransmittanceBinding, VK_SHADER_STAGE_COMPUTE_BIT);
			setLayout->declareCombinedImageSampler(ShadowMapBinding, VK_SHADER_STAGE_COMPUTE_BIT);
			setLayout->declareUniformBuffer(AirBinding, VK_SHADER_STAGE_COMPUTE_BIT);
			setLayout->declareUniformBuffer(CascadeBinding, VK_SHADER_STAGE_COMPUTE_BIT);

			if ( !layoutManager.createDescriptorSetLayout(setLayout) )
			{
				return false;
			}
		}

		StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > sets;
		sets.emplace_back(setLayout);

		m_layout = layoutManager.getPipelineLayout(sets, {});

		if ( m_layout == nullptr )
		{
			return false;
		}

		/* A pool of its own: the shared one holds no storage image. */
		const auto frameCount = m_renderer.framesInFlight();
		const std::vector< VkDescriptorPoolSize > poolSizes{
			{.type = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, .descriptorCount = frameCount},
			{.type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = frameCount * 3},
			{.type = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, .descriptorCount = frameCount * 2}
		};

		m_descriptorPool = std::make_shared< DescriptorPool >(m_renderer.device(), poolSizes, frameCount, VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT);
		m_descriptorPool->setIdentifier(ClassId, "Main", "DescriptorPool");

		if ( !m_descriptorPool->createOnHardware() )
		{
			return false;
		}

		m_descriptorSets.reserve(frameCount);
		m_airUBOs.reserve(frameCount);
		m_cascadeUBOs.reserve(frameCount);

		for ( uint32_t frame = 0; frame < frameCount; ++frame )
		{
			const auto suffix = "-F" + std::to_string(frame);

			auto & airUBO = m_airUBOs.emplace_back(std::make_unique< UniformBufferObject >(m_renderer.device(), sizeof(AirBlock)));
			airUBO->setIdentifier(ClassId, "Air" + suffix, "UniformBufferObject");

			auto & cascadeUBO = m_cascadeUBOs.emplace_back(std::make_unique< UniformBufferObject >(m_renderer.device(), sizeof(CSMCascadeBlock)));
			cascadeUBO->setIdentifier(ClassId, "Cascades" + suffix, "UniformBufferObject");

			auto & set = m_descriptorSets.emplace_back(std::make_unique< DescriptorSet >(m_descriptorPool, setLayout));
			set->setIdentifier(ClassId, "Main" + suffix, "DescriptorSet");

			/* The haze and the shadow map are the ones of the frame: writeInputs(). */
			const auto isReady =
				airUBO->createOnHardware() && cascadeUBO->createOnHardware() && set->create() &&
				set->writeStorageImage(GridBinding, *m_grid->storageView()) &&
				set->writeUniformBufferObject(AirBinding, *airUBO) &&
				set->writeUniformBufferObject(CascadeBinding, *cascadeUBO);

			if ( !isReady )
			{
				return false;
			}
		}

		return true;
	}

	void
	AirGrid::buildPipelines (const std::stop_token & stopToken) noexcept
	{
		/* In the order of AirDescription::Fog. */
		constexpr std::array FogNames{"Clear", "OpenFog", "ShadowedFog"};
		constexpr std::array FogDefines{"", "#define EMEN_AIR_OPEN_FOG\n", "#define EMEN_AIR_SHADOWED_FOG\n" EMEN_CSM_SAMPLING_GLSL(3, 5)};

		static_assert(PipelineCount == FogNames.size() * 2, "Every air needs its pipeline !");

		for ( size_t index = 0; index < PipelineCount; ++index )
		{
			/* The driver's compilation cannot be cut short: at least the next one does not start. */
			if ( stopToken.stop_requested() )
			{
				return;
			}

			const auto withHaze = index % 2 != 0;
			const auto shaderName = std::string{"AirGrid"} + *std::next(FogNames.begin(), static_cast< std::ptrdiff_t >(index / 2)) + (withHaze ? "HazeCS" : "CS");
			const auto source = std::string{"#version 450\n"} + (withHaze ? "#define EMEN_AIR_HAZE\n" : "") + *std::next(FogDefines.begin(), static_cast< std::ptrdiff_t >(index / 2)) + GridShader;
			const auto module = m_renderer.shaderManager().getShaderModuleFromSourceCode(m_renderer.device(), shaderName, Saphir::ShaderType::ComputeShader, source);

			if ( module == nullptr )
			{
				TraceError{ClassId} << "Failed to compile the shader '" << shaderName << "' !";

				return;
			}

			auto pipeline = std::make_unique< ComputePipeline >(m_layout);
			pipeline->setIdentifier(ClassId, shaderName, "ComputePipeline");
			pipeline->setShaderModule(module->handle());

			if ( !pipeline->createOnHardware() )
			{
				TraceError{ClassId} << "Failed to create the pipeline '" << shaderName << "' !";

				return;
			}

			*std::next(m_pipelines.begin(), static_cast< std::ptrdiff_t >(index)) = std::move(pipeline);
		}
	}

	void
	AirGrid::destroy () noexcept
	{
		/* The job first: it writes the pipelines. */
		m_job.reset();

		for ( auto & pipeline : m_pipelines )
		{
			pipeline.reset();
		}

		m_descriptorSets.clear();
		m_descriptorPool = nullptr;
		m_airUBOs.clear();
		m_cascadeUBOs.clear();
		m_layout.reset();

		/* Let go, never emptied: the bindless set of a scene may still hold it. */
		m_grid.reset();
	}

	bool
	AirGrid::writeInputs (uint32_t frameIndex, const FrameView & frameView, const AirDescription & air, float reach) const noexcept
	{
		const auto & descriptorSet = *m_descriptorSets[frameIndex];

		if ( air.haze != nullptr )
		{
			if ( !descriptorSet.writeCombinedImageSampler(HazeLightBinding, air.haze->aerialPerspectiveInscatter()) || !descriptorSet.writeCombinedImageSampler(HazeTransmittanceBinding, air.haze->aerialPerspectiveTransmittance()) )
			{
				return false;
			}
		}

		const auto cascadeCount = std::min(air.cascadeCount, MaxCascades);

		if ( air.fog == AirDescription::Fog::Shadowed )
		{
			if ( air.shadowMap == nullptr || !air.shadowMap->writeCombinedImageSampler(descriptorSet, ShadowMapBinding) )
			{
				return false;
			}

			const auto * const cascadedView = air.shadowMap->viewMatrices().asCascaded();

			if ( cascadedView == nullptr )
			{
				return false;
			}

			CSMCascadeBlock cascades;

			for ( uint32_t cascade = 0; cascade < cascadeCount; ++cascade )
			{
				const auto & matrix = cascadedView->cascadeViewProjectionMatrix(frameView.readStateIndex(), cascade);

				std::copy_n(matrix.data(), 16, std::next(cascades.matrices.begin(), static_cast< std::ptrdiff_t >(cascade) * 16));

				*std::next(cascades.splitDistances.begin(), static_cast< std::ptrdiff_t >(cascade)) = cascadedView->splitDistance(frameView.readStateIndex(), cascade);
			}

			if ( !m_cascadeUBOs[frameIndex]->writeData(MemoryRegion{&cascades, sizeof(cascades)}) )
			{
				return false;
			}
		}

		/* The matrices of the read state: the ones the scene is drawn with. */
		const auto inverse = (frameView.projectionMatrix() * frameView.infinityViewMatrix()).inverse();
		const auto & view = frameView.viewMatrix();
		const auto & position = frameView.position();

		AirBlock block{
			.camera = {position[Math::X], position[Math::Y], position[Math::Z], reach},
			/* The third row of a view matrix looks backwards. */
			.forward = {-view(2, 0), -view(2, 1), -view(2, 2), m_renderer.preExposure()},
			.medium = {air.density, air.heightFalloff, air.baseHeight, air.maxDistance},
			.scattered = {air.scattered[0], air.scattered[1], air.scattered[2], air.directionality},
			.towardLight = {air.scatteredTowardLight[0], air.scatteredTowardLight[1], air.scatteredTowardLight[2], air.shadowBias},
			.light = {air.lightDirection[0], air.lightDirection[1], air.lightDirection[2], static_cast< float >(cascadeCount)},
			.haze = {SkyAtmosphere::AerialPerspectiveKmPerSlice, static_cast< float >(SkyAtmosphere::AerialPerspectiveSize), 0.0F, 0.0F}
		};

		std::copy_n(inverse.data(), block.inverseRelativeViewProjection.size(), block.inverseRelativeViewProjection.begin());

		return m_airUBOs[frameIndex]->writeData(MemoryRegion{&block, sizeof(block)});
	}

	void
	AirGrid::record (const CommandBuffer & commandBuffer, const FrameView & frameView, const AirDescription & air, float reach) noexcept
	{
		const auto frameIndex = m_renderer.currentFrameIndex();

		if ( m_grid == nullptr || frameIndex >= m_descriptorSets.size() )
		{
			return;
		}

		/* What cannot be read on this frame is no air: the sprites read the grid whatever it holds. */
		const auto isReadable = this->writeInputs(frameIndex, frameView, air, reach);
		const auto index = isReadable ? pipelineIndex(air.fog, air.haze != nullptr) : pipelineIndex(AirDescription::Fog::None, false);
		const auto & pipeline = *std::next(m_pipelines.begin(), static_cast< std::ptrdiff_t >(index));

		if ( pipeline == nullptr )
		{
			return;
		}

		/* The whole grid is written: what it held is dropped. The frame before may still read it. */
		commandBuffer.pipelineBarrier(Sync::ImageMemoryBarrier{*m_grid->image(), 0, VK_ACCESS_SHADER_WRITE_BIT, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL}, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT);

		commandBuffer.bind(*pipeline);
		commandBuffer.bind(*m_descriptorSets[frameIndex], *m_layout, VK_PIPELINE_BIND_POINT_COMPUTE, 0);
		commandBuffer.dispatch((AirGridGLSL::Width + GroupSize - 1) / GroupSize, (AirGridGLSL::Height + GroupSize - 1) / GroupSize, 1);

		commandBuffer.pipelineBarrier(Sync::ImageMemoryBarrier{*m_grid->image(), VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
	}
}
