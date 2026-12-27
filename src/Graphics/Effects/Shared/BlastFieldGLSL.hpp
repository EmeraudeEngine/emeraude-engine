/*
 * src/Graphics/Effects/Shared/BlastFieldGLSL.hpp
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
 * @brief The procedural explosion, as the shaders read it: the GLSL twin of EmEn::Graphics::BlastField.
 *
 * ⚠️ The same formulas and the same constants as `Graphics/BlastField.cpp`, line for line, for the soot: the emission a luminous
 * power asks for and the power of the companion light come from there. One never changes without the other. The dust, which
 * gives no light, lives here alone.
 *
 * It needs `EmCloud` (MediumVolumeGLSL.hpp) and `emFlameNoise()` (FlameFieldGLSL.hpp). An explosion fills two records, at the same
 * index: its `EmCloud` holds the box of the moment, the glow and the colour of the smoke, its `EmBlast` the state of the moment.
 *   EmCloud.centerAndExtinction.w  the extinction of the smoke at full density (1/m)
 *   EmCloud.shape                  x = the ramp's row, z = contrast, w = emission (chain units per metre)
 *   EmCloud.look                   z = the ramp's heat of the coldest soot, w = of the hottest
 *   EmCloud.albedo                 rgb = the colour of the smoke
 */

/* Project configuration. */
#include "emeraude_export.hpp"

/* STL inclusions. */
#include <array>

namespace EmEn::Graphics
{
	/** @brief The optical depth of one radius of the dust of an explosion, at full density. */
	constexpr float BlastDustOpticalThickness{4.2F};

	/**
	 * @brief The state of an explosion as the shaders read it (std140: eleven vec4). All zero for a flame.
	 * @note ⚠️ The GLSL twin is `EmBlast`, below: one file, one layout.
	 */
	struct EMEN_API BlastBlock
	{
		/** @brief x = radius of the ball (0: the volume is a flame), y = contact with the surface, z = metres per unit, w = how far behind the
		 * surface there is something. Lengths in radii of the ball at its fullest, points from the one of the surface it bursts against, in world axes. */
		std::array< float, 4 > ball{};
		/** @brief xyz = centre of the ball, w = seed. */
		std::array< float, 4 > centre{};
		/** @brief xyz = centre of the box. */
		std::array< float, 4 > middle{};
		/** @brief xyz = unit normal of the surface, w = how far the middle of its card stands over what it turns around, in metres (BlastCardGLSL.hpp). */
		std::array< float, 4 > normal{};
		/** @brief x = roll, y = stem, z = drift, w = erosion. */
		std::array< float, 4 > motion{};
		/** @brief x = heat, y = jets, z = jet count, w = streaks. */
		std::array< float, 4 > fire{};
		/** @brief x = ring radius, y = ring width, z = dust, w = the extinction of the dust at full density (1/m). */
		std::array< float, 4 > ring{};
		/** @brief rgb = the colour of the dust, w = how much of its card is shown (0: no film). */
		std::array< float, 4 > dustColor{};
		/** @brief rgb = the luminous intensity of the fire, in the exposed unit of the scene colour × m². */
		std::array< float, 4 > light{};
		/** @brief The film which stands for it (Atmosphere::BlastFilms): x = where its image stands in the depth of the textures, y = the share of
		 * the explosion it draws, the rest is marched (0: no film, 1: a film alone), z = the emission of the whole explosion × metres per unit,
		 * w = half the height of its card, in metres. */
		std::array< float, 4 > film{};
		/** @brief xyz = what its card turns around, in the world, w = half its width, in metres; below 0, the film is turned round. */
		std::array< float, 4 > card{};
	};

	static_assert(sizeof(BlastBlock) == 176, "BlastBlock must be eleven vec4 to match the GLSL std140 struct !");
}

/**
 * @brief Declares `EmBlast`, `EmBlastSample` and `emBlastField()`.
 */
#define EMEN_BLAST_FIELD_GLSL R"GLSL(
/* ---- The ONE explosion (Graphics/BlastField.cpp is its CPU twin) ---- */

struct EmBlast
{
	vec4 ball;		/* x = radius (0: a flame), y = contact with the surface, z = metres per unit, w = depth behind the surface. */
	vec4 centre;	/* xyz = centre of the ball, w = seed. */
	vec4 middle;	/* xyz = centre of the box. */
	vec4 normal;	/* xyz = unit normal of the surface, w = how far the middle of its card stands over what it turns around. */
	vec4 motion;	/* x = roll, y = stem, z = drift, w = erosion. */
	vec4 fire;		/* x = heat, y = jets, z = jet count, w = streaks. */
	vec4 ring;		/* x = radius, y = width, z = dust, w = extinction of the dust (1/m). */
	vec4 dustColor;	/* rgb, w = how much of its card is shown. */
	vec4 light;		/* rgb = luminous intensity of the fire, exposed, w = how far from the centre of its box its film and its dust reach, in metres; 0 = no film. */
	vec4 film;		/* x = place of the image in the films, y = share of the explosion the film draws, z = emission x metres per unit, w = half height of the card. */
	vec4 card;		/* xyz = what the card turns around, w = its half width; below 0, the film is turned round. */
};

struct EmBlastSample
{
	float density;	/* The soot, in [0, 1]. */
	float heat;		/* In [0, 1]. */
	float shade;	/* How much of the light around reaches the soot, in [0, 1]. */
	float dust;		/* The dust along the surface, 0 or more. */
};

/* Must match LobeReach and JetReach of BlastField.cpp. */
const float EmBlastLobeReach = 1.5;
const float EmBlastJetReach = 1.05;
/* How fast the jets come near, per radius walked (see 'empty' below): between them stands most of the box, and it is empty. Like
 * EmFlameCurlSlope, a value which holds almost everywhere, not a bound: what a jump misses is the thin rim of a jet, under the dither. */
const float EmBlastJetSlope = 6.0;
/* Where the ring of dust ends, in squares of its width. */
const float EmBlastDustEdge = 1.6;

/* Where the ring may stand, whatever its noise does: x = how far over the surface, y and z = between which distances from its axis (y below 0: no
 * hollow). 'edge' ends at EmBlastDustEdge, whose root is 1.265. Upward, 1.265 * (1.1 + 0.9). */
vec3
emBlastDustBounds (EmBlast blast)
{
	return vec3(blast.ring.y * 2.53, blast.ring.x * 0.78 - blast.ring.y * 4.05, blast.ring.x * 1.23 + blast.ring.y * 1.14);
}

/* The dust thrown along the surface. 'over' is how far the point stands from it, 'voxels' what a sample stands for, in voxels of a
 * noise of one cell per unit. */
float
emBlastDust (EmBlast blast, vec3 point, float over, float voxels, out float empty)
{
	float ringRadius = blast.ring.x;
	float ringWidth = blast.ring.y;
	vec3 along = point - blast.normal.xyz * over;
	float across = length(along);
	vec3 bounds = emBlastDustBounds(blast);

	empty = max(max(abs(over) - bounds.x, across - bounds.z), bounds.y - across);

	if ( empty > 0.0 )
	{
		return 0.0;
	}

	empty = 0.0;

	float seed = blast.centre.w;
	vec3 outward = along / max(across, 1.0e-3);
	vec2 tongues = emFlameNoise(outward * 1.3 + vec3(seed, 0.0, 0.0), voxels * 1.3);
	float middle = ringRadius * (0.78 + 0.45 * tongues.x);
	float x = (across - middle) / (ringWidth * (across < middle ? 3.2 : 0.9));
	float y = over / (ringWidth * (1.1 + 0.9 * tongues.y));
	float edge = x * x + y * y;

	if ( edge > EmBlastDustEdge )
	{
		return 0.0;
	}

	vec3 carried = point - outward * (ringRadius * 0.8);
	float wide = emFlameNoise(carried * 1.7 + vec3(seed, seed, 0.0), voxels * 1.7).x;
	float fine = emFlameNoise(carried * 4.3 + vec3(seed, 0.0, seed), voxels * 4.3).y;

	/* Thinned toward the edge: where the noise is high there was still dust to cut there, and the ring ended on a wall. */
	return blast.ring.z * smoothstep(0.0, 0.35, 1.9 * wide + 0.9 * fine - 1.0 - 0.65 * edge) * (1.0 - smoothstep(0.6 * EmBlastDustEdge, EmBlastDustEdge, edge));
}

/* The explosion at a point of its box. 'footprint' is the length the sample stands for, in metres. 'empty' is a distance around the
 * point, in metres, which holds nothing; 0 when none is known. */
EmBlastSample
emBlastField (EmCloud volume, EmBlast blast, vec3 box, float footprint, out float empty)
{
	float metres = blast.ball.z;
	float radius = blast.ball.x;
	float jets = blast.fire.y;
	float seed = blast.centre.w;
	float contact = blast.ball.y;
	vec3 normal = blast.normal.xyz;

	EmBlastSample result = EmBlastSample(0.0, 0.0, 0.0, 0.0);

	/* In radii of the ball at its fullest, from the point of the surface it bursts against. */
	vec3 point = box * vec3(volume.axisX.w, volume.axisY.w, volume.axisZ.w) / metres + blast.middle.xyz;
	float over = dot(point, normal);

	/* A wall stops the fire. */
	if ( over < -blast.ball.w )
	{
		empty = (-blast.ball.w - over) * metres;

		return result;
	}

	float voxels = EmFlameVoxelsPerCell * footprint / metres;
	float dustEmpty = 3.0e38;

	if ( blast.ring.z > 0.0 )
	{
		result.dust = emBlastDust(blast, point, over, voxels, dustEmpty);
	}

	/* From the centre: upright for what the heat does, along the normal for what the surface does. The side which faces the surface is
	 * flattened. */
	vec3 fromCentre = point - blast.centre.xyz;
	float across = length(fromCentre.xz);
	float above = fromCentre.y;
	float pressed = min(dot(fromCentre, normal), 0.0);
	float distanceToCentre = sqrt(across * across + 1.05 * above * above + 0.30 * contact * pressed * pressed) / radius;
	float bound = EmBlastLobeReach * (1.0 + EmBlastJetReach * jets);

	if ( distanceToCentre > bound )
	{
		/* A length is counted up to sqrt(1.35) times too long: a distance is never shorter than its share. */
		empty = min((distanceToCentre - bound) * radius * 0.86, dustEmpty) * metres;

		return result;
	}

	empty = 0.0;

	/* 1. The jets: the direction from the charge decides how far the fire is thrown. */
	vec3 fromCharge = point - blast.centre.xyz * (1.0 - 0.90 * contact);
	float chargeDistance = max(length(fromCharge), 1.0e-4);
	vec3 direction = fromCharge / chargeDistance;
	vec3 turn = seed * vec3(1.7, 0.9, 2.3);
	float turnVoxels = voxels / chargeDistance;
	float wideJets = emFlameNoise(direction * (0.62 * blast.fire.z) + turn, turnVoxels * 0.62 * blast.fire.z).x;
	float fineJets = emFlameNoise(direction * (1.55 * blast.fire.z) + turn, turnVoxels * 1.55 * blast.fire.z).y;
	float thrown = pow(clamp((wideJets - 0.48) / 0.36, 0.0, 1.0), 1.4) * 0.75 + pow(clamp((fineJets - 0.56) / 0.32, 0.0, 1.0), 1.6) * 0.85;
	float upward = 1.0 - contact * (1.0 - smoothstep(-0.35, 0.15, dot(direction, normal)));
	float ball = distanceToCentre / (1.0 + jets * min(EmBlastJetReach, 1.25 * (1.0 - exp(-thrown))) * upward);

	/* 2. The foot of smoke, from the surface to the ball, joined to it. */
	float foot = 9.0;
	float stemLength = length(blast.centre.xyz);
	vec3 stemAxis = blast.centre.xyz / max(stemLength, 1.0e-4);
	float along = dot(point, stemAxis);

	if ( along < stemLength )
	{
		float width = (0.30 + 0.12 * sin(along * 2.1 + 1.0)) * (0.55 + 0.45 * radius) + 0.12 * (1.0 - smoothstep(0.0, 0.5, along));

		foot = length(point - stemAxis * along) / max(width, 0.05) * 0.8 + (1.0 - blast.motion.y) * 2.0 + 3.0 * (1.0 - smoothstep(-0.5, -0.1, along));
	}

	float share = clamp(0.5 + 0.5 * (foot - ball) / 0.25, 0.0, 1.0);
	float base = mix(foot, ball, share) - 0.25 * share * (1.0 - share);

	if ( base > EmBlastLobeReach )
	{
		empty = min((base - EmBlastLobeReach) * radius / EmBlastJetSlope, dustEmpty) * metres;

		return result;
	}

	/* 3. The roll: the turn of a vortex ring, undone. */
	float core = 0.58 * radius;
	float fromCore = across - core;
	float aboveCore = above + 0.05 * radius;
	float angle = blast.motion.x * exp(-(fromCore * fromCore + aboveCore * aboveCore) / (radius * radius * 0.30));
	float cosAngle = cos(angle);
	float sinAngle = sin(angle);
	float rolledAcross = core + fromCore * cosAngle - aboveCore * sinAngle;
	float rolledAbove = fromCore * sinAngle + aboveCore * cosAngle;
	float scale = rolledAcross / (max(across, 1.0e-4) * radius);
	vec3 rolled = vec3(fromCentre.x * scale, rolledAbove / radius - blast.motion.z, fromCentre.z * scale) + seed * vec3(1.31, 2.17, 0.73);

	/* 4. The billows. */
	float billowVoxels = voxels / radius;
	vec2 bend = emFlameNoise(rolled * 0.75, billowVoxels * 0.75);
	vec3 bent = rolled + vec3((bend.x - 0.5) * 0.45, (bend.y - 0.5) * 0.45, (bend.x - bend.y) * 0.32);
	vec2 large = emFlameNoise(bent * 1.35, billowVoxels * 1.35);
	vec2 medium = emFlameNoise(bent * 3.1 + vec3(0.3, 0.7, 0.1), billowVoxels * 3.1);
	vec2 small = emFlameNoise(bent * 6.7 + vec3(0.1, 0.2, 0.9), billowVoxels * 6.7);
	float largeBillow = abs(2.0 * large.x - 1.0);
	float mediumBillow = abs(2.0 * medium.x - 1.0);
	float smallBillow = abs(2.0 * small.y - 1.0);
	float lobes = 0.62 + 0.62 * largeBillow + 0.30 * mediumBillow + 0.13 * smallBillow;

	/* 5. Stretched by the burst, at first. */
	if ( blast.fire.w > 0.0 )
	{
		float wide = emFlameNoise(direction * 2.1 + turn * 1.3 + vec3(distanceToCentre * 0.35, 0.0, distanceToCentre * 0.2), turnVoxels * 2.1).x;
		float fine = emFlameNoise(direction * 5.2 + turn * 0.7 + vec3(0.0, distanceToCentre * 0.7, 0.0), turnVoxels * 5.2).y;

		lobes = mix(lobes, 0.55 + 0.85 * wide + 0.35 * fine, blast.fire.w);
	}

	float depth = lobes - base - blast.motion.w * (0.35 + 0.9 * medium.y);

	if ( depth <= 0.0 )
	{
		return result;
	}

	/* 6. Hot inside and in the folds, soot on the faces of the lobes. */
	float heat = blast.fire.x;

	result.density = smoothstep(0.0, 0.16, depth) * (0.55 + 0.45 * large.y);
	result.heat = clamp(heat * (0.62 + 0.75 * min(depth, 0.8) + 0.55 * (large.y - 0.5) + 0.35 * (0.35 - mediumBillow)) - 0.10 * (1.0 - heat) + 0.25 * blast.fire.w, 0.0, 1.0);
	result.shade = (0.25 + 0.75 * smoothstep(0.05, 0.75, largeBillow * 0.7 + mediumBillow * 0.45)) * (0.62 + 0.38 * clamp(above / radius, -1.0, 1.0));

	return result;
}
)GLSL"
