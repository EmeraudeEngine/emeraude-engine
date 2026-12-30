/*
 * src/Saphir/Generator/ShadowCasting.cpp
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

#include "ShadowCasting.hpp"

/* STL inclusions. */
#include <array>

/* Local inclusions. */
#include "Graphics/DepthConvention.hpp"
#include "Graphics/Geometry/MeshShadingSurface.hpp"
#include "Graphics/Types.hpp"
#include "Graphics/ViewMatricesInterface.hpp"
#include "MeshShadingSurfaceHelper.hpp"
#include "Saphir/AbstractVertexStage.hpp"
#include "Saphir/Declaration/InputAttribute.hpp"
#include "Saphir/Declaration/ShaderStorageBlock.hpp"
#include "Saphir/Declaration/Types.hpp"
#include "Saphir/FragmentShader.hpp"
#include "Saphir/Generator/Abstract.hpp"
#include "Saphir/Generator/ProgramKey.hpp"
#include "Saphir/Keys.hpp"
#include "Saphir/MeshShader.hpp"
#include "Saphir/Program.hpp"
#include "Saphir/SetIndexes.hpp"
#include "Saphir/TaskShader.hpp"
#include "Saphir/VertexShader.hpp"
#include "StaticVector.hpp"
#include "Tracer.hpp"
#include "Vulkan/DescriptorSetLayout.hpp"
#include "Vulkan/GraphicsPipeline.hpp"

/* Local inclusions. */
#include "Graphics/RenderTarget/Abstract.hpp"
#include "Graphics/Renderer.hpp"
#include "HeightfieldSurfaceHelper.hpp"
#include "OceanSurfaceHelper.hpp"
#include "Saphir/Code.hpp"
#include "Scenes/SceneInstanceTransforms.hpp"
#include "Vulkan/Framebuffer.hpp"
#include "Vulkan/RenderPass.hpp"

namespace EmEn::Saphir::Generator
{
	using namespace Base;
	using namespace Graphics;
	using namespace Vulkan;
	using namespace Saphir::Keys;

	bool
	ShadowCasting::needsAlphaTestedShadows () const noexcept
	{
		/* NOTE: getMaterialInterface() already returns nullptr when no renderable instance
		 * is available, so this single call subsumes materialEnabled() and avoids walking
		 * the same renderable/layer lookup twice. */
		const auto * material = this->getMaterialInterface();

		return material != nullptr && material->requiresAlphaTestedShadows();
	}

	bool
	ShadowCasting::isPulledVertexGeometry () const noexcept
	{
		if ( !this->isRenderableInstanceAvailable() )
		{
			return false;
		}

		const auto * renderable = this->getRenderable();

		if ( renderable == nullptr )
		{
			return false;
		}

		const auto * geometry = renderable->geometry(0);

		return geometry != nullptr && geometry->vertexBufferObject() == nullptr;
	}

	bool
	ShadowCasting::readsViewProjectionFromViewBlock () const noexcept
	{
		if ( this->isFlagEnabled(IsInstancingEnabled) || this->isUsingInfinityView() || this->isMeshShadingSurfaceEnabled() || this->isPulledVertexGeometry() )
		{
			return false;
		}

		const auto renderTarget = this->renderTarget();

		if ( renderTarget->isCubemap() || renderTarget->isCascadedShadowMap() )
		{
			return false;
		}

		const auto * material = this->getMaterialInterface();

		if ( material == nullptr )
		{
			return false;
		}

		/* NOTE: A material that displaces the vertices too: its displace() reads the model matrix. */
		return material->displacesVertices() || ( material->requiresAlphaTestedShadows() && material->shadowPassReadsWorldSpace() );
	}

	bool
	ShadowCasting::reliefReadsWorld () const noexcept
	{
		if ( !this->isMeshShadingSurfaceEnabled() )
		{
			return false;
		}

		const auto * material = this->getMaterialInterface();

		return material != nullptr && material->surfaceReliefReadsWorld();
	}

	bool
	ShadowCasting::materialDisplacesVertices () const noexcept
	{
		/* NOTE: A mesh-shading surface displaces by its own stages; a pulled-vertex geometry has no vertex to displace. What
		 * is drawn at infinity (a sky) has no model matrix its depth program could give to displace(): its shadow, if it
		 * casts one, is the one of the geometry. */
		if ( this->isMeshShadingSurfaceEnabled() || this->isPulledVertexGeometry() || this->isUsingInfinityView() )
		{
			return false;
		}

		const auto * material = this->getMaterialInterface();

		return material != nullptr && material->displacesVertices();
	}

	void
	ShadowCasting::prepareUniformSets (SetIndexes & setIndexes) noexcept
	{
		/* NOTE: Enable PerView set for instancing OR multiview rendering (cubemap or CSM).
		 * Cubemap shadow maps require the UBO with 6 view matrices indexed by gl_ViewIndex.
		 * CSM shadow maps require the UBO with N (up to 4) cascade view matrices indexed by gl_ViewIndex.
		 * A pulled-vertex geometry (a path) needs it too: its pixel width reads the projection, the eye and the viewport.
		 * ⚠️ The ENABLING order is the set index order, and onCreateDataLayouts() appends the layouts in that order.
		 * The render target is fetched once: renderTarget() returns a shared_ptr by value,
		 * so each call pays for an atomic refcount increment/decrement. */
		const bool pulledVertices = this->isPulledVertexGeometry();

		if ( this->isFlagEnabled(IsInstancingEnabled) || pulledVertices )
		{
			setIndexes.enableSet(SetType::PerView);
		}
		else
		{
			const auto renderTarget = this->renderTarget();

			if ( renderTarget->isCubemap() || renderTarget->isCascadedShadowMap() )
			{
				setIndexes.enableSet(SetType::PerView);
			}
			/* A cutout whose surface reads the view (the animation time of a material written in a file). */
			else if ( const auto * material = this->getMaterialInterface(); material != nullptr && material->requiresAlphaTestedShadows() && material->shadowPassReadsView() )
			{
				setIndexes.enableSet(SetType::PerView);
			}
			/* A cutout whose surface reads the world space, or a material that moves the vertices: the view-projection matrix is in the view's block. */
			else if ( this->readsViewProjectionFromViewBlock() )
			{
				setIndexes.enableSet(SetType::PerView);
			}
			/* A mesh-shading surface whose relief is laid by the world: its mesh stage reads the sea of the scene there. */
			else if ( this->reliefReadsWorld() )
			{
				setIndexes.enableSet(SetType::PerView);
			}
		}

		/* Vegetation wind: the shadow map must hold the DISPLACED tree, or a swaying canopy casts
		 * a frozen shadow. The set is enabled per renderable, exactly like the skinning one below,
		 * so the sealed pipeline layout of every OTHER shadow caster is untouched. A path reads its points, and its model
		 * matrix, in the same set. */
		if ( this->isRenderableInstanceAvailable() )
		{
			const auto * renderable = this->getRenderable();

			/* A mesh-shading surface whose relief is laid by the world reads its model matrix there: the push block of a
			 * classic shadow map holds the whole local-to-clip matrix only. */
			if ( (renderable != nullptr && renderable->hasVegetationWind()) || pulledVertices || this->reliefReadsWorld() )
			{
				setIndexes.enableSet(SetType::PerSceneTransforms);
			}
		}

		/* Enable the bone matrix SSBO set for skeletal meshes, or the surface of a heightfield: the
		 * shadow map must hold the DISPLACED terrain, selected and morphed like the one it falls on. */
		if ( this->isSkeletalAnimationEnabled() || this->isHeightfieldSurfaceEnabled() )
		{
			setIndexes.enableSet(SetType::PerModel);
		}

		/* Enable the material set for alpha-tested shadows, and for a mesh-shading surface: its stages displace by
		 * the material's height map (UBO + height sampler). */
		if ( this->needsAlphaTestedShadows() || this->isMeshShadingSurfaceEnabled() || this->materialDisplacesVertices() )
		{
			setIndexes.enableSet(SetType::PerModelLayer);
		}
	}

	bool
	ShadowCasting::onGenerateShadersCode (Program & program) noexcept
	{
		const bool needsAlphaTest = this->needsAlphaTestedShadows();
		const bool isCubemap = this->renderTarget()->isCubemap();

		/* Generate the vertex shader stage — or the task + mesh stages of a mesh-shading surface, whose shadow is
		 * the DISPLACED relief (owner decision, 2026-09-22: flagstones shadowing each other is what the parallax
		 * cannot do).
		 * NOTE: For cubemap shadow maps, multiview rendering is used instead of geometry shaders.
		 * The vertex shader uses gl_ViewIndex to select the correct view matrix from the UBO. */
		if ( this->isMeshShadingSurfaceEnabled() ? !this->generateMeshShadingStages(program, needsAlphaTest) : !this->generateVertexShader(program, needsAlphaTest) )
		{
			/* NOTE: Error message is generated by the function. */
			return false;
		}

		/* Generate the fragment shader stage.
		 * NOTE: Required for cubemap shadow maps (linear depth) OR alpha-tested shadows. */
		if ( isCubemap || needsAlphaTest )
		{
			if ( !this->generateFragmentShader(program, needsAlphaTest) )
			{
				/* NOTE: Error message is generated by the function. */
				return false;
			}
		}

		if ( this->debuggingEnabled() )
		{
			if ( program.hasMeshShader() )
			{
				program.meshShader()->traceSuccessfulGeneration();
			}
			else
			{
				program.vertexShader()->traceSuccessfulGeneration();
			}

			if ( isCubemap || needsAlphaTest )
			{
				program.fragmentShader()->traceSuccessfulGeneration();
			}
		}

		return true;
	}

	bool
	ShadowCasting::onCreateDataLayouts (Renderer & renderer, const SetIndexes & setIndexes, StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > & descriptorSetLayouts, StaticVector< VkPushConstantRange, 4 > & pushConstantRanges) noexcept
	{
		/* NOTE: The per-vertex stage owns the push constants: the vertex shader (VERTEX, unchanged), or the mesh
		 * shader of a mesh-shading program, whose task stage reads them too (MESH | TASK). */
		const auto & program = this->shaderProgram();
		Abstract::generatePushConstantRanges(program->perVertexStage()->pushConstantBlockDeclarations(), pushConstantRanges, program->hasMeshShader() ? program->perVertexStageFlags() : static_cast< VkShaderStageFlags >(VK_SHADER_STAGE_VERTEX_BIT));

		const bool needsAlphaTest = this->needsAlphaTestedShadows();

		if ( this->renderTarget()->isCubemap() || needsAlphaTest )
		{
			Abstract::generatePushConstantRanges(this->shaderProgram()->fragmentShader()->pushConstantBlockDeclarations(), pushConstantRanges, VK_SHADER_STAGE_FRAGMENT_BIT);
		}

		/* Add the instance transforms SSBO layout, which carries the vegetation wind state.
		 * ⚠️ FIRST, and before the skinning one: the order of this list IS the set index order
		 * (PerView, PerSceneTransforms, PerLight, PerModel, PerModelLayer), and the PerView layout
		 * is already appended by the base class before this hook runs.
		 * ⚠️⚠️ Enabling the set is NOT enough on its own: without its layout here the pipeline is
		 * refused with VUID-VkGraphicsPipelineCreateInfo-layout-07988, "uses descriptor [Set 0,
		 * Binding 0, variable ubInstanceTransforms] but was not declared in the pipeline layout",
		 * and EVERY shadow program of the renderable fails to build. */
		if ( setIndexes.isSetEnabled(SetType::PerSceneTransforms) )
		{
			auto descriptorSetLayout = Scenes::SceneInstanceTransforms::getDescriptorSetLayout(renderer.layoutManager());

			if ( descriptorSetLayout == nullptr )
			{
				Tracer::error(ClassId, "Unable to get the instance transforms descriptor set layout !");

				return false;
			}

			descriptorSetLayouts.emplace_back(descriptorSetLayout);
		}

		/* Add the skinning SSBO descriptor set layout for skeletal meshes, or the heightfield surface's. */
		if ( setIndexes.isSetEnabled(SetType::PerModel) )
		{
			auto descriptorSetLayout = this->perModelDescriptorSetLayout(renderer.layoutManager());

			if ( descriptorSetLayout == nullptr )
			{
				Tracer::error(ClassId, "Unable to get the PerModel descriptor set layout (skinning SSBO or heightfield surface) !");

				return false;
			}

			descriptorSetLayouts.emplace_back(descriptorSetLayout);
		}

		/* Add the material descriptor set layout for alpha-tested shadows, or a mesh-shading surface. */
		if ( (needsAlphaTest || this->isMeshShadingSurfaceEnabled() || this->materialDisplacesVertices()) && setIndexes.isSetEnabled(SetType::PerModelLayer) )
		{
			auto descriptorSetLayout = this->getMaterialInterface()->descriptorSetLayout();

			if ( descriptorSetLayout == nullptr )
			{
				Tracer::error(ClassId, "Unable to get the material descriptor set layout for alpha-tested shadows !");

				return false;
			}

			descriptorSetLayouts.emplace_back(descriptorSetLayout);
		}

		return true;
	}

	bool
	ShadowCasting::generateFragmentShader (Program & program, bool needsAlphaTest) noexcept
	{
		const bool isCubemap = this->renderTarget()->isCubemap();

		auto * fragmentShader = program.initFragmentShader(this->name() + "FragmentShader");
		fragmentShader->setExtensionBehavior("GL_ARB_separate_shader_objects", "enable");

		/* Input: Position in view space (from Vertex Shader) and texture coordinates if needed. */
		if ( program.hasMeshShader() ? !fragmentShader->connectFromPreviousShader(*program.meshShader()) : !fragmentShader->connectFromPreviousShader(*program.vertexShader()) )
		{
			return false;
		}

		/* Alpha-tested shadows: sample the texture and discard transparent pixels. */
		if ( needsAlphaTest )
		{
			const auto * material = this->getMaterialInterface();

			if ( material != nullptr && !material->generateShadowAlphaTestCode(*this, *fragmentShader) )
			{
				Tracer::error(ClassId, "Unable to generate shadow alpha test code !");

				return false;
			}
		}

		/* A flat caster which stands for a volume (an imposter): the map holds the depth of the volume, in front of the card or behind
		 * it. The depth of a selection is compared with the scene's, which holds the volume too: it takes the front of the bounding
		 * sphere, or the grain of the relief would hide parts of the selection behind itself. */
		const auto * reliefMaterial = needsAlphaTest ? this->getMaterialInterface() : nullptr;
		auto relief = reliefMaterial != nullptr ? reliefMaterial->shadowReliefExpression() : std::string{};

		if ( !relief.empty() && this->renderTarget()->renderType() == Graphics::RenderTargetType::SelectionDepth )
		{
			relief = "1.0";
		}

		if ( !relief.empty() && !isCubemap )
		{
			Code{*fragmentShader} << "const float reliefClipW = 1.0 / gl_FragCoord.w;";
			Code{*fragmentShader} << "const float relief = " << relief << ";";
			Code{*fragmentShader} << "gl_FragDepth = clamp((gl_FragCoord.z * reliefClipW + relief * " << ShaderVariable::ImposterReliefDepth << ".x) / (reliefClipW + relief * " << ShaderVariable::ImposterReliefDepth << ".y), 0.0, 1.0);";
		}

		/* Cubemap shadow maps: write linear depth. */
		if ( isCubemap )
		{
			/* Uniform: View Matrices to get the far plane distance. */
			if ( !this->declareViewUniformBlock(*fragmentShader) )
			{
				return false;
			}

			/* Main: Write linear depth to gl_FragDepth. */
			Code{*fragmentShader} << "float linearDepth = length(" << ShaderVariable::PositionViewSpace << ".xyz);";

			if ( !relief.empty() )
			{
				Code{*fragmentShader} << "linearDepth = max(linearDepth - " << relief << " * length(" << ShaderVariable::ImposterReliefAxis << "), 0.0);";
			}

			/* NOTE: layout(std140, set = X, binding = Y) uniform View { ... float farDistance; ... } ubView; */
			/* The far distance is at offset 27 (floats) in the UBO buffer data array. */
			Code{*fragmentShader} << "linearDepth /= " << UniformBlock::View << "." << UniformBlock::Component::ViewProperties << ".w;";
			Code{*fragmentShader} << "gl_FragDepth = linearDepth;";
		}

		return fragmentShader->generateSourceCode(*this);
	}

	bool
	ShadowCasting::generateVertexShader (Program & program, bool needsAlphaTest) noexcept
	{
		/* NOTE: Fetched once — renderTarget() returns a shared_ptr by value, so each call
		 * pays for an atomic refcount increment/decrement on top of the virtual dispatch. */
		const auto renderTarget = this->renderTarget();
		const bool isCubemap = renderTarget->isCubemap();
		const bool isCSM = renderTarget->isCascadedShadowMap();
		const bool readsViewMatrixArray = isCubemap || isCSM;

		/* NOTE: Cubemap and CSM shadow maps read their view matrix from an ARRAY in the view UBO:
		 * a cubemap indexes its 6 faces by gl_ViewIndex (one multiview pass), a CSM its N cascades by the
		 * cascade index its pass pushes (one single-view pass per cascade, different UBO layout). */
		auto * vertexShader = program.initVertexShader(
			this->name() + "VertexShader",
			this->isFlagEnabled(IsInstancingEnabled),
			false,
			this->isFlagEnabled(IsRenderableFacingCamera),
			isCubemap /* enableCubemapMode - only for cubemap, NOT for CSM */
		);
		vertexShader->setExtensionBehavior("GL_ARB_separate_shader_objects", "enable");

		/* An upright sprite turns toward the camera around the world's vertical only. */
		if ( this->isFlagEnabled(IsRenderableUpright) )
		{
			vertexShader->enableUprightBillBoarding();
		}

		/* Heightfield surface, before the matrices push-constant block (which appends the node). The
		 * depth pass needs positions only: no pixel frame. */
		if ( this->isHeightfieldSurfaceEnabled() )
		{
			if ( this->isOceanSurfaceEnabled() )
			{
				vertexShader->enableOceanSurface();
			}
			else
			{
				vertexShader->enableHeightfieldSurface();
			}

			const auto declared = this->isOceanSurfaceEnabled() ?
				declareOceanSurface(*vertexShader, program.setIndexes().set(SetType::PerModel), false) :
				declareHeightfieldSurface(*vertexShader, program.setIndexes().set(SetType::PerModel), false);

			if ( !declared )
			{
				return false;
			}
		}

		/* Instanced motion history: fixes the per-instance VBO stride (previous model matrix). */
		if ( this->isInstanceMotionHistoryEnabled() )
		{
			vertexShader->enableInstanceMotionHistory();
		}

		/* Enable CSM mode for cascaded shadow maps (different UBO layout than cubemap). */
		if ( isCSM )
		{
			vertexShader->enableCSMMode();
		}

		/* NOTE: Enable multiview extension for cubemap rendering to use gl_ViewIndex. A CSM pass is single-view
		 * (one pass per cascade): it selects its cascade with a pushed index, never gl_ViewIndex. */
		if ( isCubemap )
		{
			vertexShader->setExtensionBehavior("GL_EXT_multiview", "enable");
		}

		/* A pulled-vertex geometry (a path): the model matrix comes from the instance's entry in the instance-transforms
		 * SSBO (the slot is the draw's firstInstance), which selects the VP + jitter push block — BEFORE its declaration. */
		const bool pulledVertices = this->isPulledVertexGeometry();

		if ( pulledVertices )
		{
			vertexShader->enableInstanceTransforms();
		}

		/* A cutout whose surface reads the world space, or a material that moves the vertices, in a classic 2D target: the model matrix is pushed alone and the
		 * view-projection matrix read in the view's block — BEFORE the push block's declaration, which follows it. */
		const bool viewBlockViewProjection = this->readsViewProjectionFromViewBlock();

		if ( viewBlockViewProjection )
		{
			vertexShader->enableViewProjectionFromViewBlock();
		}

		if ( !this->declareMatrixPushConstantBlock(*vertexShader) )
		{
			return false;
		}

		/* For cubemap/CSM, declare the view UBO with the view matrix array.
		 * Instancing also declares it: the billboard path recomposes VP from the view UBO
		 * projection × the pushed view matrix (the V + VP push block was 132 B, above the
		 * 128 B Vulkan minimum guarantee). The PerView set is already enabled and bound
		 * for every instanced shadow program. */
		if ( readsViewMatrixArray || this->isFlagEnabled(IsInstancingEnabled) || pulledVertices || viewBlockViewProjection )
		{
			if ( !this->declareViewUniformBlock(*vertexShader) )
			{
				return false;
			}
		}

		/* Vegetation wind: declare the same SSBO the scene pass declares — the header layout must
		 * stay in lockstep with Scenes::SceneInstanceTransforms — and displace with it, so the
		 * depth written here is the depth of the SWAYING tree. */
		if ( program.setIndexes().isSetEnabled(SetType::PerSceneTransforms) )
		{
			if ( !this->declareInstanceTransformsBlock(*vertexShader) )
			{
				return false;
			}

			/* The set also carries a path's points: the wind is the vegetation's only. */
			if ( !pulledVertices )
			{
				vertexShader->enableVegetationWind();

				/* The shadow of a leaf flutters with the leaf. */
				if ( this->isRenderableInstanceAvailable() && this->getRenderable() != nullptr && this->getRenderable()->isVegetationFoliageLayer(this->layerIndex()) )
				{
					vertexShader->enableVegetationFlutter();
				}
			}
		}

		/* Skeletal animation: declare bone attributes and SSBO. */
		if ( this->isSkeletalAnimationEnabled() )
		{
			vertexShader->enableSkinning();

			vertexShader->declare(Declaration::InputAttribute{Graphics::VertexAttributeType::BoneInfluence});
			vertexShader->declare(Declaration::InputAttribute{Graphics::VertexAttributeType::BoneWeight});

			const auto setIndex = program.setIndexes().set(SetType::PerModel);

			Declaration::ShaderStorageBlock ssbo{setIndex, 0, Declaration::MemoryLayout::Std430, "SkinningMatrices", "ubSkinningMatrices"};
			ssbo.setAccessQualifier(Declaration::AccessQualifier::ReadOnly);
			ssbo.addMember(Declaration::VariableType::Matrix4, "bones[]");
			vertexShader->declare(ssbo);
		}

		/* A material that displaces its vertices: the depth written here is the one of the displaced surface. After the
		 * skinning and the wind, whose result it displaces. */
		if ( this->materialDisplacesVertices() && !this->getMaterialInterface()->generateVertexDisplacementCode(*this, *vertexShader) )
		{
			Tracer::error(ClassId, "Unable to generate the displacement of the material in the shadow pass !");

			return false;
		}

		/* Request the screen space position output.
		 * In multiview mode, this will use the UBO view matrix indexed by gl_ViewIndex. */
		if ( !vertexShader->requestSynthesizeInstruction(ShaderVariable::PositionScreenSpace) )
		{
			return false;
		}

		/* For cubemap shadow maps, we need the view space position in the fragment shader to compute linear depth.
		 * NOTE: CSM does not need linear depth - it uses standard depth values. */
		if ( isCubemap )
		{
			if ( !vertexShader->requestSynthesizeInstruction(ShaderVariable::PositionViewSpace) )
			{
				return false;
			}
		}

		/* For alpha-tested shadows, we need texture coordinates in the fragment shader. */
		if ( needsAlphaTest )
		{
			const auto * material = this->getMaterialInterface();

			if ( material != nullptr && !material->generateShadowVertexCode(*this, *vertexShader) )
			{
				Tracer::error(ClassId, "Unable to generate shadow vertex code for alpha testing !");

				return false;
			}
		}

		return vertexShader->generateSourceCode(*this);
	}

	bool
	ShadowCasting::generateMeshShadingStages (Program & program, bool needsAlphaTest) noexcept
	{
		using Graphics::Geometry::MeshShadingSurface;

		const auto renderTarget = this->renderTarget();
		const bool isCubemap = renderTarget->isCubemap();
		const bool isCSM = renderTarget->isCascadedShadowMap();

		/* The same meshlet ceilings as the scene pass (SceneRendering::generateMeshShadingStages()). */
		constexpr uint32_t MaxVertices = (MeshShadingSurface::MeshletVertices * MeshShadingSurface::MeshletVertices);
		constexpr uint32_t MaxPrimitives = (2 * MeshShadingSurface::MeshletQuads * MeshShadingSurface::MeshletQuads);
		constexpr std::array< uint32_t, 3 > Workgroup{MeshShadingSurface::WorkgroupSize, 1, 1};

		auto * meshShader = program.initMeshShader(this->name() + "MeshShader", MeshOutputTopology::Triangles, MaxVertices, MaxPrimitives, Workgroup);
		auto * taskShader = program.initTaskShader(this->name() + "TaskShader", Workgroup);

		if ( meshShader == nullptr || taskShader == nullptr )
		{
			Tracer::error(ClassId, "Unable to create the task and mesh stages of a mesh-shading surface !");

			return false;
		}

		/* The modes generateVertexShader() gives its vertex shader (a depth pass: no advanced matrices). */
		if ( isCubemap )
		{
			meshShader->enableCubemapMode();
		}

		if ( isCSM )
		{
			meshShader->enableCSMMode();
		}

		if ( isCubemap || isCSM )
		{
			meshShader->setExtensionBehavior("GL_EXT_multiview", "enable");
		}

		meshShader->setInstanceIndexExpression(meshSurfaceInstanceIndexExpression());

		/* A detail surface over a terrain stands on its heightfield: both stages read the base heights (the depth
		 * pass needs positions only, no pixel frame). */
		if ( this->isHeightfieldSurfaceEnabled() )
		{
			meshShader->enableHeightfieldBase();

			if ( !declareHeightfieldSurface(*meshShader, program.setIndexes().set(SetType::PerModel), false) || !declareHeightfieldSurface(*taskShader, program.setIndexes().set(SetType::PerModel), false) )
			{
				return false;
			}
		}

		if ( !this->declareMatrixPushConstantBlock(*meshShader) || !this->declareMatrixPushConstantBlock(*taskShader) )
		{
			return false;
		}

		if ( (isCubemap || isCSM) && !this->declareViewUniformBlock(*meshShader) )
		{
			return false;
		}

		if ( !meshShader->requestSynthesizeInstruction(ShaderVariable::PositionScreenSpace) )
		{
			return false;
		}

		if ( isCubemap && !meshShader->requestSynthesizeInstruction(ShaderVariable::PositionViewSpace) )
		{
			return false;
		}

		if ( needsAlphaTest && !this->getMaterialInterface()->generateShadowVertexCode(*this, *meshShader) )
		{
			Tracer::error(ClassId, "Unable to generate shadow vertex code for alpha testing !");

			return false;
		}

		/* The task stage culls the tiles against the light's clip volume (a classic map; no culling for a cubemap or
		 * a CSM, see declareMeshSurfaceCullingMatrix()). */
		std::string cullingMatrix;

		if ( !declareMeshSurfaceCullingMatrix(*this, *taskShader, cullingMatrix) )
		{
			return false;
		}

		if ( !generateMeshShadingSurface(*this, *this->getMaterialInterface(), *taskShader, *meshShader, cullingMatrix, false) )
		{
			Tracer::error(ClassId, "Unable to generate the mesh-shading surface stages of a shadow map !");

			return false;
		}

		return taskShader->generateSourceCode(*this) && meshShader->generateSourceCode(*this);
	}

	bool
	ShadowCasting::onGraphicsPipelineConfiguration (const Program & /*program*/, GraphicsPipeline & graphicsPipeline) noexcept
	{
		/* Conventional for a shadow map, reversed for the depth of a selection. */
		const auto depthConvention = this->renderTarget()->viewMatrices().depthConvention();

		/* A cubemap shadow map renders through a mirrored projection — the front face must follow. */
		if ( !graphicsPipeline.configureRasterizationState(depthConvention, nullptr, 0, this->renderTarget()->isCubemap()) )
		{
			Tracer::error(ClassId, "Unable to configure the graphics pipeline rasterization state !");

			return false;
		}

		/* The SELECTION depth pass (Graphics::SelectionDepthTarget) borrows these depth-only programs: its depth is
		 * compared with the scene's, pixel for pixel, so neither the caster bias nor the near-plane clamp belong there —
		 * biased, every visible part of the selection read "behind the scene" and was drawn dimmed. */
		const bool isSelectionDepth = this->renderTarget()->renderType() == Graphics::RenderTargetType::SelectionDepth;

		/* Configure the rasterizer */
		{
			VkPipelineRasterizationStateCreateInfo createInfo{};
			createInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
			createInfo.pNext = nullptr;
			createInfo.flags = 0;
			/* ⚠️ ENABLED here and NOWHERE ELSE: this is the shadow CAST pass, the one place where
			 * clamping is right rather than wrong. A caster between the light and the light's near
			 * plane must still occlude — clamped onto the near plane it writes depth 0.0 and casts;
			 * clipped away (depthClampEnable = FALSE) it writes nothing, the map keeps its 1.0 clear
			 * and the receiver reads "lit", leaving a shadow-shaped HOLE exactly where the tallest
			 * caster is. Requires the depthClamp DEVICE feature — distinct from depthBiasClamp
			 * below, and requested in Instance.cpp alongside it.
			 * The far side needs no such care: past the far plane a clamped fragment writes 1.0,
			 * which is the clear value anyway. */
			createInfo.depthClampEnable = isSelectionDepth ? VK_FALSE : VK_TRUE;
			createInfo.rasterizerDiscardEnable = VK_FALSE;
			createInfo.polygonMode = VK_POLYGON_MODE_FILL;
			createInfo.cullMode = VK_CULL_MODE_NONE;
			createInfo.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
			createInfo.depthBiasEnable = isSelectionDepth ? VK_FALSE : VK_TRUE;
			createInfo.depthBiasConstantFactor = 3.0F;
			createInfo.depthBiasClamp = 0.07F;
			createInfo.depthBiasSlopeFactor = DepthBiasSlopeFactor;
			createInfo.lineWidth = 1.0F;

			if ( !graphicsPipeline.configureRasterizationState(createInfo) )
			{
				Tracer::error(ClassId, "Unable to configure the graphics pipeline rasterization state !");

				return false;
			}
		}

		/* Configure the depth/stencil buffer */
		{
			VkPipelineDepthStencilStateCreateInfo createInfo{};
			createInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
			createInfo.pNext = nullptr;
			createInfo.flags = 0;
			createInfo.depthTestEnable = VK_TRUE;
			createInfo.depthWriteEnable = VK_TRUE;
			createInfo.depthCompareOp = nearestDepthCompareOp(depthConvention);
			createInfo.depthBoundsTestEnable = VK_FALSE;
			createInfo.stencilTestEnable = VK_FALSE;
			createInfo.minDepthBounds = 0.0F;
			createInfo.maxDepthBounds = 0.0F;

			if ( !graphicsPipeline.configureDepthStencilState(createInfo) )
			{
				Tracer::error(ClassId, "Unable to configure the graphics pipeline depth/stencil state !");

				return false;
			}
		}

		/* NOTE: Use dynamic viewport and scissor to avoid pipeline recreation on window resize. */
		const StaticVector< VkDynamicState, 16 > dynamicStates{
			VK_DYNAMIC_STATE_VIEWPORT,
			VK_DYNAMIC_STATE_SCISSOR
		};

		if ( !graphicsPipeline.configureDynamicStates(dynamicStates) )
		{
			Tracer::error(ClassId, "Unable to configure the graphics pipeline dynamic states !");

			return false;
		}

		return true;
	}

	ProgramKey
	ShadowCasting::computeProgramCacheKey () const noexcept
	{
		ProgramKey key{ClassId};

		/* NOTE: Fetched once — renderTarget() returns a shared_ptr by value, so each call
		 * pays for an atomic refcount increment/decrement on top of the virtual dispatch. */
		const auto renderTarget = this->renderTarget();

		/* 1. Render pass identity (critical for pipeline compatibility). */
		if ( const auto * framebuffer = renderTarget->framebuffer(); framebuffer != nullptr )
		{
			key.add(framebuffer->renderPass()->cacheIdentity());
		}

		/* 2. Render target type (cubemap vs single layer vs CSM). */
		key.add(renderTarget->isCubemap());
		key.add(renderTarget->isCascadedShadowMap());
		/* The selection depth drops the bias and the clamp (onGraphicsPipelineConfiguration()). */
		key.add(renderTarget->renderType());

		/* 3. Renderable identity (geometry combination via resource name). */
		if ( this->isRenderableInstanceAvailable() )
		{
			const auto * renderable = this->getRenderable();

			if ( renderable != nullptr )
			{
				key.add(renderable->cacheIdentity());

				/* The wind changes the vertex stage AND adds a descriptor set to the layout, so it
				 * changes the program. The name alone would already separate a tree from anything
				 * else, but a key must state what it depends on rather than rely on that. */
				key.add(renderable->hasVegetationWind());
				key.add(renderable->isVegetationFoliageLayer(this->layerIndex()));
			}

			/* A heightfield surface: another vertex stage and another PerModel layout. */
			key.add(this->isHeightfieldSurfaceEnabled());
			key.add(this->isOceanSurfaceEnabled());

			/* A mesh-shading surface: task + mesh stages and the material set. */
			key.add(this->isMeshShadingSurfaceEnabled());

			/* A pulled-vertex geometry (a path): the ribbon, the view and instance-transforms sets. */
			key.add(this->isPulledVertexGeometry());
		}

		/* 4. Layer index. */
		key.add(this->layerIndex());

		/* 5. Generator flags (instancing, facing camera). */
		key.add(this->flags());

		/* 6. Alpha-tested shadows state and material layout.
		 * NOTE: The material interface is fetched once and reused below (descriptor set
		 * layout, flags) instead of calling needsAlphaTestedShadows() + getMaterialInterface()
		 * repeatedly, which would each re-walk the same renderable/layer lookup. */
		if ( const auto * material = this->getMaterialInterface(); material != nullptr && material->requiresAlphaTestedShadows() )
		{
			key.add(true);

			/* Include material layout signature for alpha-tested shadows. */
			if ( const auto & layout = material->descriptorSetLayout(); layout != nullptr )
			{
				key.add(layout->getHash());
			}

			/* Material codegen flag bits: same layout, structurally different shadow GLSL
			 * (e.g. which alpha source feeds the discard) must not share a cached program. */
			key.add(material->flags());
			key.add(material->codegenIdentity());
		}
		/* 7. A material that displaces the vertices: its set, and the text of its displace(). */
		else if ( material != nullptr && material->displacesVertices() )
		{
			key.add(true);

			if ( const auto & layout = material->descriptorSetLayout(); layout != nullptr )
			{
				key.add(layout->getHash());
			}

			key.add(material->codegenIdentity());
		}

		return key;
	}
}
