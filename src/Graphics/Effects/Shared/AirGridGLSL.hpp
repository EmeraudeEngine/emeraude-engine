/*
 * src/Graphics/Effects/Shared/AirGridGLSL.hpp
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
#include <string>

/**
 * @file
 * @brief The air in front of what floats before the surfaces, as the shaders read it (EmEn::Graphics::AirGrid), and what the passes which lay the air
 * over the surfaces do about it.
 *
 * ⚠️ Why (owner decision 2026-12-27, graphics doc 57): a blended sprite writes no depth. Laid over the finished picture, the air was measured to the
 * surface BEHIND it: the smoke of a missile took the outline of every wall and every trunk it hides, and none at all before the sky. So each sprite
 * lays its own air when it is drawn, read in a small grid, and the passes of the chain lay the rest.
 *
 * The grid is a 3D texture over the screen. A texel holds the light the air sends between the eye and its depth (rgb, at the scale of the scene
 * colour), and the share it lets through (a, the mean of the three channels). Its slices get longer with the depth: the slice k stands at
 * reach × ((k + 0.5) / slices)², in metres along the axis of the view.
 *
 * Unreal Engine 5 and Unity's HDRP read the fog and the haze of a translucent surface in such a grid too.
 */
namespace EmEn::Graphics::AirGridGLSL
{
	/** @brief The size of the grid. ⚠️ The slices are written in EMEN_AIR_GRID_BODY_GLSL. */
	constexpr uint32_t Width{160};
	constexpr uint32_t Height{90};
	constexpr uint32_t Slices{64};

	/** @brief The samplers a pass which lays the air takes for the sprites: their light, then the reactive mask (their coverage in its green). */
	constexpr uint32_t SamplerCount{2};

	/**
	 * @brief Returns what lays the air over the picture of a pixel, in the descriptor set 0.
	 * @note The picture is C = S + P: the surface as the sprites let it through, and the light of the sprites, each with its own air already. The air of
	 * the surface goes on the surface alone: S × T + P + (1 - a) × L, with `a` what the sprites cover. Written with C: C × T + P × (1 - T) + (1 - a) × L.
	 * Two passes in a row (the haze, then the fog) give the same as one which lays both.
	 * @param firstBinding The binding of the light of the sprites; the reactive mask takes the next one.
	 * @return std::string
	 */
	[[nodiscard]]
	inline
	std::string
	sourceGLSL (uint32_t firstBinding) noexcept
	{
		const auto sampler = [] (uint32_t binding, const char * name) {
			return "layout(set = 0, binding = " + std::to_string(binding) + ") uniform sampler2D " + name + ";\n";
		};

		return sampler(firstBinding, "emSpriteLightTex") + sampler(firstBinding + 1U, "emSpriteCoverTex") + R"GLSL(
/* Lays the air of the surface over the picture (Graphics/Effects/Shared/AirGridGLSL.hpp). 'spritesApart': the frame keeps the light of the sprites. */
vec3
emLayAir (vec3 picture, vec3 airLight, vec3 airTransmittance, bool spritesApart)
{
	vec3 sprites = vec3(0.0);
	float covered = 0.0;

	if ( spritesApart )
	{
		ivec2 texel = ivec2(gl_FragCoord.xy);

		sprites = texelFetch(emSpriteLightTex, texel, 0).rgb;
		covered = texelFetch(emSpriteCoverTex, texel, 0).g;
	}

	return picture * airTransmittance + sprites * (1.0 - airTransmittance) + (1.0 - covered) * airLight;
}
)GLSL";
	}
}

/**
 * @brief The body of `vec4 emAirBefore (uint slot, float reach, vec2 uv, float depth)`: the light of the air, then the share it lets through.
 * @note `uv` is the place on the screen, `depth` the depth in metres. Under the first slice the air thins down to nothing at the eye.
 * @param textures The name of the array of 3D samplers of the bindless table, a string literal.
 */
#define EMEN_AIR_GRID_BODY_GLSL(textures) \
"	const float place = sqrt(clamp(depth / reach, 0.0, 1.0));\n" \
"	const float within = min(place * 128.0, 1.0);\n" \
"	return mix(vec4(0.0, 0.0, 0.0, 1.0), textureLod(" textures "[slot], vec3(uv, place), 0.0), within * within);\n"
