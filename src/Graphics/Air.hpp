/*
 * src/Graphics/Air.hpp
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
#include <cstdint>
#include <memory>

/* Forward declarations. */
namespace EmEn
{
	namespace Graphics
	{
		class FrameView;
		class SkyAtmosphere;

		namespace RenderTarget
		{
			class Abstract;
		}
	}

	namespace Scenes
	{
		class AtmosphericMedium;
		class LightSet;
	}
}

namespace EmEn::Graphics
{
	/**
	 * @brief What a frame offers to describe its air (IndirectPostProcessEffect::describeAir()): the same things the chain is given
	 * (IndirectPostProcessEffect::FrameContext), before it runs.
	 */
	struct AirFrame final
	{
		/** @brief The main view of the frame. Null: no air. */
		const FrameView * frameView{nullptr};
		/** @brief The lights of the scene; null for none. */
		const Scenes::LightSet * lightSet{nullptr};
		/** @brief The participating medium of the scene; null when it declares none. */
		const Scenes::AtmosphericMedium * medium{nullptr};
		/** @brief The physical sky this frame submitted; null without one. */
		const SkyAtmosphere * atmosphere{nullptr};
		/** @brief The scale of the scene colour, from nits. */
		float preExposure{1.0F};
	};

	/**
	 * @brief The air between the eye and the scene on a frame: what every pass which lays it reads, the ones of the chain over the surfaces and the grid
	 * for what floats before them (AirGrid).
	 * @note Every light in it is at the scale of the scene colour.
	 */
	struct AirDescription final
	{
		/** @brief How the light of the main light reaches the fog. */
		enum class Fog : uint8_t
		{
			/** @brief No fog. */
			None = 0,
			/** @brief Everywhere: the fog is known in closed form (Effects::Atmosphere::AtmosphericFog). */
			Open = 1,
			/** @brief Where its cascaded shadow map lets it: the fog is marched (Effects::Atmosphere::VolumetricScattering). */
			Shadowed = 2
		};

		/** @brief The haze of the physical sky; null for none (Effects::Atmosphere::AerialPerspective). It stands behind the fog. */
		const SkyAtmosphere * haze{nullptr};
		/** @brief Shadowed: the cascaded shadow map of the main light. */
		std::shared_ptr< RenderTarget::Abstract > shadowMap;
		/** @brief The direction the light travels, a unit vector. */
		std::array< float, 3 > lightDirection{0.0F, -1.0F, 0.0F};
		/** @brief Open: the light the fog sends whatever the direction. Shadowed: the light it scatters over the sphere, before the phase function. */
		std::array< float, 3 > scattered{0.0F, 0.0F, 0.0F};
		/** @brief Open: the light it sends when one looks at the light. */
		std::array< float, 3 > scatteredTowardLight{0.0F, 0.0F, 0.0F};
		/** @brief Open: the exponent which goes from the one to the other. Shadowed: the anisotropy of the phase function. */
		float directionality{0.0F};
		/** @brief The medium, as Scenes::AtmosphericMedium gives it. */
		float density{0.0F};
		float heightFalloff{0.0F};
		float baseHeight{0.0F};
		float maxDistance{0.0F};
		/** @brief Shadowed: the bias of the shadow map. */
		float shadowBias{0.0F};
		/** @brief Shadowed: the cascades of the shadow map, 4 at most. */
		uint32_t cascadeCount{0};
		Fog fog{Fog::None};
	};

	/**
	 * @brief Where a sprite finds the air in front of it, on a frame: written in the block of the main view ('airGrid').
	 * @note Built once per frame by Scenes::Scene::updateVideoMemory().
	 */
	struct AirGridAccess final
	{
		/** @brief The bindless 3D slot of the grid, plus one. 0: none is given, and nothing else is read. */
		uint32_t slotPlusOne{0};
		/** @brief How far the grid goes, in metres of depth. */
		float reach{0.0F};
	};
}
