/*
 * src/Graphics/CombinePass.cpp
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

#include "CombinePass.hpp"

/* STL inclusions. */
#include <ranges>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/Effects/Shared/ViewDepthGLSL.hpp"
#include "Graphics/IndirectPostProcessEffect.hpp"
#include "Graphics/IntermediateRenderTarget.hpp"
#include "Graphics/PostProcessor.hpp"
#include "Graphics/Renderer.hpp"
#include "Math/Vector.hpp"
#include "Saphir/ShaderManager.hpp"
#include "Saphir/Types.hpp"
#include "StaticVector.hpp"
#include "Tracer.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/LayoutManager.hpp"
#include "Vulkan/MemoryFamily.hpp"
#include "Vulkan/UniformBufferObject.hpp"

/* Forward declarations. */
namespace EmEn::Vulkan
{
	class CommandBuffer;
	class DescriptorSetLayout;
	class TextureInterface;
}

static constexpr auto TracerTag{"CombinePass"};

namespace EmEn::Graphics
{
	using namespace Base;
	using namespace Vulkan;
	using namespace Saphir;

	CombinePass::CombinePass (Renderer & renderer) noexcept
		: IndirectPostProcessEffect{renderer}
	{

	}

	CombinePass::~CombinePass () = default;

	namespace
	{
		/* Context sampler names, declared in a fixed order after the chain color. */
		constexpr std::array< const char *, 5 > ContextSamplerNames{"emDepth", "emNormals", "emMaterialProps", "emAlbedo", "emReactive"};

		/* Maximum dynamics vec4 slots per contribution (mirrors CombineContribution::dynamics). */
		constexpr uint32_t DynamicsSlots{2};
	}

	/* ---- Lifecycle ---- */

	bool
	CombinePass::create (uint32_t width, uint32_t height) noexcept
	{
		constexpr auto format = VK_FORMAT_R16G16B16A16_SFLOAT;

		auto & renderer = this->renderer();

		/* The chain's combine targets are a frame's images, not an effect's. */
		for ( auto & target : m_targets )
		{
			target.setMemoryFamily(Vulkan::MemoryFamily::FrameTarget, ClassId);
		}

		for ( size_t index = 0; index < m_targets.size(); ++index )
		{
			/* TRANSFER_SRC: the pre-translucency half of a cut frame blits the LAST combine output
			 * back into the scene colour (PostProcessor::recordWriteBack). Without the flag the
			 * barrier to TRANSFER_SRC_OPTIMAL is rejected and the blit runs against a stale layout
			 * — four VUIDs a frame pointing at the blit, not at this line. */
			if ( !m_targets[index].create(renderer, width, height, format, "CombineGroup" + std::to_string(index), VK_IMAGE_USAGE_TRANSFER_SRC_BIT) )
			{
				TraceError{TracerTag} << "Failed to create the combine target #" << index << " !";

				return false;
			}
		}

		return true;
	}

	void
	CombinePass::destroy () noexcept
	{
		for ( auto & variant : m_variants | std::views::values )
		{
			variant.descriptorSetsPerFrame.clear();
			variant.uniformBuffersPerFrame.clear();
			variant.pipeline.reset();
			variant.pipelineLayout.reset();
		}

		m_variants.clear();

		for ( auto & target : m_targets )
		{
			target.destroy();
		}
	}

	/* ---- Shader generation ---- */

	std::string
	CombinePass::buildFragmentShaderSource (const std::vector< GroupEntry > & contributions, const ContextNeeds & needs) noexcept
	{
		std::stringstream source;

		source <<
			"#version 450\n\n"
			"layout(location = 0) in vec2 vUV;\n"
			"layout(location = 0) out vec4 outColor;\n\n"
			"layout(set = 0, binding = 0) uniform sampler2D emChainColor;\n" EMEN_VIEW_DEPTH_GLSL;

		uint32_t binding = 1;

		for ( size_t index = 0; index < ContextSamplerNames.size(); ++index )
		{
			if ( needs[index] )
			{
				source << "layout(set = 0, binding = " << binding++ << ") uniform sampler2D " << ContextSamplerNames[index] << ";\n";
			}
		}

		for ( const auto & contribution : contributions )
		{
			for ( const auto & sampler : contribution.samplers )
			{
				source << "layout(set = 0, binding = " << binding++ << ") uniform sampler2D " << contribution.prefix << sampler.nameSuffix << ";\n";
			}
		}

		/* Per-frame scalars: a fixed two-vec4 block per contribution (std140-safe). */
		source << "\nlayout(set = 0, binding = " << binding << ") uniform CombineDynamics\n{\n";

		for ( const auto & contribution : contributions )
		{
			for ( uint32_t slot = 0; slot < DynamicsSlots; ++slot )
			{
				source << "\tvec4 " << contribution.prefix << "Dynamics" << slot << ";\n";
			}
		}

		source << "} emDyn;\n";

		/* Matches PostProcessor::PushConstants. */
		source <<
			"\nlayout(push_constant) uniform PushConstants\n"
			"{\n"
			"\tfloat frameWidth;\n"
			"\tfloat frameHeight;\n"
			"\tfloat time;\n"
			"\tfloat deltaTime;\n"
			"};\n\n"
			"void main()\n"
			"{\n"
			"\tvec4 em_Color = texture(emChainColor, vUV);\n\n";

		/* A smoke is drawn before this pass, over the surface the snippets shade: that surface's light passes through it as far as
		 * it is transparent, as if the smoke had been drawn last. */
		const bool hidesSurfaces = needs[ReactiveNeed];

		if ( hidesSurfaces )
		{
			source <<
				"\tfloat em_Covered = texture(emReactive, vUV).g;\n"
				"\tvec3 em_Before;\n\n";
		}

		for ( const auto & contribution : contributions )
		{
			const bool isHidden = hidesSurfaces && contribution.appliesToSurface;

			source << "\t/* --- " << contribution.prefix << " --- */\n";

			if ( isHidden )
			{
				source << "\tem_Before = em_Color.rgb;\n";
			}

			source << contribution.code;

			if ( isHidden )
			{
				source << "\tem_Color.rgb = mix(em_Color.rgb, em_Before, em_Covered);\n";
			}

			source << '\n';
		}

		source <<
			"\toutColor = em_Color;\n"
			"}\n";

		return source.str();
	}

	CombinePass::ContextNeeds
	CombinePass::contextNeeds (const std::vector< GroupEntry > & contributions, const FrameContext & context) noexcept
	{
		ContextNeeds needs{};

		for ( const auto & contribution : contributions )
		{
			needs[0] = needs[0] || contribution.needsDepth;
			needs[1] = needs[1] || contribution.needsNormals;
			needs[2] = needs[2] || contribution.needsMaterialProperties;
			needs[3] = needs[3] || contribution.needsAlbedo;
			/* The scene target holds the mask with the velocity only: without it, no smoke says what it covers. */
			needs[ReactiveNeed] = needs[ReactiveNeed] || (contribution.appliesToSurface && context.reactive != nullptr);
		}

		return needs;
	}

	const ExactKey &
	CombinePass::buildLookupKey (const std::vector< GroupEntry > & contributions, const ContextNeeds & needs) noexcept
	{
		/* NOTE: A bool of its own: libc++ answers a proxy for the bit of a constant bitset. */
		const bool readsReactive = needs[ReactiveNeed];

		m_lookupKey.reset(ClassId).add(contributions.size()).add(readsReactive);

		for ( const auto & contribution : contributions )
		{
			m_lookupKey.add(std::string_view{contribution.prefix});
			m_lookupKey.add(contribution.samplers.size());

			for ( const auto & sampler : contribution.samplers )
			{
				m_lookupKey.add(std::string_view{sampler.nameSuffix});
			}

			m_lookupKey.add(contribution.needsDepth).add(contribution.needsNormals).add(contribution.needsMaterialProperties).add(contribution.needsAlbedo).add(contribution.appliesToSurface);
			m_lookupKey.add(std::string_view{contribution.code});
		}

		return m_lookupKey;
	}

	/* ---- Variant management ---- */

	CombinePass::Variant *
	CombinePass::getOrCreateVariant (const ExactKey & key, const std::vector< GroupEntry > & contributions, const ContextNeeds & needs) noexcept
	{
		const auto existing = m_variants.find(key);

		if ( existing != m_variants.end() )
		{
			return existing->second.pipeline != nullptr ? &existing->second : nullptr;
		}

		auto & renderer = this->renderer();
		auto & variant = m_variants[key];

		/* Sampler count: chain color + required context samplers + per-effect samplers. */
		auto samplerCount = 1U + static_cast< uint32_t >(needs.count());

		for ( const auto & contribution : contributions )
		{
			samplerCount += static_cast< uint32_t >(contribution.samplers.size());
		}

		variant.samplerCount = samplerCount;

		/* Shader module: a debug name from the prefixes (ShaderManager compiles source code without any cache). */
		const auto source = buildFragmentShaderSource(contributions, needs);

		std::stringstream shaderName;
		shaderName << "CombineFS";

		for ( const auto & contribution : contributions )
		{
			shaderName << '_' << contribution.prefix;
		}

		auto vertexModule = this->getFullscreenVertexShader();
		auto fragmentModule = renderer.shaderManager().getShaderModuleFromSourceCode(renderer.device(), shaderName.str(), ShaderType::FragmentShader, source);

		if ( vertexModule == nullptr || fragmentModule == nullptr )
		{
			TraceError{TracerTag} << "Failed to compile the combine shader '" << shaderName.str() << "' !";

			return nullptr;
		}

		/* Descriptor set layout: samplers + the dynamics UBO. */
		auto descriptorSetLayout = this->getInputLayout(samplerCount, 1);

		if ( descriptorSetLayout == nullptr )
		{
			return nullptr;
		}

		/* Pipeline layout: the shared post-processing push constants. */
		{
			StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > sets;
			sets.emplace_back(descriptorSetLayout);

			variant.pipelineLayout = renderer.layoutManager().getPipelineLayout(sets, {
				VkPushConstantRange{
					.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
					.offset = 0,
					.size = sizeof(PostProcessor::PushConstants)
				}
			});
		}

		if ( variant.pipelineLayout == nullptr )
		{
			return nullptr;
		}

		/* The pipeline joins the variant LAST: a variant is served only with its pipeline set, so a failure below must not
		 * leave one without its sets. */
		auto pipeline = this->createFullscreenPipeline(ClassId, shaderName.str(), vertexModule, fragmentModule, variant.pipelineLayout, m_targets[0]);

		if ( pipeline == nullptr )
		{
			return nullptr;
		}

		/* Per-frame descriptor sets + dynamics uniform buffers. */
		variant.descriptorSetsPerFrame = this->createPerFrameDescriptorSets(descriptorSetLayout, ClassId, shaderName.str() + "DescSet");

		if ( variant.descriptorSetsPerFrame.empty() )
		{
			return nullptr;
		}

		const VkDeviceSize uboSize = static_cast< VkDeviceSize >(contributions.size()) * DynamicsSlots * 4 * sizeof(float);

		variant.uniformBuffersPerFrame = this->createPerFrameUniformBuffers(uboSize, ClassId, shaderName.str() + "Dynamics");

		if ( variant.uniformBuffersPerFrame.empty() )
		{
			return nullptr;
		}

		/* Bind each per-frame UBO to its descriptor set once (binding = samplerCount). */
		for ( size_t frameIndex = 0; frameIndex < variant.descriptorSetsPerFrame.size(); ++frameIndex )
		{
			if ( !variant.descriptorSetsPerFrame[frameIndex]->writeUniformBufferObject(samplerCount, *variant.uniformBuffersPerFrame[frameIndex]) )
			{
				TraceError{TracerTag} << "Failed to bind the combine dynamics UBO !";

				return nullptr;
			}
		}

		variant.pipeline = std::move(pipeline);

		return &variant;
	}

	/* ---- Recording ---- */

	const TextureInterface &
	CombinePass::record (const CommandBuffer & commandBuffer, const TextureInterface & inputColor, const std::vector< GroupEntry > & contributions, const FrameContext & context, uint32_t groupIndex) noexcept
	{
		if ( contributions.empty() || !this->isCreated() )
		{
			return inputColor;
		}

		const auto needs = contextNeeds(contributions, context);
		auto * variant = this->getOrCreateVariant(this->buildLookupKey(contributions, needs), contributions, needs);

		if ( variant == nullptr )
		{
			/* Creation failed: the chain continues on the unmodified color (traced above). */
			return inputColor;
		}

		const auto frameIndex = this->renderer().currentFrameIndex();
		auto & descriptorSet = *variant->descriptorSetsPerFrame[frameIndex];

		/* Rebind every sampler for this frame: chain color, context, then effect textures. */
		uint32_t binding = 0;

		static_cast< void >(descriptorSet.writeCombinedImageSampler(binding++, inputColor));

		{
			const std::array< const TextureInterface *, 5 > contextTextures{context.depth, context.normals, context.materialProperties, context.albedo, context.reactive};

			for ( size_t index = 0; index < contextTextures.size(); ++index )
			{
				if ( !needs[index] )
				{
					continue;
				}

				if ( contextTextures[index] == nullptr )
				{
					TraceError{TracerTag} << "A combine contribution requires the missing context sampler '" << ContextSamplerNames[index] << "' !";

					return inputColor;
				}

				static_cast< void >(descriptorSet.writeCombinedImageSampler(binding++, *contextTextures[index]));
			}
		}

		for ( const auto & contribution : contributions )
		{
			for ( const auto & sampler : contribution.samplers )
			{
				if ( sampler.texture == nullptr )
				{
					TraceError{TracerTag} << "A combine contribution ('" << contribution.prefix << "') provided a null texture !";

					return inputColor;
				}

				static_cast< void >(descriptorSet.writeCombinedImageSampler(binding++, *sampler.texture));
			}
		}

		/* Upload this frame's dynamics. */
		{
			std::vector< float > dynamicsData(contributions.size() * DynamicsSlots * 4, 0.0F);

			size_t offset = 0;

			for ( const auto & contribution : contributions )
			{
				for ( uint32_t slot = 0; slot < DynamicsSlots; ++slot )
				{
					if ( slot < contribution.dynamics.size() )
					{
						const auto & vector = contribution.dynamics[slot];

						dynamicsData[offset + 0] = vector.x();
						dynamicsData[offset + 1] = vector.y();
						dynamicsData[offset + 2] = vector.z();
						dynamicsData[offset + 3] = vector.w();
					}

					offset += 4;
				}
			}

			if ( !updateUniformBufferData(*variant->uniformBuffersPerFrame[frameIndex], dynamicsData.data(), dynamicsData.size() * sizeof(float)) )
			{
				TraceError{TracerTag} << "Failed to upload the combine dynamics !";

				return inputColor;
			}
		}

		auto & target = m_targets[groupIndex % m_targets.size()];

		IndirectPostProcessEffect::recordFullscreenPass(
			commandBuffer,
			target,
			*variant->pipeline,
			*variant->pipelineLayout,
			descriptorSet,
			&context.constants,
			sizeof(PostProcessor::PushConstants)
		);

		return target;
	}
}
