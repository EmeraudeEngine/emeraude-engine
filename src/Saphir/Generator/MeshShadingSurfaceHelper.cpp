/*
 * src/Saphir/Generator/MeshShadingSurfaceHelper.cpp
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

#include "MeshShadingSurfaceHelper.hpp"

/* STL inclusions. */
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <utility>

/* Local inclusions. */
#include "Abstract.hpp"
#include "BlobTrait.hpp"
#include "Graphics/Geometry/HeightfieldSurface.hpp"
#include "Graphics/Geometry/MeshShadingSurface.hpp"
#include "Graphics/Material/Interface.hpp"
#include "Graphics/PerceptualQualityFactor.hpp"
#include "Graphics/RenderTarget/Abstract.hpp"
#include "Graphics/Types.hpp"
#include "HeightfieldSurfaceHelper.hpp"
#include "Saphir/Code.hpp"
#include "Saphir/Declaration/Function.hpp"
#include "Saphir/Declaration/StageOutput.hpp"
#include "Saphir/Keys.hpp"
#include "Saphir/MeshShader.hpp"
#include "Saphir/Program.hpp"
#include "Saphir/SetIndexes.hpp"
#include "Saphir/TaskShader.hpp"
#include "Tracer.hpp"

namespace EmEn::Saphir::Generator
{
	using namespace Keys;
	using Graphics::Geometry::MeshShadingSurface;

	namespace
	{
		constexpr auto TracerTag{"MeshShadingSurface"};

		/* What the displacement code of a material may name (Material::SurfaceDisplacementVariables). */
		constexpr auto WorldPositionName{"msWorldPosition"};
		constexpr auto WorldNormalName{"msWorldNormal"};
		constexpr auto MasksName{"msMasks"};

		/**
		 * @brief Gives the expression of the model matrix as the MESH stage of a surface reaches it.
		 * @note The entry of the instance in the transforms of the scene where the program holds that set (every lit
		 * pass; a shadow map whose generator enabled it for a relief which reads the world), else the pushed matrix of a
		 * program with the advanced matrices.
		 * @param generator The generator.
		 * @param meshShader The mesh stage.
		 * @param expression Receives the expression.
		 * @return bool False when the program gives the stage no model matrix, or when a declaration is refused.
		 */
		[[nodiscard]]
		bool
		meshSurfaceModelMatrix (const Abstract & generator, MeshShader & meshShader, std::string & expression) noexcept
		{
			const auto & program = *generator.shaderProgram();
			const bool declared = program.wasInstanceTransformsEnabled();

			if ( declared || program.setIndexes().isSetEnabled(SetType::PerSceneTransforms) )
			{
				/* NOTE: A stage with the instance transforms declared the block when it was configured. */
				if ( !declared && !generator.declareInstanceTransformsBlock(meshShader) )
				{
					return false;
				}

				expression = std::string{"ubInstanceTransforms.instanceMatrices["} + meshSurfaceInstanceIndexExpression() + " * 2]";

				return true;
			}

			if ( program.wasAdvancedMatricesEnabled() )
			{
				expression = MatrixPC(PushConstant::Component::ModelMatrix);

				return true;
			}

			return false;
		}

		/**
		 * @brief The payload both stages declare, verbatim.
		 * @return std::string
		 */
		std::string
		payloadDeclaration ()
		{
			return std::string{
				"struct MeshSurfaceTile" "\n"
				"{" "\n"
				"\t" "vec2 origin;" "\n"
				"\t" "float quadSize;" "\n"
				"\t" "uint meshletsPerSide;" "\n"
				"\t" "uint quadsPerMeshlet;" "\n"
				"\t" "uint edgeStrides;" "\n"
				"};" "\n"
				"taskPayloadSharedEXT MeshSurfaceTile "} + MeshSurfacePayload + ";";
		}

		/**
		 * @brief What the two stages of a surface share of the relief of its material.
		 */
		struct SurfaceRelief
		{
			/** The code which gives a vertex its depth, "msDepth". */
			std::string displacement;
			/** What bounds the relief, as the task stage reads it. */
			Graphics::Material::SurfaceReliefBounds bounds;
			/** The model matrix as the mesh stage reaches it, empty when nothing reads the world. */
			std::string modelMatrix;
			/** The material displaces the surface. */
			bool hasRelief{false};
			/** The displacement, or the pixels behind it, read the place of a vertex in the world. */
			bool readsWorld{false};
			/** The displacement reads the masks of the surface. */
			bool readsMasks{false};
		};

		/**
		 * @brief Asks the material for its relief and declares in both stages what it reads.
		 * @param generator The generator.
		 * @param material The material of the surface.
		 * @param taskShader The task stage.
		 * @param meshShader The mesh stage.
		 * @param pixelsRunSurface Whether the pixels of this program run the surface of the material.
		 * @param relief Receives the relief.
		 * @return bool False when a declaration is refused, or when the program cannot give the relief what it reads.
		 */
		[[nodiscard]]
		bool
		prepareSurfaceRelief (Abstract & generator, const Graphics::Material::Interface & material, TaskShader & taskShader, MeshShader & meshShader, bool pixelsRunSurface, SurfaceRelief & relief) noexcept
		{
			const std::string grid{MatrixPC(PushConstant::Component::MeshSurfaceGrid)};
			const bool heightfieldBase = generator.isHeightfieldSurfaceEnabled();

			/* The material's relief. ⚠️ Without one, nothing of the material is read: only a material with a relief gives its
			 * bounds and its descriptor set to the task stage (Material::ShaderResource has neither; found on the `terrain`
			 * demo, 2026-12-24). The surface is then its base alone: one quad per tile. */
			std::string displacement;

			const bool hasRelief = material.generateSurfaceDisplacementCode(generator, meshShader, {
				.uv = "msUV",
				.uvStep = "msUVStep",
				.metresPerUV = "msMetresPerUV",
				.geometryShare = "msGeometryShare(msDistance)",
				.worldPosition = WorldPositionName,
				.worldNormal = WorldNormalName,
				.spacing = "msSpacing",
				.masks = MasksName,
				.depth = "msDepth"
			}, displacement);

			/* What bounds the relief, as each stage reads it: the same expressions, each stage declaring what they read. */
			Graphics::Material::SurfaceReliefBounds bounds;

			if ( !hasRelief )
			{
				displacement = "const float msDepth = 0.0;";
			}
			else
			{
				const auto metresPerUV = "(1.0 / " + grid + ".w)";
				Graphics::Material::SurfaceReliefBounds meshBounds;

				if ( !material.generateSurfaceReliefBoundsCode(generator, taskShader, metresPerUV, bounds) || !material.generateSurfaceReliefBoundsCode(generator, meshShader, metresPerUV, meshBounds) )
				{
					TraceError{TracerTag} << "The material '" << material.name() << "' displaces a mesh-shading surface without bounding its relief !";

					return false;
				}
			}

			/* What a material may read of the place of a vertex in the world (a relief laid by rules: the altitude, the
			 * slope, a noise, the masks of the surface): defined only for a code which names them. */
			/* The pixels of a material which reads the world at the place BEFORE the relief are handed how far it moved
			 * them (Material::SurfaceReliefOffsetVarying): the model matrix is then needed too. */
			const bool handsOffset = hasRelief && pixelsRunSurface && material.pixelsReadSurfaceReliefOffset();
			const bool readsWorld = handsOffset || displacement.find(WorldPositionName) != std::string::npos || displacement.find(WorldNormalName) != std::string::npos;
			const bool readsMasks = displacement.find(MasksName) != std::string::npos;
			std::string modelMatrix;

			if ( readsWorld && !meshSurfaceModelMatrix(generator, meshShader, modelMatrix) )
			{
				TraceError{TracerTag} << "The relief of the material '" << material.name() << "' reads the world, and this program gives the mesh stage no model matrix !";

				return false;
			}

			if ( handsOffset )
			{
				if ( !meshShader.declare(Declaration::StageOutput{generator.getNextShaderVariableLocation(), GLSL::FloatVector3, Graphics::Material::SurfaceReliefOffsetVarying, GLSL::Smooth}) )
				{
					return false;
				}

				/* The vertex went down its normal by msDepth: the way back, in the world. */
				Code{meshShader, Location::Output} <<
					Graphics::Material::SurfaceReliefOffsetVarying << " = mat3(" << modelMatrix << ") * (" << ( heightfieldBase ? "msBaseNormal" : "vec3(0.0, 1.0, 0.0)" ) << " * msDepth);";
			}

			if ( readsMasks && heightfieldBase && !declareHeightfieldVertexMasks(meshShader, generator.shaderProgram()->setIndexes().set(SetType::PerModel)) )
			{
				return false;
			}

			relief.displacement = std::move(displacement);
			relief.bounds = std::move(bounds);
			relief.modelMatrix = std::move(modelMatrix);
			relief.hasRelief = hasRelief;
			relief.readsWorld = readsWorld;
			relief.readsMasks = readsMasks;

			return true;
		}

		/**
		 * @brief Declares the functions which give a tile its subdivision: the task stage's, and what the mesh stage
		 * shares of them.
		 * @note A tile's subdivision is a pure function of its box and the camera: a tile evaluates its four NEIGHBOURS
		 * with the same functions, and welds the edge it shares with a COARSER one onto that one's lattice. Everything
		 * else a vertex reads (base, normal, relief, height map level) is a function of its position alone: two tiles
		 * compute the same bits for the vertices they share, corners included, and the surface has no crack and no
		 * overlap.
		 * @param taskShader The task stage.
		 * @param meshShader The mesh stage.
		 * @param surfaceRelief The relief of the material.
		 * @param heightfieldBase Whether the tiles stand on a terrain.
		 * @return bool False when a declaration is refused.
		 */
		[[nodiscard]]
		bool
		declareTileFunctions (TaskShader & taskShader, MeshShader & meshShader, const SurfaceRelief & surfaceRelief, bool heightfieldBase) noexcept
		{
			const std::string grid{MatrixPC(PushConstant::Component::MeshSurfaceGrid)};
			const std::string view{MatrixPC(PushConstant::Component::MeshSurfaceView)};
			const std::string relief{MatrixPC(PushConstant::Component::MeshSurfaceRelief)};
			const auto maxSubdivision = std::to_string(MeshShadingSurface::MaxTileSubdivision);
			const bool hasRelief = surfaceRelief.hasRelief;
			const auto & bounds = surfaceRelief.bounds;

			/* The tile's base height range (x = bottom, y = top): the flat plane y = 0, or the terrain cell's four lattice
			 * heights (the drawn surface is planar between them, its extremes are at the corners). */
			Declaration::Function heightRange{"msTileHeightRange", GLSL::FloatVector2};
			heightRange.addInParameter(GLSL::FloatVector2, "origin");

			if ( heightfieldBase )
			{
				Code{heightRange, Location::Output} <<
					"const float h00 = hfHeight(origin, 0);" << Line::End <<
					"const float h10 = hfHeight(origin + vec2(" << grid << ".z, 0.0), 0);" << Line::End <<
					"const float h01 = hfHeight(origin + vec2(0.0, " << grid << ".z), 0);" << Line::End <<
					"const float h11 = hfHeight(origin + vec2(" << grid << ".z), 0);" << Line::End <<
					"return vec2(min(min(h00, h10), min(h01, h11)), max(max(h00, h10), max(h01, h11)));";
			}
			else
			{
				Code{heightRange, Location::Output} << "return vec2(0.0);";
			}

			/* The distance from the camera to the nearest point of the tile's box. */
			Declaration::Function distance{"msTileDistance", GLSL::Float};
			distance.addInParameter(GLSL::FloatVector2, "origin");
			distance.addInParameter(GLSL::FloatVector2, "range");
			Code{distance, Location::Output} <<
				"const vec2 nearest = clamp(" << view << ".xz, origin, origin + vec2(" << grid << ".z));" << Line::End <<
				"return length(vec3(nearest.x, clamp(" << view << ".y, range.x, range.y), nearest.y) - " << view << ".xyz);";

			/* Geometry share of the relief at a distance: 1 − smoothstep over a band, 0 without a relief. A terrain is pushed
			 * the band of its view (Graphics::reliefBand(), none = no geometry); a flat grid reads its material's, 1 without. */
			Declaration::Function share{"msGeometryShare", GLSL::Float};
			share.addInParameter(GLSL::Float, "tileDistance");

			if ( hasRelief && heightfieldBase )
			{
				Code{share, Location::Output} <<
					"return " << relief << ".y > 0.0 ? 1.0 - smoothstep(" << relief << ".x, " << relief << ".y, tileDistance) : 0.0;";
			}
			else if ( hasRelief && !bounds.handover.empty() )
			{
				const auto & handover = bounds.handover;

				Code{share, Location::Output} <<
					"return " << handover << ".y > " << handover << ".x ? 1.0 - smoothstep(" << handover << ".x, " << handover << ".y, tileDistance) : 1.0;";
			}
			else if ( hasRelief )
			{
				/* A material without a band: nothing takes its relief over, it is geometry at every distance. */
				Code{share, Location::Output} << "return 1.0;";
			}
			else
			{
				Code{share, Location::Output} << "return 0.0;";
			}

			/* The side of a quad asked for at a distance: in proportion to it, then longer still past the foreground while the
			 * picture moves (relief.w, Graphics::distanceHardening()). The curve of Graphics::distanceDetailShare(). */
			Declaration::Function targetQuad{"msTargetQuad", GLSL::Float};
			targetQuad.addInParameter(GLSL::Float, "quadDistance");
			Code{targetQuad, Location::Output} <<
				"const float reached = max(quadDistance, 0.05);" << Line::End <<
				"const float hardening = " << relief << ".w > 0.0 ? pow(max(reached / float(" << Graphics::ForegroundDistance << "), 1.0), " << relief << ".w) : 1.0;" << Line::End <<
				"return reached * " << relief << ".z * hardening;";

			if ( !taskShader.declare(targetQuad) || !meshShader.declare(targetQuad) )
			{
				return false;
			}

			/* Quads per tile side at a distance: a power of two, one beyond the handover band. */
			Declaration::Function subdivision{"msTileSubdivision", GLSL::UnsignedInteger};
			subdivision.addInParameter(GLSL::Float, "tileDistance");
			Code{subdivision, Location::Output} <<
				"if ( msGeometryShare(tileDistance) <= 0.0 ) { return 1u; }" << Line::End <<
				"const float targetQuad = msTargetQuad(tileDistance);" << Line::End <<
				"return uint(clamp(exp2(ceil(log2(" << grid << ".z / targetQuad))), 1.0, " << maxSubdivision << ".0));";

			/* The subdivision of the tile at an origin (a neighbour). */
			Declaration::Function neighbour{"msNeighbourSubdivision", GLSL::UnsignedInteger};
			neighbour.addInParameter(GLSL::FloatVector2, "origin");
			Code{neighbour, Location::Output} <<
				"return msTileSubdivision(msTileDistance(origin, msTileHeightRange(origin)));";

			if ( !taskShader.declare(heightRange) || !taskShader.declare(distance) || !taskShader.declare(share) || !taskShader.declare(subdivision) || !taskShader.declare(neighbour) )
			{
				return false;
			}

			/* The vertices ask for their own share (the material's displacement). */
			if ( hasRelief && !meshShader.declare(share) )
			{
				return false;
			}

			return true;
		}

		/**
		 * @brief Writes the body of the task stage: one workgroup per tile.
		 * @param taskShader The task stage.
		 * @param cullingMatrix The matrix a tile is culled with, empty for no culling.
		 * @param reliefDepth The expression of the deepest relief, in the unit of the grid.
		 */
		void
		writeTaskBody (TaskShader & taskShader, const std::string & cullingMatrix, const std::string & reliefDepth) noexcept
		{
			const std::string grid{MatrixPC(PushConstant::Component::MeshSurfaceGrid)};
			const std::string tile{MeshSurfacePayload};
			const auto meshletQuads = std::to_string(MeshShadingSurface::MeshletQuads);

			Code{taskShader} <<
				"const vec2 tileOrigin = " << grid << ".xy + vec2(gl_WorkGroupID.xy) * " << grid << ".z;" << Line::End <<
				"const vec2 tileRange = msTileHeightRange(tileOrigin);" << Line::End <<
				"const float tileBottom = tileRange.x;" << Line::End <<
				"const float tileTop = tileRange.y;" << Line::End;

			/* Frustum culling: the tile's box, from its base surface down to the deepest relief, against the four side
			 * planes and the w > 0 half-space of the clip volume. Never the near and far planes: the depth convention
			 * and the shadow pass's depth clamp make them unreliable, and they cut little on a ground. A tile is kept
			 * unless ALL its corners are out on the SAME side: conservative, a kept tile may still be invisible.
			 * ⚠️ A culled tile still reaches the ONE EmitMeshTasksEXT at the end, with a zero count: no early exit in a
			 * branch, which the specification allows but leaves the whole workgroup's termination to the driver. */
			Code{taskShader} << "bool tileCulled = false;" << Line::End;

			if ( !cullingMatrix.empty() )
			{
				Code{taskShader} <<
					"{" << Line::End <<
					"	const mat4 cullMatrix = " << cullingMatrix << ";" << Line::End <<
					"	const float tileDepth = " << reliefDepth << ";" << Line::End <<
					"	uint outside = 0x1Fu;" << Line::End <<
					"	for ( uint corner = 0u; corner < 8u; ++corner ) {" << Line::End <<
					"		const vec3 p = vec3(tileOrigin.x + ((corner & 1u) != 0u ? " << grid << ".z : 0.0), (corner & 4u) != 0u ? tileBottom - tileDepth : tileTop, tileOrigin.y + ((corner & 2u) != 0u ? " << grid << ".z : 0.0));" << Line::End <<
					"		const vec4 c = cullMatrix * vec4(p, 1.0);" << Line::End <<
					"		outside &= (c.x < -c.w ? 1u : 0u) | (c.x > c.w ? 2u : 0u) | (c.y < -c.w ? 4u : 0u) | (c.y > c.w ? 8u : 0u) | (c.w <= 0.0 ? 16u : 0u);" << Line::End <<
					"	}" << Line::End <<
					"	tileCulled = outside != 0u;" << Line::End <<
					"}" << Line::End;
			}

			Code{taskShader} <<
				"const float tileDistance = msTileDistance(tileOrigin, tileRange);" << Line::End <<
				"const uint subdivision = msTileSubdivision(tileDistance);" << Line::End <<
				"const uint quadsPerMeshlet = min(subdivision, " << meshletQuads << "u);" << Line::End <<
				"const uint meshletsPerSide = subdivision / quadsPerMeshlet;" << Line::End <<
				"if ( gl_LocalInvocationIndex == 0u ) {" << Line::End <<
				"	/* One byte per edge (W, E, N, S): how many of this tile's quads one quad of the neighbour spans, 1 when it is as fine or finer. */" << Line::End <<
				"	uint edgeStrides = 0x01010101u;" << Line::End <<
				"	if ( !tileCulled && subdivision > 1u ) {" << Line::End <<
				"		const float g = " << grid << ".z;" << Line::End <<
				"		edgeStrides = subdivision / min(msNeighbourSubdivision(tileOrigin - vec2(g, 0.0)), subdivision);" << Line::End <<
				"		edgeStrides |= (subdivision / min(msNeighbourSubdivision(tileOrigin + vec2(g, 0.0)), subdivision)) << 8u;" << Line::End <<
				"		edgeStrides |= (subdivision / min(msNeighbourSubdivision(tileOrigin - vec2(0.0, g)), subdivision)) << 16u;" << Line::End <<
				"		edgeStrides |= (subdivision / min(msNeighbourSubdivision(tileOrigin + vec2(0.0, g)), subdivision)) << 24u;" << Line::End <<
				"	}" << Line::End <<
				"	" << tile << ".origin = tileOrigin;" << Line::End <<
				"	" << tile << ".quadSize = " << grid << ".z / float(subdivision);" << Line::End <<
				"	" << tile << ".meshletsPerSide = meshletsPerSide;" << Line::End <<
				"	" << tile << ".quadsPerMeshlet = quadsPerMeshlet;" << Line::End <<
				"	" << tile << ".edgeStrides = edgeStrides;" << Line::End <<
				"}" << Line::End <<
				"barrier();" << Line::End <<
				"EmitMeshTasksEXT(tileCulled ? 0u : meshletsPerSide * meshletsPerSide, 1u, 1u);";
		}

		/**
		 * @brief Declares the functions a vertex of the mesh stage calls.
		 * @param meshShader The mesh stage.
		 * @param heightfieldBase Whether the tiles stand on a terrain.
		 * @return bool False when a declaration is refused.
		 */
		[[nodiscard]]
		bool
		declareVertexFunctions (MeshShader & meshShader, bool heightfieldBase) noexcept
		{
			const std::string grid{MatrixPC(PushConstant::Component::MeshSurfaceGrid)};
			const auto maxSubdivision = std::to_string(MeshShadingSurface::MaxTileSubdivision);

			/* The spacing of the vertices around a point, in metres: the target quad there, never the tile's own quad (two tiles
			 * would read two levels of the height map on the edge they share). */
			Declaration::Function spacing{"msVertexSpacing", GLSL::Float};
			spacing.addInParameter(GLSL::Float, "vertexDistance");
			Code{spacing, Location::Output} << "return max(msTargetQuad(vertexDistance), " << grid << ".z / " << maxSubdivision << ".0);";

			if ( !meshShader.declare(spacing) )
			{
				return false;
			}

			/* The terrain's surface between lattice points, EXACTLY as the CDLOD patch and the ray-tracing proxy draw it:
			 * two planar triangles per cell, split along (x, z)–(x + 1, z + 1). A bilinear read would part from both by up
			 * to |h00 + h11 − h10 − h01| / 4 — metres on a rough relief, and a traced surface above the drawn one
			 * blackens the ray-traced effects (docs/caution-points.md § CDLOD terrain). */
			if ( heightfieldBase )
			{
				Declaration::Function baseHeight{"msBaseHeight", GLSL::Float};
				baseHeight.addInParameter(GLSL::FloatVector2, "xz");
				Code{baseHeight, Location::Output} <<
					"const float cell = hfSurface.grid.x;" << Line::End <<
					"const vec2 lattice = floor(xz / cell);" << Line::End <<
					"const vec2 f = (xz / cell) - lattice;" << Line::End <<
					"const vec2 corner = lattice * cell;" << Line::End <<
					"const float h00 = hfHeight(corner, 0);" << Line::End <<
					"const float h11 = hfHeight(corner + vec2(cell), 0);" << Line::End <<
					"if ( f.x >= f.y ) { const float h10 = hfHeight(corner + vec2(cell, 0.0), 0); return h00 + f.x * (h10 - h00) + f.y * (h11 - h10); }" << Line::End <<
					"const float h01 = hfHeight(corner + vec2(0.0, cell), 0);" << Line::End <<
					"return h00 + f.y * (h01 - h00) + f.x * (h11 - h01);";

				if ( !meshShader.declare(baseHeight) )
				{
					return false;
				}
			}

			return true;
		}

		/**
		 * @brief Writes what gives a vertex of the mesh stage its attributes.
		 * @param surfaceRelief The relief of the material.
		 * @param heightfieldBase Whether the tiles stand on a terrain.
		 * @return std::string
		 */
		[[nodiscard]]
		std::string
		vertexPrologue (const SurfaceRelief & surfaceRelief, bool heightfieldBase) noexcept
		{
			const std::string grid{MatrixPC(PushConstant::Component::MeshSurfaceGrid)};
			const std::string view{MatrixPC(PushConstant::Component::MeshSurfaceView)};
			const std::string tile{MeshSurfacePayload};
			const auto & displacement = surfaceRelief.displacement;
			const auto & modelMatrix = surfaceRelief.modelMatrix;
			const bool readsWorld = surfaceRelief.readsWorld;
			const bool readsMasks = surfaceRelief.readsMasks;

			std::stringstream prologue;
			prologue <<
				"\t" "const uint q = " << tile << ".quadsPerMeshlet;" "\n"
				"\t" "const uint mx = gl_WorkGroupID.x % " << tile << ".meshletsPerSide;" "\n"
				"\t" "const uint mz = gl_WorkGroupID.x / " << tile << ".meshletsPerSide;" "\n"
				"\t" "uvec2 node = uvec2(mx, mz) * q + uvec2(" << MeshShader::VertexIndex << " % (q + 1u), " << MeshShader::VertexIndex << " / (q + 1u));" "\n"
				"\t" "/* An edge shared with a coarser tile takes that tile's vertices: the ones between fall on the previous one. */" "\n"
				"\t" "const uint last = " << tile << ".meshletsPerSide * q;" "\n"
				"\t" "if ( node.x == 0u || node.x == last ) { const uint stride = (" << tile << ".edgeStrides >> (node.x == 0u ? 0u : 8u)) & 0xFFu; node.y -= node.y % stride; }" "\n"
				"\t" "if ( node.y == 0u || node.y == last ) { const uint stride = (" << tile << ".edgeStrides >> (node.y == 0u ? 16u : 24u)) & 0xFFu; node.x -= node.x % stride; }" "\n"
				"\t" "const vec2 msXZ = " << tile << ".origin + vec2(node) * " << tile << ".quadSize;" "\n";

			if ( heightfieldBase )
			{
				/* On the terrain: the CDLOD's own UV (hfSurface.textureCoordinates: U, V per metre and at the origin) so the
				 * texture does not jump at the window's border, the relief pushed along the terrain's normal, and the
				 * CDLOD's frame (T = dP/du along +X, B = N × T). `hfPosition` feeds the per-pixel frame outputs. */
				prologue <<
					"\t" "const float msBase = msBaseHeight(msXZ);" "\n"
					"\t" "const vec3 msBaseNormal = normalize(hfNormalAt(msXZ, 0));" "\n"
					"\t" "const vec2 msUV = (msXZ * hfSurface.textureCoordinates.xy) + hfSurface.textureCoordinates.zw;" "\n"
					"\t" "const float msMetresPerUV = 1.0 / hfSurface.textureCoordinates.x;" "\n"
					"\t" "const float msDistance = length(vec3(msXZ.x, msBase, msXZ.y) - " << view << ".xyz);" "\n"
					"\t" "const float msSpacing = msVertexSpacing(msDistance);" "\n"
					"\t" "const float msUVStep = msSpacing * hfSurface.textureCoordinates.x;" "\n";

				if ( readsWorld )
				{
					prologue <<
						"\t" "const vec3 " << WorldPositionName << " = (" << modelMatrix << " * vec4(msXZ.x, msBase, msXZ.y, 1.0)).xyz;" "\n"
						"\t" "const vec3 " << WorldNormalName << " = normalize(mat3(" << modelMatrix << ") * msBaseNormal);" "\n";
				}

				if ( readsMasks )
				{
					prologue << "\t" "const vec4 " << MasksName << " = " << Graphics::Geometry::HeightfieldSurface::VertexMasksFunctionName << "(msXZ, msSpacing);" "\n";
				}

				prologue <<
					"\t" << displacement << "\n"
					"\t" "const vec3 hfPosition = vec3(msXZ.x, msBase, msXZ.y);" "\n"
					"\t" "const vec3 " << Attribute::Position << " = hfPosition - (msBaseNormal * msDepth);" "\n"
					"\t" "const vec3 " << Attribute::Normal << " = msBaseNormal;" "\n"
					"\t" "const vec3 " << Attribute::Tangent << " = normalize(vec3(msBaseNormal.y, -msBaseNormal.x, 0.0));" "\n"
					"\t" "const vec3 " << Attribute::Binormal << " = cross(msBaseNormal, " << Attribute::Tangent << ");" "\n"
					"\t" "const vec2 " << Attribute::Primary2DTextureCoordinates << " = msUV;" "\n";
			}
			else
			{
				prologue <<
					"\t" "/* The flat grid's own UV and frame (VertexGridResource): u along +X, v along +Z, T = +X, N = +Y, B = N × T = −Z. */" "\n"
					"\t" "const vec2 msUV = (msXZ - " << grid << ".xy) * " << grid << ".w;" "\n"
					"\t" "const float msMetresPerUV = 1.0 / " << grid << ".w;" "\n"
					"\t" "const float msDistance = length(vec3(msXZ.x, 0.0, msXZ.y) - " << view << ".xyz);" "\n"
					"\t" "const float msSpacing = msVertexSpacing(msDistance);" "\n"
					"\t" "const float msUVStep = msSpacing * " << grid << ".w;" "\n";

				if ( readsWorld )
				{
					prologue <<
						"\t" "const vec3 " << WorldPositionName << " = (" << modelMatrix << " * vec4(msXZ.x, 0.0, msXZ.y, 1.0)).xyz;" "\n"
						"\t" "const vec3 " << WorldNormalName << " = normalize(mat3(" << modelMatrix << ") * vec3(0.0, 1.0, 0.0));" "\n";
				}

				if ( readsMasks )
				{
					/* A flat grid paints nothing. */
					prologue << "\t" "const vec4 " << MasksName << " = vec4(0.0);" "\n";
				}

				prologue <<
					"\t" << displacement << "\n"
					"\t" "const vec3 " << Attribute::Position << " = vec3(msXZ.x, -msDepth, msXZ.y);" "\n"
					"\t" "const vec3 " << Attribute::Normal << " = vec3(0.0, 1.0, 0.0);" "\n"
					"\t" "const vec3 " << Attribute::Tangent << " = vec3(1.0, 0.0, 0.0);" "\n"
					"\t" "const vec3 " << Attribute::Binormal << " = vec3(0.0, 0.0, -1.0);" "\n"
					"\t" "const vec2 " << Attribute::Primary2DTextureCoordinates << " = msUV;" "\n";
			}

			return prologue.str();
		}

		/**
		 * @brief Writes what gives a triangle of the mesh stage its three vertices.
		 * @param heightfieldBase Whether the tiles stand on a terrain.
		 * @return std::string
		 */
		[[nodiscard]]
		std::string
		primitiveSource (bool heightfieldBase) noexcept
		{
			const std::string tile{MeshSurfacePayload};

			std::stringstream primitives;
			primitives <<
				"\t\t" "const uint q = " << tile << ".quadsPerMeshlet;" "\n"
				"\t\t" "const uint quad = " << MeshShader::PrimitiveIndex << " / 2u;" "\n"
				"\t\t" "const uint TL = (quad / q) * (q + 1u) + quad % q;" "\n"
				"\t\t" "const uint BL = TL + q + 1u;" "\n" <<
				(heightfieldBase
					/* On a terrain: the CDLOD's diagonal (TL-BR), same winding — the surface msBaseHeight() and the ray-tracing
					 * proxy describe. */
					? "\t\t" "gl_PrimitiveTriangleIndicesEXT[" + std::string{MeshShader::PrimitiveIndex} + "] = (" + MeshShader::PrimitiveIndex + " & 1u) == 0u ? uvec3(TL, BL, BL + 1u) : uvec3(TL, BL + 1u, TL + 1u);" "\n"
					/* The flat grid's winding: its strip rows give (TL, BL, TR) and (TR, BL, BR). */
					: "\t\t" "gl_PrimitiveTriangleIndicesEXT[" + std::string{MeshShader::PrimitiveIndex} + "] = (" + MeshShader::PrimitiveIndex + " & 1u) == 0u ? uvec3(TL, BL, TL + 1u) : uvec3(TL + 1u, BL, BL + 1u);" "\n");

			return primitives.str();
		}
	}

	const char *
	meshSurfaceInstanceIndexExpression () noexcept
	{
		static const std::string expression = "floatBitsToUint(" + MatrixPC(PushConstant::Component::MeshSurfaceView) + ".w)";

		return expression.c_str();
	}

	bool
	declareMeshSurfaceCullingMatrix (const Abstract & generator, TaskShader & taskShader, std::string & expression) noexcept
	{
		expression.clear();

		const auto & renderTarget = generator.renderTarget();

		if ( renderTarget->isCubemap() || renderTarget->isCascadedShadowMap() )
		{
			return true;
		}

		/* The model matrix, as AbstractVertexStage synthesises it: the InstanceTransforms entry (stride 2) or the
		 * pushed one. */
		const auto & program = *generator.shaderProgram();
		std::string model;

		if ( program.wasInstanceTransformsEnabled() )
		{
			if ( !generator.declareInstanceTransformsBlock(taskShader) )
			{
				return false;
			}

			model = std::string{"ubInstanceTransforms.instanceMatrices["} + meshSurfaceInstanceIndexExpression() + " * 2]";
		}

		/* The branches of Abstract::declareMatrixPushConstantBlock() (no instancing for a surface). */
		if ( program.wasAdvancedMatricesEnabled() )
		{
			if ( !generator.declareViewUniformBlock(taskShader) )
			{
				return false;
			}

			expression = ViewUB(UniformBlock::Component::ProjectionMatrix, false) + " * " + MatrixPC(PushConstant::Component::ViewMatrix) + " * " +
				(model.empty() ? MatrixPC(PushConstant::Component::ModelMatrix) : model);
		}
		else if ( !model.empty() )
		{
			expression = MatrixPC(PushConstant::Component::ViewProjectionMatrix) + " * " + model;
		}
		else
		{
			expression = MatrixPC(PushConstant::Component::ModelViewProjectionMatrix);
		}

		return true;
	}

	bool
	generateMeshShadingSurface (Abstract & generator, const Graphics::Material::Interface & material, TaskShader & taskShader, MeshShader & meshShader, const std::string & cullingMatrix, bool pixelsRunSurface) noexcept
	{
		const std::string tile{MeshSurfacePayload};
		/* A DETAIL surface over a terrain (engine item mesh-shading-surface-on-heightfield): the tiles stand on the
		 * terrain's height clipmap (declareHeightfieldSurface() was called on both stages), one tile per terrain cell. */
		const bool heightfieldBase = generator.isHeightfieldSurfaceEnabled();

		taskShader.setTaskPayload(payloadDeclaration());
		meshShader.setTaskPayload(payloadDeclaration());

		/* The material's relief, then the task stage. */
		SurfaceRelief relief;

		if ( !prepareSurfaceRelief(generator, material, taskShader, meshShader, pixelsRunSurface, relief) || !declareTileFunctions(taskShader, meshShader, relief, heightfieldBase) )
		{
			return false;
		}

		writeTaskBody(taskShader, cullingMatrix, relief.hasRelief ? relief.bounds.depth : std::string{"0.0"});

		/* ---- MESH: the material's displacement (asked above), then the vertex and primitive sources. ---- */
		if ( !declareVertexFunctions(meshShader, heightfieldBase) )
		{
			return false;
		}

		std::stringstream counts;
		counts << "((" << tile << ".quadsPerMeshlet + 1u) * (" << tile << ".quadsPerMeshlet + 1u))";

		meshShader.setVertexSource(counts.str(), vertexPrologue(relief, heightfieldBase), {
			Graphics::VertexAttributeType::Position,
			Graphics::VertexAttributeType::Normal,
			Graphics::VertexAttributeType::Tangent,
			Graphics::VertexAttributeType::Binormal,
			Graphics::VertexAttributeType::Primary2DTextureCoordinates
		});

		std::stringstream primitiveCount;
		primitiveCount << "(2u * " << tile << ".quadsPerMeshlet * " << tile << ".quadsPerMeshlet)";

		meshShader.setPrimitiveSource(primitiveCount.str(), primitiveSource(heightfieldBase));

		TraceDebug{TracerTag} << "Mesh-shading surface stages generated for material '" << material.name() << "'.";

		return true;
	}
}
