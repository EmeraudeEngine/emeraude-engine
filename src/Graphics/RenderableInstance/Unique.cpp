/*
 * src/Graphics/RenderableInstance/Unique.cpp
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

#include "Unique.hpp"

/* STL inclusions. */
#include <cstring>
#include <array>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions. */
#include "Graphics/Renderable/Abstract.hpp"
#include "Graphics/RenderableInstance/Abstract.hpp"
#include "Graphics/Types.hpp"
#include "Graphics/ViewMatricesInterface.hpp"
#include "Math/Matrix.hpp"
#include "Math/Vector.hpp"
#include "Vulkan/CommandBuffer.hpp"
#include "Vulkan/PipelineLayout.hpp"

namespace EmEn::Graphics::RenderableInstance
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Vulkan;

	void
	Unique::pushMatricesForShadowCasting (const RenderPassContext & passContext, const PushConstantContext & pushContext, const CartesianFrame< float > * worldCoordinates) const noexcept
	{
		if ( pushContext.useInstanceTransforms )
		{
			/* A pulled-vertex geometry (a path, the selection depth pass only): the model matrix is the instance's entry in
			 * the instance-transforms SSBO. VP + jitter + frameIndex, the layout of pushMatricesForRendering(); UNJITTERED
			 * (see below), so the jitter is zero. */
			const auto & viewMatrix = passContext.viewMatrices->viewMatrix(passContext.readStateIndex, this->isUsingInfinityView(), 0);
			const auto & projectionMatrix = passContext.viewMatrices->unjitteredProjectionMatrix(passContext.readStateIndex);
			const auto viewProjectionMatrix = projectionMatrix * viewMatrix;

			std::array< float, Matrix4Alignment + 3 > buffer{};
			std::memcpy(buffer.data(), viewProjectionMatrix.data(), MatrixBytes);
			buffer[Matrix4Alignment + 2] = static_cast< float >(this->frameIndexFor(passContext, pushContext));

			vkCmdPushConstants(passContext.commandBuffer->handle(), pushContext.pipelineLayout->handle(), pushContext.stageFlags, 0, MatrixBytes + (3 * sizeof(float)), buffer.data());

			return;
		}

		/* Prepare the model matrix (M). */
		Matrix< 4, float > modelMatrix;

		/* NOTE: If world coordinates are a nullptr, we assume to render the object at the origin. */
		if ( worldCoordinates != nullptr )
		{
			modelMatrix = this->worldModelMatrix(*worldCoordinates, passContext.viewMatrices->position(passContext.readStateIndex));
		}

		this->applyLocalTransformation(modelMatrix, passContext.readStateIndex);

		/* ⚠️ The frame index FOLLOWS the matrix in every branch (offset 64, the member
		 * Saphir::Generator::Abstract::declareMatrixPushConstantBlock() appends to every block): the cutout of an animated
		 * material samples its flipbook in the depth-only pass too. Until 2026-12-24 these two branches pushed the matrix
		 * alone and such a cutout read a frame index nobody had written. A cascade's index comes after it (offset 68) and
		 * is pushed by its pass: these 68 bytes stop before it. */
		std::array< float, Matrix4Alignment + 1 > buffer{};
		buffer[Matrix4Alignment] = static_cast< float >(this->frameIndexFor(passContext, pushContext));

		/* For cubemap/CSM rendering, View/Projection matrices are in UBO indexed by gl_ViewIndex.
		 * We only push the Model matrix. A classic 2D program that reads the view-projection matrix in its view block
		 * (the cutout of a material whose surface reads the world space) takes the same push. */
		if ( passContext.isCubemap || passContext.isCSM || pushContext.useViewBlockViewProjection )
		{
			std::memcpy(buffer.data(), modelMatrix.data(), MatrixBytes);
		}
		else
		{
			/* Classic 2D rendering: compute and push MVP. UNJITTERED: this depth-only pass never jitters — a shadow map's
			 * view has no jitter, and the selection depth pass (Graphics::SelectionDepthTarget) draws through the MAIN
			 * camera's view, whose jitter would make the selection outline tremble. */
			const auto & viewMatrix = passContext.viewMatrices->viewMatrix(passContext.readStateIndex, this->isUsingInfinityView(), 0);
			const auto & projectionMatrix = passContext.viewMatrices->unjitteredProjectionMatrix(passContext.readStateIndex);
			const auto modelViewProjectionMatrix = projectionMatrix * viewMatrix * modelMatrix;

			std::memcpy(buffer.data(), modelViewProjectionMatrix.data(), MatrixBytes);
		}

		vkCmdPushConstants(
			passContext.commandBuffer->handle(),
			pushContext.pipelineLayout->handle(),
			pushContext.stageFlags,
			0,
			MatrixBytes + sizeof(float),
			buffer.data()
		);
	}

	void
	Unique::pushMatricesForRendering (const RenderPassContext & passContext, const PushConstantContext & pushContext, const CartesianFrame< float > * worldCoordinates) const noexcept
	{
		/* InstanceTransforms SSBO paths: the model matrix is read from the per-instance
		 * SSBO entry selected by the firstInstance draw parameter (the slot staged at
		 * Scene::prepareRender()), so its CPU-side computation is skipped entirely.
		 * Classic: push VP + jitter + frameIndex (76 B). Advanced: push V + jitter + frameIndex
		 * (76 B, the projection comes from the view UBO) — this replaces the V+M+frameIndex
		 * fallback (132 B) that violates the 128 B Vulkan minimum guarantee.
		 * The pushed matrices are UNJITTERED: the sub-pixel TAA offset is applied to
		 * gl_Position by the vertex shader from the jitter member, so the velocity clip
		 * positions stay jitter-free. Layout MUST match
		 * Saphir::Generator::Abstract::declareMatrixPushConstantBlock().
		 * NOTE: The generator only sets this flag on non-cubemap programs. */
		if ( pushContext.useInstanceTransforms )
		{
			const auto & viewMatrix = passContext.viewMatrices->viewMatrix(passContext.readStateIndex, this->isUsingInfinityView(), 0);

			std::array< float, Matrix4Alignment + 3 > buffer{};

			if ( pushContext.useAdvancedMatrices )
			{
				std::memcpy(buffer.data(), viewMatrix.data(), MatrixBytes);
			}
			else
			{
				const auto & projectionMatrix = passContext.viewMatrices->unjitteredProjectionMatrix(passContext.readStateIndex);
				const auto viewProjectionMatrix = projectionMatrix * viewMatrix;

				std::memcpy(buffer.data(), viewProjectionMatrix.data(), MatrixBytes);
			}

			const auto & projectionJitter = passContext.viewMatrices->projectionJitter();

			buffer[Matrix4Alignment] = projectionJitter.x();
			buffer[Matrix4Alignment + 1] = projectionJitter.y();
			buffer[Matrix4Alignment + 2] = static_cast< float >(this->frameIndexFor(passContext, pushContext));

			vkCmdPushConstants(passContext.commandBuffer->handle(), pushContext.pipelineLayout->handle(), pushContext.stageFlags, 0, MatrixBytes + (3 * sizeof(float)), buffer.data());

			return;
		}

		/* Prepare the model matrix (M). */
		Matrix< 4, float > modelMatrix;

		/* NOTE: If world coordinates are a nullptr, we assume to render the object at the origin. */
		if ( worldCoordinates != nullptr )
		{
			modelMatrix = this->worldModelMatrix(*worldCoordinates, passContext.viewMatrices->position(passContext.readStateIndex));
		}

		this->applyLocalTransformation(modelMatrix, passContext.readStateIndex);

		const auto handle = passContext.commandBuffer->handle();
		const auto layout = pushContext.pipelineLayout->handle();
		const auto flags = pushContext.stageFlags;
		const auto frameIndex = static_cast< float >(this->frameIndexFor(passContext, pushContext));

		/* For cubemap rendering, View/Projection matrices are in UBO indexed by gl_ViewIndex.
		 * We only push the Model matrix (and optionally normal matrix for lighting). */
		if ( passContext.isCubemap )
		{
			/* Push the model matrix (M) + frameIndex. */
			std::array< float, Matrix4Alignment + 1 > buffer{};
			std::memcpy(buffer.data(), modelMatrix.data(), MatrixBytes);
			buffer[Matrix4Alignment] = frameIndex;

			vkCmdPushConstants(handle, layout, flags, 0, MatrixBytes + sizeof(float), buffer.data());
		}
		else if ( pushContext.useAdvancedMatrices )
		{
			/* Classic 2D with advanced matrices: push View, Model, and frameIndex.
			 * ASSUMED LIMIT: this fallback (reachable only when the scene provides no
			 * InstanceTransforms SSBO) carries NO jitter member — the block is already at 132 B,
			 * above the 128 B Vulkan minimum guarantee, and must not grow. Its projection comes
			 * from the view UBO, which is now always clean, so these renderables are rasterized
			 * unjittered while TAA is active: they simply do not benefit from the temporal AA
			 * (stable, no artifact — their velocity output is zero anyway). */
			const auto & viewMatrix = passContext.viewMatrices->viewMatrix(passContext.readStateIndex, this->isUsingInfinityView(), 0);

			std::array< float, (Matrix4Alignment * 2) + 1 > buffer{};
			std::memcpy(buffer.data(), viewMatrix.data(), MatrixBytes);
			std::memcpy(&buffer[Matrix4Alignment], modelMatrix.data(), MatrixBytes);
			buffer[Matrix4Alignment * 2] = frameIndex;

			vkCmdPushConstants(handle, layout, flags, 0, (MatrixBytes * 2UL) + sizeof(float), buffer.data());
		}
		else
		{
			/* Classic 2D simple: compute and push MVP + frameIndex.
			 * NOTE: projectionMatrix() serves the JITTERED matrix while TAA is active — wanted
			 * here: a CPU-computed MVP is this path's only way to jitter, and it emits no
			 * velocity (no previous-matrix source), so nothing has to undo the offset. */
			const auto & viewMatrix = passContext.viewMatrices->viewMatrix(passContext.readStateIndex, this->isUsingInfinityView(), 0);
			const auto & projectionMatrix = passContext.viewMatrices->projectionMatrix(passContext.readStateIndex);
			const auto modelViewProjectionMatrix = projectionMatrix * viewMatrix * modelMatrix;

			std::array< float, Matrix4Alignment + 1 > buffer{};
			std::memcpy(buffer.data(), modelViewProjectionMatrix.data(), MatrixBytes);
			buffer[Matrix4Alignment] = frameIndex;

			vkCmdPushConstants(handle, layout, flags, 0, MatrixBytes + sizeof(float), buffer.data());
		}
	}

	void
	Unique::bindInstanceModelLayer (const CommandBuffer & commandBuffer, uint32_t layerIndex, uint32_t LODLevel) const noexcept
	{
		/* Bind the geometry VBO and the optional IBO. */
		commandBuffer.bind(*this->renderable()->geometry(LODLevel), layerIndex);
	}
}
