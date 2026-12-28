/*
 * src/Saphir/Generator/PostProcessing.cpp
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

#include "PostProcessing.hpp"

/* STL inclusions. */
#include <algorithm>
#include <string>
#include <utility>

/* Local inclusions. */
#include "Graphics/Effects/Shared/ViewReconstructionGLSL.hpp"
#include "Graphics/MergedPostProcessEffect.hpp"
#include "Graphics/PostProcessor.hpp"
#include "Graphics/Renderer.hpp"
#include "Graphics/RenderTarget/Abstract.hpp"
#include "Graphics/ShaderEffectResource.hpp"
#include "Graphics/Types.hpp"
#include "Saphir/Code.hpp"
#include "Saphir/Declaration/InputAttribute.hpp"
#include "Saphir/Declaration/PushConstantBlock.hpp"
#include "Saphir/Declaration/Sampler.hpp"
#include "Saphir/Declaration/StageOutput.hpp"
#include "Saphir/Declaration/Types.hpp"
#include "Saphir/Declaration/UniformBlock.hpp"
#include "Saphir/FragmentShader.hpp"
#include "Saphir/Generator/Abstract.hpp"
#include "Saphir/Generator/ProgramKey.hpp"
#include "Saphir/Keys.hpp"
#include "Saphir/Program.hpp"
#include "Saphir/VertexShader.hpp"
#include "StaticVector.hpp"
#include "Tracer.hpp"
#include "Vulkan/Framebuffer.hpp"
#include "Vulkan/GraphicsPipeline.hpp"
#include "Vulkan/RenderPass.hpp"

namespace EmEn::Saphir::Generator
{
	using namespace Base;
	using namespace Graphics;
	using namespace Vulkan;
	using namespace Saphir::Keys;

	bool
	PostProcessing::onGenerateShadersCode (Program & program) noexcept
	{
		/* Generate the vertex shader stage. */
		if ( !this->generateVertexShader(program) )
		{
			return false;
		}

		if ( this->debuggingEnabled() )
		{
			program.vertexShader()->traceSuccessfulGeneration();
		}

		/* Generate the fragment shader stage. */
		if ( !this->generateFragmentShader(program) )
		{
			return false;
		}

		if ( this->debuggingEnabled() )
		{
			program.fragmentShader()->traceSuccessfulGeneration();
		}

		return true;
	}

	bool
	PostProcessing::onCreateDataLayouts (Renderer & renderer, const SetIndexes & /*setIndexes*/, StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > & descriptorSetLayouts, StaticVector< VkPushConstantRange, 4 > & pushConstantRanges) noexcept
	{
		auto descriptorSetLayout = PostProcessor::getDescriptorSetLayout(renderer.layoutManager());

		if ( descriptorSetLayout == nullptr )
		{
			Tracer::error(ClassId, "Unable to get the post-processing descriptor set layout !");

			return false;
		}

		descriptorSetLayouts.emplace_back(descriptorSetLayout);

		/* NOTE: Push constants are visible to both vertex and fragment stages. */
		Abstract::generatePushConstantRanges(this->shaderProgram()->vertexShader()->pushConstantBlockDeclarations(), pushConstantRanges, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT);

		return true;
	}

	bool
	PostProcessing::generateVertexShader (Program & program) noexcept
	{
		auto * vertexShader = program.initVertexShader(this->name() + "VertexShader", false, false, false);
		vertexShader->setExtensionBehavior("GL_ARB_separate_shader_objects", "enable");

		/* Push constant block for post-processing parameters.
		 * NOTE: Must match PostProcessor::PushConstants struct layout exactly. */
		{
			Declaration::PushConstantBlock pushConstantBlock{PushConstant::Type::PostProcessing, PushConstant::PostProcessing};
			pushConstantBlock.addMember(Declaration::VariableType::FloatVector2, PushConstant::Component::FrameSize);
			pushConstantBlock.addMember(Declaration::VariableType::Float, PushConstant::Component::Time);
			/* NOTE: Mirror of Graphics::PostProcessor::PushConstants, which is what the CPU pushes (16 B).
			 * Missing here, the block declared 24 B and the push overran the range — hidden until
			 * 2026-09-22 by PushConstantBlock::bytes() counting the vec2 frame size as 16 B. */
			pushConstantBlock.addMember(Declaration::VariableType::Float, "deltaTime");

			if ( !vertexShader->declare(pushConstantBlock) )
			{
				return false;
			}
		}

		/* Input: vertex position (NDC quad [-1,1]). */
		if ( !vertexShader->declare(Declaration::InputAttribute{VertexAttributeType::Position}) )
		{
			return false;
		}

		Code{*vertexShader, Location::Output} << "gl_Position = vec4(" << Attribute::Position << ", 1.0);";

		/* Input: texture coordinates. */
		{
			if ( !vertexShader->declare(Declaration::InputAttribute{VertexAttributeType::Primary2DTextureCoordinates}) )
			{
				return false;
			}

			if ( !vertexShader->declare(Declaration::StageOutput{this->getNextShaderVariableLocation(), GLSL::FloatVector2, ShaderVariable::Primary2DTextureCoordinates, GLSL::Smooth}) )
			{
				return false;
			}

			Code{*vertexShader, Location::Output} << ShaderVariable::Primary2DTextureCoordinates << " = " << Attribute::Primary2DTextureCoordinates << ';';
		}

		return vertexShader->generateSourceCode(*this);
	}

	bool
	PostProcessing::generateFragmentShader (Program & program) noexcept
	{
		auto * fragmentShader = program.initFragmentShader(this->name() + "FragmentShader");
		fragmentShader->setExtensionBehavior("GL_ARB_separate_shader_objects", "enable");

		/* Automatic input declarations from the vertex shader. */
		if ( !fragmentShader->connectFromPreviousShader(*program.vertexShader()) )
		{
			return false;
		}

		/* Push constant block for post-processing parameters (must match vertex shader layout). */
		{
			Declaration::PushConstantBlock pushConstantBlock{PushConstant::Type::PostProcessing, PushConstant::PostProcessing};
			pushConstantBlock.addMember(Declaration::VariableType::FloatVector2, PushConstant::Component::FrameSize);
			pushConstantBlock.addMember(Declaration::VariableType::Float, PushConstant::Component::Time);
			/* NOTE: Mirror of Graphics::PostProcessor::PushConstants, which is what the CPU pushes (16 B).
			 * Missing here, the block declared 24 B and the push overran the range — hidden until
			 * 2026-09-22 by PushConstantBlock::bytes() counting the vec2 frame size as 16 B. */
			pushConstantBlock.addMember(Declaration::VariableType::Float, "deltaTime");

			if ( !fragmentShader->declare(pushConstantBlock) )
			{
				return false;
			}
		}

		/* GrabPass color sampler at set=PerModel, binding=0. */
		if ( !fragmentShader->declare(Declaration::Sampler{program.setIndex(SetType::PerModel), 0, GLSL::Sampler2D, Uniform::PrimarySampler}) )
		{
			return false;
		}

		if ( !fragmentShader->declareDefaultOutputFragment() )
		{
			return false;
		}

		/* NOTE: The pass writes DISPLAY codes. An `_SRGB` target encodes on write: the codes are decoded by the inverse
		 * sRGB curve first, so the hardware gives them back (docs/subsystems/vulkan/02-vulkan-specific-rules.md
		 * § Swap-Chain Format Configuration). */
		if ( m_sRGBTarget && !fragmentShader->declare(FragmentShader::generateToLinearColorFunction()) )
		{
			return false;
		}

		const char * const outputOpen = m_sRGBTarget ? "toLinearColor(" : "(";

		if ( m_shaderEffect != nullptr )
		{
			this->generateShaderEffectCode(*fragmentShader, program.setIndex(SetType::PerModel));

			Code{*fragmentShader, Location::Output} <<
				ShaderVariable::OutputFragment << " = " << outputOpen << PostProcessor::Fragment << ");";
		}
		else if ( m_effects.empty() )
		{
			/* Passthrough: sample GrabPass and output unchanged. */
			Code{*fragmentShader, Location::Output} <<
				ShaderVariable::OutputFragment << " = " << outputOpen << "texture(" << Uniform::PrimarySampler << ", " << ShaderVariable::Primary2DTextureCoordinates << "));";
		}
		else
		{
			/* The values of the effects, packed one effect after the other (PostProcessor::mergeEffects()). The length is the one
			 * the code reads: the buffer behind has the room of the longest list. */
			uint32_t valueCount = 0;

			for ( const auto & entry : m_effects )
			{
				valueCount += static_cast< uint32_t >(entry.state.values().size());
			}

			if ( valueCount > 0 )
			{
				Declaration::UniformBlock uniformBlock{program.setIndex(SetType::PerModel), PostProcessor::EffectValuesBinding, Declaration::MemoryLayout::Std140, UniformBlock::Type::Effects, UniformBlock::Effects};

				if ( !uniformBlock.addArrayMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::EffectValues, (valueCount + 3) / 4) )
				{
					return false;
				}

				if ( !fragmentShader->declare(uniformBlock) )
				{
					return false;
				}
			}

			/* Declare the working fragment variable. */
			Code{*fragmentShader, Location::Top} << "vec4 " << PostProcessor::Fragment << ";";

			/* Fetch the fragment from the GrabPass texture (unless an effect overrides fetching). */
			{
				const bool fetchOverridden = std::ranges::any_of(m_effects, [] (const auto & entry) {
					return entry.effect->overrideFragmentFetching();
				});

				if ( !fetchOverridden )
				{
					Code{*fragmentShader} <<
						PostProcessor::Fragment << " = texture(" << Uniform::PrimarySampler << ", " << ShaderVariable::Primary2DTextureCoordinates << ");";
				}
			}

			/* Apply each effect in order. */
			uint32_t firstValue = 0;

			for ( const auto & entry : m_effects )
			{
				if ( !entry.effect->generateFragmentShaderCode(*this, *fragmentShader, MergedEffectParameters{entry.state, firstValue}) )
				{
					Tracer::error(ClassId, "Unable to generate fragment shader code for a post-processing effect !");

					return false;
				}

				firstValue += static_cast< uint32_t >(entry.state.values().size());
			}

			/* Output the processed fragment. */
			Code{*fragmentShader, Location::Output} <<
				ShaderVariable::OutputFragment << " = " << outputOpen << PostProcessor::Fragment << ");";
		}

		return fragmentShader->generateSourceCode(*this);
	}

	void
	PostProcessing::generateShaderEffectCode (FragmentShader & fragmentShader, uint32_t set) const noexcept
	{
		std::string code;

		const auto declare = [&code, set] (uint32_t binding, const char * layout, const std::string & declaration) {
			code += "layout(set = " + std::to_string(set) + ", binding = " + std::to_string(binding) + layout + ") uniform " + declaration + "\n";
		};

		if ( const auto & members = m_shaderEffect->parametersGLSL(); !members.empty() )
		{
			/* NOTE: Without an instance name, the author reads 'uBrightness'. */
			declare(PostProcessor::EffectValuesBinding, ", std140", "EmEffectParameters\n{\n" + members + "};\n");
		}

		code +=
			"struct EffectInput" "\n"
			"{" "\n"
			"\t" "vec2 uv; /* This pixel in the image, 0 to 1. */" "\n"
			"\t" "vec2 resolution; /* The image, in pixels. */" "\n"
			"\t" "float time; /* In seconds. It stands still in a pause. */" "\n"
			"};" "\n\n"
			"/* The image the effects before this one left. */" "\n"
			"vec4 emSceneColor (vec2 uv)" "\n"
			"{" "\n"
			"\t" "return textureLod(" + std::string{Uniform::PrimarySampler} + ", uv, 0.0);" "\n"
			"}" "\n\n";

		if ( m_shaderEffect->requiresDepth() )
		{
			declare(PostProcessor::DepthBinding, "", "sampler2D emDepthTexture;\n");

			code += ViewReconstructionGLSL::sourceGLSL(set, PostProcessor::ViewBinding);
			code +=
				"/* The value of the depth buffer: the nearer the greater, 1 at the near plane, 0 where nothing was drawn (emNearestDepth(), emIsNearer()" "\n"
				" * compare two of them). Never filtered: a depth between two surfaces is none. */" "\n"
				"float emRawDepth (vec2 uv)" "\n"
				"{" "\n"
				"\t" "ivec2 size = textureSize(emDepthTexture, 0);" "\n"
				"\t" "return texelFetch(emDepthTexture, clamp(ivec2(uv * vec2(size)), ivec2(0), size - 1), 0).r;" "\n"
				"}" "\n\n"
				"/* The distance along the view axis, in metres. */" "\n"
				"float emSceneDepth (vec2 uv)" "\n"
				"{" "\n"
				"\t" "return emViewDepth(uv, emRawDepth(uv));" "\n"
				"}" "\n\n"
				"bool emIsSky (vec2 uv)" "\n"
				"{" "\n"
				"\t" "return emNothingDrawn(emRawDepth(uv));" "\n"
				"}" "\n\n";
		}

		if ( m_shaderEffect->requiresNormals() )
		{
			declare(PostProcessor::NormalsBinding, "", "sampler2D emNormalsTexture;\n");

			code +=
				"/* The view-space normal (the camera looks down -Z), vec3(0) where there is none. */" "\n"
				"vec3 emSceneNormal (vec2 uv)" "\n"
				"{" "\n"
				"\t" "ivec2 size = textureSize(emNormalsTexture, 0);" "\n"
				"\t" "vec3 normal = texelFetch(emNormalsTexture, clamp(ivec2(uv * vec2(size)), ivec2(0), size - 1), 0).xyz;" "\n"
				"\t" "float squaredLength = dot(normal, normal);" "\n"
				"\t" "return squaredLength < 0.0001 ? vec3(0.0) : normal * inversesqrt(squaredLength);" "\n"
				"}" "\n\n";
		}

		code += m_shaderEffectSource->code;

		fragmentShader.setSuppliedCode(std::move(code));

		Code{fragmentShader, Location::Top} << "vec4 " << PostProcessor::Fragment << " = emSceneColor(" << ShaderVariable::Primary2DTextureCoordinates << ");";
		Code{fragmentShader} <<
			"effect(EffectInput(" << ShaderVariable::Primary2DTextureCoordinates << ", " <<
			PostProcessingPC(PushConstant::Component::FrameSize) << ", " <<
			PostProcessingPC(PushConstant::Component::Time) << "), " << PostProcessor::Fragment << ");";
	}

	bool
	PostProcessing::onGraphicsPipelineConfiguration (const Program & /*program*/, GraphicsPipeline & graphicsPipeline) noexcept
	{
		/* Dynamic viewport and scissor. */
		{
			const StaticVector< VkDynamicState, 16 > dynamicStates{
				VK_DYNAMIC_STATE_VIEWPORT,
				VK_DYNAMIC_STATE_SCISSOR
			};

			if ( !graphicsPipeline.configureDynamicStates(dynamicStates) )
			{
				Tracer::error(ClassId, "Unable to configure the graphics pipeline dynamic states !");

				return false;
			}
		}

		/* Rasterization: fill, no cull, CCW. */
		{
			VkPipelineRasterizationStateCreateInfo createInfo{};
			createInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
			createInfo.pNext = nullptr;
			createInfo.flags = 0;
			createInfo.depthClampEnable = VK_FALSE;
			createInfo.rasterizerDiscardEnable = VK_FALSE;
			createInfo.polygonMode = VK_POLYGON_MODE_FILL;
			createInfo.cullMode = VK_CULL_MODE_NONE;
			createInfo.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
			createInfo.depthBiasEnable = VK_FALSE;
			createInfo.depthBiasConstantFactor = 0.0F;
			createInfo.depthBiasClamp = 0.0F;
			createInfo.depthBiasSlopeFactor = 0.0F;
			createInfo.lineWidth = 1.0F;

			if ( !graphicsPipeline.configureRasterizationState(createInfo) )
			{
				Tracer::error(ClassId, "Unable to configure the graphics pipeline rasterization state !");

				return false;
			}
		}

		/* Depth: test OFF, write OFF. */
		{
			VkPipelineDepthStencilStateCreateInfo createInfo{};
			createInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
			createInfo.pNext = nullptr;
			createInfo.flags = 0;
			createInfo.depthTestEnable = VK_FALSE;
			createInfo.depthWriteEnable = VK_FALSE;
			createInfo.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
			createInfo.depthBoundsTestEnable = VK_FALSE;
			createInfo.stencilTestEnable = VK_FALSE;
			createInfo.minDepthBounds = 0.0F;
			createInfo.maxDepthBounds = 1.0F;

			if ( !graphicsPipeline.configureDepthStencilState(createInfo) )
			{
				Tracer::error(ClassId, "Unable to configure the graphics pipeline depth/stencil state !");

				return false;
			}
		}

		/* Color blend: opaque (no blending, full framebuffer replacement). */
		{
			const StaticVector< VkPipelineColorBlendAttachmentState, 8 > attachments{
				VkPipelineColorBlendAttachmentState{
					.blendEnable = VK_FALSE,
					.srcColorBlendFactor = VK_BLEND_FACTOR_ONE,
					.dstColorBlendFactor = VK_BLEND_FACTOR_ZERO,
					.colorBlendOp = VK_BLEND_OP_ADD,
					.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
					.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO,
					.alphaBlendOp = VK_BLEND_OP_ADD,
					.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT
				}
			};

			VkPipelineColorBlendStateCreateInfo createInfo{};
			createInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
			createInfo.pNext = nullptr;
			createInfo.flags = 0;
			createInfo.logicOpEnable = VK_FALSE;
			createInfo.logicOp = VK_LOGIC_OP_COPY;
			createInfo.attachmentCount = static_cast< uint32_t >(attachments.size());
			createInfo.pAttachments = attachments.data();
			createInfo.blendConstants[0] = 0.0F;
			createInfo.blendConstants[1] = 0.0F;
			createInfo.blendConstants[2] = 0.0F;
			createInfo.blendConstants[3] = 0.0F;

			if ( !graphicsPipeline.configureColorBlendState(attachments, createInfo) )
			{
				Tracer::error(ClassId, "Unable to configure the graphics pipeline color blend state !");

				return false;
			}
		}

		return true;
	}

	ProgramKey
	PostProcessing::computeProgramCacheKey () const noexcept
	{
		ProgramKey key{ClassId};

		/* Render pass identity (critical for pipeline compatibility). */
		{
			const auto * fb = this->pipelineFramebuffer();

			if ( fb == nullptr )
			{
				fb = this->renderTarget()->framebuffer();
			}

			if ( fb != nullptr )
			{
				key.add(fb->renderPass()->cacheIdentity());
			}
		}

		/* Each effect by its identity, never by its address: this cache outlives the effects, and a freed address comes back
		 * for another one. Then its choices, and the room of its values, which places the next effect's: never a value. */
		key.add(m_effects.size());

		for ( const auto & entry : m_effects )
		{
			key.add(entry.effect->cacheIdentity());
			key.add(entry.state.structure());
			key.add(entry.state.values().size());
		}

		/* An effect written in a file: its text by its hash, then what the engine declares around it. */
		key.add(m_shaderEffect != nullptr);

		if ( m_shaderEffect != nullptr )
		{
			key.add(m_shaderEffectSource->hash);
			key.add(std::hash< std::string >{}(m_shaderEffect->parametersGLSL()));
			key.add(m_shaderEffect->requiresDepth());
			key.add(m_shaderEffect->requiresNormals());
		}

		/* The output's decode (an `_SRGB` target): a codegen input. */
		key.add(m_sRGBTarget);

		return key;
	}
}
