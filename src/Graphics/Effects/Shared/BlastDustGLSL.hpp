/*
 * src/Graphics/Effects/Shared/BlastDustGLSL.hpp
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
 * @brief The dust of an explosion its film stands for (Atmosphere::BlastFilms), as a ray meets it.
 *
 * A film is taken from one side: it cannot hold a ring which lies along a surface, a band seen from above. The ring is marched instead, with
 * the noise of the volume (`emBlastDust()`): its bounds are a slab and two cylinders, so a ray knows at once where it may meet it. No grid of
 * light stands for such an explosion: what hides the light is taken from the shape of the ring.
 */

/* STL inclusions. */
#include <string_view>

/* Local inclusions for usages. */
#include "Graphics/Effects/Shared/SmokeShadowGLSL.hpp"

namespace EmEn::Graphics
{
	/**
	 * @brief Declares `emBlastDustSheets()`: the dust before the ball of an explosion, and the dust behind it.
	 * @note It needs the frame block, EMEN_BLAST_FIELD_GLSL, `EmSheet`, `sunOnSmoke()`, `rayWidth()`, `emMarchStart`, `MaxMediumLight`,
	 * `EmAround`, SmokeLampsGLSL and SmokeSurfaceLightGLSL.
	 */
	inline constexpr std::string_view BlastDustGLSL{R"GLSL(
/* ---- The dust of an explosion its film stands for ---- */

/* ⚠️ Must match BlastDustOpticalThickness. */
const float EmDustOpticalThickness = 4.2;
/* The mean density of the ring over its section, for what hides the light. */
const float EmDustMeanDensity = 0.5;
/* The least step, in radii, and the most steps of a ray. A reflection takes them twice as long: the lobe of its surface spreads what they lose. */
#ifdef EMEN_MEDIA_REFLECTED
const float EmDustStep = 0.3;
const int EmDustStepCount = 14;
#else
const float EmDustStep = 0.15;
const int EmDustStepCount = 28;
#endif
/* Below this transmittance nothing behind the dust shows. */
const float EmDustLeastTransmittance = 0.01;

/* The share of a light which goes through (SmokeShadowGLSL.hpp). */
float
emDustOpening (float depth)
{
	return )GLSL" EMEN_SMOKE_OPENING_GLSL R"GLSL(;
}

/* How much dust stands from a point of the ring along a direction, in optical depths: the ring is taken as straight, and its section as the
 * ellipse emBlastDust() cuts its noise in. 'place' and 'way' are across the ring, then over the surface. */
float
emDustDepth (EmBlast blast, vec2 place, vec2 way)
{
	vec2 size = blast.ring.y * vec2(place.x < 0.0 ? 3.2 : 0.9, 1.5) * 1.1;
	vec2 from = place / size;
	vec2 along = way / size;
	float a = max(dot(along, along), 1.0e-4);
	float b = dot(from, along);
	float inside = b * b - a * (dot(from, from) - 1.0);

	if ( inside <= 0.0 )
	{
		return 0.0;
	}

	float reach = max((sqrt(inside) - b) / a, 0.0);

	/* From the wide side toward the steep one, it ends sooner. */
	if ( place.x < 0.0 && way.x > 1.0e-3 )
	{
		reach = min(reach, (blast.ring.y - place.x) / way.x);
	}

	return EmDustOpticalThickness * blast.ring.z * EmDustMeanDensity * min(reach, blast.ring.x);
}

/* How much smoke of the ball stands from a point along a direction, in optical depths. */
float
emBallDepth (EmBlast blast, float thickness, vec3 point, vec3 way)
{
	vec3 toCentre = blast.centre.xyz - point;
	float along = dot(toCentre, way);
	float reach = 1.1 * blast.ball.x;
	float inside = reach * reach - (dot(toCentre, toCentre) - along * along);

	return along > 0.0 && inside > 0.0 ? thickness * 2.0 * sqrt(inside) * EmDustMeanDensity : 0.0;
}

/* The dust of an explosion along a ray, as two sheets: what stands before the middle of the ring, where its ball is, and what stands past it.
 * 'pixelWidth' is the width of what the ray stands for, in metres per metre of distance. */
void
emBlastDustSheets (int index, vec3 origin, vec3 direction, float sceneDistance, float pixelWidth, EmAround around, out EmSheet before, out EmSheet behind)
{
	EmCloud volume = emFrame.clouds[MaxClouds + index];
	EmBlast blast = emFrame.blasts[index];
	float metres = blast.ball.z;
	vec3 normal = blast.normal.xyz;

	before = EmSheet(vec3(0.0), 1.0, 3.0e38);
	behind = before;

	if ( blast.ring.z <= 0.0 )
	{
		return;
	}

	/* ---- Where the ray may meet it, in radii: a slab along the surface, between two cylinders. ---- */
	vec3 bounds = emBlastDustBounds(blast);
	vec3 surfacePoint = volume.centerAndExtinction.xyz - blast.middle.xyz * metres;
	vec3 from = (origin - surfacePoint) / metres;
	float fromOver = dot(from, normal);
	float wayOver = dot(direction, normal);
	vec3 fromAlong = from - normal * fromOver;
	vec3 wayAlong = direction - normal * wayOver;
	vec2 slab = (vec2(-min(bounds.x, blast.ball.w), bounds.x) - fromOver) / (abs(wayOver) < 1.0e-5 ? 1.0e-5 : wayOver);
	float squared = max(dot(wayAlong, wayAlong), 1.0e-6);
	/* The place of the ray nearest to the axis of the ring. */
	float middle = -dot(fromAlong, wayAlong) / squared;
	vec3 nearest = fromAlong + wayAlong * middle;
	float apart = dot(nearest, nearest);

	if ( apart >= bounds.z * bounds.z )
	{
		return;
	}

	float outer = sqrt((bounds.z * bounds.z - apart) / squared);
	float hollow = bounds.y > 0.0 ? sqrt(max(bounds.y * bounds.y - apart, 0.0) / squared) : 0.0;
	float enter = max(max(min(slab.x, slab.y), middle - outer), emMarchStart / metres);
	float leave = min(min(max(slab.x, slab.y), middle + outer), min(sceneDistance, 1.0e30) / metres);
	/* The two stretches, on each side of the hollow. */
	float enterAgain = max(enter, middle + hollow);
	float first = max(min(leave, middle - hollow) - enter, 0.0);
	float whole = first + max(leave - enterAgain, 0.0);

	if ( whole <= 0.0 )
	{
		return;
	}

	/* ---- The march. ---- */
	float stepLength = max(EmDustStep, whole / float(EmDustStepCount));
	float dither = emInterleavedGradientNoise(gl_FragCoord.xy);
	/* Per radius: while it fades, the march of the volume draws the rest. */
	float extinction = EmDustOpticalThickness * blast.dustColor.w;
	float ballThickness = volume.centerAndExtinction.w * metres / (blast.film.y < 1.0 ? max(1.0 - blast.film.y, 1.0e-2) : 1.0);
	vec3 toSun = -emFrame.sunDirection.xyz;
	bool isSunUp = toSun.y > 0.0;

	/* Of each sheet: what passes, the sun and the fire received, the openness (over the surface, away from the ring, toward the surface), and the
	 * distance, all as much as they count. */
	float transmittances[2] = float[2](1.0, 1.0);
	vec3 suns[2] = vec3[2](vec3(0.0), vec3(0.0));
	float fires[2] = float[2](0.0, 0.0);
	vec3 opens[2] = vec3[2](vec3(0.0), vec3(0.0));
	float distances[2] = float[2](0.0, 0.0);

	/* The points: where the ray enters, the dithered ones, where it leaves. ⚠️ At places which do not move from a pixel to the next, the edge of the ring was
	 * cut in as many layers. The dither is spread by the pass which reads the image back; the shadow of the scene, a hard edge, is read twice a step.
	 * ⚠️ The density of a step is the mean of its two ends, never that of the noise taken as a line between them (the pre-integration of K. Engel, M. Kraus
	 * and T. Ertl, Graphics Hardware 2001): most of the ring is the peaks of its noise, a line cuts them, and a third of the dust was lost. */
	float lastWalked = 0.0;
	float lastDust = 0.0;

	for ( int stepIndex = 0; stepIndex <= EmDustStepCount + 1 && lastWalked < whole; ++stepIndex )
	{
		if ( transmittances[0] * transmittances[1] < EmDustLeastTransmittance )
		{
			break;
		}

		float walked = stepIndex == 0 ? 0.0 : min((float(stepIndex - 1) + dither) * stepLength, whole);
		float t = walked < first ? enter + walked : enterAgain + walked - first;
		vec3 point = from + direction * t;
		float empty;
		float found = emBlastDust(blast, point, dot(point, normal), EmFlameVoxelsPerCell * max(stepLength, rayWidth(t * metres, pixelWidth) / metres), empty);
		float walk = walked - lastWalked;
		float dust = 0.5 * (lastDust + found);

		lastWalked = walked;
		lastDust = found;

		if ( dust * walk <= 0.0 )
		{
			continue;
		}

		/* The middle of the stretch. */
		walked -= 0.5 * walk;
		t = walked < first ? enter + walked : enterAgain + walked - first;
		point = from + direction * t;

		float over = dot(point, normal);
		int side = t < middle ? 0 : 1;
		float stepTransmittance = exp(-extinction * dust * walk);
		float weight = transmittances[side] * (1.0 - stepTransmittance);
		vec3 along = point - normal * over;
		float across = length(along);
		vec3 outward = along / max(across, 1.0e-3);
		vec2 place = vec2(across - blast.ring.x, over);

		if ( isSunUp )
		{
			vec3 world = origin + direction * ((t + (0.5 * dither - 0.5) * walk) * metres);
			vec3 farther = world + direction * (0.5 * walk * metres);
			float depth = emDustDepth(blast, place, vec2(dot(toSun, outward), dot(toSun, normal))) + emBallDepth(blast, ballThickness, point, toSun);

			vec3 sun = sunOnSmoke(world, dot(world - emFrame.cameraPosition.xyz, emFrame.cameraForward.xyz)) + sunOnSmoke(farther, dot(farther - emFrame.cameraPosition.xyz, emFrame.cameraForward.xyz));

			suns[side] += sun * (0.5 * weight * emDustOpening(depth));
		}

		vec3 toFire = blast.centre.xyz - point;
		float fireSquared = dot(toFire, toFire);
		vec3 fireWay = toFire * inversesqrt(max(fireSquared, 1.0e-6));

		fires[side] += weight * emDustOpening(emDustDepth(blast, place, vec2(dot(fireWay, outward), dot(fireWay, normal)))) / (fireSquared + 0.1);
		opens[side] += weight * exp(-vec3(emDustDepth(blast, place, vec2(0.0, 1.0)), emDustDepth(blast, place, vec2(1.0, 0.0)), max(over, 0.0) * EmDustOpticalThickness * blast.ring.z * EmDustMeanDensity));
		distances[side] += weight * t * metres;
		transmittances[side] *= stepTransmittance;
	}

	/* ---- The light. ---- */
	int lampCount = clamp(int(blast.middle.w), 0, EmMaxSmokeLamps);
	vec3 fireCentre = surfacePoint + blast.centre.xyz * metres;

	for ( int side = 0; side < 2; ++side )
	{
		float hidden = 1.0 - transmittances[side];

		if ( hidden <= 1.0e-4 )
		{
			continue;
		}

		float standing = distances[side] / hidden;
		vec3 world = origin + direction * standing;
		vec3 point = (world - surfacePoint) / metres;
		float over = dot(point, normal);
		vec3 along = point - normal * over;
		float across = length(along);
		vec3 outward = along / max(across, 1.0e-3);
		vec2 place = vec2(across - blast.ring.x, over);
		vec3 received = suns[side] + blast.light.rgb * (fires[side] / (metres * metres));

		for ( int lamp = 0; lamp < lampCount; ++lamp )
		{
			vec3 toLamp;
			vec3 lit = emSmokeLampLight(emSmokeLamps[index * EmMaxSmokeLamps + lamp], world, 0.01 * metres * metres, toLamp);
			float depth = emDustDepth(blast, place, vec2(dot(toLamp, outward), dot(toLamp, normal))) + emBallDepth(blast, ballThickness, point, toLamp);

			received += lit * (hidden * emDustOpening(depth));
		}

		/* What stands around, as the fourteen directions of the grid of light share it: five over the surface, four along it, five toward it. Of the
		 * four, the ring itself closes two. */
		vec3 surface = surfaceLight(index, lampCount, world - normal * (max(over, 0.0) * metres), normal, around.sky, fireCentre);
		vec3 seenOver = normal.y >= -0.05 ? around.sky : around.ground;
		vec3 seenAside = outward.y >= -0.05 ? around.sky : around.ground;

		vec3 light = received * (EmSmokeGain * EmSmokePhase) + (seenOver * (5.0 * opens[side].x) + seenAside * (2.0 * opens[side].y) + surface * (5.0 * opens[side].z)) / 14.0;

		light *= blast.dustColor.rgb;
		light *= min(1.0, MaxMediumLight / max(max(light.r, light.g), max(light.b, 1.0e-3)));

		EmSheet sheet = EmSheet(light, transmittances[side], standing);

		if ( side == 0 )
		{
			before = sheet;
		}
		else
		{
			behind = sheet;
		}
	}
}
)GLSL"};
}
