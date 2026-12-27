/*
 * src/Graphics/Effects/Shared/EnvironmentBRDFGLSL.hpp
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
 * @brief The ONE weight of a reflected light: what every reflection of the engine multiplies what it reflects by.
 *
 * Read by the two reflection effects (RTR, SSR) and by what burns in them (VolumetricMedia): a fire and the wall behind it are
 * reflected with the same strength.
 *
 * Usage in an effect's constexpr GLSL literal: `)GLSL" EMEN_ENVIRONMENT_BRDF_GLSL R"GLSL(` then `environmentBRDF(F0, roughness, NdotV)`.
 */

#define EMEN_ENVIRONMENT_BRDF_GLSL R"GLSL(
/* ENVIRONMENT BRDF — the SECOND half of the split-sum approximation (Karis, "Real Shading in
 * Unreal Engine 4", SIGGRAPH 2013), in its analytic form (Karis' mobile fit, the one Unreal and
 * Filament ship). It returns `F0 * A + B`: the integral of the specular BRDF over the lobe, which
 * is what must multiply the PREFILTERED environment — never a raw Fresnel.
 *
 * ⚠️ This effect used raw Schlick as the composite weight and compensated with a roughness fade and
 * a reflectivity nibble. That is the defect: Schlick rises to 1.0 at grazing incidence whatever the
 * roughness, while the real BRDF integral does not — a rough dielectric simply cannot return its
 * whole lobe. Measured on Sponza's cypress (F0 = 0.04, roughness 0.5), at grazing incidence the
 * bounded Schlick gives 0.500 and this term gives 0.155: a 3.2x overestimate, applied precisely on
 * the alpha silhouettes where the authored normal is near-tangent (mean Z +0.272 against +0.676 on
 * the needle body) and therefore on most of a canopy's visible surface. That is the white rim.
 *
 * ⚠️ A smooth metal is UNTOUCHED: F0 = 1, roughness 0, head-on returns 1.0 to three decimals, so
 * the calibrated 0.82 mirror of `post-processor-effect-debug` cannot move.
 *
 * ⚠️ The raster IBL path already does this properly through the engine's BRDF LUT
 * (`IBLTexture::Role::BRDFLut`). The reflection effects did not, so the raster and the reflections
 * disagreed on the same surface. This closes that gap analytically rather than by binding the LUT
 * into two more effects. */
vec3 environmentBRDF (vec3 F0, float roughness, float NdotV)
{
	const vec4 c0 = vec4(-1.0, -0.0275, -0.572, 0.022);
	const vec4 c1 = vec4(1.0, 0.0425, 1.04, -0.04);
	const vec4 r = roughness * c0 + c1;
	const float a004 = min(r.x * r.x, exp2(-9.28 * NdotV)) * r.x + r.y;
	const vec2 AB = vec2(-1.04, 1.04) * a004 + r.zw;

	return F0 * AB.x + AB.y;
}
)GLSL"
