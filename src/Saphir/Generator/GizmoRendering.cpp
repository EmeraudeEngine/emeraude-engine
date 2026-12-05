/*
 * src/Saphir/Generator/GizmoRendering.cpp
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

#include "GizmoRendering.hpp"

/* Local inclusions. */
#include "Graphics/RenderTarget/Abstract.hpp"
#include "Graphics/Types.hpp"
#include "Saphir/AbstractShader.hpp"
#include "Saphir/Code.hpp"
#include "Saphir/Declaration/InputAttribute.hpp"
#include "Saphir/Declaration/PushConstantBlock.hpp"
#include "Saphir/Declaration/StageOutput.hpp"
#include "Saphir/Declaration/Types.hpp"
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

	/** @brief Gizmo push constant component names. */
	static constexpr auto HighlightFactor{"highlightFactor"};

	namespace
	{
	/**
	 * @brief Declares the gizmo push constant block in a shader.
	 * Layout: mat4 MVP (64B) + float frameIndex (4B) + float highlightFactor (4B) = 72 bytes.
	 * @param shader The shader to declare the block in.
	 * @return bool
	 */
	bool
	declareGizmoPushConstantBlock (AbstractShader & shader) noexcept
	{
		Declaration::PushConstantBlock pushConstantBlock{PushConstant::Type::Matrices, PushConstant::Matrices};
		pushConstantBlock.addMember(Declaration::VariableType::Matrix4, PushConstant::Component::ModelViewProjectionMatrix);
		pushConstantBlock.addMember(Declaration::VariableType::Float, PushConstant::Component::FrameIndex);
		pushConstantBlock.addMember(Declaration::VariableType::Float, HighlightFactor);

		return shader.declare(pushConstantBlock);
	}
	}

	void
	GizmoRendering::prepareUniformSets (SetIndexes & /*setIndexes*/) noexcept
	{
		/* NOTE: The gizmo has no descriptor sets (no textures, no UBOs).
		 * Everything is passed via push constants. */
	}

	bool
	GizmoRendering::onGenerateShadersCode (Program & program) noexcept
	{
		if ( !this->generateVertexShader(program) )
		{
			return false;
		}

		if ( this->debuggingEnabled() )
		{
			program.vertexShader()->traceSuccessfulGeneration();
		}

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
	GizmoRendering::onCreateDataLayouts (Renderer & /*renderer*/, const SetIndexes & /*setIndexes*/, StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > & /*descriptorSetLayouts*/, StaticVector< VkPushConstantRange, 4 > & pushConstantRanges) noexcept
	{
		/* NOTE: Push constants visible to both vertex (MVP) and fragment (highlightFactor) stages. */
		Abstract::generatePushConstantRanges(this->shaderProgram()->vertexShader()->pushConstantBlockDeclarations(), pushConstantRanges, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT);

		return true;
	}

	bool
	GizmoRendering::generateVertexShader (Program & program) noexcept
	{
		auto * vertexShader = program.initVertexShader(this->name() + "VertexShader", false, false, false);
		vertexShader->setExtensionBehavior("GL_ARB_separate_shader_objects", "enable");

		/* NOTE: Declare the gizmo push constant block (MVP + frameIndex + highlightFactor). */
		if ( !declareGizmoPushConstantBlock(*vertexShader) )
		{
			return false;
		}

		/* NOTE: Declare position input attribute. */
		if ( !vertexShader->declare(Declaration::InputAttribute{VertexAttributeType::Position}) )
		{
			return false;
		}

		/* NOTE: Declare vertex color input attribute and stage output. */
		if ( !vertexShader->declare(Declaration::StageOutput{this->getNextShaderVariableLocation(), GLSL::FloatVector4, ShaderVariable::PrimaryVertexColor, GLSL::Smooth}) )
		{
			return false;
		}

		if ( !vertexShader->declare(Declaration::InputAttribute{VertexAttributeType::VertexColor}) )
		{
			return false;
		}

		/* NOTE: Transform position by MVP and passthrough vertex color. */
		Code{*vertexShader, Location::Output} <<
			"gl_Position = " << MatrixPC(PushConstant::Component::ModelViewProjectionMatrix) << " * vec4(" << Attribute::Position << ", 1.0);" << '\n' <<
			'\t' << ShaderVariable::PrimaryVertexColor << " = " << Attribute::Color << ';';

		return vertexShader->generateSourceCode(*this);
	}

	bool
	GizmoRendering::generateFragmentShader (Program & program) noexcept
	{
		auto * fragmentShader = program.initFragmentShader(this->name() + "FragmentShader");
		fragmentShader->setExtensionBehavior("GL_ARB_separate_shader_objects", "enable");

		/* NOTE: Receive vertex color from vertex shader. */
		if ( !fragmentShader->connectFromPreviousShader(*program.vertexShader()) )
		{
			return false;
		}

		/* NOTE: Declare the same push constant block for fragment access to highlightFactor. */
		if ( !declareGizmoPushConstantBlock(*fragmentShader) )
		{
			return false;
		}

		/* NOTE: Declare default output fragment (location 0, vec4). */
		if ( !fragmentShader->declareDefaultOutputFragment() )
		{
			return false;
		}

		/* NOTE: The colours are DISPLAY codes. An `_SRGB` target encodes on write: they are decoded by the inverse sRGB
		 * curve first, so the hardware gives them back (docs/subsystems/vulkan/02-vulkan-specific-rules.md
		 * § Swap-Chain Format Configuration). */
		if ( m_sRGBTarget && !fragmentShader->declare(FragmentShader::generateToLinearColorFunction()) )
		{
			return false;
		}

		/* NOTE: Apply highlight factor to vertex color.
		 * highlightFactor = 1.0 → normal color.
		 * highlightFactor > 1.0 → brighter (lerp toward white). */
		Code{*fragmentShader, Location::Output} <<
			"float hf = " << MatrixPC(HighlightFactor) << ';' << '\n' <<
			'\t' << "vec4 baseColor = " << ShaderVariable::PrimaryVertexColor << ';' << '\n' <<
			'\t' << ShaderVariable::OutputFragment << " = " << ( m_sRGBTarget ? "toLinearColor(" : "(" ) << "vec4(mix(baseColor.rgb, vec3(1.0), clamp(hf - 1.0, 0.0, 1.0)), baseColor.a));";

		return fragmentShader->generateSourceCode(*this);
	}

	bool
	GizmoRendering::onGraphicsPipelineConfiguration (const Program & /*program*/, GraphicsPipeline & graphicsPipeline) noexcept
	{
		/* NOTE: Dynamic viewport and scissor. */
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

		/* NOTE: Rasterization: fill polygons, no face culling (gizmo viewed from all angles). */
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

		/* NOTE: Depth test and write disabled — gizmo always renders on top. */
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

		/* NOTE: Standard alpha blending for potential transparency. */
		if ( !graphicsPipeline.configureColorBlendStateForAlphaBlending(false) )
		{
			Tracer::error(ClassId, "Unable to configure the graphics pipeline color blend state !");

			return false;
		}

		return true;
	}

	ProgramKey
	GizmoRendering::computeProgramCacheKey () const noexcept
	{
		ProgramKey key{ClassId};

		/* 1. Render pass handle (critical for pipeline compatibility). */
		{
			const auto * fb = this->pipelineFramebuffer();

			if ( fb == nullptr )
			{
				fb = this->renderTarget()->framebuffer();
			}

			if ( fb != nullptr )
			{
				key.add(static_cast< const void * >(fb->renderPass()->handle()));
			}
		}

		/* 2. Render target type. */
		key.add(this->renderTarget()->isCubemap());

		/* 3. The output's decode (an `_SRGB` target). */
		key.add(m_sRGBTarget);

		return key;
	}
}
