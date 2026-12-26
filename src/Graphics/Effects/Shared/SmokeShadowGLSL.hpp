/*
 * src/Graphics/Effects/Shared/SmokeShadowGLSL.hpp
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
#include <string> // IWYU pragma: keep (the generated materials make a std::string of the body, the other shaders do not)

/**
 * @file
 * @brief What the smoke of the explosions lets through of a light, as the lit shaders read it (EmEn::Graphics::Effects::Atmosphere::SmokeShadowGrid).
 *
 * Two 3D textures of the bindless table, in world space:
 *  - the density: how much the smoke and the dust stop the light, in 1/m. Two tiles of 32 cells a side, side by side along X, each one the box of FOUR
 *    explosions: one per channel. The explosion i is the channel i & 3 of the tile i >> 2. Behind them (z = 32), the same averaged over 2 cells a side,
 *    in tiles of 16;
 *  - the boxes, never filtered. The row i is the explosion i: 0 = the centre of its box, 1 = its half extents, 2 = where the light it gives stands (w =
 *    0: it gives none). The row EmSmokeShadowViewRow is the main view: three texels, the rows of its transform back to the world.
 *
 * A lit point follows the ray toward the light through the boxes it crosses, and sums what the smoke stops. Past two explosions it reads the coarser
 * cells: every light looks through every smoke. An explosion never shades the light it gives: what its own smoke stops of it is counted already
 * (BlastField::LightCurve).
 *
 * ⚠️ The sizes written in the GLSL are those of SmokeShadowGrid, which checks them.
 */

/**
 * @brief The share of a light which goes through the smoke, over a depth named `depth`.
 * @note Part of what is stopped is scattered forward and goes on: three octaves of the same law, each one stopped less (Wrenninge et al., Oz: The Great
 * and Volumetric, SIGGRAPH 2013). The same for the smoke itself (SmokeLightGrid) and for what stands behind it.
 */
#define EMEN_SMOKE_OPENING_GLSL "0.65 * exp(-depth) + 0.25 * exp(-0.35 * depth) + 0.10 * exp(-0.12 * depth)"

/** @brief The row of the boxes where the main view stands, after the explosions. */
#define EMEN_SMOKE_SHADOW_VIEW_ROW_GLSL "8"

/**
 * @brief The light a point receives, in lux times the pre-exposure of the view, under which its shadow is not looked for: white paper would send back less
 * than a thousandth of the white of the screen. ⚠️ An explosion which dies is a lamp at the edge of darkness, and each lamp looks through every smoke.
 */
#define EMEN_SMOKE_SHADOW_LEAST_LIGHT_GLSL "0.002"

/**
 * @brief The body of `float emSmokeShadow (uvec3 smoke, vec3 position, vec3 toLight, float lightDistance)`.
 * @note `smoke` is Graphics::SmokeShadow; `position`, the lit point, and `toLight`, a unit vector, are in world space; `lightDistance` is in metres.
 * @param textures The name of the array of 3D samplers of the bindless table, a string literal.
 */
#define EMEN_SMOKE_SHADOW_BODY_GLSL(textures) \
"	/* Along an axis of the boxes: never divided by zero. */\n" \
"	const vec3 way = mix(toLight, vec3(1.0e-6), lessThan(abs(toLight), vec3(1.0e-6)));\n" \
"	/* Past two explosions, the coarser cells. */\n" \
"	const bool isCoarse = bitCount(smoke.x) > 2;\n" \
"	const float halfCells = isCoarse ? 8.0 : 16.0;\n" \
"	const vec3 corner = vec3(0.0, 0.0, isCoarse ? 32.0 : 0.0);\n" \
"	float depth = 0.0;\n" \
"	for ( uint casters = smoke.x; casters != 0u; casters &= casters - 1u )\n" \
"	{\n" \
"		const int index = findLSB(casters);\n" \
"		const vec3 halfExtents = texelFetch(" textures "[smoke.z], ivec3(1, index, 0), 0).xyz;\n" \
"		const vec3 from = (position - texelFetch(" textures "[smoke.z], ivec3(0, index, 0), 0).xyz) / halfExtents;\n" \
"		const vec3 along = way / halfExtents;\n" \
"		const vec3 first = (vec3(-1.0) - from) / along;\n" \
"		const vec3 last = (vec3(1.0) - from) / along;\n" \
"		const vec3 nearest = min(first, last);\n" \
"		const vec3 farthest = max(first, last);\n" \
"		const float enters = max(max(nearest.x, max(nearest.y, nearest.z)), 0.0);\n" \
"		const float leaves = min(min(farthest.x, min(farthest.y, farthest.z)), lightDistance);\n" \
"		if ( leaves <= enters )\n" \
"		{\n" \
"			continue;\n" \
"		}\n" \
"		/* The light this very explosion gives. */\n" \
"		const vec4 own = texelFetch(" textures "[smoke.z], ivec3(2, index, 0), 0);\n" \
"		if ( own.w > 0.0 && distance(own.xyz, position + toLight * lightDistance) < 0.05 )\n" \
"		{\n" \
"			continue;\n" \
"		}\n" \
"		/* A step for one cell and a half: twelve steps on every ray went over a thin jet of smoke when the sun is low. */\n" \
"		const int stepCount = clamp(int(ceil(length(along) * (leaves - enters) * halfCells / 1.5)), 2, 24);\n" \
"		const float stretch = (leaves - enters) / float(stepCount);\n" \
"		float sum = 0.0;\n" \
"		for ( int rank = 0; rank < stepCount; ++rank )\n" \
"		{\n" \
"			/* Never past the middle of the last cell: the next one belongs to another explosion. */\n" \
"			const vec3 cell = clamp((from + along * (enters + (float(rank) + 0.5) * stretch)) * halfCells + halfCells, 0.5, 2.0 * halfCells - 0.5);\n" \
"			sum += textureLod(" textures "[smoke.y], (corner + vec3(cell.x + float(index >> 2) * 2.0 * halfCells, cell.yz)) / vec3(64.0, 32.0, 48.0), 0.0)[index & 3];\n" \
"		}\n" \
"		depth += sum * stretch;\n" \
"		/* Nothing left to be seen of the light. */\n" \
"		if ( depth > 24.0 )\n" \
"		{\n" \
"			break;\n" \
"		}\n" \
"	}\n" \
"	return " EMEN_SMOKE_OPENING_GLSL ";\n"

/** @brief The whole function, for the shaders written as literals. */
#define EMEN_SMOKE_SHADOW_GLSL(textures) \
"/* What the smoke of the explosions lets through of a light (Graphics/Effects/Shared/SmokeShadowGLSL.hpp). */\n" \
"float emSmokeShadow (uvec3 smoke, vec3 position, vec3 toLight, float lightDistance)\n" \
"{\n" \
EMEN_SMOKE_SHADOW_BODY_GLSL(textures) \
"}\n"
