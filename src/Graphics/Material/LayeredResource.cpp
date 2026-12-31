/*
 * src/Graphics/Material/LayeredResource.cpp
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

#include "LayeredResource.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <functional>
#include <initializer_list>
#include <optional>
#include <ranges>
#include <span>
#include <string_view>
#include <utility>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "FastJSON.hpp"
#include "Graphics/ImageResource.hpp"
#include "Graphics/Material/AbstractSurface.hpp"
#include "Graphics/Material/GPURTMaterialData.hpp"
#include "Graphics/Material/Interface.hpp"
#include "Graphics/Material/LayeredRayTable.hpp"
#include "Graphics/Material/LayerRules.hpp"
#include "Graphics/Material/LayerRulesGLSL.hpp"
#include "Graphics/Material/SurfaceProgram.hpp"
#include "Graphics/ReliefThresholds.hpp"
#include "Graphics/Renderer.hpp"
#include "Graphics/TextureResource/Texture2DArray.hpp"
#include "Graphics/Types.hpp"
#include "Math/Base.hpp"
#include "Mutex.hpp"
#include "Physics/PhysicalMaterial.hpp"
#include "PixelFactory/Color.hpp"
#include "PixelFactory/Pixmap.hpp"
#include "PixelFactory/Processor.hpp"
#include "PrimaryServices.hpp"
#include "Resources/Container.hpp"
#include "Saphir/AbstractShader.hpp"
#include "Saphir/AbstractVertexStage.hpp"
#include "Saphir/Declaration/Types.hpp"
#include "Saphir/Declaration/UniformBlock.hpp"
#include "Saphir/FragmentShader.hpp"
#include "Saphir/Generator/Abstract.hpp"
#include "Saphir/Keys.hpp"
#include "Saphir/Program.hpp"
#include "Saphir/SetIndexes.hpp"
#include "Saphir/Types.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"
#include "SurfaceDefinition.hpp"
#include "Tracer.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/DescriptorSetLayout.hpp"

namespace EmEn::Graphics::Material
{
	using namespace Base;
	using namespace Saphir;
	using namespace Saphir::Keys;
	using namespace Vulkan;

	namespace
	{
		using Pixmap8 = PixelFactory::Pixmap< uint8_t >;
		using Processor8 = PixelFactory::Processor< uint8_t >;
		using Channel = PixelFactory::Channel;
		using Filling = SurfaceDefinition::Filling;

		/* The height of a layer whose material has no height map: the middle, so that no layer wins by default. */
		constexpr uint8_t NeutralHeight{128};

		/* The block must hold every layer with a full rule, and fit one frame's region of a shared buffer. */
		/* With a wetness: two words of its own, one per layer, and the terms of its rule (a third word for a term which
		 * follows the waves). */
		/* With a relief: one word each time a layer is laid (by its rule, by its mask), the one which bounds them and the
		 * one of the march of the parallax. */
		constexpr size_t MaxWords{3 + LayerRules::MaxFields + (LayerRules::MaxLayers * (1 + (2 * LayerRules::MaxTerms))) + 2 + LayerRules::MaxLayers + (3 * LayerRules::MaxTerms) + (2 * LayerRules::MaxLayers) + 2};
		static_assert(LayeredResource::TriplanarPlaneOffset > 0.0F && LayeredResource::TriplanarPlaneOffset < 0.57F, "A plane must always weigh: the offset stays under 1 / sqrt(3).");

		/* The bounds of a tile given in metres. */
		constexpr float SmallestTile{0.01F};
		constexpr float LargestTile{100000.0F};
		static_assert(MaxWords * 4 * sizeof(float) <= 16384, "The block of a layered material must stay far below a frame's region of a shared uniform buffer.");

		/* What the generated surface() calls to read a layer, after the functions of LayerRules. */
		constexpr std::string_view ReadFunctions{
			"/* Reads one slice at the scale of a layer, and at its far scale for the share 'farShare' asks." "\n"
			" * word: (repeat X, repeat Y, -, far scale over the near one). */" "\n"
			"vec4 emRead (sampler2DArray map, vec2 uv, vec2 dx, vec2 dy, float slice, vec4 word, float farShare)" "\n"
			"{" "\n"
			"\t" "vec4 texel = vec4(0.0);" "\n\n"
			"\t" "if ( farShare < 1.0 )" "\n"
			"\t" "{" "\n"
			"\t\t" "texel = textureGrad(map, vec3(uv * word.xy, slice), dx * word.xy, dy * word.xy) * (1.0 - farShare);" "\n"
			"\t" "}" "\n\n"
			"\t" "if ( farShare > 0.0 )" "\n"
			"\t" "{" "\n"
			"\t\t" "const vec2 wide = word.xy * word.w;" "\n\n"
			"\t\t" "texel += textureGrad(map, vec3(uv * wide, slice), dx * wide, dy * wide) * farShare;" "\n"
			"\t" "}" "\n\n"
			"\t" "return texel;" "\n"
			"}" "\n\n"
			EMEN_LAYER_FAR_WEIGHT_GLSL
		};

		/* What the generated surface() calls to read a triplanar layer; written when a layer asks for it.
		 * A plane is given by its frame in the world: T where u grows, B where v DECREASES (a normal map has +Y up in the
		 * image, and v goes down it), N the side the surface faces, with cross(N, T) = B as on a mesh of the engine
		 * (docs/coordinate-system.md § Tangent space and normal maps). Nothing below knows an axis: the three planes are
		 * three frames, written in emReadPlanes() and emReadPlanesNormal(), 'side' being -1 or 1 per axis:
		 *   - facing X: T = (0, 0, -side.x), B = (0, 1, 0), N = (side.x, 0, 0);
		 *   - facing Y: T = (side.y, 0, 0), B = (0, 0, -1), N = (0, side.y, 0): on level ground, the coordinates and
		 *     the frame of a heightfield, so that a layer reads the same texel by either projection;
		 *   - facing Z: T = (side.z, 0, 0), B = (0, 1, 0), N = (0, 0, side.z).
		 * On a wall the image stands upright (B is the world's up), and on both sides of a plane the picture is not
		 * mirrored. The normals are joined by the "whiteout" blend (B. Golus, "Normal Mapping for a Triplanar Shader",
		 * 2017): on each plane the normal of the geometry, seen in the frame of the plane, is bent by the texel, so the
		 * relief follows the surface and not the plane. */
		/* The wetness: how much water a layer takes. S. Lagarde, "Water drop 3b - Physically based wet surfaces", 2013,
		 * https://seblagarde.wordpress.com/2013/04/14/water-drop-3b-physically-based-wet-surfaces/ */
		constexpr std::string_view WetFunctions{EMEN_LAYER_POROSITY_GLSL};
		static_assert(LayeredResource::PorosityRoughnessStart < LayeredResource::PorosityRoughnessEnd, "The porosity grows with the roughness.");
		static_assert(LayeredResource::WetFilmFade > 0.0F, "smoothstep() needs two different edges.");

		/* How far under the surface of the sea the sheet a wave leaves ends, as the GLSL writes it. */
		constexpr auto SheetUnderFadeText{"0.02"};
		static_assert(LayeredResource::SheetUnderFade == 0.02F, "SheetUnderFadeText is LayeredResource::SheetUnderFade.");

		/* Over how many depths of the relief the march of the parallax averages the height of a layer which covers in
		 * part, before it compares it with what lies under (marchCoverGLSL()), as the GLSL writes it. */
		constexpr auto ReliefShareReachText{"1.0"};
		/* What that width adds to the level of detail the averaged height is read at, as the GLSL writes it: a read
		 * between two levels averages over two texels of its level, so the texel is half the width. */
		constexpr auto ReliefShareLevelText{"-1.0"};

		constexpr std::string_view TriplanarFunctions{
			EMEN_LAYER_PLANE_WEIGHTS_GLSL
			EMEN_LAYER_BEND_GLSL
			"/* Reads one slice on one plane, at the position p (its derivatives px, py): u grows along 'tangent', v" "\n"
			" * decreases along 'bitangent'. word: as emRead(), its repeats being per metre. */" "\n"
			"vec4 emReadPlane (sampler2DArray map, vec3 p, vec3 px, vec3 py, vec3 tangent, vec3 bitangent, float slice, vec4 word, float farShare)" "\n"
			"{" "\n"
			"\t" "return emRead(map, vec2(dot(p, tangent), -dot(p, bitangent)), vec2(dot(px, tangent), -dot(px, bitangent)), vec2(dot(py, tangent), -dot(py, bitangent)), slice, word, farShare);" "\n"
			"}" "\n\n"
			"/* Reads one slice of a triplanar layer on the planes which weigh. side: -1 or 1 per axis, the side of the" "\n"
			" * plane the surface faces. */" "\n"
			"vec4 emReadPlanes (sampler2DArray map, vec3 p, vec3 px, vec3 py, vec3 side, vec3 planes, float slice, vec4 word, float farShare)" "\n"
			"{" "\n"
			"\t" "vec4 texel = vec4(0.0);" "\n\n"
			"\t" "if ( planes.x > 0.0 )" "\n"
			"\t" "{" "\n"
			"\t\t" "texel += planes.x * emReadPlane(map, p, px, py, vec3(0.0, 0.0, -side.x), vec3(0.0, 1.0, 0.0), slice, word, farShare);" "\n"
			"\t" "}" "\n\n"
			"\t" "if ( planes.y > 0.0 )" "\n"
			"\t" "{" "\n"
			"\t\t" "texel += planes.y * emReadPlane(map, p, px, py, vec3(side.y, 0.0, 0.0), vec3(0.0, 0.0, -1.0), slice, word, farShare);" "\n"
			"\t" "}" "\n\n"
			"\t" "if ( planes.z > 0.0 )" "\n"
			"\t" "{" "\n"
			"\t\t" "texel += planes.z * emReadPlane(map, p, px, py, vec3(side.z, 0.0, 0.0), vec3(0.0, 1.0, 0.0), slice, word, farShare);" "\n"
			"\t" "}" "\n\n"
			"\t" "return texel;" "\n"
			"}" "\n\n"
			"/* Reads the normal map on one plane and bends the normal of the geometry by it: seen in the frame of the" "\n"
			" * plane, the normal takes the X and Y of the texel and keeps its own lean. Returns it in the world, not" "\n"
			" * normalized. facing: the N of the plane. */" "\n"
			"vec3 emBendOnPlane (sampler2DArray map, vec3 p, vec3 px, vec3 py, vec3 tangent, vec3 bitangent, vec3 facing, float slice, vec4 word, float farShare, vec3 normal)" "\n"
			"{" "\n"
			"\t" "return emBendBy((emReadPlane(map, p, px, py, tangent, bitangent, slice, word, farShare).rg * 2.0 - 1.0) * word.z, tangent, bitangent, facing, normal);" "\n"
			"}" "\n\n"
			"/* Reads the normal of a triplanar layer and gives its X and Y in the tangent space of the geometry." "\n"
			" * normal: of the geometry, in the world. frame: its tangent frame in the world (i.tangentFrame). */" "\n"
			"vec2 emReadPlanesNormal (sampler2DArray map, vec3 p, vec3 px, vec3 py, vec3 side, vec3 planes, float slice, vec4 word, float farShare, vec3 normal, mat3 frame)" "\n"
			"{" "\n"
			"\t" "/* Never null: a sum which cancels out leaves the normal of the geometry. */" "\n"
			"\t" "vec3 world = normal * 1.0e-6;" "\n\n"
			"\t" "if ( planes.x > 0.0 )" "\n"
			"\t" "{" "\n"
			"\t\t" "world += planes.x * emBendOnPlane(map, p, px, py, vec3(0.0, 0.0, -side.x), vec3(0.0, 1.0, 0.0), vec3(side.x, 0.0, 0.0), slice, word, farShare, normal);" "\n"
			"\t" "}" "\n\n"
			"\t" "if ( planes.y > 0.0 )" "\n"
			"\t" "{" "\n"
			"\t\t" "world += planes.y * emBendOnPlane(map, p, px, py, vec3(side.y, 0.0, 0.0), vec3(0.0, 0.0, -1.0), vec3(0.0, side.y, 0.0), slice, word, farShare, normal);" "\n"
			"\t" "}" "\n\n"
			"\t" "if ( planes.z > 0.0 )" "\n"
			"\t" "{" "\n"
			"\t\t" "world += planes.z * emBendOnPlane(map, p, px, py, vec3(side.z, 0.0, 0.0), vec3(0.0, 1.0, 0.0), vec3(0.0, 0.0, side.z), slice, word, farShare, normal);" "\n"
			"\t" "}" "\n\n"
			"\t" "return (transpose(frame) * normalize(world)).xy;" "\n"
			"}" "\n\n"
		};

		/* What the generated emLayeredRelief() is given and calls: the height of a layer at a VERTEX of a mesh-shading
		 * surface. A mesh stage has no derivative: the level read follows the distance to the next vertex, as the
		 * relief of a standard material does (StandardResource::generateSurfaceDisplacementCode()), so a coarse lattice
		 * reads a coarse level instead of aliasing the fine one. Only the near scale of a layer is read: where its far
		 * scale shows, the relief is a few pixels deep and fades into the normal map. */
		/* The weights of the planes alone, for the relief of a triplanar layer. */
		constexpr std::string_view PlaneWeightsFunctions{EMEN_LAYER_PLANE_WEIGHTS_GLSL};

		constexpr std::string_view ReliefFunctions{
			"/* What a vertex of a mesh-shading surface gives the relief of the layers: the place BEFORE the relief. */" "\n"
			"struct EmReliefInput" "\n"
			"{" "\n"
			"\t" "vec2 uv;" "\n"
			"\t" "vec3 worldPosition;" "\n"
			"\t" "vec3 worldNormal;" "\n"
			"\t" "vec4 masks;" "\n"
			"\t" "vec2 sea; /* As SurfaceInput. */" "\n"
			"\t" "float uvStep; /* The distance to the next vertex, in the coordinates of the surface. */" "\n"
			"\t" "float spacing; /* The same in metres. */" "\n"
			"\t" "float metresPerUV;" "\n"
			"};" "\n\n"
			"/* The height of a layer at a vertex, from 0 to 1. reach: the distance to the next vertex in what 'uv'" "\n"
			" * counts. word: as emRead(). */" "\n"
			"float emHeightAt (vec2 uv, float reach, float slice, vec4 word)" "\n"
			"{" "\n"
			"\t" "const float level = max(log2(max(reach * max(abs(word.x), abs(word.y)) * float(textureSize(emLayeredData, 0).x), 1.0)), 0.0);" "\n\n"
			"\t" "return textureLod(emLayeredData, vec3(uv * word.xy, slice), level).a;" "\n"
			"}" "\n\n"
		};

		/* The same for a triplanar layer: the three frames of emReadPlanes(), a plane which weighs nothing not read. */
		constexpr std::string_view ReliefPlaneFunctions{
			"/* The height of a triplanar layer at a vertex. p: its position in the world; reach: the distance to the" "\n"
			" * next vertex, in metres. */" "\n"
			"float emHeightOnPlanes (vec3 p, float reach, vec3 side, vec3 planes, float slice, vec4 word)" "\n"
			"{" "\n"
			"\t" "float height = 0.0;" "\n\n"
			"\t" "if ( planes.x > 0.0 )" "\n"
			"\t" "{" "\n"
			"\t\t" "height += planes.x * emHeightAt(vec2(-side.x * p.z, -p.y), reach, slice, word);" "\n"
			"\t" "}" "\n\n"
			"\t" "if ( planes.y > 0.0 )" "\n"
			"\t" "{" "\n"
			"\t\t" "height += planes.y * emHeightAt(vec2(side.y * p.x, p.z), reach, slice, word);" "\n"
			"\t" "}" "\n\n"
			"\t" "if ( planes.z > 0.0 )" "\n"
			"\t" "{" "\n"
			"\t\t" "height += planes.z * emHeightAt(vec2(side.z * p.x, -p.y), reach, slice, word);" "\n"
			"\t" "}" "\n\n"
			"\t" "return height;" "\n"
			"}" "\n\n"
		};

		/* What the generated emReliefBy() calls: the height of a layer where the march of the PARALLAX reads it, in a pixel.
		 * The gradients are the ones of the pixel before any shift, taken outside of every branch: the march leaves its
		 * loop per pixel, and a read with implicit derivatives there reads undefined ones. Only the near scale of a layer
		 * is read, as the relief of the vertices does: the two must dig the same relief where they share it. */
		constexpr std::string_view MarchFunctions{
			"/* The height of a layer where the march of the parallax reads it, from 0 to 1. word: as emRead(). */" "\n"
			"float emHeightBy (vec2 uv, vec2 dx, vec2 dy, float slice, vec4 word)" "\n"
			"{" "\n"
			"\t" "return textureGrad(emLayeredData, vec3(uv * word.xy, slice), dx * word.xy, dy * word.xy).a;" "\n"
			"}" "\n\n"
			"/* The height of a layer averaged over a width, from 0 to 1: ONE read, at a level of detail. level: the one of" "\n"
			" * that width for a texture laid once per unit of 'uv'; the repeats of the layer are added here. */" "\n"
			"float emBroadHeightBy (vec2 uv, float level, float slice, vec4 word)" "\n"
			"{" "\n"
			"\t" "return textureLod(emLayeredData, vec3(uv * word.xy, slice), level + log2(max(word.x, word.y))).a;" "\n"
			"}" "\n\n"
		};

		/* The same for a triplanar layer: the three frames of emReadPlanes(), a plane which weighs nothing not read. */
		constexpr std::string_view MarchPlaneFunctions{
			"/* The height of a triplanar layer where the march of the parallax reads it. p: the place in the world (its" "\n"
			" * derivatives px, py). */" "\n"
			"float emHeightByPlanes (vec3 p, vec3 px, vec3 py, vec3 side, vec3 planes, float slice, vec4 word)" "\n"
			"{" "\n"
			"\t" "float height = 0.0;" "\n\n"
			"\t" "if ( planes.x > 0.0 )" "\n"
			"\t" "{" "\n"
			"\t\t" "height += planes.x * emHeightBy(vec2(-side.x * p.z, -p.y), vec2(-side.x * px.z, -px.y), vec2(-side.x * py.z, -py.y), slice, word);" "\n"
			"\t" "}" "\n\n"
			"\t" "if ( planes.y > 0.0 )" "\n"
			"\t" "{" "\n"
			"\t\t" "height += planes.y * emHeightBy(vec2(side.y * p.x, p.z), vec2(side.y * px.x, px.z), vec2(side.y * py.x, py.z), slice, word);" "\n"
			"\t" "}" "\n\n"
			"\t" "if ( planes.z > 0.0 )" "\n"
			"\t" "{" "\n"
			"\t\t" "height += planes.z * emHeightBy(vec2(side.z * p.x, -p.y), vec2(side.z * px.x, -px.y), vec2(side.z * py.x, -py.y), slice, word);" "\n"
			"\t" "}" "\n\n"
			"\t" "return height;" "\n"
			"}" "\n\n"
			"/* The height of a triplanar layer averaged over a width: emBroadHeightBy() on the same three planes. */" "\n"
			"float emBroadHeightByPlanes (vec3 p, float level, vec3 side, vec3 planes, float slice, vec4 word)" "\n"
			"{" "\n"
			"\t" "float height = 0.0;" "\n\n"
			"\t" "if ( planes.x > 0.0 )" "\n"
			"\t" "{" "\n"
			"\t\t" "height += planes.x * emBroadHeightBy(vec2(-side.x * p.z, -p.y), level, slice, word);" "\n"
			"\t" "}" "\n\n"
			"\t" "if ( planes.y > 0.0 )" "\n"
			"\t" "{" "\n"
			"\t\t" "height += planes.y * emBroadHeightBy(vec2(side.y * p.x, p.z), level, slice, word);" "\n"
			"\t" "}" "\n\n"
			"\t" "if ( planes.z > 0.0 )" "\n"
			"\t" "{" "\n"
			"\t\t" "height += planes.z * emBroadHeightBy(vec2(side.z * p.x, -p.y), level, slice, word);" "\n"
			"\t" "}" "\n\n"
			"\t" "return height;" "\n"
			"}" "\n\n"
		};

		/** @brief Reads the scales of a layer read at the coordinates of the surface. Returns what is refused, or nullptr. */
		[[nodiscard]]
		const char *
		readRepeats (const Json::Value & node, Math::Vector< 2, float > & scale, float & farRatio) noexcept
		{
			if ( node.isMember(LayeredResource::JKTileMetres) || node.isMember(LayeredResource::JKFarTileMetres) )
			{
				return "'TileMetres' and 'FarTileMetres' are the scales of a layer whose 'Projection' is \"Triplanar\"";
			}

			if ( node.isMember(LayeredResource::JKRepeat) )
			{
				const auto repeat = FastJSON::getValue< float >(node, LayeredResource::JKRepeat);

				if ( !repeat.has_value() || *repeat <= 0.0F || *repeat > 4096.0F )
				{
					return "its 'Repeat' is a number above 0, up to 4096";
				}

				scale = {*repeat, *repeat};
			}

			if ( node.isMember(LayeredResource::JKFarRepeat) )
			{
				/* NOTE: Read before the scale of the material's own textures is folded in: the ratio does not depend on it. */
				const auto farRepeat = FastJSON::getValue< float >(node, LayeredResource::JKFarRepeat);
				const auto repeat = scale.x();

				if ( !farRepeat.has_value() || *farRepeat <= 0.0F || *farRepeat >= repeat )
				{
					return "its 'FarRepeat' is a number above 0 and under its 'Repeat'";
				}

				farRatio = *farRepeat / repeat;
			}

			return nullptr;
		}

		/** @brief Reads the scales of a triplanar layer, given in metres. Returns what is refused, or nullptr. */
		[[nodiscard]]
		const char *
		readTiles (const Json::Value & node, Math::Vector< 2, float > & scale, float & farRatio) noexcept
		{
			if ( node.isMember(LayeredResource::JKRepeat) || node.isMember(LayeredResource::JKFarRepeat) )
			{
				return "a triplanar layer gives its scales in metres ('TileMetres', 'FarTileMetres'), not 'Repeat' or 'FarRepeat'";
			}

			const auto tile = FastJSON::getValue< float >(node, LayeredResource::JKTileMetres);

			if ( !tile.has_value() || *tile < SmallestTile || *tile > LargestTile )
			{
				return "a triplanar layer gives 'TileMetres', the size of its tile in metres, from 0.01 to 100000";
			}

			scale = {1.0F / *tile, 1.0F / *tile};

			if ( node.isMember(LayeredResource::JKFarTileMetres) )
			{
				const auto farTile = FastJSON::getValue< float >(node, LayeredResource::JKFarTileMetres);

				if ( !farTile.has_value() || *farTile <= *tile || *farTile > LargestTile )
				{
					return "its 'FarTileMetres' is a number above its 'TileMetres', up to 100000";
				}

				farRatio = *tile / *farTile;
			}

			return nullptr;
		}

		/** @brief Returns a value from 0 to 1 as a byte, rounded. A value which is not a number gives 0. */
		[[nodiscard]]
		uint8_t
		toByte (float value) noexcept
		{
			if ( !( value > 0.0F ) )
			{
				return 0;
			}

			if ( value >= 1.0F )
			{
				return 255;
			}

			return static_cast< uint8_t >(std::lround(value * 255.0F));
		}

		/** @brief Says whether a component of a definition is a 2D image of the store. */
		[[nodiscard]]
		bool
		isImage (const SurfaceDefinition::Component & component) noexcept
		{
			return component.filling == Filling::Texture && component.texture.kind == FillingType::Texture;
		}

		/**
		 * @brief Brings an image to the side of a slice: enlarged as a repeating texture (Catmull-Rom), reduced by the
		 * mip filter (Kaiser), in linear light for a colour.
		 * @param source The image.
		 * @param side The side of a slice.
		 * @param sRGB The image is a colour.
		 * @param storage Where the resized copy is written when one is needed.
		 * @return const Pixmap8 * The source itself when it already has the size, the storage otherwise, nullptr on a failure.
		 */
		[[nodiscard]]
		const Pixmap8 *
		atSliceSize (const Pixmap8 & source, uint32_t side, bool sRGB, Pixmap8 & storage) noexcept
		{
			if ( source.width() == side && source.height() == side )
			{
				return &source;
			}

			const auto enlargedWidth = std::max(source.width(), side);
			const auto enlargedHeight = std::max(source.height(), side);
			const bool isEnlarged = enlargedWidth != source.width() || enlargedHeight != source.height();
			const bool isReduced = enlargedWidth != side || enlargedHeight != side;

			if ( !isReduced )
			{
				return Processor8::resampleTexture(source, side, side, storage, true) ? &storage : nullptr;
			}

			if ( !isEnlarged )
			{
				return Processor8::downsample(source, side, side, storage, PixelFactory::ReductionFilter::Kaiser, sRGB) ? &storage : nullptr;
			}

			Pixmap8 enlarged;

			if ( !Processor8::resampleTexture(source, enlargedWidth, enlargedHeight, enlarged, true) )
			{
				return nullptr;
			}

			return Processor8::downsample(enlarged, side, side, storage, PixelFactory::ReductionFilter::Kaiser, sRGB) ? &storage : nullptr;
		}

		/**
		 * @brief Returns the channel a layer reads in an image: a grey image has one, read whatever is asked; an image
		 * without an alpha gives its blue for it.
		 */
		[[nodiscard]]
		Channel
		readableChannel (const Pixmap8 & pixmap, Channel asked) noexcept
		{
			const auto count = pixmap.colorCount< size_t >();

			if ( count < 3 )
			{
				return Channel::Red;
			}

			if ( asked == Channel::Alpha && count < 4 )
			{
				return Channel::Blue;
			}

			return asked;
		}

		/** @brief What is done to a value read in an image before it is written to a slice. */
		struct Shaping final
		{
			float factor{1.0F};
			bool inverted{false};
		};

		/**
		 * @brief Writes one channel of an RGBA slice from one channel of an image of the same size.
		 * @param slice The slice.
		 * @param output The channel of the slice.
		 * @param source The image, at the size of the slice.
		 * @param sourceChannel The channel asked of the image.
		 * @param shaping The factor and the inversion applied to the value.
		 * @return bool False when the image has not the size of the slice.
		 */
		[[nodiscard]]
		bool
		writeChannel (Pixmap8 & slice, Channel output, const Pixmap8 & source, Channel sourceChannel, const Shaping & shaping) noexcept
		{
			if ( !slice.copyChannel(output, source, readableChannel(source, sourceChannel)) )
			{
				return false;
			}

			/* An exact compare: the default factor, never a computed one. */
			if ( !shaping.inverted && shaping.factor == 1.0F )
			{
				return true;
			}

			auto & texels = slice.data();
			const auto stride = slice.colorCount< size_t >();

			for ( auto index = static_cast< size_t >(output); index < texels.size(); index += stride )
			{
				const auto value = static_cast< float >(texels[index]) / 255.0F;

				texels[index] = toByte(( shaping.inverted ? 1.0F - value : value ) * shaping.factor);
			}

			return true;
		}

		/** @brief The images of one layer brought to the size of a slice, each one once. */
		class SliceSources final
		{
			public:

				explicit
				SliceSources (uint32_t side) noexcept
					: m_side{side}
				{
					/* In capacity: the albedo, the normal and four data channels. Never grown: the pointers stay valid. */
					m_entries.reserve(MaxEntries);
				}

				/**
				 * @brief Returns the pixels of an image at the size of a slice, its local data leased until this object ends.
				 * @param image The image.
				 * @param sRGB The image is a colour: it is reduced in linear light.
				 * @return const Pixmap8 * nullptr, traced, when the image has no pixels or cannot be resized.
				 */
				[[nodiscard]]
				const Pixmap8 *
				get (const std::shared_ptr< ImageResource > & image, bool sRGB) noexcept
				{
					for ( const auto & entry : m_entries )
					{
						if ( entry.image == image.get() && entry.sRGB == sRGB )
						{
							return entry.pixels;
						}
					}

					if ( m_entries.size() >= MaxEntries )
					{
						return nullptr;
					}

					auto lease = image->acquireLocalData();

					if ( !lease.isValid() || !image->data().isValid() )
					{
						TraceError{LayeredResource::ClassId} << "The image '" << image->name() << "' of a layer has no pixels !";

						return nullptr;
					}

					auto & entry = m_entries.emplace_back();
					entry.image = image.get();
					entry.sRGB = sRGB;
					entry.lease = std::move(lease);
					entry.pixels = atSliceSize(image->data(), m_side, sRGB, entry.storage);

					if ( entry.pixels == nullptr )
					{
						TraceError{LayeredResource::ClassId} << "The image '" << image->name() << "' of a layer cannot be brought to " << m_side << " texels a side !";
					}

					return entry.pixels;
				}

				/** @brief Says that the images may give their pixels back: the slices hold what they gave. */
				void
				release () const noexcept
				{
					for ( const auto & entry : m_entries )
					{
						entry.image->markLocalDataReleasable();
					}
				}

			private:

				static constexpr size_t MaxEntries{6};

				struct Entry final
				{
					const ImageResource * image{nullptr};
					const Pixmap8 * pixels{nullptr};
					Pixmap8 storage;
					Resources::ResourceTrait::LocalDataLease lease;
					bool sRGB{false};
				};

				std::vector< Entry > m_entries;
				uint32_t m_side;
		};

		/** @brief What the GLSL of a layer is written from. */
		struct LayerText final
		{
			/* The word of the block which holds the layer's scales. */
			std::string word;
			/* The expression of the layer's mask: what its rule gives, or the mask which paints it. */
			std::string mask;
			/* The word of the block which holds the layer's porosity; empty for a stack without a wetness. */
			std::string porosity;
			/* The word of the block which holds the layer's relief; empty until the relief is written. */
			std::string relief;
			/* Where surface() reads the layer: the coordinates of the pixel and its place in the world, or the ones the
			 * parallax of the stack shifted. */
			const char * uv{"i.uv"};
			const char * point{"emPlanePoint"};
			size_t index{0};
			/* The layer has a far scale. */
			bool twoScales{false};
			/* The mask is the one which paints the layer: it covers the whole stack. */
			bool painted{false};
			/* The layer is read on the three planes of the world. */
			bool triplanar{false};
		};

		/** @brief Returns the expression of the share of its far scale a layer shows, the layer's word being 'word'. */
		[[nodiscard]]
		std::string
		farShareGLSL (const LayerText & text, const char * word) noexcept
		{
			if ( !text.twoScales )
			{
				return "0.0";
			}

			const std::string name{word};
			/* The narrow side of a pixel: in the coordinates of the surface, or in metres. */
			const char * const lateral = text.triplanar ? "emLateralMetres" : "emLateral";

			return std::string{"emFarWeight("} + lateral + " * max(" + name + ".x, " + name + ".y) * emViewHeight, emLayered[0].zw)";
		}

		/** @brief Returns the expression which reads one slice of a layer, its word and its far share being named. */
		[[nodiscard]]
		std::string
		sliceGLSL (const LayerText & text, const char * map, const char * word, const char * farShare) noexcept
		{
			const auto slice = std::to_string(text.index) + ".0, " + word + ", " + farShare;

			if ( text.triplanar )
			{
				return std::string{"emReadPlanes("} + map + ", " + text.point + ", emPX, emPY, emSide, emPlanes, " + slice + ")";
			}

			return std::string{"emRead("} + map + ", " + text.uv + ", emDX, emDY, " + slice + ")";
		}

		/** @brief Returns the expression of the X and Y of a layer's normal, in the tangent space of the geometry. */
		[[nodiscard]]
		std::string
		normalGLSL (const LayerText & text, const char * word, const char * farShare) noexcept
		{
			if ( text.triplanar )
			{
				return std::string{"emReadPlanesNormal(emLayeredNormal, "} + text.point + ", emPX, emPY, emSide, emPlanes, " + std::to_string(text.index) + ".0, " + word + ", " + farShare + ", i.worldNormal, i.tangentFrame)";
			}

			return "(" + sliceGLSL(text, "emLayeredNormal", word, farShare) + ".rg * 2.0 - 1.0) * " + word + ".z";
		}

		/** @brief Returns the GLSL which reads the ground, layer 0. */
		[[nodiscard]]
		std::string
		groundGLSL (const LayerText & text) noexcept
		{
			return
				"\t" "/* Layer 0, the ground. */" "\n"
				"\t" "const vec4 emGround = " + text.word + ";" "\n"
				"\t" "const float emGroundFar = " + farShareGLSL(text, "emGround") + ";" "\n"
				"\t" "vec4 emAlbedo = " + sliceGLSL(text, "emLayeredAlbedo", "emGround", "emGroundFar") + ";" "\n"
				"\t" "vec4 emData = " + sliceGLSL(text, "emLayeredData", "emGround", "emGroundFar") + ";" "\n"
				"\t" "vec2 emNormal = " + normalGLSL(text, "emGround", "emGroundFar") + ";" "\n" +
				( text.porosity.empty() ? std::string{} : "\t" "float emPorosity = emWet > 0.0 ? emPorosityOf(" + text.porosity + ".x, emData, emWetModel) : 0.0;" "\n" );
		}

		/** @brief Returns the GLSL which lays one layer over what lies under it. */
		[[nodiscard]]
		std::string
		coverGLSL (const LayerText & text) noexcept
		{
			const auto rank = std::to_string(text.index);
			const auto read = [&text] (const char * map) {
				return sliceGLSL(text, map, "emWord", "emWordFar");
			};

			return
				"\n"
				"\t" "/* Layer " + rank + ( text.painted ? ", painted: over the whole stack. */" : ". */" ) + "\n"
				"\t" "{" "\n"
				"\t\t" "const float emMask = " + text.mask + ";" "\n\n"
				"\t\t" "if ( emMask > 0.0 )" "\n"
				"\t\t" "{" "\n"
				"\t\t\t" "const vec4 emWord = " + text.word + ";" "\n"
				"\t\t\t" "const float emWordFar = " + farShareGLSL(text, "emWord") + ";" "\n"
				"\t\t\t" "const vec4 emLayerData = " + read("emLayeredData") + ";" "\n"
				"\t\t\t" "const float emShare = emCover(emMask, emLayerData.a, emData.a, emDepth);" "\n\n"
				"\t\t\t" "if ( emShare > 0.0 )" "\n"
				"\t\t\t" "{" "\n"
				"\t\t\t\t" "emAlbedo = mix(emAlbedo, " + read("emLayeredAlbedo") + ", emShare);" "\n"
				"\t\t\t\t" "emNormal = mix(emNormal, " + normalGLSL(text, "emWord", "emWordFar") + ", emShare);" "\n"
				"\t\t\t\t" "emData = mix(emData, emLayerData, emShare);" "\n" +
				( text.porosity.empty() ? std::string{} : "\t\t\t\t" "if ( emWet > 0.0 ) { emPorosity = mix(emPorosity, emPorosityOf(" + text.porosity + ".x, emLayerData, emWetModel), emShare); }" "\n" ) +
				"\t\t\t" "}" "\n"
				"\t\t" "}" "\n"
				"\t" "}" "\n";
		}

		/** @brief Returns the expression of the height of a layer at a vertex, in emLayeredRelief(). */
		[[nodiscard]]
		std::string
		vertexHeightGLSL (const LayerText & text) noexcept
		{
			const auto slice = std::to_string(text.index) + ".0, " + text.word + ")";

			if ( text.triplanar )
			{
				return "emHeightOnPlanes(i.worldPosition, i.spacing, emSide, emPlanes, " + slice;
			}

			return "emHeightAt(i.uv, i.uvStep, " + slice;
		}

		/** @brief Returns the expression of the depth of a layer in metres, 'input' naming what gives the metres of a unit of the coordinates. */
		[[nodiscard]]
		std::string
		layerDepthGLSL (const LayerText & text, const char * input = "i") noexcept
		{
			return "(" + text.relief + ".x * " + input + ".metresPerUV + " + text.relief + ".y)";
		}

		/** @brief Returns the GLSL which reads the relief of the ground, layer 0, in emLayeredRelief(). */
		[[nodiscard]]
		std::string
		groundReliefGLSL (const LayerText & text) noexcept
		{
			return
				"\t" "/* Layer 0, the ground. */" "\n"
				"\t" "float emHeight = " + vertexHeightGLSL(text) + ";" "\n"
				"\t" "float emRelief = (1.0 - emHeight) * " + layerDepthGLSL(text) + ";" "\n";
		}

		/** @brief Returns the GLSL which lays the relief of one layer over what lies under it: the shares of coverGLSL(). */
		[[nodiscard]]
		std::string
		coverReliefGLSL (const LayerText & text) noexcept
		{
			return
				"\n"
				"\t" "/* Layer " + std::to_string(text.index) + ( text.painted ? ", painted: over the whole stack. */" : ". */" ) + "\n"
				"\t" "{" "\n"
				"\t\t" "const float emMask = " + text.mask + ";" "\n\n"
				"\t\t" "if ( emMask > 0.0 )" "\n"
				"\t\t" "{" "\n"
				"\t\t\t" "const float emLayerHeight = " + vertexHeightGLSL(text) + ";" "\n"
				"\t\t\t" "const float emShare = emCover(emMask, emLayerHeight, emHeight, emDepth);" "\n\n"
				"\t\t\t" "emRelief = mix(emRelief, (1.0 - emLayerHeight) * " + layerDepthGLSL(text) + ", emShare);" "\n"
				"\t\t\t" "emHeight = mix(emHeight, emLayerHeight, emShare);" "\n"
				"\t\t" "}" "\n"
				"\t" "}" "\n";
		}

		/** @brief Returns the name of the mask of the layer laid at 'rank' (1 and beyond), once surface() computed it for the march. */
		[[nodiscard]]
		std::string
		laidMaskName (size_t rank) noexcept
		{
			return "emLaid" + std::to_string(rank);
		}

		/**
		 * @brief Returns the expression of the height of a layer where the march of the parallax reads it, in emReliefBy().
		 * @param text The layer; its relief word is written.
		 * @param broad Whether the height is read averaged over the depth of the relief (one read at the level of detail
		 * the march carries), what marchCoverGLSL() compares; false, the height the relief is made of.
		 */
		[[nodiscard]]
		std::string
		marchHeightGLSL (const LayerText & text, bool broad = false) noexcept
		{
			const auto slice = std::to_string(text.index) + ".0, " + text.word + ")";

			if ( text.triplanar )
			{
				return broad ?
					"emBroadHeightByPlanes(point, m.broadLevelInWorld, m.side, m.planes, " + slice :
					"emHeightByPlanes(point, m.px, m.py, m.side, m.planes, " + slice;
			}

			return broad ?
				"emBroadHeightBy(uv, m.broadLevel, " + slice :
				"emHeightBy(uv, m.dx, m.dy, " + slice;
		}

		/**
		 * @brief Returns the GLSL which lays the relief of one layer over the ones below it in emReliefBy().
		 * @note A layer which covers in whole replaces what lies under. One which covers in part is compared by its
		 * heights as the picture is (emCover()), but by its height AVERAGED over the depth of the relief, against the
		 * fine height of what lies under. Compared texel by texel (until 2026-12-30), the relief jumped from the depth
		 * of one layer to the depth of the other within a texel wherever a layer thins out: a wall the march cannot
		 * draw, which stretched what covers into curtains. Mixed by the mask alone (tried that day), the curtains go
		 * and so do the ridges of a layer laid in part over a wide area: a carpet of bumps where the geometry draws
		 * crests. The averaged height keeps the crests and cuts no wall narrower than the relief is deep.
		 * The layers are still laid by their fine heights where the march ends: only the place they are read at moves.
		 * @param text The layer; its relief word is written.
		 * @param rank Its rank among the layers laid, 1 and beyond.
		 */
		[[nodiscard]]
		std::string
		marchCoverGLSL (const LayerText & text, size_t rank) noexcept
		{
			const auto mask = "m.masks[" + std::to_string(rank - 1) + "]";

			return
				"\n"
				"\t" "if ( " + mask + " > 0.0 )" "\n"
				"\t" "{" "\n"
				"\t\t" "const float emLayerHeight = " + marchHeightGLSL(text) + ";" "\n"
				"\t\t" "float emShare = 1.0;" "\n\n"
				"\t\t" "if ( " + mask + " < 1.0 )" "\n"
				"\t\t" "{" "\n"
				"\t\t\t" "emShare = emCover(" + mask + ", " + marchHeightGLSL(text, true) + ", emHeight, m.blendDepth);" "\n"
				"\t\t" "}" "\n\n"
				"\t\t" "emRelief = mix(emRelief, (1.0 - emLayerHeight) * " + layerDepthGLSL(text, "m") + ", emShare);" "\n"
				"\t\t" "emHeight = mix(emHeight, emLayerHeight, emShare);" "\n"
				"\t" "}" "\n";
		}

		/**
		 * @brief Returns the GLSL which counts one layer in the two depths the march of the parallax starts from: the
		 * depth mixed by the masks, and the deepest of the layers which lie at the pixel.
		 * @param text The layer; its relief word is written.
		 * @param mask The name of its mask in surface().
		 */
		[[nodiscard]]
		std::string
		marchDepthsGLSL (const LayerText & text, const std::string & mask) noexcept
		{
			const auto depth = layerDepthGLSL(text);

			return
				"\t\t" "emMixedDepth = mix(emMixedDepth, " + depth + ", clamp(" + mask + ", 0.0, 1.0));" "\n"
				"\t\t" "emDeepest = max(emDeepest, " + mask + " > 0.0 ? " + depth + " : 0.0);" "\n";
		}

		/**
		 * @brief Returns the GLSL of emReliefBy() and of what it reads: how deep the stack digs at a place the march of
		 * the parallax reads. It is emLayeredRelief() for a pixel, a layer in part compared by its averaged height (marchCoverGLSL()).
		 * @note The masks are the ones of the pixel, computed once before the march (owner, 2026-12-28): only the heights
		 * are read again at each step, one per layer which lies there.
		 * @param texts Every layer in the order it is laid, the ground first; their relief words are written.
		 * @param triplanar Whether a layer of the stack is triplanar.
		 */
		[[nodiscard]]
		std::string
		marchFunctionGLSL (const std::vector< LayerText > & texts, bool triplanar) noexcept
		{
			std::string code{MarchFunctions};

			if ( triplanar )
			{
				code += MarchPlaneFunctions;
			}

			code +=
				"/* What the march of the parallax carries from a pixel: its place BEFORE any shift, and where each layer lies. */" "\n"
				"struct EmMarch" "\n"
				"{" "\n"
				"\t" "vec2 uv;" "\n"
				"\t" "vec2 dx;" "\n"
				"\t" "vec2 dy;" "\n"
				"\t" "vec3 tangent; /* Of the geometry, in the world: where u grows. */" "\n"
				"\t" "vec3 bitangent; /* Where v decreases. */" "\n"
				"\t" "float metresPerUV;" "\n"
				"\t" "float blendDepth; /* The depth of the blend of the stack, the one of the picture. */" "\n"
				"\t" "float broadLevel; /* The level of detail which averages over the depth of the relief, the repeats of a layer left out. */" "\n";

			if ( triplanar )
			{
				code +=
					"\t" "float broadLevelInWorld; /* The same for a layer read at the place in the world, in metres. */" "\n"
					"\t" "vec3 point;" "\n"
					"\t" "vec3 px;" "\n"
					"\t" "vec3 py;" "\n"
					"\t" "vec3 side;" "\n"
					"\t" "vec3 planes;" "\n";
			}

			if ( texts.size() > 1 )
			{
				code += "\t" "float masks[" + std::to_string(texts.size() - 1) + "];" "\n";
			}

			code +=
				"};" "\n\n"
				"/* How deep the stack digs 'shift' away from the pixel on its surface (the world, in metres), in metres. The" "\n"
				" * relief of each layer, laid as the picture lays them; a layer which covers in part is compared by its height" "\n"
				" * averaged over the depth of the relief, where the fine heights compared would cut walls. */" "\n"
				"float emReliefBy (in EmMarch m, vec3 shift)" "\n"
				"{" "\n"
				"\t" "const vec2 uv = m.uv + vec2(dot(shift, m.tangent), -dot(shift, m.bitangent)) / max(m.metresPerUV, 1.0e-6);" "\n";

			if ( triplanar )
			{
				code += "\t" "const vec3 point = m.point + shift;" "\n";
			}

			code +=
				"\t" "float emHeight = " + marchHeightGLSL(texts.front()) + ";" "\n"
				"\t" "float emRelief = (1.0 - emHeight) * " + layerDepthGLSL(texts.front(), "m") + ";" "\n";

			for ( size_t rank = 1; rank < texts.size(); ++rank )
			{
				code += marchCoverGLSL(texts[rank], rank);
			}

			code +=
				"\n"
				"\t" "return emRelief;" "\n"
				"}" "\n\n";

			return code;
		}

		/**
		 * @brief Returns the GLSL surface() runs before it reads its layers: the masks of the layers, computed once, then
		 * the march of the parallax, which leaves in 'emShiftedUV' (and 'emShiftedPoint') where the layers are read.
		 * @note The march is the one of a standard material (StandardResource::generateFragmentShaderCode()): steep
		 * parallax (N. Tatarchuk, "Practical Parallax Occlusion Mapping", GDC 2006), a bisection of the last interval
		 * (F. Policarpo, M. Oliveira, J. Comba, "Real-Time Relief Mapping on Arbitrary Polygonal Surfaces", I3D 2005),
		 * then the crossing interpolated in what is left. It runs along a shift of the pixel on its surface, in the
		 * world: a layer read at the coordinates and a triplanar one are read at the same place.
		 * @param texts Every layer in the order it is laid, the ground first; their relief words are written. The mask of
		 * each becomes the name of its variable.
		 * @param stepsWord The word of the block whose x is the count of layers of the march at a grazing view.
		 * @param triplanar Whether a layer of the stack is triplanar.
		 */
		[[nodiscard]]
		std::string
		marchGLSL (std::vector< LayerText > & texts, const std::string & stepsWord, bool triplanar) noexcept
		{
			const auto maxLayers = std::to_string(ReliefMarchMaxLayers);
			std::string code{"\t" "/* Where each layer lies, once: the march of the parallax reads the heights again, not the rules. */" "\n"};
			std::string masks;
			std::string depths;

			for ( size_t rank = 1; rank < texts.size(); ++rank )
			{
				auto & text = texts[rank];
				const auto name = laidMaskName(rank);

				code += "\t" "const float ";
				code += name;
				code += " = ";
				code += text.mask;
				code += ";" "\n";

				text.mask = name;

				if ( rank > 1 )
				{
					masks += ", ";
				}

				masks += name;
				depths += marchDepthsGLSL(text, name);
			}

			code +=
				"\n"
				"\t" "/* The parallax of the layers: what the geometry does not draw of their relief. The layers are read where the" "\n"
				"\t" " * view meets that relief, 'emShift' away from the pixel on its surface. */" "\n"
				"\t" "vec2 emShiftedUV = i.uv;" "\n";

			if ( triplanar )
			{
				code += "\t" "vec3 emShiftedPoint = emPlanePoint;" "\n";
			}

			code +=
				"\n"
				"\t" "{" "\n"
				"\t\t" "/* The depths of the layers which lie here, in metres: mixed by their masks, how far the relief shows; the" "\n"
				"\t\t" " * deepest, what the march goes down. */" "\n"
				"\t\t" "float emMixedDepth = " + layerDepthGLSL(texts.front()) + ";" "\n"
				"\t\t" "float emDeepest = emMixedDepth;" "\n" +
				depths +
				"\n"
				"\t\t" "/* The share the geometry leaves, times the fade of a relief which covers too few pixels. */" "\n"
				"\t\t" "const float emFade = i.relief.x * smoothstep(i.relief.w, i.relief.z, emMixedDepth * i.relief.y);" "\n"
				"\t\t" "const vec3 emView = transpose(i.tangentFrame) * i.viewDirection;" "\n"
				"\t\t" "const float emSteps = " + stepsWord + ".x;" "\n\n"
				"\t\t" "if ( emFade > 0.0 && emSteps >= 1.0 && emView.z > 0.0 && emDeepest > 0.0 )" "\n"
				"\t\t" "{" "\n"
				"\t\t\t" "/* A layer which covers in part is compared by its height averaged over the depth of the relief, never" "\n"
				"\t\t\t" " * over less than the footprint of the pixel: that width in metres, then in texels of a slice laid once" "\n"
				"\t\t\t" " * per unit, gives the level of detail of ONE read (an anisotropic one over that width cost as much as" "\n"
				"\t\t\t" " * the relief itself). */" "\n"
				"\t\t\t" "const float emBroadWidth = max(" + ReliefShareReachText + " * emDeepest, max(length(emDX), length(emDY)) * i.metresPerUV) * float(textureSize(emLayeredData, 0).x);" "\n"
				"\t\t\t" "const EmMarch emMarch = EmMarch(i.uv, emDX, emDY, i.tangentFrame[0], i.tangentFrame[1], i.metresPerUV, emDepth, log2(emBroadWidth / max(i.metresPerUV, 1.0e-6)) + (" + ReliefShareLevelText + ")" +
				( triplanar ? std::string{", log2(emBroadWidth) + ("} + ReliefShareLevelText + "), emPlanePoint, emPX, emPY, emSide, emPlanes" : std::string{} ) +
				( texts.size() > 1 ? ", float[" + std::to_string(texts.size() - 1) + "](" + masks + ")" : std::string{} ) +
				");" "\n"
				"\t\t\t" "/* More layers at grazing angles, where a step covers more texels; fewer as the relief fades. */" "\n"
				"\t\t\t" "const float emLayers = clamp(floor(mix(emSteps, emSteps * 0.25, emView.z) * emFade), 1.0, " + maxLayers + ".0);" "\n"
				"\t\t\t" "const float emLayerDepth = 1.0 / emLayers;" "\n"
				"\t\t\t" "/* What the whole depth shifts the pixel by. The /z is the parallax proper; bounded at 0.2 (78 degrees) so" "\n"
				"\t\t\t" " * a grazing view shifts by five depths at most. */" "\n"
				"\t\t\t" "const vec3 emSlide = (i.tangentFrame[0] * emView.x + i.tangentFrame[1] * emView.y) * (-emDeepest * emFade / max(emView.z, 0.2));" "\n"
				"\t\t\t" "const float emScale = 1.0 / emDeepest;" "\n"
				"\t\t\t" "float emCurrentLayer = 0.0;" "\n"
				"\t\t\t" "float emCurrentDepth = emReliefBy(emMarch, vec3(0.0)) * emScale;" "\n"
				"\t\t\t" "float emPreviousLayer = 0.0;" "\n"
				"\t\t\t" "float emPreviousDepth = emCurrentDepth;" "\n\n"
				"\t\t\t" "for ( int emIndex = 0; emIndex < " + maxLayers + "; ++emIndex )" "\n"
				"\t\t\t" "{" "\n"
				"\t\t\t\t" "if ( float(emIndex) >= emLayers || emCurrentLayer >= emCurrentDepth )" "\n"
				"\t\t\t\t" "{" "\n"
				"\t\t\t\t\t" "break;" "\n"
				"\t\t\t\t" "}" "\n\n"
				"\t\t\t\t" "emPreviousLayer = emCurrentLayer;" "\n"
				"\t\t\t\t" "emPreviousDepth = emCurrentDepth;" "\n"
				"\t\t\t\t" "emCurrentLayer += emLayerDepth;" "\n"
				"\t\t\t\t" "emCurrentDepth = emReliefBy(emMarch, emSlide * emCurrentLayer) * emScale;" "\n"
				"\t\t\t" "}" "\n\n"
				"\t\t\t" "/* The surface crosses the view between the two last layers: that interval is bisected, one linear step" "\n"
				"\t\t\t" " * alone leaves the layers visible as slices on every slope which faces the eye. */" "\n"
				"\t\t\t" "for ( int emStep = 0; emStep < " + std::to_string(ReliefMarchRefinements) + "; ++emStep )" "\n"
				"\t\t\t" "{" "\n"
				"\t\t\t\t" "const float emMiddleLayer = 0.5 * (emPreviousLayer + emCurrentLayer);" "\n"
				"\t\t\t\t" "const float emMiddleDepth = emReliefBy(emMarch, emSlide * emMiddleLayer) * emScale;" "\n\n"
				"\t\t\t\t" "if ( emMiddleLayer >= emMiddleDepth )" "\n"
				"\t\t\t\t" "{" "\n"
				"\t\t\t\t\t" "emCurrentLayer = emMiddleLayer;" "\n"
				"\t\t\t\t\t" "emCurrentDepth = emMiddleDepth;" "\n"
				"\t\t\t\t" "}" "\n"
				"\t\t\t\t" "else" "\n"
				"\t\t\t\t" "{" "\n"
				"\t\t\t\t\t" "emPreviousLayer = emMiddleLayer;" "\n"
				"\t\t\t\t\t" "emPreviousDepth = emMiddleDepth;" "\n"
				"\t\t\t\t" "}" "\n"
				"\t\t\t" "}" "\n\n"
				"\t\t\t" "const float emAfter = emCurrentDepth - emCurrentLayer;" "\n"
				"\t\t\t" "const float emBefore = emPreviousDepth - emPreviousLayer;" "\n"
				"\t\t\t" "const float emSpan = emAfter - emBefore;" "\n"
				"\t\t\t" "const float emCrossing = abs(emSpan) > 0.00001 ? clamp(emAfter / emSpan, 0.0, 1.0) : 0.0;" "\n"
				"\t\t\t" "const vec3 emShift = emSlide * mix(emCurrentLayer, emPreviousLayer, emCrossing);" "\n\n"
				"\t\t\t" "emShiftedUV = i.uv + vec2(dot(emShift, i.tangentFrame[0]), -dot(emShift, i.tangentFrame[1])) / max(i.metresPerUV, 1.0e-6);" "\n";

			if ( triplanar )
			{
				code += "\t\t\t" "emShiftedPoint = emPlanePoint + emShift;" "\n";
			}

			code +=
				"\t\t" "}" "\n"
				"\t" "}" "\n\n";

			for ( auto & text : texts )
			{
				text.uv = "emShiftedUV";
				text.point = "emShiftedPoint";
			}

			return code;
		}
	}

	/** @brief What the reading of one layer's material carries from one component to the next. */
	struct LayeredResource::Intake final
	{
		/* The first texture of the layer gives the scale of its coordinates: a slice has one. */
		std::optional< Math::Vector< 3, float > > textureScale;
		/* What the layer does not take from its material, for one trace. */
		std::string ignored;
		size_t index{0};

		/** @brief Notes something the layer does not take from its material. */
		void
		ignore (const char * what) noexcept
		{
			if ( !ignored.empty() )
			{
				ignored += ", ";
			}

			ignored += what;
		}

		/**
		 * @brief Asks for the image of a component, when the component is a 2D texture.
		 * @param material The layered material, which the image becomes a dependency of.
		 * @param definition The definition of the layer's material.
		 * @param type The component.
		 * @param target Where the image goes. Left empty when the component is not a 2D texture.
		 * @return bool False, traced, when the image is unknown or cannot be a dependency.
		 */
		[[nodiscard]]
		bool
		takeImage (LayeredResource & material, const SurfaceDefinition & definition, ComponentType type, std::shared_ptr< ImageResource > & target) noexcept
		{
			const auto & component = definition.component(type);

			if ( component.filling == Filling::Texture && component.texture.kind != FillingType::Texture )
			{
				this->ignore(to_cstring(type));

				return true;
			}

			if ( !isImage(component) )
			{
				return true;
			}

			if ( !textureScale.has_value() )
			{
				textureScale = component.texture.UVWScale;
			}
			else if ( *textureScale != component.texture.UVWScale )
			{
				this->ignore("a second scale of the coordinates");
			}

			target = material.requestImage(index, component.texture.resourceName);

			return target != nullptr;
		}

		/**
		 * @brief Takes what fills one channel of the data slice: the texture channel of a component, or its value.
		 * @param material The layered material.
		 * @param definition The definition of the layer's material.
		 * @param type The component.
		 * @param target The source of the channel, its constant already set to the neutral value.
		 * @return bool False, traced, when the image is unknown or cannot be a dependency.
		 */
		[[nodiscard]]
		bool
		takeChannel (LayeredResource & material, const SurfaceDefinition & definition, ComponentType type, ChannelSource & target) noexcept
		{
			const auto & component = definition.component(type);

			if ( component.filling == Filling::Value )
			{
				target.constant = toByte(component.value);
			}

			if ( !this->takeImage(material, definition, type, target.image) )
			{
				return false;
			}

			if ( target.image != nullptr )
			{
				target.channel = component.texture.sourceChannel;
				target.factor = component.factor;
			}

			return true;
		}
	};

	/** @brief The slices of the three arrays while they are composed, one per layer in each. */
	struct LayeredResource::SliceSet final
	{
		std::vector< Pixmap8 > albedo;
		std::vector< Pixmap8 > normal;
		std::vector< Pixmap8 > data;

		/** @brief Returns the slices of one array. */
		[[nodiscard]]
		std::vector< Pixmap8 > &
		of (ArrayUsage usage) noexcept
		{
			switch ( usage )
			{
				case ArrayUsage::Albedo :
					return albedo;

				case ArrayUsage::Normal :
					return normal;

				case ArrayUsage::Data :
					break;
			}

			return data;
		}

		/** @brief Returns the last word of the name of an array texture. */
		[[nodiscard]]
		static
		const char *
		roleName (ArrayUsage usage) noexcept
		{
			switch ( usage )
			{
				case ArrayUsage::Albedo :
					return "Albedo";

				case ArrayUsage::Normal :
					return "Normal";

				case ArrayUsage::Data :
					break;
			}

			return "Data";
		}

		/** @brief States what an array texture holds, before its slices are loaded: it decides its format. */
		[[nodiscard]]
		static
		bool
		stateUsage (TextureResource::Texture2DArray & array, ArrayUsage usage) noexcept
		{
			switch ( usage )
			{
				case ArrayUsage::Albedo :
					return array.enableSRGB(true);

				case ArrayUsage::Normal :
					return array.enableNormalMap(true);

				case ArrayUsage::Data :
					break;
			}

			return array.enableDataAlpha(true);
		}

		/**
		 * @brief Adds the three slices of one more layer, RGBA.
		 * @param side The side of a slice, in texels.
		 * @return bool False when a slice cannot be allocated.
		 */
		[[nodiscard]]
		bool
		addLayer (uint32_t side) noexcept
		{
			return
				albedo.emplace_back().initialize(side, side, PixelFactory::ChannelMode::RGBA) &&
				normal.emplace_back().initialize(side, side, PixelFactory::ChannelMode::RGBA) &&
				data.emplace_back().initialize(side, side, PixelFactory::ChannelMode::RGBA);
		}

		/** @brief Writes the last albedo slice: the colour of the image or of the file, an opaque alpha. */
		[[nodiscard]]
		bool
		composeAlbedo (const Layer & layer, SliceSources & sources) noexcept
		{
			auto & slice = albedo.back();

			if ( layer.albedo == nullptr )
			{
				return
					slice.fillChannel(Channel::Red, layer.albedoRed) &&
					slice.fillChannel(Channel::Green, layer.albedoGreen) &&
					slice.fillChannel(Channel::Blue, layer.albedoBlue) &&
					slice.fillChannel(Channel::Alpha, uint8_t{255});
			}

			const auto * pixels = sources.get(layer.albedo, true);

			return pixels != nullptr &&
				writeChannel(slice, Channel::Red, *pixels, Channel::Red, {}) &&
				writeChannel(slice, Channel::Green, *pixels, Channel::Green, {}) &&
				writeChannel(slice, Channel::Blue, *pixels, Channel::Blue, {}) &&
				slice.fillChannel(Channel::Alpha, uint8_t{255});
		}

		/** @brief Writes the last normal slice: X and Y, the only ones a normal map texture keeps; flat without an image. */
		[[nodiscard]]
		bool
		composeNormal (const Layer & layer, SliceSources & sources) noexcept
		{
			auto & slice = normal.back();

			if ( !slice.fillChannel(Channel::Blue, uint8_t{255}) || !slice.fillChannel(Channel::Alpha, uint8_t{255}) )
			{
				return false;
			}

			if ( layer.normal == nullptr )
			{
				return slice.fillChannel(Channel::Red, uint8_t{128}) && slice.fillChannel(Channel::Green, uint8_t{128});
			}

			const auto * pixels = sources.get(layer.normal, false);

			if ( pixels == nullptr )
			{
				return false;
			}

			/* A grey image is no normal map. */
			if ( pixels->colorCount< size_t >() < 3 )
			{
				return slice.fillChannel(Channel::Red, uint8_t{128}) && slice.fillChannel(Channel::Green, uint8_t{128});
			}

			return
				writeChannel(slice, Channel::Red, *pixels, Channel::Red, {}) &&
				writeChannel(slice, Channel::Green, *pixels, Channel::Green, {});
		}

		/** @brief Writes one channel of a data slice from its source: a channel of an image, or a constant. */
		[[nodiscard]]
		static
		bool
		writeSource (Pixmap8 & slice, Channel output, const ChannelSource & source, SliceSources & sources) noexcept
		{
			if ( source.image == nullptr )
			{
				return slice.fillChannel(output, source.constant);
			}

			const auto * pixels = sources.get(source.image, false);

			return pixels != nullptr && writeChannel(slice, output, *pixels, source.channel, {.factor = source.factor, .inverted = source.inverted});
		}

		/** @brief Writes the last data slice: occlusion, roughness, metalness, height. */
		[[nodiscard]]
		bool
		composeData (const Layer & layer, SliceSources & sources) noexcept
		{
			auto & slice = data.back();

			return
				writeSource(slice, Channel::Red, layer.occlusion, sources) &&
				writeSource(slice, Channel::Green, layer.roughness, sources) &&
				writeSource(slice, Channel::Blue, layer.metalness, sources) &&
				writeSource(slice, Channel::Alpha, layer.height, sources);
		}
	};

	namespace
	{
		/**
		 * @brief The most a definition nests a number ("Layers/1/Rule/0/Noise/Scale" is six deep), and the most numbers
		 * of one are listed: what bounds the walk of a definition, whose unknown keys are not read by anything.
		 */
		constexpr size_t DefinitionMaxDepth{8};
		constexpr size_t DefinitionMaxNumbers{2048};

		/** @brief The powers of ten a float of a definition is rounded with: exact in a double up to 10^22. */
		constexpr std::array< double, 19 > PowersOfTen{1.0e0, 1.0e1, 1.0e2, 1.0e3, 1.0e4, 1.0e5, 1.0e6, 1.0e7, 1.0e8, 1.0e9, 1.0e10, 1.0e11, 1.0e12, 1.0e13, 1.0e14, 1.0e15, 1.0e16, 1.0e17, 1.0e18};

		/**
		 * @brief Returns the double of the shortest decimal which gives a float back: what a person would have written
		 * in the file (0.3, where the float itself is 0.300000011920929).
		 * @note Outside 10^-9 .. 10^9 the float itself is returned: no number of a definition lives there, and the
		 * products below stay exact inside.
		 */
		[[nodiscard]]
		double
		shortestDecimal (float value) noexcept
		{
			const auto exact = static_cast< double >(value);
			const auto magnitude = std::fabs(exact);

			if ( !std::isfinite(value) || magnitude < 1.0e-9 || magnitude >= 1.0e9 )
			{
				return exact;
			}

			/* NOTE: A float needs nine significant digits at most: the loop ends before the product leaves the integers a
			 * double holds exactly, and the quotient of two exact values is the double nearest to the decimal. */
			for ( const auto power : PowersOfTen )
			{
				const auto decimal = std::round(exact * power) / power;

				if ( static_cast< float >(decimal) == value )
				{
					return decimal;
				}
			}

			return exact;
		}

		/** @brief Returns whether a number of a definition can change in a material in use: not the size of a slice, not the mask of a layer. */
		[[nodiscard]]
		bool
		isTunablePath (std::string_view path) noexcept
		{
			if ( path == LayeredResource::JKSliceSize )
			{
				return false;
			}

			/* "Layers/<rank>/Mask" */
			constexpr std::string_view Layers{"Layers/"};
			constexpr std::string_view Mask{"/Mask"};

			if ( !path.starts_with(Layers) || !path.ends_with(Mask) || path.size() <= Layers.size() + Mask.size() )
			{
				return true;
			}

			const auto rank = path.substr(Layers.size(), path.size() - Layers.size() - Mask.size());

			return rank.find('/') != std::string_view::npos;
		}

		/** @brief One node of a definition to visit: where it is, the same node as the file gave it (null when it has
		 * none), its path, its depth. */
		struct DefinitionVisit final
		{
			const Json::Value * node{nullptr};
			const Json::Value * loaded{nullptr};
			std::string path;
			size_t depth{0};
		};

		/**
		 * @brief Lists what a node of a definition holds, in its order: the members of an object, the values of an array.
		 * @param visit The node.
		 * @param children Where they are listed; emptied first.
		 */
		void
		listChildren (const DefinitionVisit & visit, std::vector< DefinitionVisit > & children) noexcept
		{
			const auto & node = *visit.node;
			const auto & loaded = *visit.loaded;
			const auto & none = Json::Value::nullSingleton();
			const auto prefix = visit.path.empty() ? std::string{} : visit.path + '/';

			children.clear();

			if ( node.isObject() )
			{
				const bool loadedObject = loaded.isObject();

				for ( const auto & key : node.getMemberNames() )
				{
					/* A key a path cannot spell names nothing a path reaches. */
					if ( key.empty() || key.find('/') != std::string::npos )
					{
						continue;
					}

					children.push_back({.node = &node[key], .loaded = loadedObject && loaded.isMember(key) ? &loaded[key] : &none, .path = prefix + key, .depth = visit.depth + 1});
				}

				return;
			}

			if ( !node.isArray() )
			{
				return;
			}

			const bool loadedArray = loaded.isArray();

			for ( Json::ArrayIndex index = 0; index < node.size(); ++index )
			{
				children.push_back({.node = &node[index], .loaded = loadedArray && index < loaded.size() ? &loaded[index] : &none, .path = prefix + std::to_string(index), .depth = visit.depth + 1});
			}
		}

		/**
		 * @brief Lists the numbers of a definition, in its order.
		 * @note A walk with its own stack, bounded: DefinitionMaxDepth deep, DefinitionMaxNumbers numbers. What is
		 * deeper or beyond is not listed (the keys nothing reads may hold anything).
		 * @param root The definition, as it is now.
		 * @param loadedRoot The definition as the file gave it.
		 * @param numbers Where they are listed.
		 */
		void
		collectNumbers (const Json::Value & root, const Json::Value & loadedRoot, std::vector< LayeredResource::TunedNumber > & numbers) noexcept
		{
			std::vector< DefinitionVisit > pending;
			std::vector< DefinitionVisit > children;
			pending.push_back({.node = &root, .loaded = &loadedRoot, .path = {}, .depth = 0});

			while ( !pending.empty() && numbers.size() < DefinitionMaxNumbers )
			{
				const auto visit = std::move(pending.back());
				pending.pop_back();

				if ( visit.node->isNumeric() )
				{
					if ( isTunablePath(visit.path) )
					{
						numbers.push_back({.path = visit.path, .value = *visit.node, .loaded = visit.loaded->isNumeric() ? *visit.loaded : Json::Value{}});
					}

					continue;
				}

				if ( visit.depth >= DefinitionMaxDepth )
				{
					continue;
				}

				listChildren(visit, children);

				/* The first child is visited first. */
				for ( auto & child : std::views::reverse(children) )
				{
					pending.push_back(std::move(child));
				}
			}
		}

		/**
		 * @brief Reads the rank a segment of a path names in an array: digits alone, four at most.
		 * @param segment The segment.
		 * @return std::optional< Json::ArrayIndex > Nothing when the segment is not such a rank.
		 */
		[[nodiscard]]
		std::optional< Json::ArrayIndex >
		rankOf (std::string_view segment) noexcept
		{
			constexpr size_t MaxDigits{4};

			if ( segment.empty() || segment.size() > MaxDigits )
			{
				return std::nullopt;
			}

			Json::ArrayIndex rank = 0;

			for ( const char digit : segment )
			{
				if ( digit < '0' || digit > '9' )
				{
					return std::nullopt;
				}

				rank = (rank * 10) + static_cast< Json::ArrayIndex >(digit - '0');
			}

			return rank;
		}

		/**
		 * @brief Returns the number a path names in a definition, or the place of a number the definition does not hold
		 * yet: the last key of a path may be a new member of the object the rest of the path names (a "BlendDepth" the
		 * file left to its default), which is then created, null. What reads the definition says whether it is a number
		 * of a layered material.
		 * @param root The definition.
		 * @param path The keys and the ranks down to the number, joined by '/'.
		 * @param why Why the path names no number, when it does not.
		 * @return Json::Value * nullptr when the path names no number.
		 */
		[[nodiscard]]
		Json::Value *
		numberAt (Json::Value & root, std::string_view path, std::string & why) noexcept
		{
			auto * node = &root;

			for ( size_t depth = 0; depth <= DefinitionMaxDepth; ++depth )
			{
				const auto slash = path.find('/');
				const auto segment = path.substr(0, slash);

				if ( segment.empty() )
				{
					break;
				}

				if ( node->isObject() )
				{
					const std::string key{segment};

					/* Only a number is added, never an object on the way to one. */
					if ( !node->isMember(key) && slash != std::string_view::npos )
					{
						why = "the definition of the material has no '" + key + "' there";

						return nullptr;
					}

					node = &(*node)[key];
				}
				else if ( node->isArray() )
				{
					const auto rank = rankOf(segment);

					if ( !rank.has_value() || *rank >= node->size() )
					{
						why = "'" + std::string{segment} + "' is not the rank of one of the " + std::to_string(node->size()) + " there (the first is 0)";

						return nullptr;
					}

					node = &(*node)[*rank];
				}
				else
				{
					why = "'" + std::string{segment} + "' is under a value which holds nothing";

					return nullptr;
				}

				if ( slash == std::string_view::npos )
				{
					if ( node->isNumeric() || node->isNull() )
					{
						return node;
					}

					why = "what the path names is not a number";

					return nullptr;
				}

				path.remove_prefix(slash + 1);
			}

			why = "the path names no number of the definition of the material";

			return nullptr;
		}

		/** @brief Writes why a layer is refused. */
		[[nodiscard]]
		std::string
		layerRefusal (size_t index, const char * reason) noexcept
		{
			return "layer " + std::to_string(index) + ": " + reason;
		}

		/** @brief Writes why the rules refuse a rule. */
		[[nodiscard]]
		std::string
		ruleRefusal (const LayerRules::Refusal & refused, const std::string & owner) noexcept
		{
			if ( refused.term < 0 )
			{
				return "the 'Rule' of " + owner + ": " + refused.reason;
			}

			return "term " + std::to_string(refused.term) + " of the rule of " + owner + ": " + refused.reason;
		}
	}
	LayeredResource::LayeredResource (Resources::AbstractServiceProvider & serviceProvider, const std::string & name, uint32_t resourceFlags) noexcept
		: AbstractSurface{serviceProvider, name, resourceFlags}
	{

	}

	LayeredResource::~LayeredResource ()
	{
		/* The sets first, before the array textures they point to (members of this class, destroyed before the level's). */
		this->destroy();
	}

	bool
	LayeredResource::load () noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		/* One grey layer made of constants: nothing to read, nothing to resize. */
		m_stack.sliceSize = 4;
		m_stack.parallaxIterations = -1;
		m_stack.layers.clear();
		m_stack.rules.clear();
		/* Always accepted: the first layer of an empty stack, without a rule. */
		static_cast< void >(m_stack.rules.addLayer(nullptr));

		auto & layer = m_stack.layers.emplace_back();
		layer.materialName = "(neutral)";
		layer.albedoRed = 128;
		layer.albedoGreen = 128;
		layer.albedoBlue = 128;
		layer.roughness.constant = toByte(SurfaceDefinition::DefaultRoughness);
		layer.metalness.constant = toByte(SurfaceDefinition::DefaultMetalness);
		layer.height.constant = NeutralHeight;

		this->finalize();

		return this->setLoadSuccess(true);
	}

	bool
	LayeredResource::load (const Json::Value & data) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		if ( !data.isObject() )
		{
			TraceError{ClassId} << "The layered material '" << this->name() << "' is not a JSON object !";

			return this->setLoadSuccess(false);
		}

		Stack stack;
		std::string why;

		if ( !this->read(data, stack, nullptr, why) )
		{
			/* NOTE: Without a sentence, what refused the definition has traced why (an image of a layer's material). */
			if ( !why.empty() )
			{
				TraceError{ClassId} << "The layered material '" << this->name() << "' is refused: " << why << " !";
			}

			/* A refused material holds no layer: nothing half read is left to whoever asks its rules. */
			return this->setLoadSuccess(false);
		}

		m_stack = std::move(stack);

		{
			const MutexLock lock{m_tuningAccess};

			m_definition = data;
			m_loadedDefinition = data;
		}

		this->finalize();

		return this->setLoadSuccess(true);
	}

	bool
	LayeredResource::read (const Json::Value & data, Stack & stack, const std::vector< Layer > * known, std::string & why) noexcept
	{
		const auto refuse = [&why] (const char * reason) {
			why = reason;

			return false;
		};

		stack = Stack{};

		if ( data.isMember(JKSliceSize) )
		{
			const auto sliceSize = FastJSON::getValue< uint32_t >(data, JKSliceSize);

			if ( !sliceSize.has_value() || ( *sliceSize != 512U && *sliceSize != 1024U && *sliceSize != 2048U ) )
			{
				return refuse("its 'SliceSize' is 512, 1024 or 2048");
			}

			stack.sliceSize = *sliceSize;
		}

		if ( data.isMember(JKBlendDepth) )
		{
			const auto blendDepth = FastJSON::getValue< float >(data, JKBlendDepth);

			if ( !blendDepth.has_value() || *blendDepth < 0.01F || *blendDepth > 1.0F )
			{
				return refuse("its 'BlendDepth' is a number from 0.01 to 1");
			}

			stack.rules.setBlendDepth(*blendDepth);
		}

		if ( data.isMember(JKParallaxIterations) )
		{
			const auto iterations = FastJSON::getValue< int32_t >(data, JKParallaxIterations);

			static_assert(ReliefMarchMaxLayers == 64, "The refusal below names this bound.");

			if ( !iterations.has_value() || *iterations < 0 || *iterations > ReliefMarchMaxLayers )
			{
				return refuse("its 'ParallaxIterations' is a count from 0 to 64");
			}

			stack.parallaxIterations = *iterations;
		}

		if ( const auto * reason = readStackOptions(data, stack); reason != nullptr )
		{
			return refuse(reason);
		}

		/* Before the layers: a layer says how much of it its 'Porosity' is worth. */
		if ( !parseWetness(data, stack, why) )
		{
			return false;
		}

		if ( !data.isMember(JKLayers) || !data[JKLayers].isArray() || data[JKLayers].empty() )
		{
			return refuse("its 'Layers' is an array of one layer at least");
		}

		const auto & layers = data[JKLayers];

		if ( layers.size() > MaxLayers )
		{
			return refuse("it stacks more than 16 layers");
		}

		if ( known != nullptr && layers.size() != known->size() )
		{
			return refuse("the count of its layers does not change while it is in use");
		}

		stack.layers.reserve(layers.size());

		for ( Json::ArrayIndex index = 0; index < layers.size(); ++index )
		{
			if ( !this->parseLayer(index, layers[index], stack, known, why) )
			{
				return false;
			}
		}

		return true;
	}

	bool
	LayeredResource::parseLayer (size_t index, const Json::Value & node, Stack & stack, const std::vector< Layer > * known, std::string & why) noexcept
	{
		const auto refuse = [&why, index] (const char * reason) {
			why = layerRefusal(index, reason);

			return false;
		};

		const bool loading = known == nullptr;
		std::string materialName;

		if ( const auto * const reason = readLayerMaterialName(node, materialName); reason != nullptr )
		{
			return refuse(reason);
		}

		/* A material in use is read again for its numbers (setNumber()): what a layer took from its material is kept. */
		std::optional< SurfaceDefinition > definition;

		if ( loading )
		{
			if ( const auto * const reason = this->readLayerMaterial(materialName, definition.emplace()); reason != nullptr )
			{
				return refuse(reason);
			}
		}
		else if ( index >= known->size() || (*known)[index].materialName != materialName )
		{
			return refuse("its 'Material' does not change while the material is in use");
		}

		auto & layer = loading ? stack.layers.emplace_back() : stack.layers.emplace_back((*known)[index]);
		layer.materialName = materialName;
		/* What the file of the stack says of the layer is read from nothing, each time. */
		layer.scale = {1.0F, 1.0F};
		layer.farRatio = 0.0F;
		layer.porosity = DerivedPorosity;
		layer.reliefMetres = 0.0F;
		layer.triplanar = false;

		if ( const auto * const reason = readLayerPlacement(node, layer); reason != nullptr )
		{
			return refuse(reason);
		}

		if ( definition.has_value() && !this->takeDefinition(index, *definition, layer) )
		{
			/* Traced by what refused it. */
			why.clear();

			return false;
		}

		/* What the material of the layer does to the coordinates, and digs: a triplanar layer keeps its metres. */
		layer.scale = {layer.scale.x() * layer.textureScale.x(), layer.scale.y() * layer.textureScale.y()};
		layer.reliefScale = layer.materialReliefScale;

		if ( const auto * const reason = this->readLayerOptions(index, node, layer, stack, loading); reason != nullptr )
		{
			return refuse(reason);
		}

		if ( index == 0 && definition.has_value() )
		{
			/* What the physics and the sounds read: the ground's (one contact material per surface). */
			this->physicalMaterial() = definition->physicalMaterial();
		}

		return this->addLayerRule(index, node, stack, loading, why);
	}

	const char *
	LayeredResource::readLayerMaterialName (const Json::Value & node, std::string & name) noexcept
	{
		if ( !node.isObject() )
		{
			return "it is not a JSON object";
		}

		auto materialName = FastJSON::getValue< std::string >(node, JKMaterial);

		if ( !materialName.has_value() || materialName->empty() )
		{
			return "its 'Material' is not the name of a material";
		}

		name = std::move(*materialName);

		return nullptr;
	}

	const char *
	LayeredResource::readLayerPlacement (const Json::Value & node, Layer & layer) noexcept
	{
		if ( node.isMember(JKProjection) )
		{
			const auto projection = FastJSON::getValue< std::string >(node, JKProjection);

			if ( !projection.has_value() || ( *projection != ProjectionUV && *projection != ProjectionTriplanar ) )
			{
				return R"(its 'Projection' is "UV" or "Triplanar")";
			}

			layer.triplanar = *projection == ProjectionTriplanar;
		}

		return layer.triplanar ? readTiles(node, layer.scale, layer.farRatio) : readRepeats(node, layer.scale, layer.farRatio);
	}

	const char *
	LayeredResource::readLayerOptions (size_t index, const Json::Value & node, Layer & layer, const Stack & stack, bool loading) const noexcept
	{
		if ( node.isMember(JKPorosity) )
		{
			const auto porosity = FastJSON::getValue< float >(node, JKPorosity);

			if ( !porosity.has_value() || *porosity < 0.0F || *porosity > 1.0F )
			{
				return "its 'Porosity' is a number from 0 to 1";
			}

			layer.porosity = *porosity;

			if ( loading && !stack.rules.hasWetness() )
			{
				TraceWarning{ClassId} << "Layer " << index << " of the layered material '" << this->name() << "' gives a 'Porosity', which only a 'Wetness' reads: the material has none.";
			}
		}

		if ( !node.isMember(JKReliefDepth) )
		{
			return nullptr;
		}

		const auto depth = FastJSON::getValue< float >(node, JKReliefDepth);

		static_assert(LargestReliefDepth == 10.0F, "The refusal below names this bound.");

		if ( !depth.has_value() || !std::isfinite(*depth) || *depth < 0.0F || *depth > LargestReliefDepth )
		{
			return "its 'ReliefDepth' is a number of metres from 0 to 10";
		}

		if ( layer.height.image != nullptr )
		{
			layer.reliefScale = 0.0F;
			layer.reliefMetres = *depth;
		}
		else if ( loading )
		{
			/* A height which is the same everywhere would sink the whole layer, not carve it. Said once, when the
			 * file is loaded. */
			TraceWarning{ClassId} << "Layer " << index << " of the layered material '" << this->name() << "' gives a 'ReliefDepth', and its material has no height map: the layer has no relief.";
		}

		return nullptr;
	}

	bool
	LayeredResource::addLayerRule (size_t index, const Json::Value & node, Stack & stack, bool loading, std::string & why) const noexcept
	{
		const bool ruled = node.isMember(JKRule);

		if ( ruled && index == 0 && loading )
		{
			TraceWarning{ClassId} << "Layer 0 of the layered material '" << this->name() << "' is the ground, drawn everywhere: its 'Rule' is ignored.";
		}

		auto paintedBy = LayerRules::NoMask;

		if ( node.isMember(JKMask) )
		{
			const auto mask = FastJSON::getValue< uint32_t >(node, JKMask);

			if ( !mask.has_value() || *mask >= LayerRules::MaskCount )
			{
				why = layerRefusal(index, "its 'Mask' is one of the four masks of a surface, from 0 to 3");

				return false;
			}

			paintedBy = static_cast< uint8_t >(*mask);

			if ( stack.rules.paintedLayer(paintedBy) != stack.rules.layerCount() )
			{
				why = layerRefusal(index, "its 'Mask' already paints a layer under it (a mask paints one layer)");

				return false;
			}
		}

		/* One rule per layer, in the order of stack.layers. */
		const auto refused = stack.rules.addLayer(ruled && index > 0 ? &node[JKRule] : nullptr, paintedBy);

		if ( refused.reason == nullptr )
		{
			return true;
		}

		why = ruleRefusal(refused, "layer " + std::to_string(index));

		return false;
	}

	bool
	LayeredResource::parseWetness (const Json::Value & data, Stack & stack, std::string & why) noexcept
	{
		if ( !data.isMember(JKWetness) )
		{
			return true;
		}

		const auto & wetness = data[JKWetness];

		if ( !wetness.isObject() || !wetness.isMember(JKRule) )
		{
			why = "its 'Wetness' is a JSON object which holds a 'Rule'";

			return false;
		}

		if ( wetness.isMember(JKSheet) )
		{
			const auto & sheet = wetness[JKSheet];
			const auto depth = sheet.isObject() ? FastJSON::getValue< float >(sheet, JKDepth) : std::nullopt;

			if ( !depth.has_value() || *depth <= 0.0F || *depth > SheetMaxDepth )
			{
				static_assert(SheetMaxDepth == 4.0F, "The refusal below names this bound.");

				why = "the 'Sheet' of its 'Wetness' is a JSON object whose 'Depth' is a number of metres above 0, 4 at most";

				return false;
			}

			stack.sheetDepth = *depth;

			if ( sheet.isMember(JKRoughness) )
			{
				const auto roughness = FastJSON::getValue< float >(sheet, JKRoughness);

				if ( !roughness.has_value() || *roughness < 0.0F || *roughness > 1.0F )
				{
					why = "the 'Roughness' of the 'Sheet' of its 'Wetness' is a number from 0 to 1";

					return false;
				}

				stack.sheetRoughness = *roughness;
			}
		}

		const auto refused = stack.rules.setWetness(wetness[JKRule]);

		if ( refused.reason == nullptr )
		{
			return true;
		}

		why = ruleRefusal(refused, "its wetness");

		return false;
	}

	const char *
	LayeredResource::readStackOptions (const Json::Value & data, Stack & stack) noexcept
	{
		if ( data.isMember(JKFarTileSize) )
		{
			const auto farTileSize = FastJSON::getValue< float >(data, JKFarTileSize);

			if ( !farTileSize.has_value() || *farTileSize < 0.005F || *farTileSize > 1.0F )
			{
				return "its 'FarTileSize' is a share of the height of the view, from 0.005 to 1";
			}

			stack.farTileSize = *farTileSize;
		}

		if ( !data.isMember(JKVariation) )
		{
			return nullptr;
		}

		const auto & variation = data[JKVariation];

		if ( !variation.isObject() )
		{
			return "its 'Variation' is not a JSON object";
		}

		const auto amplitude = FastJSON::getValue< float >(variation, LayerRules::JKAmplitude);

		if ( !amplitude.has_value() || *amplitude < 0.0F || *amplitude > 1.0F )
		{
			return "its 'Variation' has an 'Amplitude' from 0 to 1";
		}

		stack.variationAmplitude = *amplitude;

		return stack.rules.readField(variation, stack.variationField);
	}

	std::shared_ptr< ImageResource >
	LayeredResource::requestImage (size_t index, const std::string & imageName) noexcept
	{
		auto * container = this->serviceProvider().container< ImageResource >();

		/* NOTE: An unknown name would give the default image, silently on the screen. */
		if ( container == nullptr || !container->isResourceExists(imageName) )
		{
			TraceError{ClassId} << "Layer " << index << " of the layered material '" << this->name() << "' is refused: '" << imageName << "' is not an image of the store !";

			return nullptr;
		}

		auto image = container->getResource(imageName);

		if ( image == nullptr || !this->addDependency(image) )
		{
			TraceError{ClassId} << "Layer " << index << " of the layered material '" << this->name() << "' is refused: the image '" << imageName << "' cannot be loaded !";

			return nullptr;
		}

		return image;
	}

	bool
	LayeredResource::takeDefinition (size_t index, const SurfaceDefinition & definition, Layer & layer) noexcept
	{
		Intake intake;
		intake.index = index;

		if ( !intake.takeImage(*this, definition, ComponentType::Albedo, layer.albedo) || !intake.takeImage(*this, definition, ComponentType::Normal, layer.normal) )
		{
			return false;
		}

		if ( const auto & albedo = definition.component(ComponentType::Albedo); albedo.filling == Filling::Color )
		{
			/* The colour of a file is written as is: the slice is read as sRGB, like a colour texture. */
			layer.albedoRed = toByte(albedo.color.red());
			layer.albedoGreen = toByte(albedo.color.green());
			layer.albedoBlue = toByte(albedo.color.blue());
		}

		layer.normalScale = layer.normal != nullptr ? definition.component(ComponentType::Normal).factor : 1.0F;

		/* The neutral values: what a channel holds when the material says nothing of it. */
		layer.occlusion.constant = 255;
		layer.roughness.constant = toByte(SurfaceDefinition::DefaultRoughness);
		layer.metalness.constant = toByte(SurfaceDefinition::DefaultMetalness);
		layer.height.constant = NeutralHeight;

		/* The height says which layer wins at a border, and moves the vertices of a mesh-shading surface. */
		if ( !intake.takeChannel(*this, definition, ComponentType::AmbientOcclusion, layer.occlusion) ||
			!intake.takeChannel(*this, definition, ComponentType::Roughness, layer.roughness) ||
			!intake.takeChannel(*this, definition, ComponentType::Metalness, layer.metalness) ||
			!intake.takeImage(*this, definition, ComponentType::Displacement, layer.height.image) )
		{
			return false;
		}

		layer.roughness.inverted = layer.roughness.image != nullptr && definition.roughness().inverted;

		if ( layer.height.image != nullptr )
		{
			const auto & height = definition.component(ComponentType::Displacement);

			layer.height.channel = height.texture.sourceChannel;
			/* The depth of the relief, as the standard material of the layer would dig it: per unit of the coordinates
			 * of the surface. A scale the file got wrong digs nothing rather than something absurd. */
			layer.materialReliefScale = std::isfinite(height.factor) && height.factor > 0.0F ? height.factor : 0.0F;
		}

		if ( intake.textureScale.has_value() && !layer.triplanar )
		{
			/* Folded into the scales of the layer once its own are read (parseLayer()). */
			layer.textureScale = {intake.textureScale->x(), intake.textureScale->y()};
		}
		else if ( intake.textureScale.has_value() && ( intake.textureScale->x() != 1.0F || intake.textureScale->y() != 1.0F ) )
		{
			/* A triplanar layer states the size of its tile in metres: what its material does to coordinates has no say. */
			intake.ignore("the scale of its coordinates (a triplanar layer gives 'TileMetres')");
		}

		for ( const auto type : {ComponentType::AutoIllumination, ComponentType::Opacity, ComponentType::Reflection, ComponentType::Refraction, ComponentType::ClearCoat, ComponentType::Subsurface, ComponentType::Sheen, ComponentType::Anisotropy, ComponentType::Transmission, ComponentType::Iridescence} )
		{
			if ( definition.component(type).filling != Filling::None )
			{
				intake.ignore(to_cstring(type));
			}
		}

		if ( !intake.ignored.empty() )
		{
			TraceInfo{ClassId} << "Layer " << index << " ('" << layer.materialName << "') of the layered material '" << this->name() << "' does not take from its material: " << intake.ignored << ".";
		}

		return true;
	}

	/** @brief What compose() writes the program of a stack with, one stage after the other: the words of the block, the
	 * text of surface(), and what a stage leaves for the next ones. */
	struct LayeredResource::Composer final
	{
		/** @brief Reads what the stack has (a wetness, a far scale, a relief…) and writes the first word of the block. */
		void begin (const Stack & stack) noexcept;

		/** @brief Writes the functions surface() calls, then its head: the measures, the bounds of the wetness, the
		 * waves of the sea over the pixel. */
		void writeHead (const Stack & stack) noexcept;

		/** @brief Writes the noises, the wetness and its sheet, the variation, the planes of the triplanar layers. */
		void writeFields (const Stack & stack) noexcept;

		/** @brief Writes the words of the layers and their masks, in the order they are laid. */
		void layLayers (const Stack & stack) noexcept;

		/** @brief Writes the relief of the stack on a mesh-shading surface, when a layer has one. */
		void writeRelief (const Stack & stack) noexcept;

		/** @brief Writes the parallax of the stack, when a layer has a relief. */
		void writeMarch (const Stack & stack) noexcept;

		/** @brief Returns what surface() does once its layers are read. */
		[[nodiscard]]
		std::string tail (const Stack & stack) const noexcept;

		/** @brief Lays the layers, ends surface(), and returns the whole with what the program needs. */
		[[nodiscard]]
		Composition finish (const Stack & stack) noexcept;

		Composition composition;
		BlockWords words{"emLayered"};
		/* The text of surface() and of what it calls. */
		std::string code;
		/* The wetness: its bounds and its value; the word of its film and of its sheet. */
		LayerRules::WetnessText wetText;
		std::string wetFilm;
		/* The word of the variation; empty without one. */
		std::string variation;
		/* The word which holds the offset of the planes of the triplanar layers. */
		std::string planeOffset;
		/* Every layer in the order it is laid, the ground first: what the relief of the stack is written from. */
		std::vector< LayerText > laidTexts;
		/* Where the functions surface() calls end in the text. */
		size_t functionsEnd{0};
		/* The rank of the word of the first noise. */
		size_t firstFieldWord{0};
		bool wet{false};
		/* What the wetness reads of the waves of the sea: how high they are where the pixel is, where their surface is. */
		bool sheet{false};
		bool waves{false};
		bool twoScales{false};
		bool triplanar{false};
		/* The deepest relief of a layer is not 0: the stack displaces a mesh-shading surface. */
		bool hasRelief{false};
		/* A triplanar layer on a surface the relief moved: read at the place before it, where its height was read. */
		bool planesBeforeRelief{false};
	};

	void
	LayeredResource::Composer::begin (const Stack & stack) noexcept
	{
		words.values().reserve(4 * (3 + stack.rules.fieldCount() + (stack.layers.size() * (1 + (2 * LayerRules::MaxTerms))) + 2 + stack.layers.size() + (2 * LayerRules::MaxTerms) + (2 * stack.layers.size()) + 2));

		wet = stack.rules.hasWetness();
		/* What the wetness reads of the waves of the sea: how high they are where the pixel is, where their surface is. */
		sheet = wet && stack.sheetDepth > 0.0F;
		waves = sheet || stack.rules.wavesReadByWetness();

		twoScales = std::ranges::any_of(stack.layers, [] (const Layer & layer) {
			return layer.farRatio > 0.0F;
		});
		triplanar = std::ranges::any_of(stack.layers, [] (const Layer & layer) {
			return layer.triplanar;
		});

		/* The deepest relief of a layer: with one, the stack displaces a mesh-shading surface. */

		for ( const auto & layer : stack.layers )
		{
			composition.reliefScale = std::max(composition.reliefScale, layer.reliefScale);
			composition.reliefMetres = std::max(composition.reliefMetres, layer.reliefMetres);
		}

		hasRelief = composition.reliefScale > 0.0F || composition.reliefMetres > 0.0F;
		/* A triplanar layer on a surface the relief moved: read at the place before it, where its height was read. */
		planesBeforeRelief = triplanar && hasRelief;

		static_cast< void >(words.push({stack.rules.blendDepth(), static_cast< float >(stack.layers.size()), stack.farTileSize, stack.farTileSize * 2.0F}));
	}

	void
	LayeredResource::Composer::writeHead (const Stack & stack) noexcept
	{
		/* The functions: where a layer lies (LayerRules), how it is read (this class), the noises (LayerRules). */
		code = LayerRules::blendFunctionsGLSL();
		code += ReadFunctions;

		if ( triplanar )
		{
			code += TriplanarFunctions;
		}

		if ( wet )
		{
			code += WetFunctions;
		}

		code += stack.rules.noiseFunctionsGLSL();

		/* Where the functions surface() calls end: the march of the parallax is written there once the layers are known. */
		functionsEnd = code.size();

		code +=
			"void surface (in SurfaceInput i, inout Surface s)" "\n"
			"{" "\n"
			"\t" "/* The derivatives are taken once, outside of every branch: a layer is only read where its mask is not 0. */" "\n"
			"\t" "const vec2 emDX = dFdx(i.uv);" "\n"
			"\t" "const vec2 emDY = dFdy(i.uv);" "\n";
		code += stack.rules.measuresGLSL();
		code += "\t" "const float emDepth = emLayered[0].x;" "\n";

		if ( twoScales )
		{
			code +=
				"\t" "/* The narrow side of a pixel in the coordinates: across the view, where the repetition is counted. */" "\n"
				"\t" "const float emLateral = max(min(length(emDX), length(emDY)), 1.0e-12);" "\n"
				"\t" "const float emViewHeight = max(i.viewSize.y, 1.0);" "\n";
		}

		/* The wetness is known before the layers: where the surface cannot be wet, neither its noise nor the
		 * porosity of a layer is computed. */
		wetText = wet ? stack.rules.wetnessGLSL(words) : LayerRules::WetnessText{};

		/* The film of a wet surface out of the sea, and the sheet a wave leaves: (how far under the surface the film
		 * ends, the depth of the sheet, its roughness, how many heights of the waves bound their surface). */
		wetFilm = wet ? words.push({WetFilmFade, stack.sheetDepth, stack.sheetRoughness, SheetCrestFactor}) : std::string{};

		if ( waves )
		{
			code += "\t" "const float " + std::string{LayerRules::OpenWavesName} + " = " + SurfaceProgram::SeaOpenWaveHeightFunction + "();" "\n";
		}

		if ( wet )
		{
			code += "\t" "const bool " + std::string{LayerRules::WetnessBoundName} + " = " + wetText.bound + ";" "\n";
			code += "\t" "const bool " + std::string{LayerRules::WetnessEdgeName} + " = " + LayerRules::WetnessBoundName + " && !(" + wetText.settled + ");" "\n";
		}

		if ( waves )
		{
			const std::string open{LayerRules::OpenWavesName};
			const std::string local{LayerRules::WavesName};
			/* The surface of a sea at rest is its level: nothing to read near it. */
			const auto nearTheLevel = sheet
				? "i.sea.y > 0.5 && " + open + " > 0.0 && emWaterHeight > -(" + wetFilm + ".w * " + open + ") - " + wetFilm + ".x && emWaterHeight < " + wetFilm + ".w * " + open + " + " + wetFilm + ".y"
				: std::string{"false"};

			code +=
				"\t" "/* The waves of the sea over the pixel: read where the wetness depends on them, and near the level of the sea. */" "\n"
				"\t" "const bool emSheetNear = " + nearTheLevel + ";" "\n"
				"\t" "vec3 emSeaWeights = vec3(0.0);" "\n"
				"\t" "float " + local + " = 0.0;" "\n\n"
				"\t" "if ( " + LayerRules::WetnessEdgeName + " || emSheetNear )" "\n"
				"\t" "{" "\n"
				"\t\t" "emSeaWeights = " + SurfaceProgram::SeaWeightsFunction + "(i.worldPosition.xz);" "\n"
				"\t\t" + local + " = " + SurfaceProgram::SeaWaveHeightFunction + "(emSeaWeights);" "\n"
				"\t" "}" "\n\n";
		}
	}

	void
	LayeredResource::Composer::writeFields (const Stack & stack) noexcept
	{
		/* The noises take one word each, in their order: the relief of the layers names the same ones. */
		firstFieldWord = words.count();

		code += stack.rules.fieldsGLSL(words);

		if ( wet )
		{
			code += "\t" "const float emWet = " + std::string{LayerRules::WetnessBoundName} + " ? " + wetText.value + " : 0.0;" "\n";

			/* Where the surface of the sea stands over the pixel, and the sheet of water it leaves just above itself. */
			code +=
				"\t" "float emSeaRise = 0.0;" "\n"
				"\t" "float emSheet = 0.0;" "\n";

			if ( sheet )
			{
				const std::string local{LayerRules::WavesName};

				code +=
					"\n"
					"\t" "if ( emSheetNear && emWet > 0.0 && emWaterHeight > -(" + wetFilm + ".w * " + local + ") - " + wetFilm + ".x && emWaterHeight < " + wetFilm + ".w * " + local + " + " + wetFilm + ".y )" "\n"
					"\t" "{" "\n"
					"\t\t" "emSeaRise = " + SurfaceProgram::SeaRiseFunction + "(i.worldPosition.xz, emSeaWeights);" "\n\n"
					"\t\t" "const float emAbove = emWaterHeight - emSeaRise;" "\n\n"
					"\t\t" "emSheet = emWet * smoothstep(-" + SheetUnderFadeText + ", 0.0, emAbove) * (1.0 - smoothstep(0.0, " + wetFilm + ".y, emAbove));" "\n"
					"\t" "}" "\n\n";
			}
		}

		variation = stack.variationField != LayerRules::NoField ? words.push({stack.variationAmplitude, 0.0F, 0.0F, 0.0F}) : std::string{};

		if ( triplanar )
		{
			const auto offset = words.push({TriplanarPlaneOffset, 0.0F, 0.0F, 0.0F});

			planeOffset = offset;

			code +=
				"\t" "/* The triplanar layers: the position and its derivatives, the side of each plane the surface faces, their weights. */" "\n"
				"\t" "const vec3 emPlanePoint = " + std::string{planesBeforeRelief ? "i.worldPosition + i.reliefOffset" : "i.worldPosition"} + ";" "\n"
				"\t" "const vec3 emPX = dFdx(emPlanePoint);" "\n"
				"\t" "const vec3 emPY = dFdy(emPlanePoint);" "\n"
				"\t" "const vec3 emSide = mix(vec3(-1.0), vec3(1.0), greaterThanEqual(i.worldNormal, vec3(0.0)));" "\n"
				"\t" "const vec3 emPlanes = emPlaneWeights(i.worldNormal, " + offset + ".x);" "\n";

			if ( twoScales )
			{
				code += "\t" "const float emLateralMetres = max(min(length(emPX), length(emPY)), 1.0e-12);" "\n";
			}
		}

		/* The wetness: its model. */
		if ( wet )
		{
			code += "\t" "const vec4 emWetModel = " + words.push({WetDarkestFactor, WetRoughnessShare, PorosityRoughnessStart, PorosityRoughnessEnd}) + ";" "\n";
		}

		code += '\n';
	}

	void
	LayeredResource::Composer::layLayers (const Stack & stack) noexcept
	{
		/* The layers a mask paints, laid once the rules have laid theirs. */
		std::vector< LayerText > paintedTexts;
		laidTexts.reserve(2 * stack.layers.size());

		for ( size_t index = 0; index < stack.layers.size(); ++index )
		{
			const auto & layer = stack.layers[index];

			LayerText text;
			text.index = index;
			text.twoScales = layer.farRatio > 0.0F;
			text.triplanar = layer.triplanar;
			text.word = words.push({layer.scale.x(), layer.scale.y(), layer.normalScale, layer.farRatio});

			if ( wet )
			{
				text.porosity = words.push({layer.porosity, 0.0F, 0.0F, 0.0F});
			}

			if ( index == 0 )
			{
				laidTexts.emplace_back(text);
			}
			else if ( stack.rules.liesByRule(index) )
			{
				text.mask = stack.rules.maskGLSL(index, words);

				laidTexts.emplace_back(text);
			}

			if ( auto painted = stack.rules.paintedGLSL(index); !painted.empty() )
			{
				text.mask = std::move(painted);
				text.painted = true;

				paintedTexts.emplace_back(std::move(text));
			}
		}

		laidTexts.insert(laidTexts.end(), paintedTexts.cbegin(), paintedTexts.cend());
	}

	std::string
	LayeredResource::Composer::tail (const Stack & stack) const noexcept
	{
		/* What surface() does once its layers are read. */
		std::string tail{"\n" "\t" "s.albedo = emAlbedo.rgb"};

		if ( !variation.empty() )
		{
			tail += " * (1.0 + " + variation + ".x * (2.0 * " + LayerRules::fieldName(stack.variationField) + " - 1.0))";
		}

		tail +=
			";" "\n"
			"\t" "s.normal = normalize(vec3(emNormal, sqrt(max(1.0 - dot(emNormal, emNormal), 0.0)) + 1.0e-4));" "\n"
			"\t" "s.ambientOcclusion = emData.r;" "\n"
			"\t" "s.roughness = emData.g;" "\n"
			"\t" "s.metalness = emData.b;" "\n";

		if ( wet )
		{
			/* A wet surface is the same surface, darker and smoother: laid over whatever the layers gave (S. Lagarde, 2013). */
			tail +=
				"\n"
				"\t" "/* The wetness: the colour goes down with the porosity, the roughness with it at a share of the wetness. A" "\n"
				"\t" " * ground under the sea is darker, not glossier: it has no film of water in the air. */" "\n"
				"\n"
				"\t" "if ( emWet > 0.0 )" "\n"
				"\t" "{" "\n"
				"\t\t" "const float emWetFactor = mix(1.0, emWetModel.x, emPorosity);" "\n"
				"\t\t" "const float emFilm = emWet * mix(1.0, smoothstep(-" + wetFilm + ".x, 0.0, i.worldPosition.y - i.sea.x - emSeaRise), i.sea.y);" "\n\n"
				"\t\t" "s.albedo *= mix(1.0, emWetFactor, emWet);" "\n"
				"\t\t" "s.roughness *= mix(1.0, emWetFactor, emWetModel.y * emFilm);" "\n";

			if ( sheet )
			{
				tail +=
					"\n"
					"\t\t" "/* The sheet of water a wave leaves just above itself: smooth, and flat over the relief of the ground. */" "\n"
					"\t\t" "s.roughness = mix(s.roughness, " + wetFilm + ".z, emSheet);" "\n"
					"\t\t" "s.normal = normalize(mix(s.normal, vec3(0.0, 0.0, 1.0), emSheet));" "\n";
			}

			tail += "\t" "}" "\n";
		}

		tail += "}" "\n";

		return tail;
	}

	void
	LayeredResource::Composer::writeRelief (const Stack & stack) noexcept
	{
		/* The relief of the stack on a mesh-shading surface: the depth of each layer, mixed by the shares surface() mixes
		 * their pictures by. The same masks, read from the same words, in the same order; the heights are read at the
		 * vertex. A layer without a height map digs nothing (its word is 0), and is still laid: its height, the neutral
		 * one, moves the border like in the picture. */

		if ( !hasRelief )
		{
			return;
		}

		std::string relief{LayerRules::blendFunctionsGLSL()};
		relief += ReliefFunctions;

		if ( triplanar )
		{
			relief += PlaneWeightsFunctions;
			relief += ReliefPlaneFunctions;
		}

		relief += stack.rules.noiseFunctionsGLSL();
		relief +=
			"/* How deep the relief of the stack digs under the surface at a vertex, in metres. */" "\n"
			"float emLayeredRelief (in EmReliefInput i)" "\n"
			"{" "\n";
		relief += stack.rules.measuresGLSL();
		relief += "\t" "const float emDepth = emLayered[0].x;" "\n";
		relief += stack.rules.vertexFieldsGLSL(words, firstFieldWord);

		if ( triplanar )
		{
			relief +=
				"\t" "const vec3 emSide = mix(vec3(-1.0), vec3(1.0), greaterThanEqual(i.worldNormal, vec3(0.0)));" "\n"
				"\t" "const vec3 emPlanes = emPlaneWeights(i.worldNormal, " + planeOffset + ".x);" "\n";
		}

		relief += '\n';

		for ( auto & text : laidTexts )
		{
			const auto & layer = stack.layers[text.index];

			text.relief = words.push({layer.reliefScale, layer.reliefMetres, 0.0F, 0.0F});

			relief += &text == laidTexts.data() ? groundReliefGLSL(text) : coverReliefGLSL(text);
		}

		relief +=
			"\n"
			"\t" "return emRelief;" "\n"
			"}" "\n";

		composition.reliefBoundWord = words.push({composition.reliefScale, composition.reliefMetres, 0.0F, 0.0F});
		composition.relief = std::move(relief);
	}

	void
	LayeredResource::Composer::writeMarch (const Stack & stack) noexcept
	{
		/* The parallax of the stack: the same relief, where the geometry does not draw it (the pixels a mesh-shading
		 * surface hands over, a surface without displaced geometry, a device without mesh shader). The count of layers of
		 * its march is a value of the block: the file's, or the engine-wide setting the creation writes. */

		if ( !hasRelief )
		{
			return;
		}

		composition.marchWord = words.count();

		const auto stepsWord = words.push({static_cast< float >(std::max(stack.parallaxIterations, 0)), 0.0F, 0.0F, 0.0F});

		code.insert(functionsEnd, marchFunctionGLSL(laidTexts, triplanar));
		code += marchGLSL(laidTexts, stepsWord, triplanar);
	}

	LayeredResource::Composition
	LayeredResource::Composer::finish (const Stack & stack) noexcept
	{
		/* The ground, then what covers it: the layers laid by their rule, then the painted ones. */
		for ( size_t rank = 0; rank < laidTexts.size(); ++rank )
		{
			code += rank == 0 ? groundGLSL(laidTexts[rank]) : coverGLSL(laidTexts[rank]);
		}

		code += this->tail(stack);

		composition.surface = std::move(code);
		composition.requirements = BaseRequirements;

		if ( twoScales )
		{
			composition.requirements |= static_cast< uint16_t >(SurfaceProgram::Requirement::ViewSize);
		}

		if ( stack.rules.isPainted() )
		{
			composition.requirements |= static_cast< uint16_t >(SurfaceProgram::Requirement::SurfaceMasks);
		}

		if ( triplanar )
		{
			composition.requirements |= static_cast< uint16_t >(SurfaceProgram::Requirement::TangentFrame);
		}

		if ( planesBeforeRelief )
		{
			composition.requirements |= static_cast< uint16_t >(SurfaceProgram::Requirement::ReliefOffset);
		}

		/* The march of the parallax: the view, the frame it is read in, how much of the relief is the pixel's to draw. */
		if ( hasRelief )
		{
			composition.requirements |= ParallaxRequirements;
		}

		/* The wetness reads the sea whatever its rule: what lies under it is not smoothed. */
		if ( wet || stack.rules.readsWater() )
		{
			composition.requirements |= static_cast< uint16_t >(SurfaceProgram::Requirement::SeaLevel);
		}

		if ( waves )
		{
			composition.requirements |= static_cast< uint16_t >(SurfaceProgram::Requirement::SeaWaves);
		}

		composition.values = std::move(words.values());

		return std::move(composition);
	}

	LayeredResource::Composition
	LayeredResource::compose (const Stack & stack) noexcept
	{
		Composer composer;
		composer.begin(stack);
		composer.writeHead(stack);
		composer.writeFields(stack);
		composer.layLayers(stack);
		composer.writeRelief(stack);
		composer.writeMarch(stack);

		return composer.finish(stack);
	}

	void
	LayeredResource::finalize () noexcept
	{
		auto composition = compose(m_stack);

		m_surfaceGLSL = std::move(composition.surface);
		m_reliefGLSL = std::move(composition.relief);
		m_reliefBoundWord = std::move(composition.reliefBoundWord);
		m_marchWord = composition.marchWord;
		m_wordCount = static_cast< uint32_t >(composition.values.size() / 4);
		m_requirements = composition.requirements;
		m_reliefScale = composition.reliefScale;
		m_reliefMetres = composition.reliefMetres;
		m_painted = m_stack.rules.isPainted();
		m_layersReadWater = m_stack.rules.layersReadWater();
		m_codegenIdentity = std::hash< std::string >{}(m_surfaceGLSL);

		if ( !m_reliefGLSL.empty() )
		{
			/* The mesh stage is part of the program too (boost-style hash_combine). */
			m_codegenIdentity ^= std::hash< std::string >{}(m_reliefGLSL) + 0x9E3779B9U + (m_codegenIdentity << 6U) + (m_codegenIdentity >> 2U);
		}

		{
			const MutexLock lock{this->propertiesAccess()};

			m_values = std::move(composition.values);
			m_rules = m_stack.rules;
		}

		/* NOTE: The coordinates are only looked at with TextureEnabled (AbstractSurface::usingPrimaryTextureCoordinates());
		 * the keys of the programs read these flags with the others. */
		this->enableFlag(TextureEnabled);
		this->enableFlag(UsePrimaryTextureCoordinates);
		this->enableFlag(UseTangentSpace);
	}

	void
	LayeredResource::Stack::takeNumbers (const Stack & other) noexcept
	{
		const auto count = std::min(layers.size(), other.layers.size());

		for ( size_t index = 0; index < count; ++index )
		{
			auto & layer = layers[index];
			const auto & source = other.layers[index];

			layer.scale = source.scale;
			layer.farRatio = source.farRatio;
			layer.porosity = source.porosity;
			layer.reliefScale = source.reliefScale;
			layer.reliefMetres = source.reliefMetres;
		}

		rules = other.rules;
		farTileSize = other.farTileSize;
		variationAmplitude = other.variationAmplitude;
		sheetDepth = other.sheetDepth;
		sheetRoughness = other.sheetRoughness;
		parallaxIterations = other.parallaxIterations;
		variationField = other.variationField;
	}

	const char *
	LayeredResource::readLayerMaterial (const std::string & materialName, SurfaceDefinition & definition) const noexcept
	{
		/* The materials share one store: this class's container finds the file of a standard one. */
		const auto * container = this->serviceProvider().container< LayeredResource >();
		const auto filepath = container != nullptr ? container->localFilepath(materialName) : std::nullopt;

		if ( !filepath.has_value() )
		{
			return "its 'Material' is not a material of the store";
		}

		const auto root = FastJSON::getRootFromFile(*filepath);

		if ( !root.has_value() || !root->isObject() )
		{
			return "the file of its material cannot be read";
		}

		/* NOTE: The keys of the two other kinds of the store: a material written in GLSL, another layered one. */
		if ( root->isMember("Source") || root->isMember("Parent") || root->isMember(JKLayers) )
		{
			return "its 'Material' is not a standard material (a layer has no surface function and no layers of its own)";
		}

		if ( !definition.read(*root, materialName) )
		{
			return "the definition of its material is refused";
		}

		return nullptr;
	}

	LayerRules
	LayeredResource::rules () const noexcept
	{
		const MutexLock lock{this->propertiesAccess()};

		return m_rules;
	}

	std::vector< LayeredResource::TunedNumber >
	LayeredResource::numbers () const noexcept
	{
		std::vector< TunedNumber > numbers;

		const MutexLock tuning{m_tuningAccess};

		if ( m_definition.isObject() )
		{
			collectNumbers(m_definition, m_loadedDefinition, numbers);
		}

		return numbers;
	}

	Json::Value
	LayeredResource::definition () const noexcept
	{
		const MutexLock tuning{m_tuningAccess};

		return m_definition;
	}

	std::string
	LayeredResource::setNumber (std::string_view path, float value) noexcept
	{
		bool changed = false;
		auto why = this->tune(path, value, changed);

		if ( changed )
		{
			/* Once the values are written and the locks released (Abstract::markVideoMemoryDirty()). */
			this->markVideoMemoryDirty();
		}

		return why;
	}

	std::string
	LayeredResource::tune (std::string_view path, float value, bool & changed) noexcept
	{
		constexpr auto ProgramChanges{"with this value the program of the material changes, not its numbers alone (a relief, a far scale, a variation or a sheet of water which appears or disappears, a noise several terms share which one of them leaves): write it in the file and load the material again"};

		changed = false;

		if ( !std::isfinite(value) )
		{
			return "the value is a finite number";
		}

		if ( !isTunablePath(path) )
		{
			return "this number is read once, when the material is created: write it in the file and load the material again";
		}

		const MutexLock tuning{m_tuningAccess};

		if ( !this->isCreated() )
		{
			return "the material is not created yet";
		}

		if ( !m_definition.isObject() )
		{
			return "the material has no definition";
		}

		auto edited = m_definition;
		std::string why;
		auto * const number = numberAt(edited, path, why);

		if ( number == nullptr )
		{
			return why;
		}

		/* A whole value is written as an integer where the definition holds one (a count of octaves, a seed), and where
		 * it holds nothing yet: what reads a real number reads an integer too. */
		constexpr auto LargestWholeFloat{16777216.0F};
		const bool whole = ( number->isNull() || number->isIntegral() ) && value == std::trunc(value) && std::fabs(value) <= LargestWholeFloat;
		const auto written = whole ? Json::Value{static_cast< Json::Int >(value)} : Json::Value{shortestDecimal(value)};

		if ( number->isNumeric() && written.asDouble() == number->asDouble() )
		{
			return {};
		}

		*number = written;

		/* Read by what reads the file: the same limits, the same sentences. */
		Stack candidate;

		if ( !this->read(edited, candidate, &m_stack.layers, why) )
		{
			return !why.empty() ? why : std::string{"the definition is refused"};
		}

		const auto current = compose(m_stack);
		auto composition = compose(candidate);

		if ( composition.surface != current.surface || composition.relief != current.relief || composition.values.size() != current.values.size() ||
			composition.marchWord != current.marchWord || composition.reliefBoundWord != current.reliefBoundWord || composition.requirements != current.requirements )
		{
			return ProgramChanges;
		}

		if ( composition.reliefScale > m_reliefScale || composition.reliefMetres > m_reliefMetres )
		{
			return "the relief of a layer goes no deeper than the deepest relief the file gave the stack, which bounds the surfaces drawn with the material: write it in the file and load the material again";
		}

		auto table = rayTableOf(candidate, m_layerMeans);
		const auto currentTable = rayTableOf(m_stack, m_layerMeans);

		if ( table.size() != currentTable.size() )
		{
			return ProgramChanges;
		}

		if ( composition.values == current.values && table == currentTable )
		{
			return "this number changes nothing of a material in use: nothing reads it";
		}

		{
			const MutexLock lock{this->propertiesAccess()};

			/* The count of layers of the march the creation took from the engine-wide setting stays (prepareCreation()). */
			if ( const auto offset = composition.marchWord * 4; composition.marchWord != 0 && candidate.parallaxIterations < 0 && offset < m_values.size() && offset < composition.values.size() )
			{
				composition.values[offset] = m_values[offset];
			}

			m_values = std::move(composition.values);
			m_rayTable = std::move(table);
			m_rules = candidate.rules;
		}

		m_stack.takeNumbers(candidate);
		m_definition = std::move(edited);
		changed = true;

		return {};
	}
	size_t
	LayeredResource::memoryOccupied () const noexcept
	{
		/* NOTE: The slices are counted by the array textures, which own them. */
		return sizeof(*this) + (m_stack.layers.capacity() * sizeof(Layer)) + (static_cast< size_t >(m_wordCount) * 4 * sizeof(float)) + m_surfaceGLSL.capacity();
	}

	bool
	LayeredResource::samplesTexture (const TextureInterface * texture) const noexcept
	{
		const auto isIt = [texture] (const std::shared_ptr< TextureResource::Texture2DArray > & array) {
			return static_cast< const TextureInterface * >(array.get()) == texture;
		};

		return texture != nullptr && ( isIt(m_albedoArray) || isIt(m_normalArray) || isIt(m_dataArray) );
	}

	bool
	LayeredResource::composeLayer (size_t index, const Layer & layer, SliceSet & slices) const noexcept
	{
		if ( !slices.addLayer(m_stack.sliceSize) )
		{
			TraceError{ClassId} << "Unable to allocate the slices of layer " << index << " of the layered material '" << this->name() << "' !";

			return false;
		}

		SliceSources sources{m_stack.sliceSize};

		if ( !slices.composeAlbedo(layer, sources) || !slices.composeNormal(layer, sources) || !slices.composeData(layer, sources) )
		{
			TraceError{ClassId} << "Unable to compose the slices of layer " << index << " ('" << layer.materialName << "') of the layered material '" << this->name() << "' !";

			return false;
		}

		sources.release();

		return true;
	}

	std::shared_ptr< TextureResource::Texture2DArray >
	LayeredResource::createArray (Renderer & renderer, const std::stop_token & stopToken, ArrayUsage usage, SliceSet & slices) noexcept
	{
		auto * container = this->serviceProvider().container< TextureResource::Texture2DArray >();

		if ( container == nullptr )
		{
			TraceError{ClassId} << "No container of 2D array textures for the layered material '" << this->name() << "' !";

			return nullptr;
		}

		const auto arrayName = "Layered/" + this->name() + '/' + SliceSet::roleName(usage);

		auto array = container->getOrCreateResourceSync(arrayName, [&list = slices.of(usage), usage] (TextureResource::Texture2DArray & texture) {
			return SliceSet::stateUsage(texture, usage) && texture.load(std::move(list));
		});

		if ( array == nullptr || array->sliceCount() != m_stack.layers.size() )
		{
			TraceError{ClassId} << "Unable to make the array texture '" << arrayName << "' of the layered material '" << this->name() << "' !";

			return nullptr;
		}

		if ( !array->isCreated() && !array->createTexture(renderer, stopToken) )
		{
			TraceError{ClassId} << "Unable to create the array texture '" << arrayName << "' of the layered material '" << this->name() << "' !";

			return nullptr;
		}

		return array;
	}

	bool
	LayeredResource::prepareCreation (Renderer & renderer, const std::stop_token & stopToken) noexcept
	{
		SliceSet slices;
		slices.albedo.reserve(m_stack.layers.size());
		slices.normal.reserve(m_stack.layers.size());
		slices.data.reserve(m_stack.layers.size());

		/* The means of every layer, taken while its slices are in memory: what a ray which reads no texture takes. */
		std::vector< LayerMeans > means;
		means.reserve(m_stack.layers.size());

		for ( size_t index = 0; index < m_stack.layers.size(); ++index )
		{
			if ( stopToken.stop_requested() || !this->composeLayer(index, m_stack.layers[index], slices) )
			{
				return false;
			}

			means.emplace_back(meansOf(slices));
		}

		m_albedoArray = this->createArray(renderer, stopToken, ArrayUsage::Albedo, slices);
		m_normalArray = this->createArray(renderer, stopToken, ArrayUsage::Normal, slices);
		m_dataArray = this->createArray(renderer, stopToken, ArrayUsage::Data, slices);

		if ( m_albedoArray == nullptr || m_normalArray == nullptr || m_dataArray == nullptr )
		{
			return false;
		}

		{
			auto table = rayTableOf(m_stack, means);
			/* In this order, as setNumber() takes them. */
			const MutexLock tuning{m_tuningAccess};
			const MutexLock lock{this->propertiesAccess()};

			m_rayTable = std::move(table);
			m_layerMeans = std::move(means);
		}

		/* A stack which does not give the count of layers of its parallax takes the engine-wide one, as a standard
		 * material does: resolved once here, a value of the block, so it never enters the key of a program. */
		if ( m_marchWord != 0 && m_stack.parallaxIterations < 0 )
		{
			const auto iterations = renderer.primaryServices().settings().getOrSetDefault< int >(GraphicsTexturePOMIterationsKey, DefaultGraphicsTexturePOMIterations);
			const MutexLock lock{this->propertiesAccess()};

			if ( const auto offset = m_marchWord * 4; offset < m_values.size() )
			{
				m_values[offset] = static_cast< float >(std::clamp(iterations, 0, ReliefMarchMaxLayers));
			}
		}

		TraceInfo{ClassId} << "The layered material '" << this->name() << "' holds " << m_stack.layers.size() << " layer(s) in three array textures of " << m_stack.sliceSize << " texels a side.";

		return true;
	}

	LayeredResource::LayerMeans
	LayeredResource::meansOf (const SliceSet & slices) noexcept
	{
		LayerMeans means;

		if ( slices.albedo.empty() || slices.data.empty() )
		{
			return means;
		}

		/* The slices are four bytes a texel (SliceSet::addLayer()). */
		constexpr size_t Channels{4};

		/* What a byte of the albedo is in linear light (IEC 61966-2-1): the mean of a colour is taken there. */
		std::array< float, 256 > linear{};

		for ( size_t code = 0; auto & value : linear )
		{
			const auto encoded = static_cast< float >(code) / 255.0F;

			value = encoded <= 0.04045F ? encoded / 12.92F : Math::power((encoded + 0.055F) / 1.055F, 2.4F);

			++code;
		}

		/* NOTE: A byte reads the table whole: 256 values. */
		const std::span< const float, 256 > toLinear{linear};

		/* NOTE: Sums in double: a slice of 4096 texels a side holds 16 million values. */
		if ( const auto & bytes = slices.albedo.back().data(); bytes.size() >= Channels )
		{
			std::array< double, 3 > sums{};
			const auto texels = bytes.size() / Channels;

			for ( size_t texel = 0; texel < texels; ++texel )
			{
				const auto offset = texel * Channels;

				sums[0] += static_cast< double >(toLinear[bytes[offset]]);
				sums[1] += static_cast< double >(toLinear[bytes[offset + 1]]);
				sums[2] += static_cast< double >(toLinear[bytes[offset + 2]]);
			}

			std::ranges::transform(sums, means.albedo.begin(), [texels] (double sum) {
				return static_cast< float >(sum / static_cast< double >(texels));
			});
		}

		if ( const auto & bytes = slices.data.back().data(); bytes.size() >= Channels )
		{
			std::array< double, Channels > sums{};
			const auto texels = bytes.size() / Channels;
			auto byte = bytes.cbegin();

			/* NOTE: texels * Channels bytes are read: never past the end. */
			for ( size_t texel = 0; texel < texels; ++texel )
			{
				for ( auto & sum : sums )
				{
					sum += static_cast< double >(*byte);

					++byte;
				}
			}

			std::ranges::transform(sums, means.data.begin(), [texels] (double sum) {
				return static_cast< float >(sum / (static_cast< double >(texels) * 255.0));
			});
		}

		return means;
	}

	std::vector< float >
	LayeredResource::rayTableOf (const Stack & stack, const std::vector< LayerMeans > & means) noexcept
	{
		std::vector< float > words;
		words.reserve(LayeredRayTable::wordCount(stack.layers.size()) * 4);

		const auto * wetness = stack.rules.wetness();

		/* SlotsWord: the scene writes it. */
		words.insert(words.end(), {-1.0F, -1.0F, -1.0F, -1.0F});
		/* StackWord. */
		words.insert(words.end(), {stack.rules.blendDepth(), static_cast< float >(stack.layers.size()), static_cast< float >(stack.rules.fieldCount()), wetness != nullptr ? static_cast< float >(wetness->size()) : -1.0F});
		/* ScalesWord: the two shares are those of word 0 of the block. */
		words.insert(words.end(), {stack.farTileSize, stack.farTileSize * 2.0F, stack.variationField != LayerRules::NoField ? static_cast< float >(stack.variationField) : -1.0F, stack.variationAmplitude});
		/* WetModelWord, WetFilmWord: the words surface() names emWetModel and the film's. */
		words.insert(words.end(), {WetDarkestFactor, WetRoughnessShare, PorosityRoughnessStart, PorosityRoughnessEnd});
		words.insert(words.end(), {WetFilmFade, wetness != nullptr ? stack.sheetDepth : 0.0F, stack.sheetRoughness, SheetCrestFactor});
		/* PlanesWord. */
		words.insert(words.end(), {TriplanarPlaneOffset, SheetUnderFade, 0.0F, 0.0F});

		stack.rules.appendRayFields(words);

		LayerRules::appendRayRule(words, wetness != nullptr ? *wetness : LayerRules::Rule{});

		for ( size_t index = 0; index < stack.layers.size(); ++index )
		{
			const auto & layer = stack.layers[index];
			const auto & layerMeans = index < means.size() ? means[index] : LayerMeans{};
			const auto painted = stack.rules.paintedBy(index);
			const auto flags =
				( layer.triplanar ? LayeredRayTable::Triplanar : 0U ) |
				( stack.rules.liesByRule(index) ? 0U : LayeredRayTable::PaintedAlone );

			words.insert(words.end(), {layer.scale.x(), layer.scale.y(), layer.normalScale, layer.farRatio});
			words.insert(words.end(), {static_cast< float >(flags), painted != LayerRules::NoMask ? static_cast< float >(painted) : -1.0F, static_cast< float >(stack.rules.rule(index).size()), layer.porosity});
			words.insert(words.end(), {layerMeans.albedo[0], layerMeans.albedo[1], layerMeans.albedo[2], 0.0F});
			words.insert(words.end(), {layerMeans.data[0], layerMeans.data[1], layerMeans.data[2], layerMeans.data[3]});

			LayerRules::appendRayRule(words, stack.rules.rule(index));
		}

		return words;
	}

	void
	LayeredResource::exportRTMaterialData (GPURTMaterialData & outData) const noexcept
	{
		outData = GPURTMaterialData{};

		const MutexLock lock{this->propertiesAccess()};

		if ( m_rayTable.size() < LayeredRayTable::wordCount(1) * 4 )
		{
			return;
		}

		/* The means of the ground: what a program which reads no table shows of the material. */
		const auto ground = (LayeredRayTable::LayersWord + 2) * 4;

		outData.albedo = {m_rayTable[ground], m_rayTable[ground + 1], m_rayTable[ground + 2], 1.0F};
		outData.roughness = m_rayTable[ground + 5];
		outData.metalness = m_rayTable[ground + 6];
		outData.flags |= GPURTMaterialData::IsLayered;
	}

	void
	LayeredResource::exportRTTable (std::vector< float > & words) const noexcept
	{
		const MutexLock lock{this->propertiesAccess()};

		words.insert(words.end(), m_rayTable.cbegin(), m_rayTable.cend());
	}

	void
	LayeredResource::collectRTArrayTextures (std::vector< std::shared_ptr< Vulkan::TextureInterface > > & textures) const noexcept
	{
		/* NOTE: The arrays are set by the creation, before the material is given to anything which draws. */
		textures.emplace_back(m_albedoArray);
		textures.emplace_back(m_dataArray);
		textures.emplace_back(m_normalArray);
	}

	std::string
	LayeredResource::getSharedUniformBufferIdentifier () const noexcept
	{
		/* The size of the block: all the shared buffer and the layout depend on (three samplers, always). */
		return ClassId + std::to_string(m_wordCount) + "Words";
	}

	bool
	LayeredResource::declareDescriptorSetLayout (DescriptorSetLayout & layout, VkShaderStageFlags meshStages) const noexcept
	{
		/* The block and the data array (the heights) are read by the stages of a mesh-shading surface too: the relief
		 * of the layers (generateSurfaceDisplacementCode(), generateSurfaceReliefBoundsCode()). */
		if ( !layout.declareUniformBuffer(BlockBinding, VK_SHADER_STAGE_FRAGMENT_BIT | meshStages) )
		{
			return false;
		}

		return
			layout.declareCombinedImageSampler(AlbedoBinding, VK_SHADER_STAGE_FRAGMENT_BIT) &&
			layout.declareCombinedImageSampler(NormalBinding, VK_SHADER_STAGE_FRAGMENT_BIT) &&
			layout.declareCombinedImageSampler(DataBinding, VK_SHADER_STAGE_FRAGMENT_BIT | meshStages);
	}

	bool
	LayeredResource::writeDescriptorSet (DescriptorSet & descriptorSet, uint32_t region) const noexcept
	{
		const auto write = [this, &descriptorSet, region] (uint32_t binding, const TextureResource::Texture2DArray * array) {
			if ( array != nullptr && descriptorSet.writeCombinedImageSampler(binding, *array) )
			{
				return true;
			}

			TraceError{ClassId} << "Unable to write the array texture of binding " << binding << " to the descriptor set #" << region << " of layered material '" << this->name() << "' !";

			return false;
		};

		return write(AlbedoBinding, m_albedoArray.get()) && write(NormalBinding, m_normalArray.get()) && write(DataBinding, m_dataArray.get());
	}

	void
	LayeredResource::enableBlending (BlendingMode /*mode*/) noexcept
	{
		TraceWarning{ClassId} << "The layered material '" << this->name() << "' is opaque, the request of a blending is ignored !";
	}

	std::string
	LayeredResource::fragmentColor () const noexcept
	{
		return SurfaceProgram::SurfaceAlbedo;
	}

	Declaration::UniformBlock
	LayeredResource::getUniformBlock (uint32_t set, uint32_t binding) const noexcept
	{
		/* NOTE: For its size only: the GLSL of the block is written by declarationsGLSL(). */
		Declaration::UniformBlock block{set, binding, Declaration::MemoryLayout::Std140, UniformBlock::Type::ShaderMaterial, UniformBlock::Material};
		static_cast< void >(block.addArrayMember(Declaration::VariableType::FloatVector4, UniformBlock::Component::EffectValues, m_wordCount));

		return block;
	}

	bool
	LayeredResource::setupLightGenerator (LightGenerator & lightGenerator) const noexcept
	{
		if ( !this->isCreated() )
		{
			TraceError{ClassId} << "The layered material '" << this->name() << "' is not created ! It can't configure the light generator.";

			return false;
		}

		SurfaceProgram::declareToLightGenerator(lightGenerator, this->surfaceDescription());

		return true;
	}

	bool
	LayeredResource::generateVertexShaderCode (Generator::Abstract & generator, AbstractVertexStage & vertexShader) const noexcept
	{
		if ( !this->isCreated() )
		{
			TraceError{ClassId} << "The layered material '" << this->name() << "' is not created ! It can't generate a vertex shader source code.";

			return false;
		}

		return SurfaceProgram::requestVertexInputs(generator, vertexShader, *this, this->surfaceDescription());
	}

	std::string
	LayeredResource::declarationsGLSL (uint32_t materialSet) const noexcept
	{
		const auto set = "layout(set = " + std::to_string(materialSet) + ", binding = ";

		std::string code =
			this->blockGLSL(materialSet) +
			set + std::to_string(AlbedoBinding) + ") uniform sampler2DArray emLayeredAlbedo;" "\n" +
			set + std::to_string(NormalBinding) + ") uniform sampler2DArray emLayeredNormal;" "\n" +
			set + std::to_string(DataBinding) + ") uniform sampler2DArray emLayeredData;" "\n";

		code += SurfaceProgram::structuresGLSL(this->surfaceDescription());
		code += m_surfaceGLSL;

		return code;
	}

	std::string
	LayeredResource::blockGLSL (uint32_t materialSet) const noexcept
	{
		return
			"layout(set = " + std::to_string(materialSet) + ", binding = " + std::to_string(BlockBinding) + ", std140) uniform EmLayeredValues" "\n"
			"{" "\n"
			"\t" "vec4 emLayered[" + std::to_string(m_wordCount) + "];" "\n"
			"};" "\n";
	}

	bool
	LayeredResource::generateSurfaceDisplacementCode (const Generator::Abstract & generator, AbstractVertexStage & stage, const SurfaceDisplacementVariables & variables, std::string & code) const noexcept
	{
		/* No layer has a height map: the stack has no relief, the surface draws its base. */
		if ( m_reliefGLSL.empty() )
		{
			return false;
		}

		/* Where a layer lies is told by the world: a caller which does not give it cannot lay the relief. */
		if ( variables.worldPosition.empty() || variables.worldNormal.empty() || variables.spacing.empty() || ( m_painted && variables.masks.empty() ) )
		{
			TraceError{ClassId} << "The relief of the layered material '" << this->name() << "' is not given the place of the vertex in the world: the surface is drawn without it !";

			return false;
		}

		const auto materialSet = generator.shaderProgram()->setIndex(SetType::PerModelLayer);
		std::string sea{"vec2(0.0)"};

		if ( m_layersReadWater )
		{
			if ( !generator.declareViewUniformBlock(stage) )
			{
				TraceError{ClassId} << "The relief of the layered material '" << this->name() << "' reads the sea of the scene, and the block of the view is refused: the surface is drawn without it !";

				return false;
			}

			sea = ViewUB(UniformBlock::Component::SeaLevel, false) + ".xy";
		}

		stage.setSuppliedCode(
			this->blockGLSL(materialSet) +
			"layout(set = " + std::to_string(materialSet) + ", binding = " + std::to_string(DataBinding) + ") uniform sampler2DArray emLayeredData;" "\n\n" +
			m_reliefGLSL
		);

		/* Nothing is read where the surface draws no relief as geometry. */
		const auto share = variables.depth + "Share";

		code =
			"const float " + share + " = " + variables.geometryShare + ";" "\n\t"
			"const float " + variables.depth + " = " + share + " > 0.0 ? emLayeredRelief(EmReliefInput(" +
				variables.uv + ", " + variables.worldPosition + ", " + variables.worldNormal + ", " +
				( m_painted ? variables.masks : std::string{"vec4(0.0)"} ) + ", " + sea + ", " +
				variables.uvStep + ", " + variables.spacing + ", " + variables.metresPerUV + ")) * " + share + " : 0.0;";

		return true;
	}

	bool
	LayeredResource::generateSurfaceReliefBoundsCode (const Generator::Abstract & generator, AbstractShader & stage, const std::string & metresPerUV, SurfaceReliefBounds & bounds) const noexcept
	{
		if ( m_reliefBoundWord.empty() )
		{
			return false;
		}

		/* The mesh stage holds the block since generateSurfaceDisplacementCode(), with the relief itself. */
		if ( stage.type() != ShaderType::MeshShader )
		{
			stage.setSuppliedCode(this->blockGLSL(generator.shaderProgram()->setIndex(SetType::PerModelLayer)));
		}

		bounds.depth = "max(" + m_reliefBoundWord + ".x * " + metresPerUV + ", " + m_reliefBoundWord + ".y)";
		bounds.handover.clear();

		return true;
	}

	bool
	LayeredResource::generateFragmentShaderCode (Generator::Abstract & generator, LightGenerator & /*lightGenerator*/, FragmentShader & fragmentShader) const noexcept
	{
		if ( !this->isCreated() )
		{
			TraceError{ClassId} << "The layered material '" << this->name() << "' is not created ! It can't generate a fragment shader source code.";

			return false;
		}

		fragmentShader.setSuppliedCode(this->declarationsGLSL(generator.shaderProgram()->setIndex(SetType::PerModelLayer)));

		const auto description = this->surfaceDescription();

		return SurfaceProgram::writeSurfaceCall(generator, fragmentShader, description) && SurfaceProgram::writeSurfaceResults(generator, fragmentShader, description);
	}
}
