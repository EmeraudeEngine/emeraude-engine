/*
 * src/Scenes/EntityDrawing.cpp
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

#include "EntityDrawing.hpp"

/* Local inclusions. */
#include "Graphics/RenderableInstance/Abstract.hpp"

namespace EmEn::Scenes
{
	InstanceSelection
	InstanceSelection::of (const Graphics::RenderableInstance::Abstract & instance, bool isParticlesEmitter) noexcept
	{
		const auto isBakeOnly = instance.isBakeOnly();

		return {
			.drawNearDistance = instance.drawNearDistance(),
			.drawFarDistance = instance.drawFarDistance(),
			.shadowCastingDistance = instance.shadowCastingDistance(),
			.castsShadows = !isBakeOnly && !instance.isShadowCastingDisabled(),
			.isRayTraced = !isBakeOnly && !instance.isRayTracingDisabled(),
			.isParticlesEmitter = isParticlesEmitter
		};
	}

	uint32_t
	EntityDrawing::instancesSelectionVersion () const noexcept
	{
		uint32_t version = 0;

		for ( const auto & instance : instances )
		{
			version += instance->selectionVersion();
		}

		return version;
	}
}
