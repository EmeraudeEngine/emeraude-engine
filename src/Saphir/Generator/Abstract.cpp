/*
 * src/Saphir/Generator/Abstract.cpp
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
#include <mutex>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/Renderer.hpp"
#include "Graphics/RenderTarget/Abstract.hpp"
#include "Graphics/Types.hpp"
#include "Graphics/ViewMatricesInterface.hpp"
#include "HeightfieldSurfaceHelper.hpp"
#include "OceanSurfaceHelper.hpp"
#include "Saphir/AbstractShader.hpp"
#include "Saphir/Code.hpp"
#include "Saphir/Declaration/InputAttribute.hpp"
#include "Saphir/Declaration/ShaderStorageBlock.hpp"
#include "Saphir/Declaration/Structure.hpp"
#include "Saphir/Declaration/Types.hpp"
#include "Saphir/Declaration/UniformBlock.hpp"
#include "Saphir/FragmentShader.hpp"
#include "Saphir/Keys.hpp"
#include "Saphir/Program.hpp"
#include "Saphir/SetIndexes.hpp"
#include "Saphir/ShaderManager.hpp"
#include "Saphir/VertexShader.hpp"
#include "SkinningLayoutHelper.hpp"
#include "Tracer.hpp"
#include "Vulkan/DescriptorSetLayout.hpp"
#include "Vulkan/Device.hpp"
#include "Vulkan/Framebuffer.hpp"
#include "Vulkan/GraphicsPipeline.hpp"
#include "Vulkan/LayoutManager.hpp"
#include "Vulkan/PhysicalDevice.hpp"
#include "Vulkan/PipelineLayout.hpp"
#include "Vulkan/RenderPass.hpp"

namespace EmEn::Saphir::Generator
{
	using namespace Base;
	using namespace Graphics;
	using namespace Vulkan;
	using namespace Saphir::Keys;

	constexpr auto TracerTag{"ShaderGenerator"};

	bool
	Abstract::generateFallBackVertexShader (Program & program) noexcept
	{
		if ( program.setIndexes().isSetEnabled(SetType::PerView) )
		{
			auto * vertexShader = program.initVertexShader(
				this->name( ) + "FallbackMVPVertexShader",
				program.wasInstancingEnabled(),
				program.wasAdvancedMatricesEnabled(),
				program.wasBillBoardingEnabled()
			);
			vertexShader->setExtensionBehavior("GL_ARB_separate_shader_objects", "enable");

			if ( !vertexShader->declare(Declaration::InputAttribute{VertexAttributeType::Position}) )
			{
				return false;
			}

			/* Declare the view uniform block. */
			if ( !this->declareViewUniformBlock(*vertexShader) )
			{
				return false;
			}

			/* NOTE: The position is always required and available. */
			if ( !vertexShader->requestSynthesizeInstruction(ShaderVariable::PositionScreenSpace) )
			{
				return false;
			}

			if ( !vertexShader->generateSourceCode(*this) )
			{
				return false;
			}
		}
		else
		{
			auto * vertexShader = program.initVertexShader(
				this->name( ) + "FallbackVertexShader",
				program.wasInstancingEnabled(),
				program.wasAdvancedMatricesEnabled(),
				program.wasBillBoardingEnabled()
			);
			vertexShader->setExtensionBehavior("GL_ARB_separate_shader_objects", "enable");

			if ( !vertexShader->declare(Declaration::InputAttribute{VertexAttributeType::Position}) )
			{
				return false;
			}

			/* TODO: Try to use at least the model view if exists */
			Code{*vertexShader, Location::Output} << "gl_Position = vec4(" << Attribute::Position << ", 1.0);";

			if ( !vertexShader->generateSourceCode(*this) )
			{
				return false;
			}
		}

		return true;
	}

	bool
	Abstract::generateFallBackFragmentShader (Program & program) noexcept
	{
		auto * fragmentShader = program.initFragmentShader(this->name( ) + "FallbackFragmentShader");
		fragmentShader->setExtensionBehavior("GL_ARB_separate_shader_objects", "enable");

		/* Automatic input declarations from the vertex shader. */
		if ( !fragmentShader->connectFromPreviousShader(*program.vertexShader()) )
		{
			return false;
		}

		if ( !fragmentShader->declareDefaultOutputFragment() )
		{
			return false;
		}

		Code{*fragmentShader, Location::Output} << ShaderVariable::OutputFragment << " = vec4(1.0, 0.0, 1.0, 1.0);";

		return fragmentShader->generateSourceCode(*this);
	}

	bool
	Abstract::createDataLayout (Renderer & renderer) noexcept
	{
		StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > descriptorSetLayouts;
		StaticVector< VkPushConstantRange, 4 > pushConstantRanges;

		const auto & setIndexes = m_shaderProgram->setIndexes();

		/* Prepare the descriptor set a layout for the view. */
		if ( setIndexes.isSetEnabled(SetType::PerView) )
		{
			const auto descriptorSetLayout = RenderTarget::Abstract::getDescriptorSetLayout(renderer.layoutManager());

			if ( descriptorSetLayout == nullptr )
			{
				Tracer::error(TracerTag, "Unable to get the view descriptor set layout !");

				return false;
			}

			descriptorSetLayouts.emplace_back(descriptorSetLayout);
		}

		/* Let child class generate all other descriptor set layouts. */
		if ( !this->onCreateDataLayouts(renderer, setIndexes, descriptorSetLayouts, pushConstantRanges) )
		{
			Tracer::error(TracerTag, "Unable to create the data layouts at child shader generator level !");

			return false;
		}

		/* Get the proper pipeline layout according to all descriptor set layouts to build the graphics pipeline.
		 * NOTE: This step will check if the pipeline layout already exists. */
		const auto pipelineLayout = renderer.layoutManager().getPipelineLayout(descriptorSetLayouts, pushConstantRanges);

		if ( pipelineLayout == nullptr )
		{
			TraceError{TracerTag} << "Unable to get the pipeline layout of the program '" << this->name() << "' !";

			return false;
		}

		m_shaderProgram->setPipelineLayout(pipelineLayout);

		return true;
	}

	bool
	Abstract::createGraphicsPipeline (Renderer & renderer) noexcept
	{
		/* Create a graphics pipeline base and configure it before letting the renderer handle the final invocation on GPU.  */
		auto graphicsPipeline = std::make_shared< GraphicsPipeline >(renderer.device());
		graphicsPipeline->setIdentifier(TracerTag, this->name(), "GraphicsPipeline");
		graphicsPipeline->setLabel(this->name());

		{
			auto shaderModules = renderer.shaderManager().getShaderModules(renderer.device(), m_shaderProgram, this->generatorClassId());

			if ( shaderModules.empty() || !graphicsPipeline->configureShaderStages(shaderModules) )
			{
				Tracer::error(TracerTag, "Unable to configure the graphics pipeline with shader stages !");

				return false;
			}
		}

		/* NOTE: A mesh-shading pipeline has no vertex input nor input assembly: the mesh stage emits the
		 * primitives itself (GraphicsPipeline::finalize() skips both states when it sees a mesh stage). */
		if ( !m_shaderProgram->hasMeshShader() )
		{
			const auto & vertexBufferFormat = *m_shaderProgram->vertexBufferFormat();

			/* A geometry without a vertex buffer (Geometry::PulledVertexResource) gets NO vertex input: nothing is bound
			 * for it, a declared binding would read the previous draw's buffer. */
			const auto * geometry = this->isRenderableInstanceAvailable() ? this->getGeometryInterface() : nullptr;
			const bool pulledVertices = geometry != nullptr && geometry->vertexBufferObject() == nullptr;

			if ( !(pulledVertices ? graphicsPipeline->configureEmptyVertexInputState() : graphicsPipeline->configureVertexInputState(vertexBufferFormat)) )
			{
				Tracer::error(TracerTag, "Unable to configure the graphics pipeline vertex input state !");

				return false;
			}

			if ( !graphicsPipeline->configureInputAssemblyState(vertexBufferFormat) )
			{
				Tracer::error(TracerTag, "Unable to configure the graphics pipeline input assembly state !");

				return false;
			}
		}

		/* NOTE: If tesselation wasn't enabled, there is no point to configure it. */
		if ( m_shaderProgram->useTesselation() )
		{
			if ( !graphicsPipeline->configureTessellationState(0) )
			{
				Tracer::error(TracerTag, "Unable to configure the graphics pipeline tesselation state !");

				return false;
			}
		}

		/* FIXME: Only to get the width/height. This can become a dynamic state! */
		if ( const auto & extent = m_renderTarget->extent(); !graphicsPipeline->configureViewportState(extent.width, extent.height) )
		{
			Tracer::error(TracerTag, "Unable to configure the graphics pipeline viewport state !");

			return false;
		}

		/* Configure multisample state: use override framebuffer (single-sample) or render target.
		 * NOTE: This conditional exists because the post-process pass has no dedicated RenderTarget.
		 * TODO: Remove this branch when a dedicated post-process RenderTarget is introduced. */
		if ( m_pipelineFramebuffer != nullptr )
		{
			if ( !graphicsPipeline->configureMultisampleState(1) )
			{
				Tracer::error(TracerTag, "Unable to configure the graphics pipeline multisample state (override) !");

				return false;
			}
		}
		else
		{
			if ( !graphicsPipeline->configureMultisampleState(*m_renderTarget) )
			{
				Tracer::error(TracerTag, "Unable to configure the graphics pipeline multisample state !");

				return false;
			}
		}

		if ( !this->onGraphicsPipelineConfiguration(*m_shaderProgram, *graphicsPipeline) )
		{
			Tracer::error(TracerTag, "Unable to configure the graphics pipeline at child shader generator level !");

			return false;
		}

		/* Finalize: use override framebuffer or render target for render pass.
		 * NOTE: Same workaround as the multisample state above.
		 * TODO: Remove this branch when a dedicated post-process RenderTarget is introduced. */
		if ( m_pipelineFramebuffer != nullptr )
		{
			if ( !renderer.finalizeGraphicsPipeline(*m_pipelineFramebuffer, *m_shaderProgram, graphicsPipeline) )
			{
				TraceError{TracerTag} << "Unable to finalize the graphics pipeline of the program '" << m_shaderProgram->name() << "' (override) !";

				return false;
			}
		}
		else
		{
			if ( !renderer.finalizeGraphicsPipeline(*m_renderTarget, *m_shaderProgram, graphicsPipeline) )
			{
				TraceError{TracerTag} << "Unable to finalize the graphics pipeline of the program '" << m_shaderProgram->name() << "' !";

				return false;
			}
		}

		m_shaderProgram->setGraphicsPipeline(graphicsPipeline);

		return true;
	}

	bool
	Abstract::generateShaderProgram (Renderer & renderer, const std::string & GLSLVersion, const std::string & GLSLProfile) noexcept
	{
		/* NOTE: A mesh-shading surface takes the task + mesh path only where the device has it; latched here,
		 * BEFORE the cache key, which isMeshShadingSurfaceEnabled() enters. */
		m_meshShadingAvailable = renderer.device()->meshShadersEnabled();

		/* NOTE: A mesh pipeline cannot render more views than maxMeshMultiviewViewCount (VUID-…-renderPass-12325): a
		 * cubemap shadow map (6 views) on a device that allows 4 takes the vertex path for that target (owner decision
		 * 2026-10-12: the flat grid, like a device without mesh shaders), where the pipeline creation failed before
		 * and every frame retried it. */
		if ( m_meshShadingAvailable && m_renderTarget != nullptr && m_renderTarget->framebuffer() != nullptr )
		{
			const auto viewCount = m_renderTarget->framebuffer()->renderPass()->viewCount();
			const auto maxMeshViews = renderer.device()->physicalDevice()->meshShaderProperties().maxMeshMultiviewViewCount;

			if ( viewCount > 1 && viewCount > maxMeshViews )
			{
				m_meshShadingAvailable = false;

				const auto * geometry = this->getGeometryInterface();

				if ( geometry != nullptr && geometry->meshShadingSurfaceEnabled() )
				{
					static std::once_flag multiviewFallbackTraced;

					std::call_once(multiviewFallbackTraced, [viewCount, maxMeshViews] {
						TraceInfo{TracerTag} << "A mesh-shading surface renders a " << viewCount << "-view target through its flat grid: this device allows " << maxMeshViews << " views to a mesh pipeline.";
					});
				}
			}
		}

		if ( !renderer.device()->meshShadersEnabled() )
		{
			const auto * geometry = this->getGeometryInterface();

			if ( geometry != nullptr && geometry->meshShadingSurfaceEnabled() )
			{
				static std::once_flag fallbackTraced;

				std::call_once(fallbackTraced, [] {
					TraceInfo{TracerTag} << "A mesh-shading surface falls back to its flat grid (and its material's parallax): this device has no VK_EXT_mesh_shader.";
				});
			}
		}

		/* NOTE: Check if we have a cached program with the same configuration.
		 * This avoids redundant shader generation for identical renderable instances. */
		const auto programCacheKey = this->computeProgramCacheKey();

		if ( auto cachedProgram = renderer.findCachedProgram(programCacheKey); cachedProgram != nullptr )
		{
			bool isCompatible = true;

			/* Safety Check: Ensure the cached program's layout for Set 1 (Material) matches the current material.
			 * This prevents collisions if the cache key hashing is insufficient or collides.
			 * NOTE: materialEnabled() + getMaterialInterface() would each independently re-walk
			 * isRenderableInstanceAvailable() -> renderable() -> material(m_layerIndex); a single
			 * call is enough since materialEnabled() is exactly "getMaterialInterface() != nullptr". */
			if ( const auto * materialInterface = this->getMaterialInterface(); materialInterface != nullptr )
			{
				const auto * materialLayout = materialInterface->descriptorSetLayout().get();
				const auto * cachedPipelineLayout = cachedProgram->pipelineLayout().get();

				/* Note: Set 1 is the material set. */
				if ( cachedPipelineLayout != nullptr && materialLayout != nullptr && cachedProgram->setIndexes().isSetEnabled(SetType::PerModelLayer) )
				{
					const auto setIndex = cachedProgram->setIndex(SetType::PerModelLayer);
					const auto & layouts = cachedPipelineLayout->descriptorSetLayouts();

					if ( setIndex < layouts.size() )
					{
						const auto * cachedSet1Layout = layouts[setIndex].get();
					
						if ( cachedSet1Layout != nullptr && cachedSet1Layout->getHash() != materialLayout->getHash() )
						{
							isCompatible = false;
							Tracer::warning(TracerTag, "Program cache key collision detected! Forcing regeneration.");
						}
					}
				}
			}

			if ( isCompatible )
			{
				if constexpr ( IsDebug )
				{
					if ( this->verifiesCachedPrograms() )
					{
						this->verifyCachedProgram(renderer, *cachedProgram, GLSLVersion, GLSLProfile);
					}
				}

				m_shaderProgram = cachedProgram;
				renderer.notifyProgramReused();
				return true;
			}
		}

		/* NOTE: A program whose generation failed before is not built again: the cache only holds the successes, so a
		 * failing program was generated, compiled and traced at every request (at every frame for the final
		 * post-processing pass). The failure was reported when it happened. */
		m_knownFailure = renderer.hasProgramFailed(programCacheKey);

		if ( m_knownFailure )
		{
			return false;
		}

		if ( !this->buildShaderProgram(renderer, GLSLVersion, GLSLProfile) )
		{
			renderer.rememberFailedProgram(programCacheKey);

			TraceError{TracerTag} << "The shader program '" << this->name() << "' could not be generated: it is not tried again (Core.RendererService.retryFailedPrograms() lifts this).";

			return false;
		}

		/* NOTE: Cache the program for future reuse by identical renderable instances. */
		renderer.cacheProgram(programCacheKey, m_shaderProgram);

		return true;
	}

	bool
	Abstract::compileShaders (Renderer & renderer) noexcept
	{
		m_shaderProgram = std::make_shared< Program >(this->name(), DefaultGLSLVersion, DefaultGLSLProfile);

		this->prepareUniformSets(m_shaderProgram->setIndexes());

		return this->onGenerateShadersCode(*m_shaderProgram) && !renderer.shaderManager().getShaderModules(renderer.device(), m_shaderProgram, this->generatorClassId()).empty();
	}

	void
	Abstract::verifyCachedProgram (Renderer & renderer, const Program & cachedProgram, const std::string & GLSLVersion, const std::string & GLSLProfile) noexcept
	{
		if ( !this->buildShaderProgram(renderer, GLSLVersion, GLSLProfile) )
		{
			TraceError{TracerTag} << "The program cache served '" << this->name() << "' (" << this->generatorClassId() << ") for a request whose own program cannot be generated: an input is missing from its key !";

			return;
		}

		/* NOTE: The renderer shares a pipeline between two EQUAL requests (Renderer::finalizeGraphicsPipeline(): the shader
		 * modules, the layout and every fixed state, compared exactly). Another pipeline object is another program. */
		if ( m_shaderProgram->graphicsPipeline() != cachedProgram.graphicsPipeline() )
		{
			TraceError{TracerTag} <<
				"The program cache served the wrong program for '" << this->name() << "' (" << this->generatorClassId() << ")"
				", renderable '" << (this->isRenderableInstanceAvailable() && this->getRenderable() != nullptr ? this->getRenderable()->name() : std::string{"none"}) << "', layer " << m_layerIndex << ": "
				"an input that changes the shaders or the pipeline is missing from computeProgramCacheKey() !";
		}
	}

	bool
	Abstract::buildShaderProgram (Renderer & renderer, const std::string & GLSLVersion, const std::string & GLSLProfile) noexcept
	{
		if ( renderer.shaderManager().showSourceCode() )
		{
			Tracer::debug(TracerTag, "Enabling shader generator logs...");

			this->enableDebugging(true);
		}

		/* NOTE: Declare a new program. */
		m_shaderProgram = std::make_shared< Program >(this->name(), GLSLVersion, GLSLProfile);

		/* Prepare the number of binding sets and identifiers. */
		this->prepareUniformSets(m_shaderProgram->setIndexes());

		/* NOTE: First, we generate all shader source code. */
		if ( !this->onGenerateShadersCode(*m_shaderProgram) )
		{
			/* NOTE: Error messages will be generated by subclasses. */
			return false;
		}

		/* NOTE: A mesh-shading program fetches no vertex: it has no vertex buffer format. */
		if ( m_shaderProgram->hasMeshShader() )
		{
			/* Nothing to prepare. */
		}
		else if ( this->isRenderableInstanceAvailable() )
		{
			if ( !m_shaderProgram->createVertexBufferFormat(renderer.vertexBufferFormatManager(), this->getGeometryInterface()) )
			{
				Tracer::error(TracerTag, "Unable to create the vertex buffer format !");

				return false;
			}
		}
		else
		{
			if ( !m_shaderProgram->createVertexBufferFormat(renderer.vertexBufferFormatManager(), m_topology, m_geometryFlags) )
			{
				Tracer::error(TracerTag, "Unable to create the vertex buffer format !");

				return false;
			}
		}

		if ( !m_shaderProgram->isComplete() )
		{
			Tracer::error(TracerTag, "The shader program is not complete !");

			return false;
		}

		/* The second step is to check every resource needed by shaders (UBO, Samples, etc.).
		 * NOTE: VBO is an exception done before. */
		if ( !this->createDataLayout(renderer) )
		{
			/* NOTE: Error messages will be generated by the function. */
			return false;
		}

		/* NOTE: The third step is to check if separate shaders already exist to avoid an extra compilation.
		 * Retrieve the graphics pipeline for the combination of the current renderable instance layer and the render pass. */
		if ( !this->createGraphicsPipeline(renderer) )
		{
			/* NOTE: Error messages will be generated by the function. */
			return false;
		}

		return true;
	}

	std::shared_ptr< Vulkan::DescriptorSetLayout >
	Abstract::perModelDescriptorSetLayout (Vulkan::LayoutManager & layoutManager) const noexcept
	{
		if ( this->isOceanSurfaceEnabled() )
		{
			return getOceanSurfaceDescriptorSetLayout(layoutManager);
		}

		if ( this->isHeightfieldSurfaceEnabled() )
		{
			return getHeightfieldSurfaceDescriptorSetLayout(layoutManager);
		}

		return getSkinningDescriptorSetLayout(layoutManager);
	}

	uint32_t
	Abstract::getNextShaderVariableLocation (uint32_t increment) noexcept
	{
		const auto location = m_nextShaderVariableLocation;

		m_nextShaderVariableLocation += increment;

		return location;
	}

	bool
	Abstract::declareMatrixPushConstantBlock (AbstractShader & shader) const noexcept
	{
		Declaration::PushConstantBlock pushConstantBlock{PushConstant::Type::Matrices, PushConstant::Matrices};

		if ( m_shaderProgram->wasInstancingEnabled() )
		{
			if ( m_shaderProgram->wasAdvancedMatricesEnabled() || m_shaderProgram->wasBillBoardingEnabled() )
			{
				/* NOTE: Push the view matrix (V) ONLY — the shader recomposes VP from the
				 * view UBO projection × V. Pushing V + VP + frameIndex was 132 B, above
				 * the 128 B Vulkan minimum guarantee for maxPushConstantsSize. */
				pushConstantBlock.addMember(Declaration::VariableType::Matrix4, PushConstant::Component::ViewMatrix);

				/* NOTE: The TAA sub-pixel jitter travels per-draw because the view UBO
				 * projection it would otherwise perturb is SINGLE-buffered: a frame-varying
				 * value in there races the GPU and corrupts the velocity buffer.
				 * V + jitter + frameIndex = 76 B. */
				pushConstantBlock.addMember(Declaration::VariableType::FloatVector2, PushConstant::Component::ProjectionJitter);
			}
			else
			{
				/* NOTE: Push the view projection matrix (VP), UNJITTERED, + the TAA jitter (see
				 * the branch above): baking the jitter in the pushed VP would make the velocity
				 * clip positions carry it while the SSBO history matrix does not.
				 * VP + jitter + frameIndex = 76 B. */
				pushConstantBlock.addMember(Declaration::VariableType::Matrix4, PushConstant::Component::ViewProjectionMatrix);
				pushConstantBlock.addMember(Declaration::VariableType::FloatVector2, PushConstant::Component::ProjectionJitter);
			}
		}
		else
		{
			/* NOTE: In cubemap/CSM mode, the projection and view matrices come from the UBO (indexed by gl_ViewIndex
			 * for a cubemap, by the pushed cascade index for a CSM).
			 * We only need to push the model matrix (M) alone. The CPU code pushes only the model matrix at offset 0. */
			if ( m_renderTarget->isCubemap() || m_renderTarget->isCascadedShadowMap() || m_shaderProgram->wasViewProjectionFromViewBlockEnabled() )
			{
				/* NOTE: Push only the model matrix (M). The third case is a classic 2D depth pass whose fragment stage
				 * needs a world-space position or vector: its view-projection is the last member of the 2D view block. */
				pushConstantBlock.addMember(Declaration::VariableType::Matrix4, PushConstant::Component::ModelMatrix);
			}
			else if ( m_shaderProgram->wasAdvancedMatricesEnabled() )
			{
				/* NOTE: Push the view matrix (V) — the projection comes from the view UBO. */
				pushConstantBlock.addMember(Declaration::VariableType::Matrix4, PushConstant::Component::ViewMatrix);

				/* NOTE: On the InstanceTransforms SSBO, the model matrix comes from the
				 * per-instance entry (indexed by gl_InstanceIndex) — V + jitter + frameIndex
				 * = 76 B. The V+M+frameIndex fallback (132 B) VIOLATES the 128 B Vulkan
				 * minimum guarantee and only remains for scenes without instance transforms. */
				if ( m_shaderProgram->wasInstanceTransformsEnabled() )
				{
					/* NOTE: The TAA sub-pixel jitter travels per-draw (see the instanced branch
					 * above): the view UBO projection is single-buffered and must stay clean.
					 * V + jitter + frameIndex = 76 B. NOT added to the V+M+frameIndex fallback
					 * below, already at 132 B — and jittering requires velocity, which requires
					 * the instance transforms SSBO anyway. */
					pushConstantBlock.addMember(Declaration::VariableType::FloatVector2, PushConstant::Component::ProjectionJitter);
				}
				else
				{
					pushConstantBlock.addMember(Declaration::VariableType::Matrix4, PushConstant::Component::ModelMatrix);
				}
			}
			else if ( m_shaderProgram->wasInstanceTransformsEnabled() )
			{
				/* NOTE: Classic path on the InstanceTransforms SSBO: push the view projection
				 * matrix (VP) only — the model matrix is read from the
				 * per-instance SSBO entry indexed by gl_InstanceIndex. The VP is UNJITTERED and
				 * the TAA jitter travels next to it (see the instanced branches above):
				 * VP + jitter + frameIndex = 76 B. */
				pushConstantBlock.addMember(Declaration::VariableType::Matrix4, PushConstant::Component::ViewProjectionMatrix);
				pushConstantBlock.addMember(Declaration::VariableType::FloatVector2, PushConstant::Component::ProjectionJitter);
			}
			else
			{
				/* NOTE: Push the model view projection matrix (MVP). */
				pushConstantBlock.addMember(Declaration::VariableType::Matrix4, PushConstant::Component::ModelViewProjectionMatrix);
			}
		}

		/* NOTE: Append the animated texture frame index to every matrix push constant block.
		 * This allows shaders to construct 3D texture coordinates from 2D UVs + frame index. */
		pushConstantBlock.addMember(Declaration::VariableType::Float, PushConstant::Component::FrameIndex);

		/* NOTE: A cascaded shadow map renders each cascade in its OWN pass (per-cascade caster lists), so the
		 * cascade matrix is selected by an index pushed per pass instead of gl_ViewIndex. 4 B after the frame
		 * index: 72 B (model matrix) or 80 B (instanced VP + jitter), and the heightfield/mesh-surface vec4
		 * below realign on 16 bytes — still 112 B at most. */
		if ( m_renderTarget->isCascadedShadowMap() )
		{
			m_shaderProgram->setCascadeIndexPushConstantOffset(pushConstantBlock.bytes());

			pushConstantBlock.addMember(Declaration::VariableType::UnsignedInteger, PushConstant::Component::CascadeIndex);
		}

		/* NOTE: A heightfield pushes its NODE per draw (and the camera the nodes were selected for),
		 * after everything else: std430 aligns the vec4 on 16 bytes, so the largest block (76 B) puts
		 * the node at 80 and the camera at 96 — 112 B, under the 128 B Vulkan minimum guarantee. The
		 * offset is recorded on the program for the draw that pushes it.
		 * ⚠️ There is no room left for a third per-node vec4 under that guarantee. */
		if ( m_shaderProgram->wasHeightfieldSurfaceEnabled() )
		{
			const auto matricesBytes = pushConstantBlock.bytes();
			const auto nodeOffset = (matricesBytes + 15U) & ~15U;

			pushConstantBlock.addMember(Declaration::VariableType::FloatVector4, PushConstant::Component::HeightfieldNode);
			pushConstantBlock.addMember(Declaration::VariableType::FloatVector4, PushConstant::Component::HeightfieldCamera);

			if ( pushConstantBlock.bytes() > 128U )
			{
				TraceError{TracerTag} << "The heightfield push constants end at byte " << pushConstantBlock.bytes() << ", past the 128 B Vulkan minimum guarantee !";

				return false;
			}

			m_shaderProgram->setHeightfieldPushConstantOffset(nodeOffset);
		}

		/* NOTE: A mesh-shading surface pushes its tiling, its camera + instance slot and its relief band per draw, after
		 * the matrices, like the heightfield: at most 80 B of matrices put them at 80, 96 and 112 — 128 B, all of the
		 * Vulkan minimum guarantee. */
		if ( m_shaderProgram->hasMeshShader() )
		{
			const auto matricesBytes = pushConstantBlock.bytes();
			const auto surfaceOffset = (matricesBytes + 15U) & ~15U;

			pushConstantBlock.addMember(Declaration::VariableType::FloatVector4, PushConstant::Component::MeshSurfaceGrid);
			pushConstantBlock.addMember(Declaration::VariableType::FloatVector4, PushConstant::Component::MeshSurfaceView);
			pushConstantBlock.addMember(Declaration::VariableType::FloatVector4, PushConstant::Component::MeshSurfaceRelief);

			if ( pushConstantBlock.bytes() > 128U )
			{
				TraceError{TracerTag} << "The mesh-shading surface push constants end at byte " << pushConstantBlock.bytes() << ", past the 128 B Vulkan minimum guarantee !";

				return false;
			}

			m_shaderProgram->setMeshSurfacePushConstantOffset(surfaceOffset);
		}

		return shader.declare(pushConstantBlock);
	}

	void
	Abstract::generatePushConstantRanges (const StaticVector< Declaration::PushConstantBlock, 4 > & pushConstantBlocks, StaticVector< VkPushConstantRange, 4 > & pushConstantRanges, VkShaderStageFlags stageFlags) noexcept
	{
		uint32_t offset = 0;

		for ( const auto & pushConstantBlock : pushConstantBlocks )
		{
			const auto bytes = pushConstantBlock.bytes();

			pushConstantRanges.push_back({
				.stageFlags = stageFlags,
				.offset = offset,
				.size = bytes
			});

			offset += bytes;
		}

		/*for ( const auto & pushConstantBlock : pushConstantBlocks )
		{
			uint32_t offset = 0;

			for ( const auto & range : pushConstantBlock.members() )
			{
				const uint32_t bytes = range.second.bytes();

				pushConstantRanges.push_back({
					.stageFlags = stageFlags,
					.offset = offset,
					.size = bytes
				});

				offset += bytes;
			}
		}*/
	}

	bool
	Abstract::declareInstanceTransformsBlock (AbstractShader & shader) const noexcept
	{
		/* NOTE: {model, previousModel} interleaved (stride 2), preceded by the
		 * {previousViewProjection, previousViewProjectionInfinity} header reserved for the
		 * motion-vector pass — the second one serves the renderables rendered with the
		 * translation-free INFINITY view (the sky), whose velocity would otherwise be wrong
		 * by the camera translation. Both header matrices are UNJITTERED — the TAA sub-pixel
		 * jitter is a per-draw push constant applied to gl_Position only, so the velocity clip
		 * positions computed from this header need no jitter correction.
		 * Must match Scenes::SceneInstanceTransforms GPU layout. */
		Declaration::ShaderStorageBlock ssbo{m_shaderProgram->setIndex(SetType::PerSceneTransforms), 0, Declaration::MemoryLayout::Std430, "InstanceTransforms", "ubInstanceTransforms"};
		ssbo.setAccessQualifier(Declaration::AccessQualifier::ReadOnly);
		ssbo.addMember(Declaration::VariableType::Matrix4, "previousViewProjection");
		ssbo.addMember(Declaration::VariableType::Matrix4, "previousViewProjectionInfinity");
		/* NOTE: The vegetation wind rides in the same header: it is per-frame like the matrices,
		 * and the motion-vector pass needs its PREVIOUS value from the place it already reads the
		 * previous view-projection. xyz/w = direction/strength, then {time, previousTime, gust}. */
		ssbo.addMember(Declaration::VariableType::FloatVector4, "windDirectionStrength");
		ssbo.addMember(Declaration::VariableType::FloatVector4, "windTimes");
		ssbo.addMember(Declaration::VariableType::Matrix4, "instanceMatrices[]");

		return shader.declare(ssbo);
	}

	bool
	Abstract::declarePathBlocks (AbstractShader & shader) const noexcept
	{
		const auto setIndex = m_shaderProgram->setIndex(SetType::PerSceneTransforms);

		Declaration::ShaderStorageBlock directory{setIndex, 1, Declaration::MemoryLayout::Std430, "PathDirectory", "ubPathDirectory"};
		directory.setAccessQualifier(Declaration::AccessQualifier::ReadOnly);
		directory.addMember(Declaration::VariableType::UIntVector4, "pathSpans[]");

		Declaration::ShaderStorageBlock points{setIndex, 2, Declaration::MemoryLayout::Std430, "PathPoints", "ubPathPoints"};
		points.setAccessQualifier(Declaration::AccessQualifier::ReadOnly);
		points.addMember(Declaration::VariableType::FloatVector4, "pathPoints[]");

		return shader.declare(directory) && shader.declare(points);
	}

	bool
	Abstract::declareViewUniformBlock (AbstractShader & shader, uint32_t binding) const noexcept
	{
		const auto setIndex = m_shaderProgram->setIndex(SetType::PerView);

		/* IDEMPOTENT (2026-09-24, owner decision): several parts of one shader need the view block — the
		 * lighting, a transmissive material's refraction and depth-based opacity — and this helper is the
		 * ONE place that builds it, so a block already declared at the same set and binding is this very
		 * block. Declared again, AbstractShader::declare() warned once per program ("'View' already
		 * exists", 14 lines for one diamond on forest). A view block at ANOTHER place is a real conflict
		 * and still reaches that warning. */
		{
			const auto & declared = shader.uniformBlockDeclarations();

			if ( std::ranges::any_of(declared, [setIndex, binding] (const auto & block) {
				return block.instanceName() == UniformBlock::View && block.set() == setIndex && block.binding() == binding;
			}) )
			{
				return true;
			}
		}

		if ( m_renderTarget->isCubemap() )
		{
			Declaration::UniformBlock uniformBlock{setIndex, binding, Declaration::MemoryLayout::Std140, UniformBlock::Type::CubemapView, UniformBlock::View};
			{
				Declaration::Structure structure{Struct::CubemapFace};
				structure.addMember(Declaration::VariableType::Matrix4, UniformBlock::Component::ViewMatrix);

				uniformBlock.addArrayMember(structure, UniformBlock::Component::Instance, 6);
			}
			uniformBlock.addMember(Declaration::VariableType::Matrix4, UniformBlock::Component::ProjectionMatrix);
			uniformBlock.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::PositionWorldSpace);
			uniformBlock.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::Velocity);
			uniformBlock.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::ViewProperties);
			uniformBlock.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::AmbientLightColor);
			uniformBlock.addMember(Declaration::VariableType::Float, UniformBlock::Component::AmbientLightIntensity);
			uniformBlock.addMember(Declaration::VariableType::Float, UniformBlock::Component::EnvironmentLuminance);
			uniformBlock.addMember(Declaration::VariableType::Float, UniformBlock::Component::IBLDiffuseWeight);
			uniformBlock.addMember(Declaration::VariableType::Float, UniformBlock::Component::PreExposure);
			uniformBlock.addMember(Declaration::VariableType::UnsignedInteger, UniformBlock::Component::IBLSlotBase);
			uniformBlock.addMember(Declaration::VariableType::Float, UniformBlock::Component::AnimationTime);
			uniformBlock.addMember(Declaration::VariableType::Float, UniformBlock::Component::PreviousAnimationTime);
			uniformBlock.addMember(Declaration::VariableType::Float, UniformBlock::Component::PerceptualQualityFactor);
			uniformBlock.addMember(Declaration::VariableType::UIntVector4, UniformBlock::Component::SmokeShadow);
			uniformBlock.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::SeaLevel);
			uniformBlock.addArrayMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::SeaWaves, Graphics::ViewSea::WaveWordCount);

			return shader.declare(uniformBlock);
		}

		if ( m_renderTarget->isCascadedShadowMap() )
		{
			/* CSM UBO layout (must match ViewMatricesCascadedUBO):
			 * mat4[4] cascadeViewProjectionMatrices - offset 0
			 * vec4 cascadeSplitDistances - offset 256
			 * vec4 (cascadeCount, reserved, reserved, reserved) - offset 272
			 * vec4 worldPosition - offset 288
			 * vec4 velocity - offset 304
			 * vec4 viewProperties - offset 320
			 * vec4 ambientLightColor - offset 336
			 * float ambientLightIntensity - offset 352
			 * float environmentLuminance - offset 356
			 * float iblDiffuseWeight - offset 360
			 * float preExposure - offset 364
			 * uint iblSlotBase - offset 368
			 * float animationTime - offset 372
			 * float previousAnimationTime - offset 376
			 * float perceptualQualityFactor - offset 380
			 * vec4 seaLevel - offset 384
			 * vec4 seaWaves[5] - offset 400
			 * No smokeShadow: a cascade draws depths, nothing in it is lit. */
			Declaration::UniformBlock uniformBlock{setIndex, binding, Declaration::MemoryLayout::Std140, UniformBlock::Type::CSMView, UniformBlock::View};
			uniformBlock.addArrayMember(Declaration::VariableType::Matrix4, UniformBlock::Component::CascadeViewProjectionMatrices, 4);
			uniformBlock.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::CascadeSplitDistances);
			uniformBlock.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::CascadeProperties); /* ⚠️ .x = cascadeCount; .y/.z/.w RESERVED. The .y lane advertised a shadowBias that nothing ever wrote or read — see ViewMatricesCascadedUBO::CascadeCountOffset. */
			uniformBlock.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::PositionWorldSpace);
			uniformBlock.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::Velocity);
			uniformBlock.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::ViewProperties);
			uniformBlock.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::AmbientLightColor);
			uniformBlock.addMember(Declaration::VariableType::Float, UniformBlock::Component::AmbientLightIntensity);
			uniformBlock.addMember(Declaration::VariableType::Float, UniformBlock::Component::EnvironmentLuminance);
			uniformBlock.addMember(Declaration::VariableType::Float, UniformBlock::Component::IBLDiffuseWeight);
			uniformBlock.addMember(Declaration::VariableType::Float, UniformBlock::Component::PreExposure);
			uniformBlock.addMember(Declaration::VariableType::UnsignedInteger, UniformBlock::Component::IBLSlotBase);
			uniformBlock.addMember(Declaration::VariableType::Float, UniformBlock::Component::AnimationTime);
			uniformBlock.addMember(Declaration::VariableType::Float, UniformBlock::Component::PreviousAnimationTime);
			uniformBlock.addMember(Declaration::VariableType::Float, UniformBlock::Component::PerceptualQualityFactor);
			uniformBlock.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::SeaLevel);
			uniformBlock.addArrayMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::SeaWaves, Graphics::ViewSea::WaveWordCount);

			return shader.declare(uniformBlock);
		}

		Declaration::UniformBlock uniformBlock{setIndex, binding, Declaration::MemoryLayout::Std140, UniformBlock::Type::View, UniformBlock::View};
		uniformBlock.addMember(Declaration::VariableType::Matrix4, UniformBlock::Component::ProjectionMatrix);
		uniformBlock.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::PositionWorldSpace);
		uniformBlock.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::Velocity);
		uniformBlock.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::ViewProperties);
		uniformBlock.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::AmbientLightColor);
		uniformBlock.addMember(Declaration::VariableType::Float, UniformBlock::Component::AmbientLightIntensity);
		uniformBlock.addMember(Declaration::VariableType::Float, UniformBlock::Component::EnvironmentLuminance);
		uniformBlock.addMember(Declaration::VariableType::Float, UniformBlock::Component::IBLDiffuseWeight);
		uniformBlock.addMember(Declaration::VariableType::Float, UniformBlock::Component::PreExposure);
		uniformBlock.addMember(Declaration::VariableType::UnsignedInteger, UniformBlock::Component::IBLSlotBase);
		uniformBlock.addMember(Declaration::VariableType::Float, UniformBlock::Component::AnimationTime);
		uniformBlock.addMember(Declaration::VariableType::Float, UniformBlock::Component::PreviousAnimationTime);
		uniformBlock.addMember(Declaration::VariableType::Float, UniformBlock::Component::PerceptualQualityFactor);
		uniformBlock.addMember(Declaration::VariableType::UIntVector4, UniformBlock::Component::SmokeShadow);
		uniformBlock.addMember(Declaration::VariableType::UIntVector4, UniformBlock::Component::AirGrid);
		uniformBlock.addMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::SeaLevel);
		uniformBlock.addArrayMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::SeaWaves, Graphics::ViewSea::WaveWordCount);
		/* The LAST member (byte 288, Graphics::ViewMatrices2DUBO::ViewProjectionMatrixOffset): the view's unjittered
		 * projection × view, for the depth pass that pushes its model matrix alone
		 * (AbstractVertexStage::enableViewProjectionFromViewBlock()). */
		uniformBlock.addMember(Declaration::VariableType::Matrix4, UniformBlock::Component::ViewProjectionMatrix);

		return shader.declare(uniformBlock);
	}

	bool
	Abstract::declareMaterialUniformBlock (const Material::Interface & material, AbstractShader & shader, uint32_t binding) const noexcept
	{
		const auto setIndex = m_shaderProgram->setIndex(SetType::PerModelLayer);
		const auto uniformBlock = material.getUniformBlock(setIndex, binding);

		return shader.declare(uniformBlock);
	}
}
