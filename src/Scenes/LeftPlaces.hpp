/*
 * src/Scenes/LeftPlaces.hpp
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

/* Project configuration. */
#include "emeraude_export.hpp"

/* STL inclusions. */
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

/* Local inclusions for usages. */
#include "Math/CartesianFrame.hpp"
#include "Math/Space3D/AACuboid.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Physics
	{
		class CollisionModelInterface;
	}

	namespace Scenes
	{
		class AbstractEntity;
	}
}

namespace EmEn::Scenes
{
	/**
	 * @brief The places solids left since the last physics step: what sleeps against one of them wakes up.
	 *
	 * A sleeping body is in no contact: nothing of the step tells it that what held it is gone. Whoever takes a solid away, moves it or changes its shape adds the place
	 * it had, and the next step wakes what touched it.
	 *
	 * @note Owned by the scene, guarded by the lock of its physics octree.
	 * @note PhysX: `wakeOnLostTouch` of PxScene::removeActor(). Box2D 3: b2Body_WakeTouching(). Unity's manual warns that a collider without a rigid body that is moved may
	 * wake nothing.
	 */
	class EMEN_API LeftPlaces final
	{
		public:

			/** @brief Where a solid was. */
			struct Place final
			{
				Base::Math::CartesianFrame< float > frame;
				/** @brief The world box it had there. */
				Base::Math::Space3D::AACuboid< float > bounds;
				/** @brief Who left it, when its shape is still the one it had there: the shape counts. Null: its box does. */
				std::shared_ptr< const AbstractEntity > mover;
				uint64_t creationNumber{0};
				bool isCharacter{false};
				/** @brief Whether the characters and it go through each other. */
				bool isPassedByCharacters{false};
			};

			/** @brief How many places are kept: beyond, everything that sleeps wakes up. */
			static constexpr size_t MaxPlaces{4096};

			/**
			 * @brief Adds a place a solid left.
			 * @param place The place [std::move].
			 */
			void add (Place place) noexcept;

			/** @brief Everything that sleeps wakes up at the next step: the ground is another one. */
			void addEverywhere () noexcept;

			/** @brief Forgets the places: the step woke what touched them. The storage is kept. */
			void
			clear () noexcept
			{
				m_places.clear();
			}

			/** @brief Returns whether nothing left its place. */
			[[nodiscard]]
			bool
			empty () const noexcept
			{
				return m_places.empty();
			}

			/** @brief Returns the places. */
			[[nodiscard]]
			std::span< const Place >
			places () const noexcept
			{
				return m_places;
			}

			/**
			 * @brief Returns whether a shape touches one of the places.
			 * @param model The shape. Not a triangle mesh.
			 * @param frame Its world frame.
			 * @param bounds Its world box.
			 * @return bool
			 */
			[[nodiscard]]
			bool isAnyTouched (const Physics::CollisionModelInterface & model, const Base::Math::CartesianFrame< float > & frame, const Base::Math::Space3D::AACuboid< float > & bounds) const noexcept;

			/**
			 * @brief Returns whether a shape touches a place: what is closer than the margin of the contacts does.
			 * @param place The place.
			 * @param model The shape. Not a triangle mesh.
			 * @param frame Its world frame.
			 * @param bounds Its world box.
			 * @return bool
			 */
			[[nodiscard]]
			static bool isTouched (const Place & place, const Physics::CollisionModelInterface & model, const Base::Math::CartesianFrame< float > & frame, const Base::Math::Space3D::AACuboid< float > & bounds) noexcept;

			/**
			 * @brief Returns how far a solid may have gone from a place: no point of it went farther when it kept its size, and more than zero when it did not.
			 * @param place The place.
			 * @param frame Its world frame now.
			 * @return float In metres.
			 */
			[[nodiscard]]
			static float motion (const Place & place, const Base::Math::CartesianFrame< float > & frame) noexcept;

		private:

			std::vector< Place > m_places;
	};
}
