/*
 * src/Graphics/Effects/Shared/DeferredGeometryGLSL.hpp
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
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <span>

/* Local inclusions for usages. */
#include "Graphics/Effects/Shared/ViewReconstructionGLSL.hpp"

/**
 * @file
 * @brief What a fullscreen light pass reads of a pixel of the G-buffer, and where that pixel stands: the push constants
 * of the pass (the C++ structure and its GLSL twin) and the GLSL which rebuilds the position.
 *
 * ⚠️ The depth goes back to a distance through the FEW TERMS of the projection, never through its inverse matrix. Far
 * away, the inverse subtracts two numbers near 1 / near plane whose difference is 1 / distance: with a near plane at
 * 0.1 m, the rounding of single precision is worth 1 m at 1 km and 4 m at 2 km, on top of what the depth buffer lost.
 * `z = (P32 - depth P33) / (depth P23 - P22)` subtracts two numbers near 1, exactly (Sterbenz): what is left is the
 * rounding of the depth itself, distance² / near plane × 2^-24, 0.6 m at 1 km. A shadow map notices the difference.
 */
namespace EmEn::Graphics::DeferredGeometryGLSL
{
	/** @brief The push constants of the pass (std430, 112 bytes, under the 128 every device has). */
	struct Constants
	{
		/** @brief The three rows of the transform from the view space of the frame to the world. */
		std::array< float, 12 > worldFromView{};
		/** @brief The projection's depth terms P22, P32, P23, P33 (ViewReconstructionGLSL::Data::depthCoefficients). */
		std::array< float, 4 > depthCoefficients{};
		/** @brief P20, P21 (the off-centre terms, the jitter) and P30, P31 (the orthographic offsets). */
		std::array< float, 4 > perspectiveOffset{};
		/** @brief The reciprocals of P00 and P11. */
		std::array< float, 2 > inversePerspectiveScale{};
		/** @brief The reciprocals of the width and of the height of the target. */
		std::array< float, 2 > inverseExtent{};
		/** @brief The view's pre-exposure (scene colour = nits × pre-exposure). */
		float preExposure{1.0F};
		/** @brief The shadow of the smoke (Graphics::SmokeShadow): one bit per explosion. */
		uint32_t smokeCasters{0};
		/** @brief The slots of its two textures: the density in the low half, the boxes in the high one. */
		uint32_t smokeSlots{0};
		uint32_t padding{0};
	};

	static_assert(sizeof(Constants) == 112, "The push constants are written in the GLSL below (std430).");

	/** @brief The matrices of the frame, column-major. */
	struct Matrices
	{
		/** @brief The JITTERED projection the frame is rasterized with. */
		std::span< const float, 16 > projection;
		/** @brief The inverse of its view matrix. */
		std::span< const float, 16 > worldFromView;
	};

	/**
	 * @brief Returns the constants which rebuild the positions of a frame: the view's transform and the projection's terms.
	 * @note The extent, the pre-exposure and the smoke stay at their defaults: the caller fills them.
	 * @param matrices A reference to the matrices of the frame.
	 * @return std::optional< Constants > Nothing when the projection does not have the layout these few terms describe
	 * (ViewReconstructionGLSL::isSparseProjection()).
	 */
	[[nodiscard]]
	inline
	std::optional< Constants >
	constants (const Matrices & matrices) noexcept
	{
		ViewReconstructionGLSL::Data data;

		std::ranges::copy(matrices.projection, data.projection.begin());

		if ( !ViewReconstructionGLSL::isSparseProjection(data.projection) )
		{
			return std::nullopt;
		}

		ViewReconstructionGLSL::fillFastCoefficients(data);

		Constants constants;
		constants.depthCoefficients = data.depthCoefficients;
		constants.perspectiveOffset = data.perspectiveOffset;
		constants.inversePerspectiveScale = {data.perspectiveScale[2], data.perspectiveScale[3]};

		for ( size_t row = 0; row < 3; ++row )
		{
			for ( size_t column = 0; column < 4; ++column )
			{
				*std::next(constants.worldFromView.begin(), static_cast< std::ptrdiff_t >((row * 4) + column)) = *std::next(matrices.worldFromView.begin(), static_cast< std::ptrdiff_t >((column * 4) + row));
			}
		}

		const auto isFinite = [] (float value) noexcept {
			return std::isfinite(value);
		};

		if ( !std::ranges::all_of(constants.worldFromView, isFinite) || !std::ranges::all_of(constants.depthCoefficients, isFinite) || !std::ranges::all_of(constants.perspectiveOffset, isFinite) || !std::ranges::all_of(constants.inversePerspectiveScale, isFinite) )
		{
			return std::nullopt;
		}

		return constants;
	}

	/** @brief The bindings of the G-buffer in the set 0 of the pass, and the push constants. */
	constexpr auto DeclarationsGLSL = R"GLSL(
layout(set = 0, binding = 0) uniform sampler2D normalsTex;
layout(set = 0, binding = 1) uniform sampler2D materialPropertiesTex;
layout(set = 0, binding = 2) uniform sampler2D albedoTex;
layout(set = 0, binding = 3) uniform sampler2D depthTex;

layout(push_constant) uniform EmDeferredGeometry
{
	vec4 worldFromView[3];
	vec4 depthCoefficients;
	vec4 perspectiveOffset;
	vec2 inversePerspectiveScale;
	vec2 inverseExtent;
	float preExposure;
	uint smokeCasters;
	uint smokeSlots;
	uint padding;
} emDeferred;

)GLSL";

	/** @brief The functions which place a pixel (after DeclarationsGLSL). */
	constexpr auto FunctionsGLSL = R"GLSL(
/* The view-space position of a point of the screen (pixelPosition: gl_FragCoord.xy) at a depth of the buffer: the few
 * terms of the jittered projection, never its inverse (Graphics/Effects/Shared/DeferredGeometryGLSL.hpp). */
vec3 emDeferredViewPosition (vec2 pixelPosition, float depth)
{
	const vec4 k = emDeferred.depthCoefficients;
	const float z = (k.y - depth * k.w) / (depth * k.z - k.x);
	const float w = k.z * z + k.w;
	const vec2 ndc = pixelPosition * emDeferred.inverseExtent * 2.0 - 1.0;

	return vec3((ndc * w - emDeferred.perspectiveOffset.xy * z - emDeferred.perspectiveOffset.zw) * emDeferred.inversePerspectiveScale, z);
}

/* The same depth, four steps of its 32-bit float nearer to the viewer: the near side of what the rasterizer's
 * interpolation and the rounding leave undecided. With a near plane at 0.1 m a step is 6 mm at 100 m and about 4 m at
 * 2.5 km (a conventional depth: a reversed one would need none of this). Measured on far slopes under a high sun: 4441
 * pixels in their own shadow with one step, 717 with two, 161 with four. */
float emDeferredNearerDepth (float depth)
{
	const uint steps = 4u;

	return uintBitsToFloat(max(floatBitsToUint(depth), steps) - steps);
}

vec3 emDeferredWorldPosition (vec3 viewPosition)
{
	const vec4 position = vec4(viewPosition, 1.0);

	return vec3(dot(emDeferred.worldFromView[0], position), dot(emDeferred.worldFromView[1], position), dot(emDeferred.worldFromView[2], position));
}

/* A direction of the world in the view space, normalized (the view may carry a scale). */
vec3 emDeferredViewDirection (vec3 worldDirection)
{
	return normalize(emDeferred.worldFromView[0].xyz * worldDirection.x + emDeferred.worldFromView[1].xyz * worldDirection.y + emDeferred.worldFromView[2].xyz * worldDirection.z);
}

/* How far, along x and z of the world, the next pixels stand from this one on the surface it shows. A derivative of the
 * position would cross the edge of an object: of the two neighbours of each axis, the nearest in depth is taken. */
vec2 emDeferredFootprint (ivec2 pixel, float depth, vec3 worldPosition)
{
	const ivec2 last = textureSize(depthTex, 0) - ivec2(1);
	vec2 footprint = vec2(0.0);

	for ( int axis = 0; axis < 2; ++axis )
	{
		const ivec2 next = axis == 0 ? ivec2(1, 0) : ivec2(0, 1);
		const ivec2 before = max(pixel - next, ivec2(0));
		const ivec2 after = min(pixel + next, last);
		const float depthBefore = texelFetch(depthTex, before, 0).r;
		const float depthAfter = texelFetch(depthTex, after, 0).r;
		const bool takesAfter = before == pixel || (after != pixel && abs(depthAfter - depth) < abs(depthBefore - depth));
		const vec2 neighbour = vec2(takesAfter ? after : before) + 0.5;
		const vec3 position = emDeferredWorldPosition(emDeferredViewPosition(neighbour, takesAfter ? depthAfter : depthBefore));

		footprint = max(footprint, abs(position.xz - worldPosition.xz));
	}

	return footprint;
}
)GLSL";
}
