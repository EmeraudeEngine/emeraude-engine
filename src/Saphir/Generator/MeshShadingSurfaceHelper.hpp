/*
 * src/Saphir/Generator/MeshShadingSurfaceHelper.hpp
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
#include <string>

/* Forward declarations. */
namespace EmEn
{
	namespace Graphics::Material
	{
		class Interface;
	}

	namespace Saphir
	{
		class MeshShader;
		class TaskShader;

		namespace Generator
		{
			class Abstract;
		}
	}
}

namespace EmEn::Saphir::Generator
{
	/**
	 * @brief Returns the GLSL expression of the InstanceTransforms slot in a mesh-shading surface's stages: the raw
	 * uint bits of the surface view vec4's w (a mesh workgroup has no gl_InstanceIndex).
	 * @return const char * A static string (AbstractVertexStage::setInstanceIndexExpression()).
	 */
	[[nodiscard]]
	const char * meshSurfaceInstanceIndexExpression () noexcept;

	/**
	 * @brief Declares, in a mesh-shading surface's task stage, what its LOCAL-TO-CLIP matrix needs, and returns its GLSL
	 * expression: the same matrix the mesh stage's per-vertex synthesis builds, for the same push-constant layout
	 * (Abstract::declareMatrixPushConstantBlock()).
	 * @note The expression is EMPTY for a multiview target (cubemap, cascaded shadow map): their matrices are indexed
	 * by gl_ViewIndex and a tile would have to be tested against every view, so they are not culled.
	 * @warning Call after the mesh stage is configured (the program's per-vertex queries answer from it) and after
	 * the task stage declared the matrices push-constant block.
	 * @param generator The generator.
	 * @param taskShader The task stage.
	 * @param expression A reference to the returned expression.
	 * @return bool
	 */
	[[nodiscard]]
	bool declareMeshSurfaceCullingMatrix (const Abstract & generator, TaskShader & taskShader, std::string & expression) noexcept;

	/** @brief The task payload variable shared by the two stages of a mesh-shading surface. */
	static constexpr auto MeshSurfacePayload{"msSurface"};

	/**
	 * @brief Writes the task and mesh stages of a MESH-SHADING surface (Graphics::Geometry::MeshShadingSurface).
	 * @note The TASK stage: one workgroup per tile (dispatch = tile counts), which picks the tile's subdivision
	 * from the camera distance — about MeshShadingSurfaceDetail metres of quad per metre of distance, a power of
	 * two up to MeshShadingSurface::MaxTileSubdivision — and launches its meshlets. Beyond the material's
	 * geometry-to-parallax handover the relief is parallax only, so the tile is one flat quad. A tile whose box
	 * (its square, from the ground plane down to the deepest relief) lies entirely outside one side plane of the
	 * clip volume launches nothing (the frustum culling, 2026-09-23).
	 * The MESH stage: one meshlet of at most 8 × 8 quads. An edge shared with a COARSER tile takes that tile's vertices,
	 * and all a vertex reads is a function of its position alone, so the surface is watertight: no crack, no overlap,
	 * nothing to hide. It PROVIDES the vertex attributes (position, flat frame, UV)
	 * to the shared per-vertex synthesis; the depth is the MATERIAL's (Material::Interface::
	 * generateSurfaceDisplacementCode()), the same relief as its parallax.
	 * @warning The matrices push-constant block, holding the two surface vec4, must be declared on BOTH stages
	 * first (Generator::Abstract::declareMatrixPushConstantBlock()).
	 * @param generator The generator (material set, push constants).
	 * @param material The material that owns the relief.
	 * @param taskShader The task stage.
	 * @param meshShader The mesh stage.
	 * @param cullingMatrix The task stage's local-to-clip matrix (declareMeshSurfaceCullingMatrix()), empty for none.
	 * @param pixelsRunSurface Whether the pixels of this program run the surface of the material (a lit pass): the
	 * mesh stage then hands them what the material asks of it (Material::Interface::pixelsReadSurfaceReliefOffset()).
	 * False for a depth-only program (a shadow map).
	 * @return bool
	 */
	[[nodiscard]]
	bool generateMeshShadingSurface (Abstract & generator, const Graphics::Material::Interface & material, TaskShader & taskShader, MeshShader & meshShader, const std::string & cullingMatrix, bool pixelsRunSurface) noexcept;
}
