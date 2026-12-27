/*
 * src/Scenes/SkippedLights.hpp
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
#include <span>

/* Forward declarations. */
namespace EmEn::Scenes::Component
{
	class AbstractLightEmitter;
}

namespace EmEn::Scenes
{
	/**
	 * @brief The lights whose forward passes a drawing of the scene leaves out (Scene::renderOpaque(), Scene::renderTranslucent(),
	 * Scene::renderTranslucentGB()), as Graphics::DeferredLightResolve chose them for ONE target and ONE frame.
	 * @note Each list is sorted by address. All empty, the default, keeps every forward pass: any target without the resolve.
	 */
	struct SkippedLights final
	{
		using List = std::span< const Component::AbstractLightEmitter * const >;

		/** @brief The point and spot lights the resolve shades after the opaque pass: skipped for the materials which publish the
		 * deferred lighting bit (Graphics::Material::Interface::deferredLightingEligible()). */
		List deferredPunctual;
		/** @brief The directional lights it shades: skipped for the materials which publish the deferred directional lighting bit
		 * (Graphics::Material::Interface::deferredDirectionalLightingEligible()). */
		List deferredDirectional;
		/** @brief The lights beyond their draw distance, or whose reach misses the target's frustum: skipped for every batch,
		 * whatever its material. */
		List invisible;
	};
}
