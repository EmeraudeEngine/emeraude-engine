/*
 * src/Graphics/Effects/Shared/ReactiveMaskGLSL.hpp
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
 * @brief The bands of the red of the reactive mask (`FrameContext::reactive`, R8G8B8A8_UNORM): what a pixel asks the temporal anti-aliasing for,
 * because something moves there which the velocity does not tell. One value, written with a MAX or a replacement:
 * - up to 0.49, a GRADED request: less history, nothing thrown away (the caustics of a sea, a file material which reads the time);
 * - @ref ClipValue, what moves is SMOOTH and adds to the picture (a flame, a spark drawn as a sprite): the history is clipped to the present
 * neighbourhood, and tagged for the next frame. The edges seen through it keep their accumulation;
 * - 1, it is SHARP (a beam): the history is replaced, and tagged.
 * @note The green is the share the blended sprites cover, the alpha is 1 where the pixel shows water (Saphir::Generator::SceneRendering).
 * @note GLSL texts: a number through std::to_string() follows the locale.
 */
namespace EmEn::Graphics::ReactiveMaskGLSL
{
	/** @brief The value which asks for a clip: 153 / 255, exact in the attachment. */
	constexpr auto ClipValue{"0.6"};

	/** @brief Where the bands begin, for the shader which reads the mask. */
	constexpr auto BandsGLSL{R"GLSL(
/* The bands of the reactive mask (Graphics/Effects/Shared/ReactiveMaskGLSL.hpp). */
const float EmReactiveTagged = 0.5;
const float EmReactiveReplaced = 0.7;
)GLSL"};
}
