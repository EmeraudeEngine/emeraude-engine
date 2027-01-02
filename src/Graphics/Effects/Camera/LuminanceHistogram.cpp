/*
 * src/Graphics/Effects/Camera/LuminanceHistogram.cpp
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

#include "LuminanceHistogram.hpp"

/* STL inclusions. */
#include <cstdint>
#include <locale>
#include <memory>
#include <sstream>
#include <string>
#include <utility>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/Renderer.hpp"
#include "Saphir/ShaderManager.hpp"
#include "Saphir/Types.hpp"
#include "StaticVector.hpp"
#include "Tracer.hpp"
#include "Vulkan/Buffer.hpp"
#include "Vulkan/CommandBuffer.hpp"
#include "Vulkan/ComputePipeline.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/DescriptorSetLayout.hpp"
#include "Vulkan/GPUProfiler.hpp"
#include "Vulkan/Image.hpp"
#include "Vulkan/LayoutManager.hpp"
#include "Vulkan/MemoryFamily.hpp"
#include "Vulkan/PipelineLayout.hpp"
#include "Vulkan/ShaderModule.hpp"
#include "Vulkan/Sync/BufferMemoryBarrier.hpp"
#include "Vulkan/Sync/GlobalMemoryBarrier.hpp"
#include "Vulkan/TextureInterface.hpp"

namespace
{
	using namespace EmEn;

	/** @brief The side of a workgroup. Its 256 invocations each add ONE bin to the buffer, hence the number of bins. */
	constexpr uint32_t WorkgroupSide{16};

	static_assert(WorkgroupSide * WorkgroupSide == Graphics::Effects::Camera::LuminanceHistogram::BinCount, "Each invocation of a workgroup adds one bin: there must be as many bins.");

	/** @brief The storage block: the texels of each bin, the sum of their steps, the black texels, the invalid ones. */
	constexpr VkDeviceSize BufferBytes{sizeof(uint32_t) * ((2 * Graphics::Effects::Camera::LuminanceHistogram::BinCount) + 2)};

	/* After the #version line and the storage block (LuminanceHistogram::blockGLSL()).
	 *
	 * A texel adds 1 << 16 and its step (0 to 63) to its bin, in ONE atomic: a workgroup holds 256 texels, so the steps stay
	 * under 2^16 and the count under 2^9.
	 *
	 * ⚠️ NaN and infinity are told from the IEEE BITS, never with isnan() / isinf() or a float comparison, which a fast-math
	 * compiler (Metal) may fold away: with the sign cleared, the order of the bits is the order of the magnitudes.
	 *
	 * ⚠️ No early return before the last barrier(): every invocation must reach it, so one outside the picture files nothing. */
	constexpr auto HistogramComputeShader = R"GLSL(
layout(local_size_x = 16, local_size_y = 16, local_size_z = 1) in;

layout(set = 0, binding = 0) uniform sampler2D sceneColour;

layout(push_constant) uniform PushConstants
{
	uint width;
	uint height;
	uint stride;
	float inversePreExposure;
} pc;

const uint InfBits = 0x7F800000u;

shared uint s_bins[BinCount];
shared uint s_black;
shared uint s_invalid;

void
main ()
{
	s_bins[gl_LocalInvocationIndex] = 0u;

	if ( gl_LocalInvocationIndex == 0u )
	{
		s_black = 0u;
		s_invalid = 0u;
	}

	memoryBarrierShared();
	barrier();

	uvec2 texel = gl_GlobalInvocationID.xy * pc.stride;

	if ( texel.x < pc.width && texel.y < pc.height )
	{
		vec3 colour = texelFetch(sceneColour, ivec2(texel), 0).rgb;
		uvec3 magnitudes = floatBitsToUint(colour) & uvec3(0x7FFFFFFFu);
		uint worst = max(magnitudes.r, max(magnitudes.g, magnitudes.b));

		if ( worst > InfBits )
		{
			atomicAdd(s_invalid, 1u);
		}
		else
		{
			/* Rec. 709, back in ABSOLUTE nits: the scene colour holds nits x E_pre. No feedback through E_pre. */
			float luminance = dot(colour, vec3(0.2126, 0.7152, 0.0722)) * pc.inversePreExposure;

			if ( worst == InfBits )
			{
				atomicAdd(s_bins[BinCount - 1u], 65536u);
			}
			else if ( luminance > MinLuminance )
			{
				float position = clamp((log(luminance) - MinLogLuminance) * BinsPerUnit, 0.0, float(BinCount));
				uint step = min(uint(position * float(StepsPerBin)), (BinCount * StepsPerBin) - 1u);

				atomicAdd(s_bins[step / StepsPerBin], 65536u + (step % StepsPerBin));
			}
			else
			{
				atomicAdd(s_black, 1u);
			}
		}
	}

	memoryBarrierShared();
	barrier();

	uint bin = s_bins[gl_LocalInvocationIndex];

	if ( bin != 0u )
	{
		atomicAdd(histogram.texels[gl_LocalInvocationIndex], bin >> 16u);
		atomicAdd(histogram.steps[gl_LocalInvocationIndex], bin & 0xFFFFu);
	}

	if ( gl_LocalInvocationIndex == 0u )
	{
		if ( s_black != 0u )
		{
			atomicAdd(histogram.blackTexels, s_black);
		}

		if ( s_invalid != 0u )
		{
			atomicAdd(histogram.invalidTexels, s_invalid);
		}
	}
}
)GLSL";
}

namespace EmEn::Graphics::Effects::Camera
{
	using namespace Base;
	using namespace Vulkan;
	using namespace Saphir;

	LuminanceHistogram::LuminanceHistogram () noexcept = default;

	LuminanceHistogram::~LuminanceHistogram () noexcept
	{
		this->destroy();
	}

	std::string
	LuminanceHistogram::blockGLSL (uint32_t set, uint32_t binding, bool readOnly) noexcept
	{
		/* The classic locale: a decimal comma is not GLSL. */
		std::stringstream code;
		code.imbue(std::locale::classic());
		code.precision(9);
		code << std::showpoint <<
			"const uint BinCount = " << BinCount << "u;" "\n"
			"const uint StepsPerBin = 64u;" "\n"
			"const float MinLuminance = " << MinLuminance << ";" "\n"
			"const float MinLogLuminance = " << MinLogLuminance << ";" "\n"
			"const float MaxLogLuminance = " << MaxLogLuminance << ";" "\n"
			"const float BinsPerUnit = float(BinCount) / (MaxLogLuminance - MinLogLuminance);" "\n"
			"layout(set = " << set << ", binding = " << binding << ", std430) " << ( readOnly ? "readonly " : "" ) << "buffer LuminanceHistogram" "\n"
			"{" "\n"
			"	uint texels[BinCount];" "\n"
			"	uint steps[BinCount];" "\n"
			"	uint blackTexels;" "\n"
			"	uint invalidTexels;" "\n"
			"} histogram;" "\n";

		return code.str();
	}

	bool
	LuminanceHistogram::create (Renderer & renderer) noexcept
	{
		if ( this->isCreated() )
		{
			return true;
		}

		if ( !this->createPipeline(renderer) || !this->createBuffer(renderer) )
		{
			this->destroy();

			return false;
		}

		return true;
	}

	bool
	LuminanceHistogram::createPipeline (Renderer & renderer) noexcept
	{
		auto & layoutManager = renderer.layoutManager();

		m_descriptorSetLayout = layoutManager.getDescriptorSetLayout(ClassId);

		if ( m_descriptorSetLayout == nullptr )
		{
			m_descriptorSetLayout = layoutManager.prepareNewDescriptorSetLayout(ClassId);
			m_descriptorSetLayout->setIdentifier(ClassId, "Main", "DescriptorSetLayout");

			if ( !m_descriptorSetLayout->declareCombinedImageSampler(0, VK_SHADER_STAGE_COMPUTE_BIT) ||
				 !m_descriptorSetLayout->declareStorageBuffer(1, VK_SHADER_STAGE_COMPUTE_BIT) ||
				 !layoutManager.createDescriptorSetLayout(m_descriptorSetLayout) )
			{
				TraceError{ClassId} << "Unable to create the descriptor set layout !";

				return false;
			}
		}

		StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > sets;
		sets.emplace_back(m_descriptorSetLayout);

		const StaticVector< VkPushConstantRange, 4 > ranges{
			VkPushConstantRange{.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT, .offset = 0, .size = sizeof(PushConstants)}
		};

		m_pipelineLayout = layoutManager.getPipelineLayout(sets, ranges);

		if ( m_pipelineLayout == nullptr )
		{
			TraceError{ClassId} << "Unable to create the pipeline layout !";

			return false;
		}

		const auto source = "#version 450\n" + blockGLSL(0, 1, false) + HistogramComputeShader;
		const auto shaderModule = renderer.shaderManager().getShaderModuleFromSourceCode(renderer.device(), "LuminanceHistogramCS", ShaderType::ComputeShader, source);

		if ( shaderModule == nullptr )
		{
			TraceError{ClassId} << "Unable to compile the compute shader !";

			return false;
		}

		auto pipeline = std::make_unique< ComputePipeline >(m_pipelineLayout);
		pipeline->setIdentifier(ClassId, "Main", "ComputePipeline");
		pipeline->setShaderModule(shaderModule->handle());

		if ( !pipeline->createOnHardware() )
		{
			TraceError{ClassId} << "Unable to create the compute pipeline !";

			return false;
		}

		m_pipeline = std::move(pipeline);

		return true;
	}

	bool
	LuminanceHistogram::createBuffer (Renderer & renderer) noexcept
	{
		m_buffer = std::make_unique< Buffer >(renderer.device(), static_cast< VkBufferCreateFlags >(0), BufferBytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT, false);
		m_buffer->setIdentifier(ClassId, "Bins", "Buffer");
		m_buffer->setMemoryFamily(MemoryFamily::Storage, ClassId);

		if ( !m_buffer->createOnHardware() )
		{
			TraceError{ClassId} << "Unable to create the buffer !";

			return false;
		}

		const auto frameCount = renderer.framesInFlight();

		m_descriptorSets.reserve(frameCount);

		for ( uint32_t frameIndex = 0; frameIndex < frameCount; ++frameIndex )
		{
			auto descriptorSet = std::make_unique< DescriptorSet >(renderer.descriptorPool(), m_descriptorSetLayout);
			descriptorSet->setIdentifier(ClassId, "Main-F" + std::to_string(frameIndex), "DescriptorSet");

			/* The buffer once and for all; the picture at each record(). */
			if ( !descriptorSet->create() || !descriptorSet->writeStorageBuffer(1, this->descriptorInfo()) )
			{
				TraceError{ClassId} << "Unable to create the descriptor set of frame " << frameIndex << " !";

				return false;
			}

			m_descriptorSets.emplace_back(std::move(descriptorSet));
		}

		return true;
	}

	void
	LuminanceHistogram::destroy () noexcept
	{
		m_descriptorSets.clear();
		m_buffer.reset();
		m_pipeline.reset();
		m_pipelineLayout.reset();
		m_descriptorSetLayout.reset();
		m_texelCount = 0;
	}

	VkDescriptorBufferInfo
	LuminanceHistogram::descriptorInfo () const noexcept
	{
		return {.buffer = m_buffer->handle(), .offset = 0, .range = BufferBytes};
	}

	bool
	LuminanceHistogram::record (const CommandBuffer & commandBuffer, uint32_t frameIndex, const TextureInterface & sceneColour, float inversePreExposure, GPUProfiler * profiler) noexcept
	{
		const auto image = sceneColour.image();

		if ( !this->isCreated() || frameIndex >= m_descriptorSets.size() || image == nullptr )
		{
			return false;
		}

		const auto & descriptorSet = *m_descriptorSets[frameIndex];

		if ( !descriptorSet.writeCombinedImageSampler(0, sceneColour) )
		{
			return false;
		}

		/* One texel out of `stride` along each axis, the smallest one that keeps the sums in 32 bits. The sides are at least 1
		 * and under 2^31, so the loop ends long before its step reaches them. */
		const auto & extent = image->createInfo().extent;

		PushConstants constants{.width = extent.width, .height = extent.height, .stride = 1, .inversePreExposure = inversePreExposure};

		const auto columns = [&constants] {
			return ((constants.width - 1) / constants.stride) + 1;
		};
		const auto rows = [&constants] {
			return ((constants.height - 1) / constants.stride) + 1;
		};

		while ( static_cast< uint64_t >(columns()) * rows() > MaxTexelCount )
		{
			constants.stride++;
		}

		m_texelCount = columns() * rows();

		const GPUProfiler::ScopedZone profilingZone{profiler, commandBuffer, ClassId};

		/* 1. The previous frame has read the buffer (fragment shader): only then is it emptied. */
		commandBuffer.pipelineBarrier(
			Sync::BufferMemoryBarrier{*m_buffer, VK_ACCESS_SHADER_READ_BIT, VK_ACCESS_TRANSFER_WRITE_BIT},
			VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
			VK_PIPELINE_STAGE_TRANSFER_BIT
		);

		commandBuffer.fill(*m_buffer, 0, VK_WHOLE_SIZE, 0U);

		/* 2. The empty buffer, and the picture, whoever wrote it: the outbound dependency of a render pass and the barrier of
		 * recordFullscreenPass() target the FRAGMENT stage only (the reason of these stages: OverflowCensus::recordBatch()). */
		commandBuffer.pipelineBarrier(
			Sync::GlobalMemoryBarrier{
				VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_SHADER_WRITE_BIT,
				VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT
			},
			VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_TRANSFER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
			VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT
		);

		commandBuffer.bind(*m_pipeline);
		commandBuffer.bind(descriptorSet, *m_pipelineLayout, VK_PIPELINE_BIND_POINT_COMPUTE, 0);

		vkCmdPushConstants(commandBuffer.handle(), m_pipelineLayout->handle(), VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(constants), &constants);

		commandBuffer.dispatch(((columns() - 1) / WorkgroupSide) + 1, ((rows() - 1) / WorkgroupSide) + 1, 1);

		/* 3. The counts, to the fragment shader that meters them; and the next writer of the picture waits for this read. */
		commandBuffer.pipelineBarrier(
			Sync::BufferMemoryBarrier{*m_buffer, VK_ACCESS_SHADER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT},
			VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
			VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT
		);

		return true;
	}
}
