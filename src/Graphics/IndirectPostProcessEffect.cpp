/*
 * src/Graphics/IndirectPostProcessEffect.cpp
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

#include "IndirectPostProcessEffect.hpp"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "PostProcessStack.hpp"
#include "Saphir/Types.hpp"

/* STL inclusions. */
#include <array>
#include <cstring>
#include <string>
#include <utility>

/* Local inclusions. */
#include "IntermediateRenderTarget.hpp"
#include "Renderer.hpp"
#include "Saphir/ShaderManager.hpp"
#include "Tracer.hpp"
#include "Vulkan/CommandBuffer.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/DescriptorSetLayout.hpp"
#include "Vulkan/Framebuffer.hpp"
#include "Vulkan/GraphicsPipeline.hpp"
#include "Vulkan/LayoutManager.hpp"
#include "Vulkan/PipelineLayout.hpp"
#include "Vulkan/Sync/ImageMemoryBarrier.hpp"
#include "Vulkan/UniformBufferObject.hpp"

static constexpr auto TracerTag{"IndirectPostProcessEffect"};

namespace EmEn::Graphics
{
	void
	IndirectPostProcessEffect::setOwnerStack (PostProcessStack * stack) noexcept
	{
		m_ownerStack = stack;
	}

	void
	IndirectPostProcessEffect::enable (bool state) noexcept
	{
		this->setEnabledFlag(state);

		/* ⚠️ THE EXCLUSIVITY OF A CONCEPT IS ENFORCED HERE, not by the callers. A slot holds as
		 * many alternatives as an application cares to build — several RTGI and several SSGI
		 * with different Parameters, all alive at once so a runtime A/B compares them on the
		 * very same framing — but at most ONE of them may run: two indirect-diffuse effects
		 * both adding their estimate would count the same light twice. Enabling one is
		 * therefore SELECTING it. */
		if ( state && m_ownerStack != nullptr )
		{
			m_ownerStack->disableSlotSiblings(*this);
		}
	}

	using namespace Vulkan;

	/* ---- Default execute (overlay effects only) ---- */

	const TextureInterface &
	IndirectPostProcessEffect::execute (const CommandBuffer & /*commandBuffer*/, const TextureInterface & inputColor, const FrameContext & /*context*/) noexcept
	{
		/* Overlay effects are driven through recordOverlayPasses() + the combine pass:
		 * reaching this default means an executor ignored producesOverlay(). */
		Tracer::error(TracerTag, "execute() called on an overlay effect — the PostProcessor must drive it through the combine pass !");

		return inputColor;
	}

	/* ---- Default resize ---- */

	bool
	IndirectPostProcessEffect::resize (uint32_t width, uint32_t height) noexcept
	{
		this->destroy();

		return this->create(width, height);
	}

	/* ---- Shared fullscreen vertex shader ---- */

	std::shared_ptr< ShaderModule >
	IndirectPostProcessEffect::getFullscreenVertexShader () const noexcept
	{
		return m_renderer.shaderManager().getShaderModuleFromSourceCode(m_renderer.device(), "FullscreenPostProcessVS", Saphir::ShaderType::VertexShader, FullscreenVertexShaderSource);
	}

	/* ---- Shared fullscreen pipeline creation ---- */

	std::shared_ptr< GraphicsPipeline >
	IndirectPostProcessEffect::createFullscreenPipeline (const char * tracerTag, const std::string & name, const std::shared_ptr< ShaderModule > & vertexModule, const std::shared_ptr< ShaderModule > & fragmentModule, const std::shared_ptr< PipelineLayout > & pipelineLayout, const IntermediateRenderTarget & target) const noexcept
	{
		return this->createFullscreenPipeline(tracerTag, name, vertexModule, fragmentModule, pipelineLayout, target.framebuffer().renderPass(), target.width(), target.height(), 1);
	}

	std::shared_ptr< GraphicsPipeline >
	IndirectPostProcessEffect::createFullscreenPipeline (const char * tracerTag, const std::string & name, const std::shared_ptr< ShaderModule > & vertexModule, const std::shared_ptr< ShaderModule > & fragmentModule, const std::shared_ptr< PipelineLayout > & pipelineLayout, const std::shared_ptr< const RenderPass > & renderPass, uint32_t width, uint32_t height, uint32_t colorAttachmentCount) const noexcept
	{
		/* One opaque (no blend) state per colour attachment of the render pass. */
		DrawState drawState;

		for ( uint32_t index = 0; index < colorAttachmentCount; ++index )
		{
			drawState.attachments.emplace_back(VkPipelineColorBlendAttachmentState{
				.blendEnable = VK_FALSE,
				.srcColorBlendFactor = VK_BLEND_FACTOR_ONE,
				.dstColorBlendFactor = VK_BLEND_FACTOR_ZERO,
				.colorBlendOp = VK_BLEND_OP_ADD,
				.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
				.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO,
				.alphaBlendOp = VK_BLEND_OP_ADD,
				.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
								  VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT
			});
		}

		return this->createPassPipeline(tracerTag, name, vertexModule, fragmentModule, pipelineLayout, renderPass, width, height, drawState);
	}

	std::shared_ptr< GraphicsPipeline >
	IndirectPostProcessEffect::createPassPipeline (const char * tracerTag, const std::string & name, const std::shared_ptr< ShaderModule > & vertexModule, const std::shared_ptr< ShaderModule > & fragmentModule, const std::shared_ptr< PipelineLayout > & pipelineLayout, const std::shared_ptr< const RenderPass > & renderPass, uint32_t width, uint32_t height, const DrawState & drawState) const noexcept
	{
		auto pipeline = std::make_shared< GraphicsPipeline >(m_renderer.device());
		pipeline->setIdentifier(tracerTag, name, "GraphicsPipeline");

		Base::StaticVector< std::shared_ptr< ShaderModule >, 5 > shaderModules;
		shaderModules.emplace_back(vertexModule);
		shaderModules.emplace_back(fragmentModule);

		if ( !pipeline->configureShaderStages(shaderModules) )
		{
			return nullptr;
		}

		if ( !pipeline->configureEmptyVertexInputState() )
		{
			return nullptr;
		}

		if ( !pipeline->configureInputAssemblyState(drawState.topology) )
		{
			return nullptr;
		}

		Base::StaticVector< VkDynamicState, 16 > dynamicStates;
		dynamicStates.emplace_back(VK_DYNAMIC_STATE_VIEWPORT);
		dynamicStates.emplace_back(VK_DYNAMIC_STATE_SCISSOR);

		if ( !pipeline->configureDynamicStates(dynamicStates) )
		{
			return nullptr;
		}

		if ( !pipeline->configureViewportState(width, height) )
		{
			return nullptr;
		}

		VkPipelineRasterizationStateCreateInfo rasterization{};
		rasterization.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
		rasterization.rasterizerDiscardEnable = VK_FALSE;
		rasterization.polygonMode = VK_POLYGON_MODE_FILL;
		rasterization.cullMode = VK_CULL_MODE_NONE;
		rasterization.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
		rasterization.depthBiasEnable = VK_FALSE;
		rasterization.lineWidth = 1.0F;

		if ( !pipeline->configureRasterizationState(rasterization) )
		{
			return nullptr;
		}

		if ( !pipeline->configureMultisampleState(1) )
		{
			return nullptr;
		}

		VkPipelineDepthStencilStateCreateInfo depthStencil{};
		depthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
		depthStencil.depthTestEnable = VK_FALSE;
		depthStencil.depthWriteEnable = VK_FALSE;
		depthStencil.stencilTestEnable = VK_FALSE;

		if ( !pipeline->configureDepthStencilState(depthStencil) )
		{
			return nullptr;
		}

		VkPipelineColorBlendStateCreateInfo colorBlend{};
		colorBlend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
		colorBlend.logicOpEnable = VK_FALSE;

		if ( !pipeline->configureColorBlendState(drawState.attachments, colorBlend) )
		{
			return nullptr;
		}

		if ( !pipeline->finalize(renderPass, pipelineLayout, false, false) )
		{
			return nullptr;
		}

		return pipeline;
	}

	/* ---- Shared fullscreen pass recording ---- */

	void
	IndirectPostProcessEffect::recordFullscreenPass (const CommandBuffer & commandBuffer, const IntermediateRenderTarget & target, const GraphicsPipeline & pipeline, const PipelineLayout & pipelineLayout, const DescriptorSet & descriptorSet, const void * pushConstants, uint32_t pushConstantsSize, const DescriptorSet * bindlessSet) noexcept
	{
		const std::array< const IntermediateRenderTarget *, 1 > targets{&target};

		recordFullscreenPass(commandBuffer, target.framebuffer(), targets, pipeline, pipelineLayout, descriptorSet, pushConstants, pushConstantsSize, bindlessSet);
	}

	void
	IndirectPostProcessEffect::recordFullscreenPass (const CommandBuffer & commandBuffer, const Framebuffer & framebuffer, std::span< const IntermediateRenderTarget * const > targets, const GraphicsPipeline & pipeline, const PipelineLayout & pipelineLayout, const DescriptorSet & descriptorSet, const void * pushConstants, uint32_t pushConstantsSize, const DescriptorSet * bindlessSet, const std::function< void () > & drawOver) noexcept
	{
		if ( targets.empty() )
		{
			return;
		}

		/* Every attachment shares the extent of the first. DONT_CARE loads: no clear value is read. */
		const auto width = targets.front()->width();
		const auto height = targets.front()->height();

		constexpr std::array< VkClearValue, 1 > clearValues{
			VkClearValue{.color = {{0.0F, 0.0F, 0.0F, 0.0F}}}
		};

		commandBuffer.beginRenderPass(framebuffer, VkRect2D{.offset = {0, 0}, .extent = {width, height}}, clearValues, VK_SUBPASS_CONTENTS_INLINE);

		commandBuffer.bind(pipeline);

		const VkViewport viewport{
			.x = 0.0F,
			.y = 0.0F,
			.width = static_cast< float >(width),
			.height = static_cast< float >(height),
			.minDepth = 0.0F,
			.maxDepth = 1.0F
		};
		vkCmdSetViewport(commandBuffer.handle(), 0, 1, &viewport);

		const VkRect2D scissor{
			.offset = {0, 0},
			.extent = {width, height}
		};
		vkCmdSetScissor(commandBuffer.handle(), 0, 1, &scissor);

		/* NOTE: Passes using a per-frame UBO instead of push constants pass nullptr/0. */
		if ( pushConstants != nullptr && pushConstantsSize > 0 )
		{
			vkCmdPushConstants(
				commandBuffer.handle(),
				pipelineLayout.handle(),
				VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
				0,
				pushConstantsSize,
				pushConstants
			);
		}

		commandBuffer.bind(descriptorSet, pipelineLayout, VK_PIPELINE_BIND_POINT_GRAPHICS, 0);

		/* Optional: the global bindless table (reserved IBL/environment slots) at set 1. */
		if ( bindlessSet != nullptr )
		{
			commandBuffer.bind(*bindlessSet, pipelineLayout, VK_PIPELINE_BIND_POINT_GRAPHICS, 1);
		}

		commandBuffer.draw(3, 1);

		if ( drawOver )
		{
			drawOver();
		}

		commandBuffer.endRenderPass();

		/* Explicit write→read barrier between chained post-process passes.
		 * The IRT render pass already declares this ordering through its VK_SUBPASS_EXTERNAL
		 * dependencies, so on a conforming driver this barrier is redundant (and free). It is
		 * kept for MoltenVK: back-to-back render passes become separate Metal command encoders,
		 * and the external-dependency translation alone was measured insufficient on Apple M2 —
		 * tile-granular stale reads in the motion-blur chain and uninitialized reads in the
		 * bloom chain (macOS-only corruption, suppressed by MTL_DEBUG_LAYER serialization).
		 * The explicit barrier forces a real inter-encoder fence. No layout change: the pass
		 * finalLayout is already SHADER_READ_ONLY_OPTIMAL. */
		for ( const auto * target : targets )
		{
			const Sync::ImageMemoryBarrier barrier{
				*target->image(),
				VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
				VK_ACCESS_SHADER_READ_BIT,
				VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
				VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
			};

			commandBuffer.pipelineBarrier(barrier, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
		}
	}

	/* ---- What a medium let through ---- */

	IndirectPostProcessEffect::LaidMedium
	IndirectPostProcessEffect::laidMedium () const noexcept
	{
		/* NOTE: The serial of the frame, never a flag to take back: an effect switched off, or which records nothing this frame, answers nothing. */
		return m_laidMediumFrame == m_renderer.renderedFrameSerial() ? m_laidMedium : LaidMedium{};
	}

	void
	IndirectPostProcessEffect::publishLaidMedium (const TextureInterface & thickness, const std::array< float, 3 > & extinction) noexcept
	{
		m_laidMedium = {.thickness = &thickness, .extinction = extinction};
		m_laidMediumFrame = m_renderer.renderedFrameSerial();
	}

	/* ---- Shared descriptor set layout helpers ---- */

	std::shared_ptr< DescriptorSetLayout >
	IndirectPostProcessEffect::getInputLayout (uint32_t samplerCount, uint32_t uniformBufferCount) const noexcept
	{
		auto & layoutManager = m_renderer.layoutManager();

		/* NOTE: The historical "PostProcess_NSampler" identifier is kept unchanged for
		 * sampler-only layouts, so every pre-existing shared layout stays cache-compatible. */
		auto layoutId = "PostProcess_" + std::to_string(samplerCount) + "Sampler";

		if ( uniformBufferCount > 0 )
		{
			layoutId += "_" + std::to_string(uniformBufferCount) + "UBO";
		}

		auto layout = layoutManager.getDescriptorSetLayout(layoutId);

		if ( layout == nullptr )
		{
			layout = layoutManager.prepareNewDescriptorSetLayout(layoutId);
			layout->setIdentifier(TracerTag, layoutId, "DescriptorSetLayout");

			/* NOTE: The counts come from the callers, some computed at run time (the contributions of a combine pass): a
			 * binding the layout refuses (Vulkan::DescriptorSetLayout::MaxBindings) gives no layout at all, never a
			 * shorter one registered under the name of the whole. */
			for ( uint32_t bindingIndex = 0; bindingIndex < samplerCount; ++bindingIndex )
			{
				if ( !layout->declareCombinedImageSampler(bindingIndex, VK_SHADER_STAGE_FRAGMENT_BIT) )
				{
					TraceError{TracerTag} << "Unable to declare the sampler #" << bindingIndex << " of the input layout '" << layoutId << "' !";

					return nullptr;
				}
			}

			/* Uniform buffers are laid out after the samplers. */
			for ( uint32_t bufferIndex = 0; bufferIndex < uniformBufferCount; ++bufferIndex )
			{
				if ( !layout->declareUniformBuffer(samplerCount + bufferIndex, VK_SHADER_STAGE_FRAGMENT_BIT) )
				{
					TraceError{TracerTag} << "Unable to declare the uniform buffer #" << bufferIndex << " of the input layout '" << layoutId << "' !";

					return nullptr;
				}
			}

			if ( !layoutManager.createDescriptorSetLayout(layout) )
			{
				return nullptr;
			}
		}

		return layout;
	}

	/* ---- Shared per-frame uniform buffer allocation ---- */

	std::vector< std::unique_ptr< UniformBufferObject > >
	IndirectPostProcessEffect::createPerFrameUniformBuffers (VkDeviceSize size, const char * classId, const std::string & baseName) const noexcept
	{
		const auto frameCount = m_renderer.framesInFlight();

		std::vector< std::unique_ptr< UniformBufferObject > > result;
		result.reserve(frameCount);

		for ( uint32_t f = 0; f < frameCount; ++f )
		{
			auto ubo = std::make_unique< UniformBufferObject >(m_renderer.device(), size);
			ubo->setIdentifier(classId, baseName + "-F" + std::to_string(f), "UniformBufferObject");

			if ( !ubo->createOnHardware() )
			{
				TraceError{TracerTag} << "Failed to create uniform buffer '" << baseName << "' for frame " << f << " !";

				return {};
			}

			result.emplace_back(std::move(ubo));
		}

		return result;
	}

	bool
	IndirectPostProcessEffect::updateUniformBufferData (const UniformBufferObject & uniformBufferObject, const void * data, size_t size) noexcept
	{
		auto * pointer = uniformBufferObject.mapMemoryAs< uint8_t >(0, VK_WHOLE_SIZE);

		if ( pointer == nullptr )
		{
			return false;
		}

		std::memcpy(pointer, data, size);

		uniformBufferObject.unmapMemory();
		uniformBufferObject.noteHostWritten(size);

		return true;
	}

	/* ---- Shared per-frame descriptor set allocation ---- */

	std::vector< std::unique_ptr< DescriptorSet > >
	IndirectPostProcessEffect::createPerFrameDescriptorSets (const std::shared_ptr< DescriptorSetLayout > & layout, const char * classId, const std::string & baseName) const noexcept
	{
		const auto & pool = m_renderer.descriptorPool();
		const auto frameCount = m_renderer.framesInFlight();

		std::vector< std::unique_ptr< DescriptorSet > > result;
		result.reserve(frameCount);

		for ( uint32_t f = 0; f < frameCount; ++f )
		{
			auto ds = std::make_unique< DescriptorSet >(pool, layout);
			ds->setIdentifier(classId, baseName + "-F" + std::to_string(f), "DescriptorSet");

			if ( !ds->create() )
			{
				TraceError{TracerTag} << "Failed to create descriptor set '" << baseName << "' for frame " << f << " !";

				return {};
			}

			result.emplace_back(std::move(ds));
		}

		return result;
	}
}
