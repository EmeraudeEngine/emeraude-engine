/*
 * src/Graphics/Effects/Shared/BlastCardGLSL.hpp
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
 * @brief The light version of an explosion as a ray meets it: its film (Atmosphere::BlastFilms) on a card turned to the eye, lit by the
 * lights of the frame.
 *
 * The card stands on the ground under the explosion, or turns around the centre of its ball in the air. Its film is taken from five degrees
 * above the horizon: the card stays upright while the eye does not go over an eighth of a turn from there, then leans with it, so that it is
 * never seen edge-on. The dust along the surface is not in the film: BlastDustGLSL.hpp.
 */

/* STL inclusions. */
#include <string_view>

namespace EmEn::Graphics
{
	/**
	 * @brief Declares `emWithCards()`: what was marched along a ray, with the cards it crosses.
	 * @note It needs the frame block, `EmSheet`, `sunOnSmoke()`, `emMarchStart`, `MaxMediumLight`, `lightAround()`, SmokeLampsGLSL,
	 * SmokeSurfaceLightGLSL, BlastDustGLSL, EMEN_FILM_LIGHT_BINDING and EMEN_FILM_ANSWER_BINDING.
	 */
	inline constexpr std::string_view BlastCardGLSL{R"GLSL(
/* ---- The explosions their film stands for (Graphics/Effects/Atmosphere/BlastFilms.hpp) ---- */

layout(set = 0, binding = EMEN_FILM_LIGHT_BINDING) uniform sampler3D emFilmLightTex;
layout(set = 0, binding = EMEN_FILM_ANSWER_BINDING) uniform sampler3D emFilmAnswerTex;

/* ⚠️ Must match BlastFilms::ImageSize, Pitch (then its cosine and its sine) and LargestAngle. */
const float EmFilmImageSize = 96.0;
const float EmFilmPitch = 0.0872664626;
const float EmFilmPitchCosine = 0.9961946981;
const float EmFilmPitchSine = 0.0871557427;
const float EmFilmLargestAngle = 0.785398163;
/* A light which comes from everywhere is hidden more than a lamp is: what the smoke scatters again is spread over every direction. */
const float EmFilmAroundShare = 0.6;
/* The share of the edge of a card which fades. */
const float EmCardEdge = 0.08;
/* How far around its mean distance the smoke of a card is seen, in half depths, how far that distance is averaged, in texels, and how many
 * points of that depth read the shadow of the scene. */
const float EmCardSpread = 0.35;
const float EmCardDepthTexels = 2.5;
const int EmCardShadowTaps = 8;
/* How far before its card an explosion comes at its foot, over the half width of the card. */
const float EmCardFoot = 0.4;
/* The sheets of a ray: the march, then the cards; past it the farthest one gives way. */
const int EmMaxSheets = 9;

/* What is sent back of a light which comes along a direction, given on the axes of the film: each axis takes its share of it. */
float
emCardAnswer (vec3 along, vec3 positive, vec3 negative)
{
	return dot(along * along, mix(negative, positive, greaterThanEqual(along, vec3(0.0))));
}

/* The card of an explosion where a ray meets it; false when it does not. 'halfDepth' is how thick what it shows is around the sheet. */
bool
emBlastCard (int index, vec3 origin, vec3 direction, float sceneDistance, EmAround around, out EmSheet sheet, out float halfDepth)
{
	EmCloud volume = emFrame.clouds[MaxClouds + index];
	EmBlast blast = emFrame.blasts[index];
	float width = abs(blast.card.w);
	float height = blast.film.w;
	float lift = blast.normal.w;

	/* ---- Its frame: turned to the eye, and leaning with it past the largest angle. ---- */
	vec3 toOrigin = origin - blast.card.xyz - vec3(0.0, lift, 0.0);
	float across = length(toOrigin.xz);
	vec2 back = across > 1.0e-4 ? toOrigin.xz / across : vec2(0.0, 1.0);
	float elevation = atan(toOrigin.y, max(across, 1.0e-4));
	float pitch = clamp(EmFilmPitch, elevation - EmFilmLargestAngle, elevation + EmFilmLargestAngle);
	float pitchCosine = cos(pitch);
	float pitchSine = sin(pitch);
	vec3 side = vec3(back.y, 0.0, -back.x);
	vec3 up = vec3(-back.x * pitchSine, pitchCosine, -back.y * pitchSine);
	vec3 toEye = vec3(back.x * pitchCosine, pitchSine, back.y * pitchCosine);
	/* The axes the film was lit along: upright and level when the card is. */
	vec3 upright = up * EmFilmPitchCosine + toEye * EmFilmPitchSine;
	vec3 ahead = toEye * EmFilmPitchCosine - up * EmFilmPitchSine;
	vec3 middle = blast.card.xyz + upright * lift;

	sheet = EmSheet(vec3(0.0), 1.0, 3.0e38);
	halfDepth = width * EmFilmPitchCosine + (height - width * EmFilmPitchSine) * (EmFilmPitchSine / EmFilmPitchCosine);

	float facing = dot(direction, toEye);

	if ( facing > -1.0e-3 )
	{
		return false;
	}

	float t = dot(middle - origin, toEye) / facing;

	if ( t <= emMarchStart )
	{
		return false;
	}

	vec3 onCard = origin + direction * t - middle;
	float turned = blast.card.w < 0.0 ? -1.0 : 1.0;
	vec2 place = vec2(dot(onCard, side) * turned / width, dot(onCard, up) / height);
	/* How far before the card stands what the ray meets, along the ray. */
	float forward = 0.0;

	/* Seen from higher than the film was taken, a smoke which stands on a ground shows its foot, which is round: what the film holds at a height
	 * stands before the card by the half of a disc, the less the higher, and the ray meets it lower on the card. Without it the smoke
	 * ended on a straight line. */
	if ( lift > 0.0 )
	{
		float steepness = max(dot(direction, up) / facing, 0.0);
		float foot = EmCardFoot * width * max(1.0 - place.x * place.x, 0.0);
		float fromGround = (place.y + 1.0) * height;
		float lowered = steepness * foot;
		float shown = (fromGround + lowered) / (1.0 + lowered / (2.0 * height));

		place.y = shown / height - 1.0;
		forward = foot * (1.0 - shown / (2.0 * height)) * min(steepness, 1.0) / -facing;
	}

	vec2 fromEdge = 1.0 - abs(place);

	if ( min(fromEdge.x, fromEdge.y) <= 0.0 )
	{
		return false;
	}

	/* ---- The film. Between two images, the filter of the texture mixes them. ---- */
	vec2 uv = place * 0.5 + 0.5;
	float slice = blast.film.x / float(textureSize(emFilmLightTex, 0).z);
	vec4 film = textureLod(emFilmLightTex, vec3(uv, slice), 0.0);

	if ( film.a <= 1.0e-3 && max(film.r, max(film.g, film.b)) <= 0.0 )
	{
		return false;
	}

	/* Two images one over the other: never past the middle of the last texel, the next one belongs to the other. */
	float row = 0.5 * clamp(uv.y, 0.5 / EmFilmImageSize, 1.0 - 0.5 / EmFilmImageSize);
	vec4 level = textureLod(emFilmAnswerTex, vec3(uv.x, row, slice), 0.0);
	vec4 last = textureLod(emFilmAnswerTex, vec3(uv.x, row + 0.5, slice), 0.0);

	level *= level;

	vec3 positive = vec3(level.x, level.z, last.x * last.x);
	vec3 negative = vec3(level.y, level.w, last.y * last.y);
	float before = clamp((last.w * 2.0 - 1.0) / max(film.a, 1.0e-2), -1.0, 1.0);
	float standing = max(t - max(before * halfDepth, forward), emMarchStart);

	float opacity = blast.dustColor.w * smoothstep(0.0, EmCardEdge, min(fromEdge.x, fromEdge.y));
	float spread = EmCardSpread * halfDepth;

	/* ---- Where it stands, as a mean over a few texels: that of the film jumps from a billow to the next, and what cuts it or shades it would draw
	 * their outline. ---- */
	vec2 gathered = vec2(last.w, film.a);

	for ( int tap = 0; tap < 4; ++tap )
	{
		vec2 beside = uv + vec2((tap & 1) == 0 ? -1.0 : 1.0, (tap & 2) == 0 ? -1.0 : 1.0) * (EmCardDepthTexels / EmFilmImageSize);
		float besideRow = 0.5 * clamp(beside.y, 0.5 / EmFilmImageSize, 1.0 - 0.5 / EmFilmImageSize) + 0.5;

		gathered += vec2(textureLod(emFilmAnswerTex, vec3(beside.x, besideRow, slice), 0.0).a, textureLod(emFilmLightTex, vec3(beside, slice), 0.0).a);
	}

	float mean = max(t - max(clamp((gathered.x * 2.0 - 5.0) / max(gathered.y, 1.0e-2), -1.0, 1.0) * halfDepth, forward), emMarchStart);

	/* ---- What stands in the scene cuts it softly: only the smoke before it is left, as a share of its optical depth (the idea of T. Umenhoffer,
	 * L. Szirmay-Kalos and G. Szijarto, Spherical Billboards and their Application to Rendering Explosions, Graphics Interface 2006). ---- */
	float left = clamp(1.0 + (sceneDistance - mean) / spread, 0.0, 1.0);
	float whole = clamp(film.a, 1.0e-3, 0.996);

	opacity *= (1.0 - pow(1.0 - whole, left)) / whole;

	if ( opacity <= 0.0 )
	{
		return false;
	}

	/* ---- The lights of the frame. ---- */
	vec3 point = origin + direction * standing;
	mat3 axes = mat3(side * turned, upright, ahead);
	int lampCount = clamp(int(blast.middle.w), 0, EmMaxSmokeLamps);
	vec3 light = vec3(0.0);

	for ( int lamp = 0; lamp < lampCount; ++lamp )
	{
		vec3 toLamp;
		vec3 received = emSmokeLampLight(emSmokeLamps[index * EmMaxSmokeLamps + lamp], point, 0.01 * blast.ball.z * blast.ball.z, toLamp);

		light += received * emCardAnswer(toLamp * axes, positive, negative);
	}

	if ( emFrame.sunDirection.y < 0.0 )
	{
		/* The shadow of a wall over its whole depth, as the march gathers it: read at one point, its edge is a hard line across the smoke, and at a
		 * few which never move, as many lines. */
		vec3 sun = vec3(0.0);
		float dither = emInterleavedGradientNoise(gl_FragCoord.xy);

		for ( int tap = 0; tap < EmCardShadowTaps; ++tap )
		{
			vec3 shaded = origin + direction * max(mean + spread * (2.0 * (float(tap) + dither) / float(EmCardShadowTaps) - 1.0), emMarchStart);

			sun += sunOnSmoke(shaded, dot(shaded - emFrame.cameraPosition.xyz, emFrame.cameraForward.xyz));
		}

		light += sun * (emCardAnswer(-emFrame.sunDirection.xyz * axes, positive, negative) / float(EmCardShadowTaps));
	}

	light *= EmSmokeGain * EmSmokePhase;

	/* What stands around, as the fourteen directions of the grid of light share it: over the horizon the sky, under it the ground, and the
	 * surface the explosion bursts against where it faces it. */
	vec3 below = around.ground;
	vec3 surface = around.ground;
	vec3 facingPositive = vec3(0.0);
	vec3 facingNegative = vec3(0.0);

	if ( blast.ball.y > 0.0 )
	{
		vec3 surfacePoint = volume.centerAndExtinction.xyz - blast.middle.xyz * blast.ball.z;
		vec3 normal = blast.normal.xyz * axes;

		surface = surfaceLight(index, lampCount, point - blast.normal.xyz * max(dot(point - surfacePoint, blast.normal.xyz), 0.0), blast.normal.xyz, around.sky, surfacePoint + blast.centre.xyz * blast.ball.z);
		below = mix(below, surface, clamp(blast.normal.y, 0.0, 1.0));
		facingPositive = max(-normal, 0.0) * max(-normal, 0.0);
		facingNegative = max(normal, 0.0) * max(normal, 0.0);
	}

	vec3 aside = mix(around.sky, below, 2.0 / 7.0);
	vec3 surroundings =
		positive.x * mix(aside, surface, facingPositive.x) + negative.x * mix(aside, surface, facingNegative.x) +
		positive.y * mix(around.sky, surface, facingPositive.y) + negative.y * mix(below, surface, facingNegative.y) +
		positive.z * mix(aside, surface, facingPositive.z) + negative.z * mix(aside, surface, facingNegative.z);

	light += surroundings * (EmFilmAroundShare / 6.0);

	const vec3 luminance = vec3(0.2126, 0.7152, 0.0722);
	vec3 tint = volume.albedo.rgb / max(dot(volume.albedo.rgb, luminance), 1.0e-3);
	vec3 sent = film.rgb * (exp2(volume.shape.z * combustionTexel(volume, 1.0).a) * blast.film.z) + light * tint;

	sent *= min(1.0, MaxMediumLight / max(max(sent.r, sent.g), max(sent.b, 1.0e-3)));
	sheet = EmSheet(sent * opacity, 1.0 - clamp(film.a, 0.0, 1.0) * opacity, standing);

	return true;
}

/* The card of an explosion between its dust before it and its dust behind it, as one sheet. False when the ray meets nothing. */
bool
emWithDust (int index, vec3 origin, vec3 direction, float sceneDistance, float pixelWidth, EmAround around, out EmSheet sheet, out float halfDepth)
{
	bool isCrossed = emBlastCard(index, origin, direction, sceneDistance, around, sheet, halfDepth);
	EmSheet before;
	EmSheet behind;

	emBlastDustSheets(index, origin, direction, sceneDistance, pixelWidth, around, before, behind);

	if ( before.transmittance >= 1.0 && behind.transmittance >= 1.0 )
	{
		return isCrossed;
	}

	/* What each one hides of what stands behind the whole. */
	vec3 shares = vec3(1.0 - before.transmittance, before.transmittance * (1.0 - sheet.transmittance), before.transmittance * sheet.transmittance * (1.0 - behind.transmittance));
	float hidden = shares.x + shares.y + shares.z;
	float standing = shares.x * min(before.distance, 1.0e30) + shares.y * min(sheet.distance, 1.0e30) + shares.z * min(behind.distance, 1.0e30);

	/* The dust stands over the whole width of its ring. */
	halfDepth = mix(emBlastDustBounds(emFrame.blasts[index]).z * emFrame.blasts[index].ball.z, halfDepth, shares.y / hidden);
	sheet = EmSheet(before.light + before.transmittance * (sheet.light + sheet.transmittance * behind.light), 1.0 - hidden, standing / hidden);

	return true;
}

/* What was marched along a ray, with the cards it crosses, as ONE sheet. Explosions side by side go through each other: none is wholly
 * before the other, and an order between their sheets would change at once along a line. Each one is hidden by the others as far as they
 * stand before it, over the depth of both; what is hidden in all is the one the whole hides (as the weighted blended transparency of
 * M. McGuire and L. Bavoil, Weighted Blended Order-Independent Transparency, JCGT 2(2), 2013). */
EmSheet
emWithCards (EmSheet marched, int count, vec3 origin, vec3 direction, float sceneDistance, float pixelWidth)
{
	vec3 lights[EmMaxSheets];
	float transmittances[EmMaxSheets];
	float distances[EmMaxSheets];
	float halfDepths[EmMaxSheets];
	int sheetCount = 0;

	if ( marched.distance < 1.0e30 )
	{
		lights[0] = marched.light;
		transmittances[0] = marched.transmittance;
		distances[0] = marched.distance;
		halfDepths[0] = 0.0;
		sheetCount = 1;
	}

	EmAround around = lightAround();

	for ( int index = 0; index < count; ++index )
	{
		EmSheet sheet;
		float halfDepth;

		if ( emFrame.blasts[index].dustColor.w <= 0.0 || !emWithDust(index, origin, direction, sceneDistance, pixelWidth, around, sheet, halfDepth) )
		{
			continue;
		}

		int slot = sheetCount;

		if ( sheetCount == EmMaxSheets )
		{
			slot = 0;

			for ( int other = 1; other < EmMaxSheets; ++other )
			{
				slot = distances[other] > distances[slot] ? other : slot;
			}

			if ( sheet.distance >= distances[slot] )
			{
				continue;
			}
		}
		else
		{
			++sheetCount;
		}

		lights[slot] = sheet.light;
		transmittances[slot] = sheet.transmittance;
		distances[slot] = sheet.distance;
		halfDepths[slot] = 0.5 * halfDepth;
	}

	vec3 light = vec3(0.0);
	float through = 1.0;
	float hidden = 0.0;
	float standing = 0.0;
	float nearest = 3.0e38;

	for ( int index = 0; index < sheetCount; ++index )
	{
		float seen = 1.0;

		for ( int other = 0; other < sheetCount; ++other )
		{
			float reach = halfDepths[index] + halfDepths[other] + 1.0e-2;

			seen *= other == index ? 1.0 : mix(1.0, transmittances[other], smoothstep(-reach, reach, distances[index] - distances[other]));
		}

		float weight = (1.0 - transmittances[index]) * seen;

		light += lights[index] * seen;
		hidden += weight;
		standing += weight * distances[index];
		through *= transmittances[index];
		nearest = min(nearest, distances[index]);
	}

	if ( hidden <= 1.0e-4 )
	{
		return EmSheet(light, through, nearest);
	}

	return EmSheet(light * ((1.0 - through) / hidden), through, standing / hidden);
}
)GLSL"};
}
