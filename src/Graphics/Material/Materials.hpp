/*
 * src/Graphics/Material/Materials.hpp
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
#include <array>
#include <string_view>

/* Local inclusions for usages. */
#include "LayeredResource.hpp"
#include "ShaderResource.hpp"
#include "StandardResource.hpp"

namespace EmEn::Graphics::Material
{
	/* The materials a MESH may be built with: StandardResource (Cook-Torrance), ShaderResource (the same lighting, the
	 * surface written in a GLSL file) and LayeredResource (the same lighting, the surface a stack of standard materials). Material::Interface is the extension contract for structurally different models; BeamResource is one (its vertex stage builds the
	 * geometry), drawn by Scenes::Component::Beam only, hence absent from this list. */
	constexpr auto Types = std::array< std::string_view, 3 >{
		StandardResource::ClassId,
		ShaderResource::ClassId,
		LayeredResource::ClassId
	};
}
