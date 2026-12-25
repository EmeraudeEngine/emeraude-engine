/*
 * src/Graphics/Geometry/LODView.hpp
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
#include "Math/Vector.hpp"

namespace EmEn::Graphics::Geometry
{
	/**
	 * @brief The camera an adaptive geometry picks its details for, and the size things have on its picture.
	 * @note For a shadow map this is the MAIN camera, never the light: the caster must be the mesh the receiver is drawn
	 * with (Interface::prepareAdaptiveRendering()). Built by RenderTarget::Abstract::lodView().
	 */
	struct LODView
	{
		/** @brief The camera, world space. */
		Base::Math::Vector< 3, float > position;
		/**
		 * @brief The pixels one metre covers seen from one metre: lines of the TARGET / (2 × tan(field of view / 2)). A
		 * length L at a distance d covers L × pixelsAtOneMetre / d pixels, zoom included. 0: no perspective.
		 */
		float pixelsAtOneMetre{0.0F};
		/** @brief Half the width of the picture over its distance: tan(horizontal field of view / 2). */
		float horizontalSlope{0.0F};
		/** @brief How much detail the eye can see in the picture, from 0 to 1 (Graphics::PerceptualQualityFactor). */
		float perceptualQualityFactor{1.0F};
	};
}
