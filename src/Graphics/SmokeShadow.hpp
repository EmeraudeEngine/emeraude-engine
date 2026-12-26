/*
 * src/Graphics/SmokeShadow.hpp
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
#include <memory>

/* Forward declarations. */
namespace EmEn::Vulkan
{
	class TextureInterface;
}

namespace EmEn::Graphics
{
	/**
	 * @brief The smoke which shades the scene on a frame, as the effect which draws it gives it (IndirectPostProcessEffect::prepareSmokeShadow()).
	 */
	struct SmokeShadowSource final
	{
		/** @brief What the smoke stops, a 3D texture; null when the effect gives none. */
		std::shared_ptr< Vulkan::TextureInterface > density;
		/** @brief Where each explosion stands, a 3D texture; null with the other one. */
		std::shared_ptr< Vulkan::TextureInterface > boxes;
		/** @brief One bit per explosion of this frame, 0 when none casts a shadow. */
		uint32_t casters{0};
	};

	/**
	 * @brief Where a lit shader finds the smoke which stands between it and a light, on a frame: written in the block of every view
	 * ('smokeShadow'), read by `emSmokeShadow()` (Effects/Shared/SmokeShadowGLSL.hpp).
	 * @note Built once per frame by Scenes::Scene::updateVideoMemory(), from a SmokeShadowSource.
	 */
	struct SmokeShadow final
	{
		/** @brief One bit per explosion whose smoke casts a shadow. 0: none does, and nothing else is read. */
		uint32_t casters{0};
		/** @brief The bindless 3D slot of what the smoke stops. */
		uint32_t densitySlot{0};
		/** @brief The bindless 3D slot of where each explosion stands. */
		uint32_t boxesSlot{0};
	};
}
