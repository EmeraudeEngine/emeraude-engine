/*
 * src/Graphics/Effects/Shared/SeaWavesGLSL.hpp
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
/**
 * @file
 * @brief The ONE statement of where the moving surface of a sea stands over a point, read through the bindless table.
 *
 * Two generated shaders ask it and must agree: the sun's light pass, which measures the water above what it lights
 * (the caustics, `Saphir::LightGenerator::seaLightCode()`), and a material whose surface asks for the waves
 * (`Material::SurfaceProgram::Requirement::SeaWaves`: the wet shore of a layered material). Both declare the two
 * functions from the bodies below; what each gives them (the slots of the textures, the sizes of the cascades, the
 * shelter map's rectangle, the sheltered shares) is its own: a light's block on one side, the view's on the other.
 *
 * - `emSeaCascadeWeights(position, shelter, shares, shelterSlot)`: what the water keeps of each wave cascade over a
 *   world XZ, 1 in the open sea and its sheltered share where the land shelters it (one read of the shelter map).
 * - `emSeaRise(position, weights, surface, cascades, cell)`: how far the surface stands above its level at rest over a
 *   world XZ, in metres: the displacement cascades, read at the lattice point two rounds of x - D(x) land on (three
 *   reads of each cascade; one without a texture, or kept at nothing, is not read). 'cell' is the side of the finest cell
 *   of the sea's mesh: a cascade too fine for it is not in the surface drawn, so it is not counted here either.
 *
 * @note The sea's own mesh and the underwater view read the same surface through the ocean's own bindings
 * (Saphir::Generator::getOceanSurfaceStandingSource(), `ocSurfaceRiseAt()`): a 2D array there, three slots of a table
 * here. ⚠️ Both halves of that reading are needed to agree with the surface DRAWN (2027-01-02): with one round, and the
 * ripples the mesh leaves out, the sand behind a steep wave took itself for submerged up to 12 pixels from the water.
 * ⚠️ What is read here is the cascades' sum, not the flat triangles of the mesh, and the far levels of the mesh, whose
 * cells are wider, leave out more: only the finest cell, the one around the eye, is known here.
 */

/* STL inclusions. */
#include <string>
#include <string_view>

/**
 * @brief GLSL: the body of `vec3 emSeaCascadeWeights (vec2 position, vec4 shelter, vec4 shares, uint shelterSlot)`,
 * in two pieces around the name of the bindless array of 2D textures: a generated program names its own
 * (SeaWavesGLSL::cascadeWeightsBody()), a program written as a literal splices the pieces around the name it gave
 * the array (Graphics/Effects/Shared/RTLayeredGLSL.hpp). One text for both.
 */
#define EMEN_SEA_CASCADE_WEIGHTS_BEFORE_GLSL \
	"\tconst float open = textureLod("
#define EMEN_SEA_CASCADE_WEIGHTS_AFTER_GLSL \
	"[nonuniformEXT(shelterSlot)], (position - shelter.xy) * shelter.zw, 0.0).r;\n" \
	"\treturn mix(shares.xyz, vec3(1.0), open);\n"

/**
 * @brief GLSL: the body of `float emSeaRise (vec2 position, vec3 weights, vec4 surface, vec4 cascades, float cell)`, in two
 * pieces around the name of the bindless array of 2D textures, like the weights above.
 * @note The fade of a cascade is the mesh's own (Saphir::Generator, `ocCascadeWeight()`), 256 being the side of a cascade
 * in texels (OceanWaves::Resolution, asserted in Saphir/LightGenerator.LightPath.cpp).
 */
#define EMEN_SEA_RISE_BEFORE_GLSL \
	"\tconst vec3 texel = cascades.xyz / 256.0;\n" \
	"\tconst vec3 drawn = weights * (1.0 - smoothstep(2.0 * texel, 4.0 * texel, vec3(cell)));\n" \
	"\tvec2 lattice = position;\n" \
	"\tfloat rise = 0.0;\n" \
	"\tfor ( int pass = 0; pass < 3; ++pass )\n" \
	"\t{\n" \
	"\t\tvec3 displacement = vec3(0.0);\n" \
	"\t\tfor ( int cascade = 0; cascade < 3; ++cascade )\n" \
	"\t\t{\n" \
	"\t\t\tconst uint slot = floatBitsToUint(surface[cascade]);\n" \
	"\t\t\tif ( slot != 0xFFFFFFFFu && drawn[cascade] > 0.0 )\n" \
	"\t\t\t{\n" \
	"\t\t\t\tdisplacement += drawn[cascade] * textureLod("
#define EMEN_SEA_RISE_AFTER_GLSL \
	"[nonuniformEXT(slot)], lattice / cascades[cascade], 0.0).xyz;\n" \
	"\t\t\t}\n" \
	"\t\t}\n" \
	"\t\tif ( pass < 2 )\n" \
	"\t\t{\n" \
	"\t\t\tlattice = position - displacement.xz;\n" \
	"\t\t}\n" \
	"\t\telse\n" \
	"\t\t{\n" \
	"\t\t\trise = displacement.y;\n" \
	"\t\t}\n" \
	"\t}\n" \
	"\treturn rise;\n"

namespace EmEn::Graphics::SeaWavesGLSL
{
	/** @brief The name of `vec3 emSeaCascadeWeights (vec2 position, vec4 shelter, vec4 shares, uint shelterSlot)`. */
	constexpr auto CascadeWeightsFunction{"emSeaCascadeWeights"};

	/** @brief The name of `float emSeaRise (vec2 position, vec3 weights, vec4 surface, vec4 cascades, float cell)`. */
	constexpr auto RiseFunction{"emSeaRise"};

	/**
	 * @brief Returns the body of `vec3 emSeaCascadeWeights (vec2 position, vec4 shelter, vec4 shares, uint shelterSlot)`.
	 * @note 'shelter' is the map's rectangle (its first corner's world X and Z, 1 / its side on X, 1 / its side on Z),
	 * 'shares' what a sheltered water keeps of each cascade (xyz), 'shelterSlot' the map's slot. @pre The slot holds a
	 * texture: a sea without a shelter map is not asked.
	 * @param textures The name of the bindless array of 2D textures in the shader.
	 * @return std::string
	 */
	[[nodiscard]]
	inline
	std::string
	cascadeWeightsBody (std::string_view textures) noexcept
	{
		return std::string{EMEN_SEA_CASCADE_WEIGHTS_BEFORE_GLSL} + std::string{textures} + EMEN_SEA_CASCADE_WEIGHTS_AFTER_GLSL;
	}

	/**
	 * @brief Returns the body of `float emSeaRise (vec2 position, vec3 weights, vec4 surface, vec4 cascades, float cell)`.
	 * @note 'weights' is what the water keeps of each cascade here (emSeaCascadeWeights()), 'surface' the slot of each
	 * cascade's displacement as the bits of a float (xyz; 0xFFFFFFFF for none), 'cascades' the tile side of each
	 * cascade in metres (xyz), 'cell' the side of the finest cell of the sea's mesh in metres. @pre The sizes are above 0.
	 * @param textures The name of the bindless array of 2D textures in the shader.
	 * @return std::string
	 */
	[[nodiscard]]
	inline
	std::string
	riseBody (std::string_view textures) noexcept
	{
		return std::string{EMEN_SEA_RISE_BEFORE_GLSL} + std::string{textures} + EMEN_SEA_RISE_AFTER_GLSL;
	}
}
