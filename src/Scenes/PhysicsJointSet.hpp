/*
 * src/Scenes/PhysicsJointSet.hpp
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
#include <optional>
#include <string>
#include <vector>

/* Local inclusions for usages. */
#include "Math/CartesianFrame.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"
#include "StaticVector.hpp"

/* Forward declarations. */
namespace EmEn::Physics::Joint
{
	class Abstract;
}

namespace EmEn::Scenes
{
	class AbstractEntity;
}

namespace EmEn::Scenes
{
	/**
	 * @brief The physics joints of one node: what each one holds it to, and where.
	 * @note Owned by the node, shared with the scene: what hung from a node that is gone falls (PhysicsJointStep). LOGIC thread, or the
	 * thread that builds the scene.
	 */
	class EMEN_API PhysicsJointSet final
	{
		public:

			/** @brief How many joints a node owns at most. Others may be joined to it, by joints of their own. */
			static constexpr size_t MaxJoints{8};

			/**
			 * @brief Where a joint is on one of its two bodies, along the axes of that body, in metres: its scale is not read.
			 */
			struct Place final
			{
				Base::Math::Vector< 3, float > anchor{0.0F, 0.0F, 0.0F};
				/** @brief How the axes of the joint are turned: its X is the axis of the joint. */
				Base::Math::Quaternion< float > frame{0.0F, 0.0F, 0.0F, 1.0F};
			};

			/**
			 * @brief One joint.
			 */
			struct Held final
			{
				/** @brief Shared with the physics step that runs. */
				std::shared_ptr< Physics::Joint::Abstract > joint;
				/** @brief What the node is joined to. Empty: the world. */
				std::weak_ptr< AbstractEntity > other;
				/** @brief On the node. */
				Place own{};
				/** @brief On the other one, or in the world. */
				Place there{};
				/** @brief Where what the solver does not move was at a step of the physics: it tells its velocity. */
				std::optional< Base::Math::CartesianFrame< float > > lastSupport{std::nullopt};
				uint64_t lastSupportStep{0};
				bool isToWorld{false};
				/** @brief Whether one of the two was a body the physics moves, at the last step: the joint waits for it otherwise. */
				bool isHolding{false};
			};

			using List = Base::StaticVector< Held, MaxJoints >;

			/**
			 * @brief Something the node goes through, though no joint holds them.
			 */
			struct Passed final
			{
				std::weak_ptr< AbstractEntity > entity;
				uint64_t creationNumber{0};
			};

			/**
			 * @brief Returns the joints, in the order they were made.
			 * @return List &
			 */
			[[nodiscard]]
			List &
			list () noexcept
			{
				return m_list;
			}

			/**
			 * @brief Returns the joints, in the order they were made (const version).
			 * @return const List &
			 */
			[[nodiscard]]
			const List &
			list () const noexcept
			{
				return m_list;
			}

			/**
			 * @brief Returns a joint.
			 * @param name Its name.
			 * @return const Held * Null when there is none.
			 */
			[[nodiscard]]
			const Held * find (const std::string & name) const noexcept;

			/**
			 * @brief Adds a joint after the others, or puts it in the place of the one that has its name.
			 * @param held The joint [std::move].
			 * @return bool False when the set is full: nothing changes.
			 */
			bool put (Held held) noexcept;

			/**
			 * @brief Takes a joint out.
			 * @param name Its name.
			 * @return std::optional< Held > Nothing when there is none.
			 */
			[[nodiscard]]
			std::optional< Held > take (const std::string & name) noexcept;

			/**
			 * @brief Tells whether the node goes through something.
			 * @param entity The other one.
			 * @param isPassed Whether it does.
			 */
			void setPassed (const std::shared_ptr< AbstractEntity > & entity, bool isPassed) noexcept;

			/**
			 * @brief Returns what the node goes through. Something that is gone is still there until forgetGone().
			 * @return const std::vector< Passed > &
			 */
			[[nodiscard]]
			const std::vector< Passed > &
			passed () const noexcept
			{
				return m_passed;
			}

			/**
			 * @brief Leaves out what the node went through and that is gone.
			 */
			void forgetGone () noexcept;

		private:

			List m_list;
			std::vector< Passed > m_passed;
	};
}
