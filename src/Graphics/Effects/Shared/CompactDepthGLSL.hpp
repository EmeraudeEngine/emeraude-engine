/*
 * src/Graphics/Effects/Shared/CompactDepthGLSL.hpp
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
 * @brief The depth of a view in 16 bits, for a pass which reads it dozens of times per pixel.
 *
 * Why (2026-12-28, graphics doc 60 § The 16-bit copy): a GPU which compresses its textures without loss, Apple's first, reads a
 * reversed 32-bit depth slower than a conventional one: its values spread over many exponents. A search for a horizon or the march of a ray does not
 * need 32 bits: half of them, and the fetches cost less than with the conventional depth.
 *
 * THE CODE is a float of 16 bits cut for this use: the bits of the 32-bit depth, from 2^-24 (code 0) to 1 (code 65536), one code every 3072
 * of them. A perspective stores near / distance, so a step is a share of the distance: 0.018 to 0.037 %, where a half float steps by 0.05 to
 * 0.1 %. Decoding is one integer multiply-add; an exact logarithm has the same precision, and its exp2() per sample cost an RTX 3070 Ti more
 * than the 32 bits it saved. The numbers: graphics doc 60.
 * - 0 is "nothing drawn", exactly, as in the depth buffer. A surface never gets it: beyond 2^24 times the near plane, it keeps the code 1.
 * - It is NOT affine in the screen: decode the four texels, then interpolate.
 * - ⚠️ An integer texture (R16_UINT, which every Vulkan device draws in and samples): a `usampler2D`, a NEAREST sampler.
 * - ⚠️ PERSPECTIVE only. An orthographic depth is linear: near the camera a step would be 0.02 % of the whole range.
 * - The CENTRE of a pixel is read from the depth buffer itself: what is compared with it is then wrong by one rounding, not two.
 *
 * The same pass compiled with SampleForm::Raw reads its samples in the depth buffer: any projection.
 */
namespace EmEn::Graphics::CompactDepthGLSL
{
	/** @brief What the texture of the samples holds. */
	enum class SampleForm : uint8_t
	{
		/** @brief The depth buffer itself. */
		Raw,
		/** @brief The 16-bit code. */
		Compact
	};

	/** @brief The code's constants, for the pass which writes it and those which read it. */
	constexpr auto ConstantsGLSL = R"GLSL(
/* The 16-bit depth (Graphics/Effects/Shared/CompactDepthGLSL.hpp): the bits of 2^-24 as a float, and how many of them a code spans (24 * 2^23 / 2^16). */
const uint EmCompactDepthFirstBits = 0x33800000u;
const uint EmCompactDepthBitsPerCode = 3072u;
)GLSL";

	/** @brief The writing side: `emCompactDepth()`. After ConstantsGLSL and EMEN_VIEW_DEPTH_GLSL. */
	constexpr auto EncodeGLSL = R"GLSL(
/* Rounded to the nearest code. The near plane itself (code 65536) does not fit: it takes the code before it. */
uint emCompactDepth (float depth)
{
	if (emNothingDrawn(depth))
	{
		return 0u;
	}

	uint bits = max(floatBitsToUint(depth), EmCompactDepthFirstBits) - EmCompactDepthFirstBits;

	return clamp((bits + EmCompactDepthBitsPerCode / 2u) / EmCompactDepthBitsPerCode, 1u, 65535u);
}
)GLSL";

	/** @brief The reading side, SampleForm::Compact: the sampler's type, then the functions. */
	constexpr auto CompactSampleGLSL = R"GLSL(
#define EmSampleDepthSampler usampler2D

/* The depth a sample stands for; 0, "nothing drawn", stays 0. */
float emSampleDepth (uvec4 texel)
{
	return texel.r == 0u ? 0.0 : uintBitsToFloat(texel.r * EmCompactDepthBitsPerCode + EmCompactDepthFirstBits);
}

vec4 emSampleDepths (uvec4 codes)
{
	return mix(uintBitsToFloat(codes * EmCompactDepthBitsPerCode + EmCompactDepthFirstBits), vec4(0.0), equal(codes, uvec4(0u)));
}

/* What one step of the samples' texture spans at a depth: 3072 steps of a 32-bit float. */
float emSampleDepthStep (float depth)
{
	return exp2(floor(log2(max(depth, 1.0e-30))) - 23.0) * float(EmCompactDepthBitsPerCode);
}
)GLSL";

	/** @brief The reading side, SampleForm::Raw. */
	constexpr auto RawSampleGLSL = R"GLSL(
/* The samples are read in the depth buffer (Graphics/Effects/Shared/CompactDepthGLSL.hpp, SampleForm::Raw). */
#define EmSampleDepthSampler sampler2D

float emSampleDepth (vec4 texel)
{
	return texel.r;
}

vec4 emSampleDepths (vec4 depths)
{
	return depths;
}

/* One step of a 32-bit float at a depth. */
float emSampleDepthStep (float depth)
{
	return exp2(floor(log2(max(depth, 1.0e-30))) - 23.0);
}
)GLSL";

	/**
	 * @brief Returns the sampler's type (`EmSampleDepthSampler`) and the functions which read the samples: `emSampleDepth()` (a texel), `emSampleDepths()`
	 * (a gather) and `emSampleDepthStep()`.
	 * @note Before the declaration of the texture of the samples.
	 * @param form What that texture holds.
	 * @return std::string
	 */
	[[nodiscard]]
	inline
	std::string
	sourceGLSL (SampleForm form) noexcept
	{
		if ( form == SampleForm::Raw )
		{
			return RawSampleGLSL;
		}

		return std::string{ConstantsGLSL} + CompactSampleGLSL;
	}
}
