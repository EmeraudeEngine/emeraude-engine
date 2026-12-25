/*
 * src/Graphics/Effects/Shared/FlameFieldGLSL.hpp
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
 * @brief The procedural flame, as the shaders read it: the GLSL twin of EmEn::Graphics::FlameField.
 *
 * ⚠️ The same formulas and the same constants as `Graphics/FlameField.cpp`, line for line: the emission a luminous power asks
 * for and the flicker of the companion light are computed there. One never changes without the other.
 *
 * It needs `EmCloud` (MediumVolumeGLSL.hpp), whose fields a flame reads so:
 *   centerAndExtinction.w  the extinction at full density (1/m)
 *   shape                  x = the ramp's row, y = hollowness, z = contrast, w = emission (chain units per metre)
 *   look                   x = the rise phase, y = the folds' phase, z = the ramp's heat of the coldest soot, w = of the hottest
 *   albedo                 x = turbulence, y = tongues, z = folds, w = tearing
 */

/**
 * @brief Declares the noise of the flames and `emFlameField()`.
 * @param noiseBinding The binding of the noise in the set 0.
 */
#define EMEN_FLAME_FIELD_GLSL(noiseBinding) R"GLSL(
/* ---- The ONE flame (Graphics/FlameField.cpp is its CPU twin) ---- */

layout(set = 0, binding = )GLSL" #noiseBinding R"GLSL() uniform sampler3D emFlameNoiseTex;

/* Must match Graphics::FlameField::NoiseCells, NoiseSize / NoiseCells and HeightMargin. */
const float EmFlameNoiseCells = 4.0;
const float EmFlameVoxelsPerCell = 16.0;
const float EmFlameHeightMargin = 1.2;
/* How fast the curls move a point, per unit of turbulence and of distance walked (see 'empty' below). Drawn at random over 960 000
 * points for turbulences of 0.15 to 1: at 6, 10 to 35 segments per million touch the edge of the envelope; at 0, 25 000 to 52 000. */
const float EmFlameCurlSlope = 8.0;

/* The noise at a point given in cells, at the level whose voxel is half as long as what the sample stands for. */
vec2
emFlameNoise (vec3 cells, float voxelsPerSample)
{
	return textureLod(emFlameNoiseTex, cells / EmFlameNoiseCells, max(log2(voxelsPerSample) - 1.0, 0.0)).rg;
}

/* The flame at a point of its box: x = how much soot, y = how hot, both in [0, 1]. 'footprint' is the length the sample stands
 * for, in metres. 'empty' is a distance around the point, in metres, which holds no soot; 0 when none is known. */
vec2
emFlameField (EmCloud flame, vec3 box, float footprint, out float empty)
{
	empty = 0.0;

	float hollowness = flame.shape.y;
	float risePhase = flame.look.x;
	float foldPhase = flame.look.y;
	float turbulence = flame.albedo.x;
	float tongues = flame.albedo.y;
	float folds = flame.albedo.z;
	float tearing = flame.albedo.w;

	/* The box holds the curls at their widest: a flame that sways more is narrower in the same box. */
	float margin = 0.5 + turbulence;
	float width = flame.axisX.w / margin;
	float aspect = 2.0 * flame.axisY.w / (EmFlameHeightMargin * width);
	vec2 across = box.xz * margin;
	float height = (box.y * 0.5 + 0.5) * EmFlameHeightMargin;
	float y = height * aspect;
	float lift = clamp(height, 0.0, 1.0);

	float sway = turbulence * (0.1 + 0.9 * lift);
	float reach = 0.485 - 0.25 * smoothstep(0.0, 0.75, height);
	float bound = reach + sway * 1.41421356;

	/* Out of the reach of the envelope, whatever the curls do. */
	if ( dot(across, across) > bound * bound )
	{
		empty = (length(across) - (0.485 + turbulence * 1.41421356)) * width;

		return vec2(0.0);
	}

	float voxelsPerSample = EmFlameVoxelsPerCell * footprint / width;

	/* 1. The curls. */
	vec2 curls = emFlameNoise(vec3(across.x * 1.3, y * 0.9 - risePhase * 2.0, across.y * 1.3), voxelsPerSample * 1.3) - 0.5;
	vec2 swayed = across + curls * 2.0 * sway;
	float radius = length(swayed) / reach;

	if ( radius >= 1.0 )
	{
		empty = (radius - 1.0) * reach * width / (1.0 + EmFlameCurlSlope * turbulence);

		return vec2(0.0);
	}

	/* 2. The tongues: each column has its own height; the middle burns higher. */
	float column = emFlameNoise(vec3(swayed.x * tongues, y * 0.18 - risePhase + 1.1, swayed.y * tongues), voxelsPerSample * tongues).r;
	float centred = min(dot(swayed, swayed), 0.25) * 4.0;
	float top = (0.16 + 1.05 * smoothstep(0.3, 0.8, column)) * (1.0 - 0.55 * centred);

	/* 3. The envelope. */
	float core = min((1.0 - radius * radius) * 1.3, 1.1 * (1.0 - height / top));

	if ( core <= -0.12 )
	{
		return vec2(0.0);
	}

	/* 4. The folds. */
	float wide = emFlameNoise(vec3(swayed.x * folds + curls.x * 1.2, y * folds * 0.34 - foldPhase, swayed.y * folds + curls.y * 1.2), voxelsPerSample * folds).r;
	float fine = emFlameNoise(vec3(swayed.x * folds * 2.3 + curls.y * 2.0, y * folds * 0.8 - foldPhase * 2.0, swayed.y * folds * 2.3 + curls.x * 2.0), voxelsPerSample * folds * 2.3).g;
	float fold = wide * 0.74 + fine * 0.26;

	core += 0.12 - tearing * (0.22 + 0.6 * lift) * (1.0 - fold);

	if ( core <= 0.0 )
	{
		return vec2(0.0);
	}

	/* 5. The sheets, around an almost empty middle. */
	float offset = (fold - 0.5) * 18.2;
	float sheet = exp2(-offset * offset);
	float shell = 1.0 - hollowness * smoothstep(0.25, 0.7, core);
	float foot = smoothstep(0.16 * (wide - 0.3), 0.12 + 0.16 * wide, height);
	float heat = clamp(core * 1.1 + 0.55 * sheet * smoothstep(0.0, 0.3, core), 0.0, 1.0);

	return vec2(min(smoothstep(0.0, 0.16, core) * (0.1 * shell + sheet * (0.35 + 0.65 * shell)) * foot, 1.0), pow(heat, 0.8) * (1.0 - 0.2 * lift));
}
)GLSL"
