/*
 * src/Scenes/Constraint/Abstract.hpp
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
#include <optional>
#include <string>
#include <type_traits>
#include <vector>

/* Local inclusions for usages. */
#include "Animation/Follower.hpp"
#include "Animation/JointPose.hpp"
#include "Target.hpp"

/* Forward declarations. */
namespace Json
{
	class Value;
}

namespace EmEn::Scenes::Constraint
{
	class Space;
}

namespace EmEn::Scenes::Constraint
{
	/**
	 * @brief What gives a node its place, or a part of it, from other things of the scene: Node::constrain().
	 *
	 * It takes the place the node has without it (or the one the constraint before it gives) and returns another one. Its weight goes from the
	 * first to the second.
	 *
	 * @note A node owns its constraints. LOGIC thread, or the thread that builds the scene.
	 */
	class EMEN_API Abstract
	{
		public:

			using Place = Base::Animation::JointPose< float >;

			/** @brief How many targets a constraint has at most. */
			static constexpr size_t MaxTargets{4};

			Abstract (const Abstract &) = delete;
			Abstract (Abstract &&) = delete;
			Abstract & operator= (const Abstract &) = delete;
			Abstract & operator= (Abstract &&) = delete;

			/**
			 * @brief Destructs the constraint.
			 */
			virtual ~Abstract () = default;

			/**
			 * @brief Returns the kind of the constraint.
			 * @return const char *
			 */
			[[nodiscard]]
			virtual const char * kind () const noexcept = 0;

			/**
			 * @brief Returns the unique identifier of the class of the constraint.
			 * @return size_t
			 */
			[[nodiscard]]
			virtual size_t classUID () const noexcept = 0;

			/**
			 * @brief Returns this constraint as its exact type.
			 * @tparam constraint_t A final constraint class.
			 * @return constraint_t * Null when it is another one.
			 */
			template< typename constraint_t >
			[[nodiscard]]
			constraint_t *
			as () noexcept requires (std::is_final_v< constraint_t > && std::is_base_of_v< Abstract, constraint_t >)
			{
				return this->classUID() == constraint_t::getClassUID() ? static_cast< constraint_t * >(this) : nullptr;
			}

			/**
			 * @brief Returns what is wrong with the constraint, whatever the node: its settings, its targets.
			 * @return std::string Empty when nothing is.
			 */
			[[nodiscard]]
			std::string fault () const noexcept;

			/**
			 * @brief Returns whether it gives the position of the node, wholly or on an axis: something else carries it, it is no body any more.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			isCarrying () const noexcept
			{
				return false;
			}

			/**
			 * @brief Returns its name, unique on its node.
			 * @return const std::string &
			 */
			[[nodiscard]]
			const std::string &
			name () const noexcept
			{
				return m_name;
			}

			/**
			 * @brief Returns what it refers to.
			 * @return std::vector< Target > &
			 */
			[[nodiscard]]
			std::vector< Target > &
			targets () noexcept
			{
				return m_targets;
			}

			/**
			 * @brief Returns what it refers to (const version).
			 * @return const std::vector< Target > &
			 */
			[[nodiscard]]
			const std::vector< Target > &
			targets () const noexcept
			{
				return m_targets;
			}

			/**
			 * @brief Sends the weight of the constraint to another one. At 0 the node is where it would be without it.
			 * @param fade The weight, 0 to 1, and how long it takes.
			 * @return bool False, with an error, for a weight out of 0 to 1 or a time that is not finite: nothing changes.
			 */
			bool setWeight (const Base::Animation::Fade< float > & fade) noexcept;

			/**
			 * @brief Sends the weight of a target to another one. Only its share of the sum of the weights counts.
			 * @param index The target, in the order they were given.
			 * @param fade The weight, not negative, and how long it takes.
			 * @return bool False, with an error, for a target that does not exist, a weight under 0, a number that is not finite: nothing changes.
			 */
			bool setTargetWeight (size_t index, const Base::Animation::Fade< float > & fade) noexcept;

			/**
			 * @brief Goes to one target and leaves the others: a weapon from a hand to the other.
			 * @param index The target, in the order they were given.
			 * @param seconds How long it takes. 0: at once.
			 * @return bool False, with an error, for a target that does not exist, or a time that is not finite: nothing changes.
			 */
			bool goToTarget (size_t index, float seconds) noexcept;

			/**
			 * @brief Returns the weight of the constraint.
			 * @return float 0 to 1.
			 */
			[[nodiscard]]
			float
			weight () const noexcept
			{
				return m_weight.value();
			}

			/**
			 * @brief Gives the place of the node: Constraint::Set.
			 * @param space The space of its parent.
			 * @param place Where it is before this constraint, changed to where it is after.
			 */
			void apply (const Space & space, Place & place) noexcept;

			/**
			 * @brief Returns the last place it gave, in the space of the parent of the node.
			 * @return const std::optional< Place > & Nothing before the first one.
			 */
			[[nodiscard]]
			const std::optional< Place > &
			lastPlace () const noexcept
			{
				return m_lastPlace;
			}

			/**
			 * @brief Writes the state of the constraint: its kind, its name, its weight, its targets, and what is its own.
			 * @param object The JSON object to fill.
			 */
			void describe (Json::Value & object) const noexcept;

		protected:

			/**
			 * @brief Constructs a constraint.
			 * @param name Its name, unique on its node.
			 * @param targets What it refers to.
			 */
			Abstract (std::string name, std::vector< Target > targets) noexcept;

			/**
			 * @brief Returns the place between the targets, each with its weight and its offset.
			 * @param space The space it is asked in.
			 * @return std::optional< Place > Nothing while no target that counts is known. Its scale is 1.
			 */
			[[nodiscard]]
			std::optional< Place > placeOfTargets (const Space & space) noexcept;

		private:

			/**
			 * @brief Returns what is wrong with what the constraint has of its own.
			 * @return std::string Empty when nothing is.
			 */
			[[nodiscard]]
			virtual std::string ownFault () const noexcept = 0;

			/**
			 * @brief Gives the place of the node, whatever the weight of the constraint.
			 * @param space The space of its parent.
			 * @param place Where it is before this constraint, changed to where it is after. Left as it is when nothing can be said yet.
			 */
			virtual void solve (const Space & space, Place & place) noexcept = 0;

			/**
			 * @brief Writes the state that the constraint has of its own.
			 * @param object The JSON object to fill.
			 */
			virtual void describeOwn (Json::Value & object) const noexcept = 0;

			std::string m_name;
			std::vector< Target > m_targets;
			Base::Animation::EasedWeight< float > m_weight;
			std::optional< Place > m_lastPlace;
	};
}
