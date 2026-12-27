/*
 * src/Graphics/Effects/Shared/MediaLayerGLSL.hpp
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
 * @brief How an effect which integrates the air of a scene lays the media placed in it (clouds, flames, explosions) at THEIR distance.
 *
 * ⚠️ Why (owner decision 2026-12-27, graphics doc 54): a medium writes no depth. Composited before a fog which reads the depth buffer, its light was
 * fogged at the distance of the surface behind it: a smoke took the outline of the trunks it hides. So the media are handed to the fog apart
 * (IndirectPostProcessEffect::MediaLayer), and the fog, which knows the air at any distance, puts them where they stand.
 *
 * One distance a pixel, the mean of what stops the ray: exact for a smoke a few metres thick, approximate where a near flame and a far cloud share a
 * pixel, or inside a cloud thicker than the air is clear.
 */
namespace EmEn::Graphics::MediaLayerGLSL
{
	/** @brief The samplers the layer takes: its light with its distance, then its transmittance. */
	constexpr uint32_t SamplerCount{2};

	/**
	 * @brief Returns the declarations and the functions of the layer, in the descriptor set 0.
	 * @param firstBinding The binding of its light; its transmittance takes the next one.
	 * @return std::string
	 */
	[[nodiscard]]
	inline
	std::string
	sourceGLSL (uint32_t firstBinding) noexcept
	{
		const auto sampler = [] (uint32_t binding, const char * name) {
			return "layout(set = 0, binding = " + std::to_string(binding) + ") uniform sampler2D " + name + ";\n";
		};

		return sampler(firstBinding, "emMediaLightTex") + sampler(firstBinding + 1U, "emMediaTransmittanceTex") + R"GLSL(
/* The media of one pixel (Graphics/Effects/Shared/MediaLayerGLSL.hpp). */
struct EmMediaLayer
{
	vec3 light;				/* What they send toward the eye, in the unit of the scene colour. */
	float transmittance;	/* What they let through. */
	float distance;			/* Where they stand, in metres. */
};

EmMediaLayer
emMediaLayer (ivec2 texel)
{
	vec4 light = texelFetch(emMediaLightTex, texel, 0);

	return EmMediaLayer(light.rgb, texelFetch(emMediaTransmittanceTex, texel, 0).r, light.a);
}

/* Whether the pixel holds any. */
bool
emHoldsMedia (EmMediaLayer media)
{
	return media.transmittance < 1.0 || max(max(media.light.r, media.light.g), media.light.b) > 0.0;
}

/* Lays them over what stands behind them. 'behind' went through the air of its whole ray: the light of the air in front of the media is in it, and they
 * would hide it by the share they stop. It is given back here; their own light goes through that same air. */
vec3
emLayMedia (EmMediaLayer media, vec3 behind, vec3 airLight, float airTransmittance)
{
	return media.transmittance * behind + (1.0 - media.transmittance) * airLight + airTransmittance * media.light;
}
)GLSL";
	}
}
