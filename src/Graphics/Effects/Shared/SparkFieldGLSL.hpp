/*
 * src/Graphics/Effects/Shared/SparkFieldGLSL.hpp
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
 * @brief The sparks a burst throws, as the shaders draw them: welding sparks which bounce, and embers which fall slowly.
 *
 * A closed form of the age, as the explosion they leave (Graphics/BlastField.hpp): the whole flight of a spark, bounces included, is
 * computed again at every frame from its rank and the seed. Nothing is simulated, stored nor uploaded, so a burst is drawn at any age, held or
 * replayed, for one draw call and a block of 96 bytes. The lengths are in radii of the ball at its fullest, the times in its natural
 * times (BlastField::naturalTime()): gravity is then the same number at every size.
 *
 * Unreal Engine (Niagara) and Unity (VFX Graph) simulate such sparks on the GPU, a buffer written at every frame, and make them bounce
 * on the depth buffer: only on what is on screen. These bounce on two planes, the surface the burst stands against and the ground
 * under it, on screen or not, and go through everything else.
 *
 * A spark is drawn as the streak it leaves while a shutter is open: a segment between two instants of its flight. Under a pixel wide
 * it stays a pixel wide and dims (E. Persson, *Phone-wire AA*, 2012, as the beams of the engine do).
 */

/* Project configuration. */
#include "emeraude_export.hpp"

/* STL inclusions. */
#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace EmEn::Graphics
{
	/**
	 * @brief A burst of sparks as the shaders read it (push constants: six vec4).
	 * @note ⚠️ The GLSL twin is `emSparks`, below: one file, one layout.
	 */
	struct EMEN_API SparkBlock
	{
		/** @brief xyz = where the sparks start from, relative to the EYE, in metres, w = metres per unit. */
		std::array< float, 4 > origin{};
		/** @brief xyz = unit normal of the surface the burst stands against, w = how far the origin stands off it (NoPlane without one). */
		std::array< float, 4 > surface{};
		/** @brief The same for the ground under the burst. */
		std::array< float, 4 > ground{};
		/** @brief x = age, y = how long the shutter is open, z = seed, w = 1 against a surface, 0 in the air. */
		std::array< float, 4 > time{};
		/** @brief x = the ramp's row, y = the ramp's heat of the coldest soot, z = of the hottest, w = the contrast. */
		std::array< float, 4 > glow{};
		/** @brief x = the luminance of the fire where the ramp gives 1, exposed, y = rank of the first ember, z = speed over the usual one,
		 * w = metres per unit of thickness (thicknessOf()). */
		std::array< float, 4 > light{};
	};

	static_assert(sizeof(SparkBlock) == 96, "SparkBlock must be six vec4 to match the GLSL block, and fit the 128 bytes every device gives !");

	/** @brief What the CPU knows of the sparks: how many, how long, how far. Times in natural times, lengths in radii. */
	struct EMEN_API SparkField final
	{
		/** @brief The usual number of welding sparks. */
		static constexpr uint32_t WeldingCount{640};

		/** @brief The usual number of embers. */
		static constexpr uint32_t EmberCount{95};

		/** @brief When the last welding spark is out. ⚠️ The latest birth and the longest life of `emWeldingSpark()`. */
		static constexpr float WeldingEnd{1.44F};

		/** @brief When the last ember is out. ⚠️ The same for `emEmber()`. */
		static constexpr float EmberEnd{5.15F};

		/** @brief How far a plane which does not exist stands. */
		static constexpr float NoPlane{1.0e6F};

		/** @brief How far off its surface a burst throws its sparks from. In the air, they leave from the charge. */
		static constexpr float Lift{0.075F};

		/** @brief How long the shutter is open, in seconds: half of an image of the cinema, near enough. */
		static constexpr float Shutter{1.0F / 60.0F};

		/**
		 * @brief Returns how much faster the sparks leave a burst of a violence.
		 * @param violence The violence (BlastField::Shape::violence). @pre Not negative.
		 * @return float
		 */
		[[nodiscard]]
		static
		float
		speedOf (float violence) noexcept
		{
			return std::sqrt(violence);
		}

		/**
		 * @brief Returns the metres a unit of thickness is worth: the radius of a ball of 4 m, then its square root. A burst nine times as
		 * large throws thicker sparks, not nine times as thick.
		 * @param radius The radius of the ball at its fullest, in metres. @pre Not negative.
		 * @return float
		 */
		[[nodiscard]]
		static
		float
		thicknessOf (float radius) noexcept
		{
			return std::sqrt(4.0F * radius);
		}

		/**
		 * @brief Returns how far from their origin the sparks may be at an age.
		 * @param age The age.
		 * @param speed Their speed (speedOf()).
		 * @return float
		 */
		[[nodiscard]]
		static
		float
		reachOf (float age, float speed) noexcept
		{
			/* ⚠️ Where it starts, the fastest one with the least drag, its lift and its sway, then its fall: the constants of the GLSL below. */
			return age < WeldingEnd ? 0.3F + (10.2F * speed) + 2.6F : 0.6F + (1.7F * speed) + 0.9F + (0.7F * age);
		}
	};

	/** @brief Declares the block of the sparks (push constants). */
	inline constexpr std::string_view SparkBlockGLSL{R"GLSL(
layout(push_constant) uniform EmSparks
{
	vec4 origin;	/* xyz = the start, relative to the eye (m), w = metres per unit. */
	vec4 surface;	/* xyz = unit normal, w = how far the start stands off it. */
	vec4 ground;	/* The same for the ground under it. */
	vec4 time;		/* x = age, y = shutter, z = seed, w = 1 against a surface, 0 in the air. */
	vec4 glow;		/* x = ramp row, y = heat of the coldest, z = of the hottest, w = contrast. */
	vec4 light;		/* x = luminance of the fire for a ramp of 1, exposed, y = rank of the first ember, z = speed, w = metres per unit of thickness. */
} emSparks;
)GLSL"};

	/** @brief Declares `EmSpark` and `emSparkOf()`: one spark at the age of the block. Needs SparkBlockGLSL. */
	inline constexpr std::string_view SparkFieldGLSL{R"GLSL(
/* 9.81 m/s2, in radii per squared natural time: a natural time is the square root of a quarter of the radius. */
const vec3 EmSparkWeight = vec3(0.0, -2.4525, 0.0);
/* A spark lies on a plane this far off it. */
const float EmSparkRest = 0.001;
const float EmSparkNever = 1.0e6;
const int EmSparkBounces = 4;
const float EmSparkTurn = 6.2831853;
/* The luminance of a welding spark at its brightest, over the one of the hottest fire: white hot iron over a petrol flame. */
const float EmSparkBrightest = 60.0;

struct EmSpark
{
	vec3 head;			/* Where it is, from the start. */
	vec3 tail;			/* Where it was when the shutter opened. */
	float radius;		/* In units of thickness. */
	float heat;			/* Between the coldest and the hottest of the fire, in [0, 1]. */
	float luminance;	/* Over the one of the hottest fire; 0 when it is out. */
};

/* Four numbers in [0, 1[ of a spark: pcg4d (M. Jarzynski, M. Olano, Hash Functions for GPU Rendering, JCGT 9(3), 2020). */
vec4
emSparkRandom (uint spark, uint channel)
{
	uvec4 bits = uvec4(spark, channel, floatBitsToUint(emSparks.time.z), 0x9E3779B9u) * 1664525u + 1013904223u;

	bits.x += bits.y * bits.w;
	bits.y += bits.z * bits.x;
	bits.z += bits.x * bits.y;
	bits.w += bits.y * bits.z;
	bits ^= bits >> 16u;
	bits.x += bits.y * bits.w;
	bits.y += bits.z * bits.x;
	bits.z += bits.x * bits.y;
	bits.w += bits.y * bits.z;

	return vec4(bits >> 8u) / 16777216.0;
}

/* A flight under gravity and a drag which follows the speed: where, how fast, and when it meets a plane. */
struct EmSparkFlight
{
	vec3 point;
	vec3 speed;
	float drag;
};

vec3
emSparkPoint (EmSparkFlight flight, float time)
{
	vec3 fall = EmSparkWeight / flight.drag;

	return flight.point + (flight.speed - fall) * ((1.0 - exp(-flight.drag * time)) / flight.drag) + fall * time;
}

vec3
emSparkSpeed (EmSparkFlight flight, float time)
{
	vec3 fall = EmSparkWeight / flight.drag;

	return (flight.speed - fall) * exp(-flight.drag * time) + fall;
}

float
emSparkLanding (EmSparkFlight flight, vec4 plane)
{
	if ( plane.w >= EmSparkNever )
	{
		return EmSparkNever;
	}

	float height = max(dot(plane.xyz, flight.point) + plane.w, 0.0);
	float leaving = dot(plane.xyz, flight.speed);
	float weight = -dot(plane.xyz, EmSparkWeight);

	/* A wall or a ceiling: nothing brings it back, it meets the plane if it was thrown at it. */
	if ( weight <= 0.02 )
	{
		float share = height * flight.drag / max(-leaving, 1.0e-6);

		return leaving < 0.0 && share < 1.0 ? -log(1.0 - share) / flight.drag : EmSparkNever;
	}

	/* The height is concave in time: from past the landing, Newton comes down on it without missing it. Twice the time a flight
	 * without a drag would take is past it. */
	float time = max(0.05, 2.0 * (leaving + sqrt(leaving * leaving + 2.0 * weight * height)) / weight);

	for ( int iteration = 0; iteration < 6; ++iteration )
	{
		float slope = dot(plane.xyz, emSparkSpeed(flight, time));

		time = slope >= -1.0e-3 ? time * 1.5 : max(time - (dot(plane.xyz, emSparkPoint(flight, time)) + plane.w) / slope, 1.0e-3);
	}

	return time;
}

/* The direction a spark leaves in: 'rise' is the sine of its angle over the surface. */
vec3
emSparkDirection (float around, float rise)
{
	vec3 normal = emSparks.surface.xyz;
	vec3 side = normalize(abs(normal.y) < 0.9 ? cross(normal, vec3(0.0, 1.0, 0.0)) : cross(normal, vec3(1.0, 0.0, 0.0)));

	return normal * rise + (side * cos(around * EmSparkTurn) + cross(normal, side) * sin(around * EmSparkTurn)) * sqrt(max(1.0 - rise * rise, 0.0));
}

/* Where a welding spark is, a time after its birth. */
vec3
emWeldingPoint (uint spark, EmSparkFlight flight, float time)
{
	for ( int bounce = 0; bounce < EmSparkBounces; ++bounce )
	{
		float onSurface = emSparkLanding(flight, emSparks.surface);
		float onGround = emSparkLanding(flight, emSparks.ground);
		float landing = min(onSurface, onGround);

		if ( time <= landing )
		{
			return emSparkPoint(flight, time);
		}

		vec4 plane = onSurface < onGround ? emSparks.surface : emSparks.ground;
		vec4 random = emSparkRandom(spark, 8u + uint(bounce));
		vec3 speed = emSparkSpeed(flight, landing);
		float into = dot(plane.xyz, speed);
		vec3 along = speed - plane.xyz * into;
		float turn = (random.x - 0.5) * 1.3;

		time -= landing;
		flight.point = emSparkPoint(flight, landing);
		flight.point += plane.xyz * (EmSparkRest - dot(plane.xyz, flight.point) - plane.w);
		flight.speed = (along * cos(turn) + cross(plane.xyz, along) * sin(turn)) * (0.55 + 0.25 * random.y) + plane.xyz * max(0.0125, -into * (0.34 + 0.26 * random.z));
	}

	return flight.point;
}

/* 1. The welding sparks: small, white hot, fast. They bounce, and they are out in a second. */
EmSpark
emWeldingSpark (uint spark)
{
	vec4 first = emSparkRandom(spark, 0u);
	vec4 second = emSparkRandom(spark, 1u);
	float life = 0.35 + 1.05 * pow(first.y, 1.2);
	float age = emSparks.time.x - 0.04 * first.x;

	if ( age < 0.0 || age >= life )
	{
		return EmSpark(vec3(0.0), vec3(0.0), 0.0, 0.0, 0.0);
	}

	/* Mostly along the surface; every way in the air. */
	vec3 direction = emSparkDirection(first.z, mix(first.w * 2.0 - 1.0, 0.03 + 0.90 * pow(first.w, 1.25), emSparks.time.w));
	EmSparkFlight flight = EmSparkFlight(direction * 0.30, direction * ((3.5 + 14.5 * pow(second.x, 1.2)) * emSparks.light.z), 1.6 + 2.2 * second.y);
	float share = age / life;
	/* It sputters. */
	float flicker = 0.75 + 0.5 * emSparkRandom(spark, 64u + uint(age * 45.0)).x;

	return EmSpark(
		emWeldingPoint(spark, flight, age),
		emWeldingPoint(spark, flight, max(age - emSparks.time.y, 0.0)),
		0.0014 + 0.0014 * second.w,
		1.0 - 0.6 * share * share,
		EmSparkBrightest * pow(1.0 - share, 1.7) * (0.55 + 0.9 * second.z * second.z) * flicker
	);
}

/* Where an ember is: thrown, carried up by the heat, then it falls slowly and sways. y = 1 once it lies on something. */
vec3
emEmberPoint (EmSparkFlight flight, float lift, float phase, float time, out float lies)
{
	vec3 point = emSparkPoint(flight, time);
	point.y += lift * (1.0 - exp(-time / 0.55));

	float nearest = min(dot(emSparks.surface.xyz, point) + emSparks.surface.w, dot(emSparks.ground.xyz, point) + emSparks.ground.w);
	/* It stops swaying as it lands. */
	float sway = 0.08 * (1.0 - exp(-time / 0.7)) * smoothstep(0.0, 0.1, nearest);

	point.x += sway * (sin(2.7 * time + phase) + 0.5 * sin(6.1 * time + 2.0 * phase));
	point.z += sway * cos(2.2 * time + 1.7 * phase);
	point += emSparks.surface.xyz * max(EmSparkRest * 4.0 - dot(emSparks.surface.xyz, point) - emSparks.surface.w, 0.0);
	point += emSparks.ground.xyz * max(EmSparkRest * 4.0 - dot(emSparks.ground.xyz, point) - emSparks.ground.w, 0.0);
	lies = 1.0 - smoothstep(0.0, 0.02, nearest);

	return point;
}

/* 2. The embers: larger, orange, fewer. */
EmSpark
emEmber (uint spark)
{
	vec4 first = emSparkRandom(spark, 0u);
	vec4 second = emSparkRandom(spark, 1u);
	vec4 third = emSparkRandom(spark, 2u);
	float life = 1.6 + 3.0 * first.y;
	float age = emSparks.time.x - 0.10 - 0.45 * first.x;

	if ( age < 0.0 || age >= life )
	{
		return EmSpark(vec3(0.0), vec3(0.0), 0.0, 0.0, 0.0);
	}

	vec3 direction = emSparkDirection(first.z, mix(first.w * 2.0 - 1.0, 0.15 + 0.80 * first.w, emSparks.time.w));
	EmSparkFlight flight = EmSparkFlight(emSparks.surface.xyz * (0.18 * emSparks.time.w) + direction * 0.42, direction * ((1.25 + 4.75 * second.x) * emSparks.light.z), 3.6 + 2.4 * second.y);
	float lift = 0.15 + 0.60 * second.z;
	float phase = second.w * EmSparkTurn;
	float share = age / life;
	float flicker = 0.70 + 0.45 * sin(11.0 * age + phase) * sin(17.3 * age + 3.0 * phase);
	float lies;
	vec3 tail = emEmberPoint(flight, lift, phase, max(age - emSparks.time.y, 0.0), lies);
	vec3 head = emEmberPoint(flight, lift, phase, age, lies);

	return EmSpark(
		head,
		tail,
		(0.0050 + 0.0065 * third.x) * (1.0 - 0.45 * share),
		0.567 - 0.433 * share,
		0.6 * pow(1.0 - share, 0.9) * (0.6 + 0.8 * third.y) * flicker * mix(1.0, 0.35, lies) * smoothstep(0.0, 0.06, age)
	);
}

EmSpark
emSparkOf (uint rank)
{
	uint firstEmber = uint(emSparks.light.y);

	return rank >= firstEmber ? emEmber(rank) : emWeldingSpark(rank);
}
)GLSL"};
}
