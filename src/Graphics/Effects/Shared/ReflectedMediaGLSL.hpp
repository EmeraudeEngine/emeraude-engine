/*
 * src/Graphics/Effects/Shared/ReflectedMediaGLSL.hpp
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
#include <string>

/**
 * @file
 * @brief How a reflection effect lays the flames and the explosions its rays cross over what these rays met: the end of the snippet it gives
 * to the combine pass (IndirectPostProcessEffect::combineContribution()).
 *
 * ⚠️ Never through the blur of the reflections themselves: it gathers its neighbours without looking at their depth and divides by the mean
 * of their weights. A fire is thousands of times brighter than what stands around: it leaked out of the body of a car, and shone hundreds of times
 * too much where a weight was close to zero. The producer (VolumetricMedia::recordReflectedMedia()) gives an image already weighted and
 * blurred by the surface, and it is added last.
 */
namespace EmEn::Graphics::Effects::Shared
{
	/** @brief The name of the sampler of the reflected media, after the prefix of the contribution. */
	constexpr auto ReflectedMediaSampler{"Media"};

	/**
	 * @brief Returns the GLSL which writes a reflection into the chain colour, with what burns over it.
	 * @note It expects <prefix>Color (vec3, what the ray met), <prefix>Amount (float, the share of the pixel it replaces) and <prefix>Reflectivity
	 * (float), and the scene depth (needsDepth).
	 * @param p The prefix of the contribution.
	 * @param withMedia The GLSL expression of a float: above 0.5 when the sampler holds what burns this frame.
	 * @return std::string
	 */
	[[nodiscard]]
	inline
	std::string
	applyReflectionGLSL (const std::string & p, const std::string & withMedia) noexcept
	{
		return
			"\tif ( " + withMedia + " > 0.5 && " + p + "Reflectivity > 0.0 )\n"
			"\t{\n"
			"\t\t/* Half the resolution: the four texels around the pixel count as much as their depth looks like its own. */\n"
			"\t\tvec2 " + p + "MediaTexel = 1.0 / vec2(textureSize(" + p + "Media, 0));\n"
			"\t\tfloat " + p + "MediaDepth = texture(emDepth, vUV).r;\n"
			"\t\tvec4 " + p + "MediaSum = vec4(0.0);\n"
			"\t\tfloat " + p + "MediaTotal = 0.0;\n"
			"\t\tfor ( int " + p + "Tap = 0; " + p + "Tap < 4; ++" + p + "Tap )\n"
			"\t\t{\n"
			"\t\t\tvec2 " + p + "MediaUV = vUV + (vec2(" + p + "Tap & 1, " + p + "Tap >> 1) - 0.5) * " + p + "MediaTexel;\n"
			"\t\t\tfloat " + p + "MediaWeight = exp(-abs(texture(emDepth, " + p + "MediaUV).r - " + p + "MediaDepth) * 512.0) + 1e-4;\n"
			"\t\t\t" + p + "MediaSum += texture(" + p + "Media, " + p + "MediaUV) * " + p + "MediaWeight;\n"
			"\t\t\t" + p + "MediaTotal += " + p + "MediaWeight;\n"
			"\t\t}\n"
			"\t\t" + p + "MediaSum *= " + p + "Reflectivity / " + p + "MediaTotal;\n"
			"\t\t/* The smoke hides what the ray met first, then what the surface drew by itself. */\n"
			"\t\tem_Color.rgb = em_Color.rgb * (1.0 - max(" + p + "Amount, " + p + "MediaSum.a)) + " + p + "Color * max(" + p + "Amount - " + p + "MediaSum.a, 0.0) + " + p + "MediaSum.rgb;\n"
			"\t}\n"
			"\telse if ( " + p + "Amount > 0.0 )\n"
			"\t{\n"
			"\t\tem_Color.rgb = mix(em_Color.rgb, " + p + "Color, " + p + "Amount);\n"
			"\t}\n";
	}
}
