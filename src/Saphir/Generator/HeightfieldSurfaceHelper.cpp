/*
 * src/Saphir/Generator/HeightfieldSurfaceHelper.cpp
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

#include "HeightfieldSurfaceHelper.hpp"

/* STL inclusions. */
#include <string>
#include <string_view>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions. */
#include "Graphics/Geometry/HeightfieldSurface.hpp"
#include "Saphir/AbstractShader.hpp"
#include "Saphir/Declaration/Function.hpp"
#include "Saphir/Declaration/Sampler.hpp"
#include "Saphir/Declaration/Types.hpp"
#include "Saphir/Declaration/UniformBlock.hpp"
#include "Saphir/Keys.hpp"
#include "Vulkan/DescriptorSetLayout.hpp"
#include "Vulkan/Device.hpp"
#include "Vulkan/LayoutManager.hpp"

namespace EmEn::Saphir::Generator
{
	using namespace Graphics::Geometry;

	namespace
	{
		/* How the masks of a surface are read once the footprint of the reader is known ('xz', 'footprint': a vec2 in
		 * metres): the level of the MASK clipmap whose texel matches it, never finer than the finest level which holds
		 * the place, sliding to the next one over the outer tenth. The levels are the masks' own (hfSurface.maskLevels:
		 * their centre, their valid extent, their texel), not the heights'. A surface without masks reads nothing. One text for the pixel
		 * (hfMasksAt) and for the vertex of a detail surface (hfMasksOver): what the relief of a painted layer stands
		 * on is what its picture is drawn by. */
		constexpr std::string_view MasksReadText{
			"\t" "if ( hfSurface.masks.z < 0.5 )" "\n"
			"\t" "{" "\n"
			"\t\t" "return vec4(0.0);" "\n"
			"\t" "}" "\n\n"
			"\t" "const int levelCount = int(hfSurface.masks.w);" "\n"
			"\t" "const float wanted = log2(max(max(footprint.x, footprint.y) / hfSurface.masks.x, 1.0));" "\n\n"
			"\t" "float finest = float(levelCount - 1);" "\n\n"
			"\t" "for ( int level = 0; level < levelCount; ++level )" "\n"
			"\t" "{" "\n"
			"\t\t" "const vec4 extent = hfSurface.maskLevels[level];" "\n"
			"\t\t" "const vec2 offset = abs(xz - extent.xy);" "\n"
			"\t\t" "const float reach = max(offset.x, offset.y);" "\n\n"
			"\t\t" "if ( reach < extent.z )" "\n"
			"\t\t" "{" "\n"
			"\t\t\t" "finest = float(level) + clamp((reach - (extent.z * 0.9)) / (extent.z * 0.1), 0.0, 1.0);" "\n\n"
			"\t\t\t" "break;" "\n"
			"\t\t" "}" "\n"
			"\t" "}" "\n\n"
			"\t" "const float level = min(max(wanted, finest), float(levelCount - 1));" "\n"
			"\t" "const int lower = int(floor(level));" "\n"
			"\t" "const int upper = min(lower + 1, levelCount - 1);" "\n"
			"\t" "const vec2 lowerUV = ((xz / hfSurface.maskLevels[lower].w) + 0.5) / hfSurface.masks.y;" "\n"
			"\t" "const vec2 upperUV = ((xz / hfSurface.maskLevels[upper].w) + 0.5) / hfSurface.masks.y;" "\n\n"
			"\t" "return mix(textureLod(hfMasks, vec3(lowerUV, float(lower)), 0.0), textureLod(hfMasks, vec3(upperUV, float(upper)), 0.0), level - float(lower));" "\n"
		};
	}

	std::shared_ptr< Vulkan::DescriptorSetLayout >
	getHeightfieldSurfaceDescriptorSetLayout (Vulkan::LayoutManager & layoutManager) noexcept
	{
		static constexpr auto UUID{"HeightfieldSurface"};

		auto descriptorSetLayout = layoutManager.getDescriptorSetLayout(UUID);

		if ( descriptorSetLayout == nullptr )
		{
			/* The TASK and MESH stages read it too, where the device has them: a mesh-shading detail surface over a
			 * terrain samples the height clipmap for its base (engine item mesh-shading-surface-on-heightfield). */
			const VkShaderStageFlags stages = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT | layoutManager.device()->meshShadingStages();

			descriptorSetLayout = layoutManager.prepareNewDescriptorSetLayout(UUID);
			descriptorSetLayout->setIdentifier("HeightfieldSurface", "Clipmap", "DescriptorSetLayout");
			descriptorSetLayout->declareCombinedImageSampler(HeightfieldSurface::HeightsBinding, stages);
			descriptorSetLayout->declareCombinedImageSampler(HeightfieldSurface::NormalsBinding, stages);
			descriptorSetLayout->declareUniformBuffer(HeightfieldSurface::UniformsBinding, stages);
			/* The masks: the fragment stage, and the mesh stage of a detail surface whose material lays its relief by
			 * them (declareHeightfieldVertexMasks()). */
			descriptorSetLayout->declareCombinedImageSampler(HeightfieldSurface::MasksBinding, VK_SHADER_STAGE_FRAGMENT_BIT | layoutManager.device()->meshShadingStages());

			if ( !layoutManager.createDescriptorSetLayout(descriptorSetLayout) )
			{
				return nullptr;
			}
		}

		return descriptorSetLayout;
	}

	bool
	declareHeightfieldSurface (AbstractShader & shader, uint32_t setIndex, bool fragmentStage) noexcept
	{
		using namespace Keys;

		if ( !shader.declare(Declaration::Sampler{setIndex, HeightfieldSurface::HeightsBinding, GLSL::Sampler2DArray, HeightfieldSurface::HeightsSamplerName}) )
		{
			return false;
		}

		if ( !shader.declare(Declaration::Sampler{setIndex, HeightfieldSurface::NormalsBinding, GLSL::Sampler2DArray, HeightfieldSurface::NormalsSamplerName}) )
		{
			return false;
		}

		/* Mirror of Graphics::Geometry::HeightfieldSurface::Uniforms (std140, vec4 members only). */
		Declaration::UniformBlock block{setIndex, HeightfieldSurface::UniformsBinding, Declaration::MemoryLayout::Std140, HeightfieldSurface::UniformBlockName, HeightfieldSurface::UniformBlockInstance};
		block.addMember(Declaration::VariableType::FloatVector4, "grid");
		block.addMember(Declaration::VariableType::FloatVector4, "height");
		block.addMember(Declaration::VariableType::FloatVector4, "textureCoordinates");
		block.addMember(Declaration::VariableType::FloatVector4, "masks");
		block.addArrayMember(Declaration::VariableType::FloatVector4, "levels", HeightfieldSurface::MaxClipLevels);
		block.addArrayMember(Declaration::VariableType::FloatVector4, "levelsOfDetail", HeightfieldSurface::MaxLevelsOfDetail);
		block.addArrayMember(Declaration::VariableType::FloatVector4, "maskLevels", HeightfieldSurface::MaxMaskLevels);

		if ( !shader.declare(block) )
		{
			return false;
		}

		/* A world lattice point i of level l lives in texel (i mod N): the REPEAT sampler addresses it
		 * as (xz / texel + 0.5) / N, and bilinear filtering interpolates between lattice points. */
		{
			Declaration::Function function{"hfHeight", GLSL::Float};
			function.addInParameter(GLSL::FloatVector2, "xz");
			function.addInParameter(GLSL::Integer, "level");
			function.addInstruction(
				"\t" "const vec2 uv = ((xz / hfSurface.levels[level].w) + 0.5) / hfSurface.grid.y;" "\n"
				"\t" "return (textureLod(hfHeights, vec3(uv, float(level)), 0.0).r * hfSurface.height.x) + hfSurface.height.y;" "\n"
			);

			if ( !shader.declare(function) )
			{
				return false;
			}
		}

		{
			Declaration::Function function{"hfNormalAt", GLSL::FloatVector3};
			function.addInParameter(GLSL::FloatVector2, "xz");
			function.addInParameter(GLSL::Integer, "level");
			function.addInstruction(
				"\t" "const vec2 uv = ((xz / hfSurface.levels[level].w) + 0.5) / hfSurface.grid.y;" "\n"
				"\t" "const vec2 horizontal = textureLod(hfNormals, vec3(uv, float(level)), 0.0).rg;" "\n\n"
				"\t" "/* A heightfield normal always points up: Y is rebuilt from X and Z. */" "\n"
				"\t" "return vec3(horizontal.x, sqrt(max(1.0 - dot(horizontal, horizontal), 0.0)), horizontal.y);" "\n"
			);

			if ( !shader.declare(function) )
			{
				return false;
			}
		}

		if ( fragmentStage )
		{
			if ( !shader.declare(Declaration::Sampler{setIndex, HeightfieldSurface::MasksBinding, GLSL::Sampler2DArray, HeightfieldSurface::MasksSamplerName}) )
			{
				return false;
			}

			/* The masks the surface gives to its material: a clipmap of its own (hfSurface.maskLevels), addressed like
			 * the heights': a lattice point j of a mask level lives in texel (j mod masks.y). The level is chosen
			 * like the normal's below: the pixel's footprint against the MASK's texel, never finer than the finest
			 * level which holds the pixel, sliding to the next one over the outer tenth. A surface without masks
			 * reads nothing. */
			Declaration::Function masks{HeightfieldSurface::MasksFunctionName, GLSL::FloatVector4};
			masks.addInParameter(GLSL::FloatVector2, "xz");
			masks.addInstruction(std::string{
				"\t" "/* The derivatives are taken before the branch. */" "\n"
				"\t" "const vec2 footprint = max(abs(dFdx(xz)), abs(dFdy(xz)));" "\n\n"
			}.append(MasksReadText));

			if ( !shader.declare(masks) )
			{
				return false;
			}

			/* The level whose texel matches the pixel's footprint on the ground — never finer than the
			 * finest level that holds the pixel. Across the outer tenth of a level's valid extent the
			 * level slides continuously to the next one, so crossing a border leaves no seam. A distant
			 * ridge is lit by its FILTERED normal (the clip levels are a tent-filtered pyramid), not by
			 * the 1 m normal of whatever vertex lands there. */
			Declaration::Function function{"hfPixelNormalAt", GLSL::FloatVector3};
			function.addInParameter(GLSL::FloatVector2, "xz");
			function.addInstruction(
				"\t" "const int levelCount = int(hfSurface.grid.z);" "\n"
				"\t" "const vec2 footprint = max(abs(dFdx(xz)), abs(dFdy(xz)));" "\n"
				"\t" "const float wanted = log2(max(max(footprint.x, footprint.y) / hfSurface.grid.x, 1.0));" "\n\n"
				"\t" "float finest = float(levelCount - 1);" "\n\n"
				"\t" "for ( int level = 0; level < levelCount; ++level )" "\n"
				"\t" "{" "\n"
				"\t\t" "const vec4 extent = hfSurface.levels[level];" "\n"
				"\t\t" "const vec2 offset = abs(xz - extent.xy);" "\n"
				"\t\t" "const float reach = max(offset.x, offset.y);" "\n\n"
				"\t\t" "if ( reach < extent.z )" "\n"
				"\t\t" "{" "\n"
				"\t\t\t" "finest = float(level) + clamp((reach - (extent.z * 0.9)) / (extent.z * 0.1), 0.0, 1.0);" "\n\n"
				"\t\t\t" "break;" "\n"
				"\t\t" "}" "\n"
				"\t" "}" "\n\n"
				"\t" "const float level = min(max(wanted, finest), float(levelCount - 1));" "\n"
				"\t" "const int lower = int(floor(level));" "\n"
				"\t" "const int upper = min(lower + 1, levelCount - 1);" "\n\n"
				"\t" "return normalize(mix(hfNormalAt(xz, lower), hfNormalAt(xz, upper), level - float(lower)));" "\n"
			);

			if ( !shader.declare(function) )
			{
				return false;
			}
		}

		return true;
	}

	bool
	declareHeightfieldVertexMasks (AbstractShader & shader, uint32_t setIndex) noexcept
	{
		using namespace Keys;

		if ( !shader.declare(Declaration::Sampler{setIndex, HeightfieldSurface::MasksBinding, GLSL::Sampler2DArray, HeightfieldSurface::MasksSamplerName}) )
		{
			return false;
		}

		Declaration::Function masks{HeightfieldSurface::VertexMasksFunctionName, GLSL::FloatVector4};
		masks.addInParameter(GLSL::FloatVector2, "xz");
		masks.addInParameter(GLSL::Float, "spacing");
		masks.addInstruction(std::string{
			"\t" "const vec2 footprint = vec2(spacing);" "\n\n"
		}.append(MasksReadText));

		return shader.declare(masks);
	}
}
