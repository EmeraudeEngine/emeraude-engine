/*
 * src/Graphics/Effects/Shared/ViewDepthGLSL.hpp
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

/* Local inclusions for usages. */
#include "Graphics/DepthConvention.hpp"

/**
 * @file
 * @brief How a shader reads the depth buffer of a VIEW: the ONE place where its convention (Graphics/DepthConvention.hpp) is written in GLSL.
 *
 * ⚠️ A view is REVERSED: 1 at the near plane, 0 at the far one and where nothing was drawn, the nearer the greater. Never write one of these
 * numbers, a min, a max or a comparison of two raw depths in an effect: `depth >= 1.0`, "the sky" of a conventional buffer, is
 * the near plane of this one. A shadow map is NOT concerned: it is conventional.
 *
 * ViewReconstructionGLSL::sourceGLSL() holds it already; a shader which has its own inverse matrix adds it by hand, once.
 */

static_assert(EmEn::Graphics::ViewDepthConvention == EmEn::Graphics::DepthConvention::Reversed, "The GLSL below is written for a reversed depth.");

#define EMEN_VIEW_DEPTH_GLSL R"GLSL(
/* The depth buffer of a view (Graphics/Effects/Shared/ViewDepthGLSL.hpp): the nearer the greater. */
const float EmNearPlaneDepth = 1.0;
const float EmFarPlaneDepth = 0.0;

/* Whether nothing was drawn there: the far plane is the clear value, exactly. */
bool emNothingDrawn (float depth)
{
	return depth <= EmFarPlaneDepth;
}

/* Whether a depth stands strictly before another one, seen by the viewer. */
bool emIsNearer (float depth, float other)
{
	return depth > other;
}

float emNearestDepth (float depth, float other)
{
	return max(depth, other);
}

float emFarthestDepth (float depth, float other)
{
	return min(depth, other);
}

)GLSL"
