/*
 * src/Scenes/EntityDrawing.hpp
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
#include <vector>

/* Forward declarations. */
namespace EmEn::Graphics::RenderableInstance
{
	class Abstract;
}

namespace EmEn::Scenes
{
	/**
	 * @brief What the render lists select an instance on, copied from the instance.
	 */
	struct InstanceSelection final
	{
		float drawNearDistance{0.0F}; /**< RenderableInstance::Abstract::drawNearDistance(). */
		float drawFarDistance{0.0F}; /**< RenderableInstance::Abstract::drawFarDistance(), 0 for no limit. */
		float shadowCastingDistance{0.0F}; /**< RenderableInstance::Abstract::shadowCastingDistance(), 0 for no limit. */
		bool castsShadows{true}; /**< Neither shadow casting disabled nor bake-only. */
		bool isRayTraced{true}; /**< Neither ray tracing disabled nor bake-only. */
		bool isParticlesEmitter{false}; /**< Drawn and casting on the box of its own particles, apart from its entity. */

		/**
		 * @brief Reads what an instance is selected on, as it is now.
		 * @param instance The instance.
		 * @param isParticlesEmitter Whether it belongs to a Component::ParticlesEmitter.
		 * @return InstanceSelection
		 */
		[[nodiscard]]
		static InstanceSelection of (const Graphics::RenderableInstance::Abstract & instance, bool isParticlesEmitter) noexcept;

		/** @copydoc EmEn::Graphics::RenderableInstance::Abstract::isOutsideDrawDistanceRange() */
		[[nodiscard]]
		bool
		isOutsideDrawDistanceRange (float distance) const noexcept
		{
			return distance < drawNearDistance || this->isBeyondDrawDistance(distance);
		}

		/** @copydoc EmEn::Graphics::RenderableInstance::Abstract::isBeyondDrawDistance() */
		[[nodiscard]]
		bool
		isBeyondDrawDistance (float distance) const noexcept
		{
			return drawFarDistance > 0.0F && distance > drawFarDistance;
		}

		/**
		 * @brief Returns whether the instance is too far from the viewer to cast a shadow.
		 * @param viewerDistance The distance from the viewer.
		 * @return bool
		 */
		[[nodiscard]]
		bool
		isBeyondShadowCastingDistance (float viewerDistance) const noexcept
		{
			return shadowCastingDistance > 0.0F && viewerDistance > shadowCastingDistance;
		}
	};

	/**
	 * @brief What an entity draws, whatever its place: its instances and what the render lists select them on.
	 * @note Written once by the logic thread (AbstractEntity::drawing()), never changed afterwards: a component that comes or
	 * goes, or a setting that changes, makes another one. The rendering thread reads it without a lock.
	 */
	struct EntityDrawing final
	{
		std::vector< std::shared_ptr< Graphics::RenderableInstance::Abstract > > instances; /**< In the order of the components. */
		std::vector< InstanceSelection > selections; /**< One per instance. */
		uint64_t creationNumber{0}; /**< AbstractEntity::creationNumber(). */
		uint32_t selectionVersion{0}; /**< instancesSelectionVersion(), when the instances were read. */

		/**
		 * @brief Returns the sum of RenderableInstance::Abstract::selectionVersion() of the instances, as it is now.
		 * @note LOGIC thread: the settings are written under the exclusive access of the scene.
		 * @return uint32_t
		 */
		[[nodiscard]]
		uint32_t instancesSelectionVersion () const noexcept;
	};
}
