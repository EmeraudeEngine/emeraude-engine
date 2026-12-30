/*
 * src/Scenes/Constraint/Set.hpp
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
#include <limits>
#include <memory>
#include <optional>
#include <string>

/* Local inclusions for usages. */
#include "Abstract.hpp"
#include "Animation/JointPose.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Quaternion.hpp"
#include "Math/RigidMotion.hpp"
#include "Math/Vector.hpp"
#include "StaticVector.hpp"

/* Forward declarations. */
namespace EmEn::Scenes
{
	class Node;
}

namespace EmEn::Scenes::Constraint
{
	/**
	 * @brief The constraints of one node, in the order they apply: each one takes the place the one before it gives.
	 *
	 * The set keeps the OWN place of the node, the one it has without them. Whoever moves the node meanwhile, the application or an animation,
	 * moves that one: what differs from the last place written here was written by someone else.
	 *
	 * @note Owned by the node: Node::constrain(). LOGIC thread, or the thread that builds the scene.
	 */
	class EMEN_API Set final
	{
		public:

			/** @brief How many constraints a node has at most. */
			static constexpr size_t MaxConstraints{4};

			/**
			 * @brief One constraint.
			 */
			struct Held final
			{
				std::unique_ptr< Abstract > constraint;
				/** @brief Whether the node hangs from the same node under the root as one of its targets: it would go on moving with it. */
				bool isBranchShared{false};
			};

			using List = Base::StaticVector< Held, MaxConstraints >;

			/**
			 * @brief Constructs an empty set.
			 * @param place The place of the node, in its parent.
			 */
			explicit Set (const Base::Math::CartesianFrame< float > & place) noexcept;

			/* NOTE: Said, for an exported class that holds what only moves: MSVC would define the copy (docs/windows-export-api.md). The node owns it, nothing
			 * moves it either. */
			Set (const Set &) = delete;
			Set (Set &&) = delete;
			Set & operator= (const Set &) = delete;
			Set & operator= (Set &&) = delete;

			/**
			 * @brief Destructs the set.
			 */
			~Set () = default;

			/**
			 * @brief Returns the constraints, in the order they apply.
			 * @return const List &
			 */
			[[nodiscard]]
			const List &
			list () const noexcept
			{
				return m_list;
			}

			/**
			 * @brief Returns a constraint.
			 * @param name Its name.
			 * @return const Held * Null when there is none.
			 */
			[[nodiscard]]
			const Held * find (const std::string & name) const noexcept;

			/**
			 * @brief Returns whether a constraint gives the position of the node.
			 * @return bool
			 */
			[[nodiscard]]
			bool isCarrying () const noexcept;

			/**
			 * @brief Adds a constraint after the others, or puts it in the place of the one that has its name.
			 * @param held The constraint [std::move].
			 * @param place The present place of the node, in its parent.
			 * @return bool False when the set is full: nothing changes.
			 */
			bool put (Held held, const Base::Math::CartesianFrame< float > & place) noexcept;

			/**
			 * @brief Takes a constraint out. The node stays where it is, unless another constraint takes it elsewhere.
			 * @param name Its name.
			 * @param place The present place of the node, in its parent.
			 * @return std::optional< Held > Nothing when there is none.
			 */
			[[nodiscard]]
			std::optional< Held > take (const std::string & name, const Base::Math::CartesianFrame< float > & place) noexcept;

			/**
			 * @brief Declares that the node was moved, or hung elsewhere: this is its own place now.
			 * @param place The place, in its parent.
			 */
			void settleAt (const Base::Math::CartesianFrame< float > & place) noexcept;

			/**
			 * @brief Declares that the node went on from what carried it: its own position is there now. Its own orientation stays, for what still turns it.
			 * @param place The place, in its parent.
			 */
			void goOnFrom (const Base::Math::CartesianFrame< float > & place) noexcept;

			/**
			 * @brief Returns the orientation the node has without its constraints, in its parent: what an animation turns.
			 * @param place The present place of the node, in its parent.
			 * @return Base::Math::Quaternion< float >
			 */
			[[nodiscard]]
			Base::Math::Quaternion< float > ownRotation (const Base::Math::CartesianFrame< float > & place) noexcept;

			/**
			 * @brief Gives the place of the node.
			 * @param node The node.
			 * @param seconds The time elapsed since the last time. Not negative.
			 * @return std::optional< Base::Math::CartesianFrame< float > > In its parent. Nothing when it can be placed nowhere.
			 */
			[[nodiscard]]
			std::optional< Base::Math::CartesianFrame< float > > solve (const Node & node, float seconds) noexcept;

			/**
			 * @brief Records where the node is at the end of a logic cycle, for motion().
			 * @param worldPlace Its frame in the world.
			 */
			void recordPlace (const Base::Math::CartesianFrame< float > & worldPlace) noexcept;

			/**
			 * @brief Returns how the constraints were moving the node over the last logic cycle.
			 * @param point The point whose velocity is asked: Base::Math::motionBetween().
			 * @return std::optional< Base::Math::RigidMotion< float > > Nothing before two cycles.
			 */
			[[nodiscard]]
			std::optional< Base::Math::RigidMotion< float > > motion (const Base::Math::Vector< 3, float > & point) const noexcept;

			/**
			 * @brief Returns whether the node was already taken care of at a logic cycle: Constraint::Solver.
			 * @param cycle The logic cycle.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isTakenAt (size_t cycle) const noexcept
			{
				return m_takenCycle == cycle;
			}

			/**
			 * @brief Marks the node as taken care of at a logic cycle.
			 * @param cycle The logic cycle.
			 */
			void
			takeAt (size_t cycle) noexcept
			{
				m_takenCycle = cycle;
			}

		private:

			/**
			 * @brief Takes what was written by someone else since the last time as the own place of the node.
			 * @param place The present place of the node, in its parent.
			 */
			void readOwnPlace (const Base::Math::CartesianFrame< float > & place) noexcept;

			List m_list;
			/** @brief The place of the node without its constraints, in its parent. */
			Base::Animation::JointPose< float > m_ownPlace;
			/** @brief The last place given here. */
			Base::Math::CartesianFrame< float > m_written;
			/** @brief Where the node was in the world at the last two logic cycles, the newest last. */
			Base::Math::CartesianFrame< float > m_formerPlace;
			Base::Math::CartesianFrame< float > m_lastPlace;
			size_t m_takenCycle{std::numeric_limits< size_t >::max()};
			uint32_t m_recordedPlaces{0};
	};
}
