/*
 * src/Graphics/Effects/Shared/SmokeLightGLSL.hpp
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
 * @brief The light the smoke and the dust of an explosion receive, as the shaders read it (EmEn::Graphics::Effects::Atmosphere::SmokeLightGrid).
 *
 * Two small grids per explosion, side by side in two 3D textures, each cell a place of the box of its smoke:
 *  - the light: rgb = what comes from everywhere but the strong lamps and the sun (the fire, the sky, the ground, the other lamps), dimmed by
 *    the smoke on its way, a = what the smoke lets through of the sun;
 *  - the openings: what the smoke lets through of each of the four strong lamps.
 * A strong lamp and the sun are then lit at the point itself: a lamp a metre away changes much faster than a cell.
 *
 * The smoke sends light back the same way in every direction: a lamp which gives E lux gives a mean radiance of E / 4 pi. What is scattered
 * several times in the smoke is not followed, EmSmokeGain stands for it.
 * ⚠️ The sizes written in the GLSL are those of Graphics::MaxCombustionVolumes, MaxSmokeLamps, MaxStrongSmokeLamps and SmokeLightGrid.
 */

/* Project configuration. */
#include "emeraude_export.hpp"

/* STL inclusions. */
#include <array>
#include <cstdint>
#include <string_view>

/* Local inclusions for usages. */
#include "Graphics/Effects/Shared/MediumVolumeGLSL.hpp"

namespace EmEn::Graphics
{
	/** @brief How much of the light around the smoke sends back: what the grids of light and the films of the explosions share. */
	inline constexpr std::string_view SmokeScatteringGLSL{R"GLSL(
/* How much more light the smoke sends back than what one bounce gives: what is scattered again inside it. */
const float EmSmokeGain = 2.8;
const float EmSmokePhase = 0.07957747154594767;	/* 1 / (4 pi) */
/* The share of its light a source of the fire keeps: against the light which leaves the explosion for good (BlastField::LightCurve), the
 * sources and emSmokeOpening() give 1.0 to 1.8 times too much, at every distance and every age. */
const float EmSmokeFireShare = 0.7;
/* How much of the shade of its folds the smoke keeps: the grid of light already darkens its heart. */
const float EmSmokeFoldShade = 0.75;
)GLSL"};

	/** @brief The lamps an explosion takes, the strongest ones on its smoke. ⚠️ Mirrored in SmokeLampsGLSL. */
	constexpr uint32_t MaxSmokeLamps{10};

	/** @brief The first ones of them, lit at the point itself. ⚠️ Mirrored in SmokeLampsGLSL. */
	constexpr uint32_t MaxStrongSmokeLamps{4};

	/**
	 * @brief A lamp as the smoke reads it (std140: three vec4).
	 * @note ⚠️ The GLSL twin is `EmSmokeLamp`, below: one file, one layout.
	 */
	struct EMEN_API SmokeLampBlock
	{
		/** @brief xyz = world position, w = the square of the size of the source, in square metres: nothing is lit from nearer. */
		std::array< float, 4 > position{};
		/** @brief rgb = luminous intensity in the exposed unit of the scene colour × m², w = the radius it reaches, in metres (0: no limit). */
		std::array< float, 4 > intensity{};
		/** @brief The beam: with d the unit direction toward the lamp, dot(xyz, d) + w, kept in [0, 1]. A point light: 0, 0, 0, 1. */
		std::array< float, 4 > beam{0.0F, 0.0F, 0.0F, 1.0F};
	};

	static_assert(sizeof(SmokeLampBlock) == 48, "SmokeLampBlock must be three vec4 to match the GLSL std140 struct !");

	/** @brief The lamps of a frame: MaxSmokeLamps per volume, at the index of the volume. */
	using SmokeLampBlocks = std::array< SmokeLampBlock, static_cast< size_t >(MaxCombustionVolumes) * MaxSmokeLamps >;

	static_assert(sizeof(SmokeLampBlocks) <= 16384, "The lamps must fit the uniform range every device gives !");

	/**
	 * @brief Declares the lamps and `emSmokeLampLight()`.
	 * @note It needs SmokeScatteringGLSL, EMEN_SMOKE_LAMPS_BINDING, and emLightFalloff() (EMEN_LIGHT_FALLOFF_GLSL).
	 */
	inline constexpr std::string_view SmokeLampsGLSL{R"GLSL(
/* ---- The lamps on the smoke (Graphics/Effects/Shared/SmokeLightGLSL.hpp) ---- */

const int EmMaxSmokeLamps = 10;
const int EmMaxStrongSmokeLamps = 4;
/* Must match Graphics::MaxCombustionVolumes. */
const int EmMaxSmokeVolumes = 32;

struct EmSmokeLamp
{
	vec4 position;	/* w = the square of the size of the source. */
	vec4 intensity;	/* rgb = exposed intensity, w = the radius it reaches. */
	vec4 beam;		/* dot(xyz, toward the lamp) + w, in [0, 1]. */
};

layout(set = 0, binding = EMEN_SMOKE_LAMPS_BINDING, std140) uniform EmSmokeLamps
{
	EmSmokeLamp emSmokeLamps[EmMaxSmokeVolumes * EmMaxSmokeLamps];
};

/* The illuminance a lamp gives at a point, on what faces it, with nothing in between. 'leastSquared' is the square of the distance under
 * which its light no longer grows. */
vec3
emSmokeLampLight (EmSmokeLamp lamp, vec3 worldPosition, float leastSquared, out vec3 toLamp)
{
	vec3 way = lamp.position.xyz - worldPosition;
	float squared = dot(way, way);
	float distanceToLamp = sqrt(squared);

	toLamp = way / max(distanceToLamp, 1.0e-4);

	float beam = clamp(dot(lamp.beam.xyz, toLamp) + lamp.beam.w, 0.0, 1.0);

	return lamp.intensity.rgb * (beam * emLightFalloff(distanceToLamp, lamp.intensity.w) * squared / (squared + max(lamp.position.w, leastSquared)));
}
)GLSL"};

	/**
	 * @brief Declares `surfaceLight()`.
	 * @note It needs SmokeLampsGLSL, the frame block with its explosions, and EmPi.
	 */
	inline constexpr std::string_view SmokeSurfaceLightGLSL{R"GLSL(
/* The light a surface sends back where a ray meets it: the sun, the sky, the lamps and the fire, none of them shaded. */
vec3
surfaceLight (int volumeIndex, int lampCount, vec3 worldPosition, vec3 normal, vec3 sky, vec3 fireCentre)
{
	EmBlast blast = emFrame.blasts[volumeIndex];
	vec3 light = sky * EmPi * (0.5 + 0.5 * normal.y);

	if ( emFrame.sunDirection.y < 0.0 )
	{
		light += emFrame.sunIlluminance.rgb * max(-dot(normal, emFrame.sunDirection.xyz), 0.0);
	}

	for ( int index = 0; index < lampCount; ++index )
	{
		vec3 toLamp;
		vec3 received = emSmokeLampLight(emSmokeLamps[volumeIndex * EmMaxSmokeLamps + index], worldPosition, 0.0, toLamp);

		light += received * max(dot(normal, toLamp), 0.0);
	}

	vec3 toFire = fireCentre - worldPosition;
	float squared = dot(toFire, toFire);

	light += blast.light.rgb * (max(dot(normal, toFire), 0.0) * inversesqrt(max(squared, 1.0e-6)) / (squared + 0.1 * blast.ball.z * blast.ball.z));

	return light * (emFrame.ambient.y / EmPi);
}
)GLSL"};

	/**
	 * @brief Declares the two grids and `emSmokeLight()`.
	 * @note It needs SmokeLampsGLSL, EMEN_SMOKE_LIGHT_BINDING and EMEN_SMOKE_OPENINGS_BINDING. ⚠️ The sizes must match SmokeLightGrid's.
	 */
	inline constexpr std::string_view SmokeLightGLSL{R"GLSL(
layout(set = 0, binding = EMEN_SMOKE_LIGHT_BINDING) uniform sampler3D emSmokeLightTex;
layout(set = 0, binding = EMEN_SMOKE_OPENINGS_BINDING) uniform sampler3D emSmokeOpeningsTex;

/* Must match SmokeLightGrid::LightSize and ColumnCount. */
const float EmSmokeLightCells = 16.0;
const int EmSmokeColumns = 8;

/* The light a point of the smoke receives: its mean radiance over every direction. 'box' is the point in the box of the volume, 'sun' the
 * illuminance of the sun, shaded by what stands outside of the smoke, 'strongLamps' how many strong lamps the volume has. */
vec3
emSmokeLight (int volumeIndex, int strongLamps, vec3 box, vec3 worldPosition, vec3 sun)
{
	/* Never past the middle of the last cell: the next one belongs to another explosion. */
	vec3 cell = clamp((box * 0.5 + 0.5) * EmSmokeLightCells, 0.5, EmSmokeLightCells - 0.5);
	vec3 corner = vec3(float(volumeIndex % EmSmokeColumns), float(volumeIndex / EmSmokeColumns), 0.0) * EmSmokeLightCells;
	vec3 place = (corner + cell) / vec3(textureSize(emSmokeLightTex, 0));
	vec4 grid = textureLod(emSmokeLightTex, place, 0.0);
	vec3 light = sun * grid.a;

	if ( strongLamps > 0 )
	{
		vec4 openings = textureLod(emSmokeOpeningsTex, place, 0.0);

		for ( int index = 0; index < min(strongLamps, EmMaxStrongSmokeLamps); ++index )
		{
			vec3 toLamp;

			light += emSmokeLampLight(emSmokeLamps[volumeIndex * EmMaxSmokeLamps + index], worldPosition, 0.0, toLamp) * openings[index];
		}
	}

	return grid.rgb + light * (EmSmokeGain * EmSmokePhase);
}
)GLSL"};
}
