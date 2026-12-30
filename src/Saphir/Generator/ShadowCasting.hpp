/*
 * src/Saphir/Generator/ShadowCasting.hpp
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

#pragma once

/* STL inclusions. */
#include <cstdint>
#include <memory>
#include <string>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for inheritances. */
#include "Abstract.hpp"

/* Local inclusions for usages. */
#include "Graphics/Renderable/Abstract.hpp"
#include "Graphics/RenderableInstance/Abstract.hpp"
#include "Saphir/Generator/ProgramKey.hpp"

/* Forward declarations. */
namespace EmEn::Graphics::RenderTarget
{
	class Abstract;
}

namespace EmEn::Saphir
{
	class Program;
}

namespace EmEn::Saphir::Generator
{
	/**
	 * @brief The shadow shader generator. This will build the stack of shaders requested to render shadows in a scene.
	 * @extends EmEn::Saphir::Generator::Abstract This is a shader generator.
	 */
	class ShadowCasting final : public Abstract
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"ShadowCasting"};

			/** @brief The slope factor of the depth bias every shadow map is drawn with: what the map moves away, in texels along the slope of the caster. */
			static constexpr auto DepthBiasSlopeFactor{3.5F};

			/** 
			 * @brief Constructs a shadow shader generator.
			 * @param renderTarget A reference to the render target smart pointer.
			 * @param renderableInstance A reference to the renderable instance.
			 * @param layerIndex The renderable instance layer index.
			 */
			ShadowCasting (const std::shared_ptr< const Graphics::RenderTarget::Abstract > & renderTarget, const std::shared_ptr< const Graphics::RenderableInstance::Abstract > & renderableInstance, uint32_t layerIndex) noexcept
				: Abstract{ClassId, renderTarget, renderableInstance, layerIndex}
			{
				if ( renderableInstance->useModelVertexBufferObject() )
				{
					this->enableFlag(IsInstancingEnabled);
				}

				if ( renderableInstance->renderable()->isSprite() )
				{
					this->enableFlag(IsRenderableFacingCamera);

					if ( renderableInstance->renderable()->isUprightSprite() )
					{
						this->enableFlag(IsRenderableUpright);
					}
				}
			}

			/** @copydoc EmEn::Saphir::Generator::Abstract::computeProgramCacheKey() */
			[[nodiscard]]
			ProgramKey computeProgramCacheKey () const noexcept override;

			/** @copydoc EmEn::Saphir::Generator::Abstract::generatorClassId() */
			[[nodiscard]]
			const char *
			generatorClassId () const noexcept override
			{
				return ClassId;
			}

		private:

			/** @copydoc EmEn::Saphir::Generator::Abstract::prepareUniformSets() */
			void prepareUniformSets (SetIndexes & setIndexes) noexcept override;

			/** @copydoc EmEn::Saphir::Generator::Abstract::onGenerateShadersCode() */
			[[nodiscard]]
			bool onGenerateShadersCode (Program & program) noexcept override;

			/** @copydoc EmEn::Saphir::Generator::Abstract::onCreateDataLayouts() */
			[[nodiscard]]
			bool onCreateDataLayouts (Graphics::Renderer & renderer, const SetIndexes & setIndexes, Base::StaticVector< std::shared_ptr< Vulkan::DescriptorSetLayout >, 6 > & descriptorSetLayouts, Base::StaticVector< VkPushConstantRange, 4 > & pushConstantRanges) noexcept override;

			/** @copydoc EmEn::Saphir::Generator::Abstract::onGraphicsPipelineConfiguration() */
			[[nodiscard]]
			bool onGraphicsPipelineConfiguration (const Program & program, Vulkan::GraphicsPipeline & graphicsPipeline) noexcept override;

			/**
			 * @brief Checks if the material requires alpha-tested shadows.
			 * @return bool
			 */
			[[nodiscard]]
			bool needsAlphaTestedShadows () const noexcept;

			/**
			 * @brief Checks if the geometry is pulled by the vertex stage (a path, Geometry::PulledVertexResource): no
			 * vertex buffer, the ribbon is built from the path SSBOs of the instance-transforms set.
			 * @note Drawn by the SELECTION depth pass only (a path casts no shadow): the view UBO, the instance-transforms
			 * set and the material set join the layout, and the model matrix comes from the instance's entry.
			 * @return bool
			 */
			[[nodiscard]]
			bool isPulledVertexGeometry () const noexcept;

			/**
			 * @brief Checks if this classic 2D depth program pushes its model matrix alone and reads the view-projection
			 * matrix in the view's block, as a cubemap and a cascaded shadow map do.
			 * @note For a cutout whose surface reads the world space (Material::Interface::shadowPassReadsWorldSpace()),
			 * drawn through a unique instance on the pushed-matrix path: the classic model-view-projection push holds no
			 * model matrix. Every other 2D depth program keeps its layout. Never with the infinity view (the block holds the
			 * regular view), an instanced renderable (the model matrix is a vertex attribute), a pulled-vertex geometry
			 * (the instance-transforms entry) nor a mesh-shading surface.
			 * @return bool
			 */
			[[nodiscard]]
			bool readsViewProjectionFromViewBlock () const noexcept;

			/**
			 * @brief Returns whether the material of the layer displaces the vertices this program draws: the shadow map
			 * must hold the displaced surface (Material::Interface::displacesVertices()).
			 * @note The program then holds the material's set, and a model matrix its vertex stage can read.
			 * @return bool
			 */
			[[nodiscard]]
			bool materialDisplacesVertices () const noexcept;

			/**
			 * @brief Returns whether this program draws a mesh-shading surface whose material lays its relief by the
			 * world (Material::Interface::surfaceReliefReadsWorld()).
			 * @note The program then holds the transforms of the scene and the block of the view for its mesh stage.
			 * @return bool
			 */
			[[nodiscard]]
			bool reliefReadsWorld () const noexcept;

			/**
			 * @brief Generates the vertex shader stage of the graphics pipeline.
			 * @note For cubemap shadow maps, the vertex shader uses multiview rendering with gl_ViewIndex
			 *	   to select the correct view matrix from the UBO, instead of using a geometry shader.
			 * @param program A reference to the program being constructed.
			 * @param needsAlphaTest Whether alpha testing is needed for shadows.
			 * @return bool
			 */
			[[nodiscard]]
			bool generateVertexShader (Program & program, bool needsAlphaTest) noexcept;

			/**
			 * @brief Generates the task + mesh stages of a mesh-shading surface's shadow (isMeshShadingSurfaceEnabled()).
			 * @param program A reference to the program.
			 * @param needsAlphaTest Whether the material needs alpha-tested shadows.
			 * @return bool
			 */
			[[nodiscard]]
			bool generateMeshShadingStages (Program & program, bool needsAlphaTest) noexcept;

			/**
			 * @brief Generates the fragment shader stage of the graphics pipeline.
			 * @note Used for cubemap shadow maps (linear depth) and/or alpha-tested shadows.
			 * @param program A reference to the program being constructed.
			 * @param needsAlphaTest Whether alpha testing is needed for shadows.
			 * @return bool
			 */
			[[nodiscard]]
			bool generateFragmentShader (Program & program, bool needsAlphaTest) noexcept;
	};
}
