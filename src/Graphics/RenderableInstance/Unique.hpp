/*
 * src/Graphics/RenderableInstance/Unique.hpp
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

/* Project configuration. */
#include "emeraude_export.hpp"

/* STL inclusions. */
#include <cstdint>
#include <memory>

/* Local inclusions for inheritances. */
#include "Abstract.hpp"

/* Forward declarations. */
namespace EmEn::Graphics::Renderable
{
	class Abstract;
}

namespace EmEn::Graphics::RenderableInstance
{
	/**
	 * @brief This is a renderable object that uses an UBO to determine the location of the renderable object.
	 * @extends EmEn::Graphics::RenderableInstance::Abstract It needs the base of a renderable instance.
	 */
	class EMEN_LEAN_API Unique final : public Abstract
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"RenderableInstanceUnique"};

			/**
			 * @brief Constructs a renderable instance.
			 * @param renderable A reference to a smart pointer of a renderable object.
			 * @param flagBits The multiple renderable instance level flags. Default 0.
			 */
			explicit
			Unique (const std::shared_ptr< Renderable::Abstract > & renderable, uint32_t flagBits = 0) noexcept
				: Abstract{renderable, flagBits}
			{

			}

			/** @copydoc EmEn::Graphics::RenderableInstance::Abstract::isModelMatricesCreated() const */
			[[nodiscard]]
			bool
			isModelMatricesCreated () const noexcept override
			{
				return true;
			}

			/** @copydoc EmEn::Graphics::RenderableInstance::Abstract::useModelUniformBufferObject() */
			[[nodiscard]]
			bool
			useModelUniformBufferObject () const noexcept override
			{
				return true;
			}

			/** @copydoc EmEn::Graphics::RenderableInstance::Abstract::useModelVertexBufferObject() */
			[[nodiscard]]
			bool
			useModelVertexBufferObject () const noexcept override
			{
				return false;
			}

		private:

			/**
			 * @brief Push constant strategy for Unique (shadow casting).
			 *
			 * @par Matrix Distribution
			 * | Mode	| Push Constants | UBO Content					|
			 * |---------|----------------|--------------------------------|
			 * | Cubemap | M only		 | VP[6] indexed by gl_ViewIndex  |
			 * | Classic | MVP combined   | -							  |
			 *
			 * @par Rationale
			 * For cubemap shadow maps, each face needs a different View/Projection matrix.
			 * These 6 matrices are stored in a UBO and indexed by gl_ViewIndex in the shader.
			 * We only push the Model matrix via push constants.
			 *
			 * For classic 2D shadow maps, we compute and push the combined MVP matrix
			 * to minimize push constant size.
			 *
			 * @par Frame index
			 * The frame index of the layer's flipbook follows the matrix (offset 64; offset 72, after the jitter, on the instance-transforms
			 * path): the cutout of an
			 * animated material samples it in the depth-only pass too.
			 */
			void pushMatricesForShadowCasting (const RenderPassContext & passContext, const PushConstantContext & pushContext, const Base::Math::CartesianFrame< float > * worldCoordinates) const noexcept override;

			/**
			 * @brief Push constant strategy for Unique (scene rendering).
			 *
			 * @par Matrix Distribution
			 * | Mode			  | Push Constants | UBO Content					|
			 * |-------------------|----------------|--------------------------------|
			 * | Cubemap		   | M only		 | VP[6] indexed by gl_ViewIndex  |
			 * | Advanced/Billboard| V + M		  | -							  |
			 * | Simple			| MVP combined   | -							  |
			 *
			 * @par Mode Selection
			 * - **Cubemap**: Multiview rendering, VP matrices in UBO array
			 * - **Advanced**: Lighting needs world-space positions, requires separate V and M
			 * - **Billboard**: Sprites need V matrix to compute camera-facing orientation
			 * - **Simple**: No lighting, combined MVP minimizes push constant usage
			 *
			 * @par MergePushConstants Optimization
			 * When MergePushConstants is true, V and M are copied to a contiguous buffer
			 * and pushed in a single vkCmdPushConstants call instead of two separate calls.
			 */
			void pushMatricesForRendering (const RenderPassContext & passContext, const PushConstantContext & pushContext, const Base::Math::CartesianFrame< float > * worldCoordinates) const noexcept override;

			/** @copydoc EmEn::Graphics::RenderableInstance::Abstract::instanceCount() */
			[[nodiscard]]
			uint32_t
			instanceCount () const noexcept override
			{
				return 1;
			}

			/** @copydoc EmEn::Graphics::RenderableInstance::Abstract::bindInstanceModelLayer(const Vulkan::CommandBuffer &, uint32_t, uint32_t) const */
			void bindInstanceModelLayer (const Vulkan::CommandBuffer & commandBuffer, uint32_t layerIndex, uint32_t LODLevel) const noexcept override;
	};
}
