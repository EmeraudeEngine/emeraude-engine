/*
 * src/Graphics/MergedPostProcessEffect.cpp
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

#include "MergedPostProcessEffect.hpp"

/* STL inclusions. */
#include <cstdint>
#include <string>
#include <string_view>

/* Local inclusions. */
#include "Saphir/Keys.hpp"

namespace EmEn::Graphics
{
	using namespace Saphir::Keys;

	std::string
	MergedEffectParameters::valueName (uint32_t index) noexcept
	{
		/* The block is an array of vec4: std140 gives every element of an array of floats the room of a vec4. */
		constexpr std::string_view Components{"xyzw"};

		std::string name{UniformBlock::Effects};
		name += '.';
		name += UniformBlock::Component::EffectValues;
		name += '[';
		name += std::to_string(index / 4);
		name += "].";
		name += Components.substr(index % 4, 1);

		return name;
	}
}
