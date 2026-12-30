/*
 * src/Graphics/Material/LayerRulesGLSL.hpp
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
 * @brief The GLSL of the layered material which TWO kinds of programs carry: the surface() a material generates
 * (Material::LayerRules, Material::LayeredResource) and the programs of the rays, which evaluate the same stack at a
 * hit from the table of the material (Graphics/Effects/Shared/RTLayeredGLSL.hpp).
 *
 * One text per function, so that a raster pixel and a ray hit cannot drift apart: only what DRIVES them differs (code
 * written for one material on one side, a loop over a table on the other).
 *
 * Each text is a MACRO holding one raw string: the programs of the rays are literals spliced at compile time, and a
 * `constexpr std::string_view` cannot be spliced into one. ⚠️ One raw string per macro, nothing after it (cppcheck's
 * preprocessor gives up a translation unit otherwise: Graphics/Effects/Shared/RTAlphaTestGLSL.hpp).
 *
 * ⚠️ Every function which has a C++ twin in LayerRules.cpp (emBand, emCover, emHash, emValueNoise, emField and their
 * volume forms) is written there under the same order of operations: a change here is a change there.
 */

/**
 * @brief GLSL: `emBand(value, term)`, 1 inside the band of a term and falling to 0 over its feathers, and
 * `emCover(mask, height, below, depth)`, how much a layer covers what lies under it.
 */
#define EMEN_LAYER_BLEND_GLSL R"GLSL(/* 1 from term.x to term.y, falling to 0 over term.z below and over term.w above. */
float emBand (float value, vec4 term)
{
	float low = clamp((value - term.x) / max(term.z, 1.0e-6) + 1.0, 0.0, 1.0);
	float high = clamp((term.y - value) / max(term.w, 1.0e-6) + 1.0, 0.0, 1.0);
	return low * low * (3.0 - 2.0 * low) * high * high * (3.0 - 2.0 * high);
}

/* How much a layer covers what lies under it: its mask is a threshold the difference of the heights is
 * compared with, over 'depth'. 0 where the mask is 0, 1 where it is 1, whatever the heights. */
float emCover (float mask, float height, float below, float depth)
{
	float relative = clamp(0.5 + 0.5 * (height - below), 0.0, 1.0);
	return clamp((relative - (1.0 - mask) * (1.0 + depth) + depth) / depth, 0.0, 1.0);
}

)GLSL"

/**
 * @brief GLSL: `emHash()`, `emValueNoise()` and `emField(position, metres, field)`, a noise over two coordinates.
 * @note Integer arithmetic up to the last line of the hash: LayerRules::hash() computes the same field.
 */
#define EMEN_LAYER_NOISE_GLSL R"GLSL(/* A number from 0 to 1 for a cell of the grid (pcg2d: M. Jarzynski, M. Olano, "Hash Functions for GPU
 * Rendering", Journal of Computer Graphics Techniques 9(3), 2020). */
float emHash (ivec2 cell, uint seed)
{
	uvec2 v = (uvec2(cell) + seed * uvec2(0x9E3779B1u, 0x85EBCA6Bu)) * 1664525u + 1013904223u;

	v.x += v.y * 1664525u;
	v.y += v.x * 1664525u;
	v ^= v >> 16u;
	v.x += v.y * 1664525u;
	v.y += v.x * 1664525u;
	v ^= v >> 16u;

	return float(v.x >> 8u) * (1.0 / 16777216.0);
}

float emValueNoise (vec2 p, uint seed)
{
	const vec2 base = floor(p);
	const vec2 f = p - base;
	const vec2 u = f * f * (3.0 - 2.0 * f);
	const ivec2 cell = ivec2(base);

	return mix(
		mix(emHash(cell, seed), emHash(cell + ivec2(1, 0), seed), u.x),
		mix(emHash(cell + ivec2(0, 1), seed), emHash(cell + ivec2(1, 1), seed), u.x),
		u.y);
}

/* A field from 0 to 1, 0.5 on average. field: (1 / scale in metres, octaves, seed, -); 'metres' is the
 * ground a pixel covers: an octave whose cell falls under a pixel fades to its mean instead of sparkling.
 * The sum is stretched by 2 around its mean: a sum of octaves seldom leaves the middle half. */
float emField (vec2 position, float metres, vec4 field)
{
	const uint seed = uint(field.z);
	const int octaves = int(field.y);
	vec2 p = position * field.x;
	float cells = metres * field.x;
	float sum = 0.0;
	float amplitude = 0.5;
	float weights = 0.0;

	for ( int octave = 0; octave < 4; ++octave )
	{
		if ( octave >= octaves )
		{
			break;
		}

		sum += amplitude * mix(emValueNoise(p, seed), 0.5, smoothstep(0.5, 1.0, cells));
		weights += amplitude;
		p = p * 2.03 + vec2(17.1, 5.7);
		cells *= 2.03;
		amplitude *= 0.5;
	}

	return clamp(0.5 + (sum / max(weights, 1.0e-6) - 0.5) * 2.0, 0.0, 1.0);
}

)GLSL"

/**
 * @brief GLSL: `emVolumeHash()`, `emVolumeNoise()` and `emVolumeField(position, metres, field)`, the same over three
 * coordinates (LayerRules::volumeHash()).
 */
#define EMEN_LAYER_VOLUME_NOISE_GLSL R"GLSL(/* A number from 0 to 1 for a cell of a grid in three dimensions (pcg3d, the same paper). */
float emVolumeHash (ivec3 cell, uint seed)
{
	uvec3 v = (uvec3(cell) + seed * uvec3(0x9E3779B1u, 0x85EBCA6Bu, 0xC2B2AE35u)) * 1664525u + 1013904223u;

	v.x += v.y * v.z;
	v.y += v.z * v.x;
	v.z += v.x * v.y;
	v ^= v >> 16u;
	v.x += v.y * v.z;
	v.y += v.z * v.x;
	v.z += v.x * v.y;

	return float(v.x >> 8u) * (1.0 / 16777216.0);
}

float emVolumeNoise (vec3 p, uint seed)
{
	const vec3 base = floor(p);
	const vec3 f = p - base;
	const vec3 u = f * f * (3.0 - 2.0 * f);
	const ivec3 cell = ivec3(base);

	return mix(
		mix(
			mix(emVolumeHash(cell, seed), emVolumeHash(cell + ivec3(1, 0, 0), seed), u.x),
			mix(emVolumeHash(cell + ivec3(0, 1, 0), seed), emVolumeHash(cell + ivec3(1, 1, 0), seed), u.x),
			u.y),
		mix(
			mix(emVolumeHash(cell + ivec3(0, 0, 1), seed), emVolumeHash(cell + ivec3(1, 0, 1), seed), u.x),
			mix(emVolumeHash(cell + ivec3(0, 1, 1), seed), emVolumeHash(cell + ivec3(1, 1, 1), seed), u.x),
			u.y),
		u.z);
}

/* emField() over the three coordinates of the world: 'metres' is what a pixel covers of the surface. */
float emVolumeField (vec3 position, float metres, vec4 field)
{
	const uint seed = uint(field.z);
	const int octaves = int(field.y);
	vec3 p = position * field.x;
	float cells = metres * field.x;
	float sum = 0.0;
	float amplitude = 0.5;
	float weights = 0.0;

	for ( int octave = 0; octave < 4; ++octave )
	{
		if ( octave >= octaves )
		{
			break;
		}

		sum += amplitude * mix(emVolumeNoise(p, seed), 0.5, smoothstep(0.5, 1.0, cells));
		weights += amplitude;
		p = p * 2.03 + vec3(17.1, 11.3, 5.7);
		cells *= 2.03;
		amplitude *= 0.5;
	}

	return clamp(0.5 + (sum / max(weights, 1.0e-6) - 0.5) * 2.0, 0.0, 1.0);
}

)GLSL"

/**
 * @brief GLSL: `emPorosityOf(given, data, model)`, how much water a layer takes (S. Lagarde, "Water drop 3b -
 * Physically based wet surfaces", 2013, https://seblagarde.wordpress.com/2013/04/14/water-drop-3b-physically-based-wet-surfaces/).
 */
#define EMEN_LAYER_POROSITY_GLSL R"GLSL(/* How much water a layer takes, from 0 to 1: what its file gives, or else what its roughness (data.g) and its
 * metalness (data.b) tell. model: (-, -, the roughness where the porosity begins, the one where it is whole). */
float emPorosityOf (float given, vec4 data, vec4 model)
{
	return given >= 0.0 ? given : clamp((data.g - model.z) / max(model.w - model.z, 1.0e-6), 0.0, 1.0) * (1.0 - data.b);
}

)GLSL"

/**
 * @brief GLSL: `emFarWeight(tilesPerView, blend)`, how much of its far scale a layer shows.
 */
#define EMEN_LAYER_FAR_WEIGHT_GLSL R"GLSL(/* How much of its far scale a layer shows: 1 where one of its tiles is narrower than blend.x of the
 * height of the view, 0 where it is wider than blend.y. */
float emFarWeight (float tilesPerView, vec2 blend)
{
	return 1.0 - smoothstep(blend.x, blend.y, 1.0 / max(tilesPerView, 1.0e-6));
}

)GLSL"

/**
 * @brief GLSL: `emPlaneWeights(normal, offset)`, the weights of the three planes of the world for a triplanar layer.
 */
#define EMEN_LAYER_PLANE_WEIGHTS_GLSL R"GLSL(/* The weights of the three planes of the world for a surface of this normal: their sum is 1, and a plane
 * the surface faces by less than 'offset' weighs exactly 0. */
vec3 emPlaneWeights (vec3 normal, float offset)
{
	const vec3 weights = max(abs(normal) - offset, 0.0);

	return weights / max(weights.x + weights.y + weights.z, 1.0e-6);
}

)GLSL"

/**
 * @brief GLSL: `emBendBy(bump, tangent, bitangent, facing, normal)`, the normal of a geometry bent on one plane of a
 * triplanar layer by a texel of its normal map (the "whiteout" blend: B. Golus, "Normal Mapping for a Triplanar
 * Shader", 2017, https://bgolus.medium.com/normal-mapping-for-a-triplanar-shader-10bf39dca05a).
 */
#define EMEN_LAYER_BEND_GLSL R"GLSL(/* The normal of the geometry bent on one plane by a texel of a normal map: seen in the frame of the plane
 * (tangent, bitangent, facing), it takes the X and Y of the texel (bump, already scaled) and keeps its own lean.
 * Returns it in the world, not normalized. */
vec3 emBendBy (vec2 bump, vec3 tangent, vec3 bitangent, vec3 facing, vec3 normal)
{
	const vec2 lean = bump + vec2(dot(normal, tangent), dot(normal, bitangent));
	const float along = sqrt(max(1.0 - dot(bump, bump), 0.0)) * dot(normal, facing);

	return lean.x * tangent + lean.y * bitangent + along * facing;
}

)GLSL"
