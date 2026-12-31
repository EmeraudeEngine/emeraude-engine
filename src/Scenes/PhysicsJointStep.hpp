/*
 * src/Scenes/PhysicsJointStep.hpp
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
#include <span>
#include <utility>
#include <vector>

/* Local inclusions for usages. */
#include "Math/CartesianFrame.hpp"
#include "Math/RigidMotion.hpp"
#include "Physics/SoftStepSolver.hpp"
#include "PhysicsJointSet.hpp"

/* Forward declarations. */
namespace EmEn::Physics::Joint
{
	class Abstract;
}

namespace EmEn::Scenes
{
	class AbstractEntity;
	class Node;
}

namespace EmEn::Scenes
{
	/**
	 * @brief The joints of a scene in the physics step: who is joined to whom, who wakes up, what the solver is given, what breaks.
	 *
	 * They are taken in the order their nodes were created, then in the one they were made on them: the same on every machine.
	 *
	 * @note Owned by the scene. LOGIC thread only, within Scene::resolveCollisions().
	 */
	class EMEN_API PhysicsJointStep final
	{
		public:

			using Body = Physics::SoftStepSolver::Body;
			using Link = Physics::SoftStepSolver::JointLink;

			/** @brief The entity of each body, in the order they were created. The first one is null: the static world. */
			using Entities = std::span< const std::shared_ptr< AbstractEntity > >;

			/**
			 * @brief A joint that gave way.
			 */
			struct Broken final
			{
				std::shared_ptr< Node > node;
				/** @brief The joint itself: another one may have taken its name since. */
				std::shared_ptr< Physics::Joint::Abstract > joint;
			};

			/**
			 * @brief Takes the nodes that were joined since the last step.
			 * @param nodes The nodes, left empty.
			 */
			void take (std::vector< std::weak_ptr< Node > > & nodes) noexcept;

			/**
			 * @brief Begins a step: lets go what lost one of its two sides, and wakes up what a joint is about to move.
			 * @param bodies The bodies of the step. One that wakes up becomes dynamic.
			 * @param entities Their entities.
			 */
			void begin (std::vector< Body > & bodies, Entities entities) noexcept;

			/**
			 * @brief Wakes up the bodies joined to one that is awake.
			 * @param bodies The bodies of the step.
			 * @param entities Their entities.
			 */
			void spreadWaking (std::vector< Body > & bodies, Entities entities) noexcept;

			/**
			 * @brief Returns whether two entities do not collide with each other: they are joined, or one was told to go through the other.
			 * @param firstNumber The creation number of an entity.
			 * @param secondNumber The one of the other.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			keepsApart (uint64_t firstNumber, uint64_t secondNumber) const noexcept
			{
				return !m_apart.empty() && this->isApart(firstNumber, secondNumber);
			}

			/**
			 * @brief Makes what the solver is given: the joints of which a body is awake.
			 * @param bodies The bodies of the step, where they are now.
			 * @return std::vector< Link > &
			 */
			[[nodiscard]]
			std::vector< Link > & prepare (const std::vector< Body > & bodies) noexcept;

			/**
			 * @brief Returns whether a joint does not let its body sleep: its motor is moving it, or what it hangs from moves.
			 * @param link The joint.
			 * @return bool
			 */
			[[nodiscard]]
			static bool keepsAwake (const Link & link) noexcept;

			/**
			 * @brief Records the joints that gave way, once the solver is done.
			 */
			void findBroken () noexcept;

			/**
			 * @brief Ends the step: nothing of the scene is held any more, but the nodes of the broken joints.
			 */
			void finish () noexcept;

			/**
			 * @brief Returns the joints given to the solver, until finish().
			 * @return const std::vector< Link > &
			 */
			[[nodiscard]]
			const std::vector< Link > &
			links () const noexcept
			{
				return m_links;
			}

			/**
			 * @brief Returns the joints that gave way in the last step, to be taken away once it is over.
			 * @return std::vector< Broken > &
			 */
			[[nodiscard]]
			std::vector< Broken > &
			broken () noexcept
			{
				return m_broken;
			}

		private:

			/** @brief A node that has joints. */
			struct Jointed final
			{
				std::weak_ptr< Node > node;
				std::shared_ptr< PhysicsJointSet > joints;
				uint64_t creationNumber{0};
			};

			/**
			 * @brief A joint in this step, and the row of its two bodies: 0 for what is no body.
			 * @note It keeps the joint: a node the step moves calls its components, which may release one.
			 */
			struct Active final
			{
				std::shared_ptr< Physics::Joint::Abstract > joint;
				PhysicsJointSet::Place own{};
				PhysicsJointSet::Place there{};
				std::shared_ptr< Node > node;
				/** @brief Null: the world. */
				std::shared_ptr< AbstractEntity > other;
				/** @brief Where what the solver does not move was as the step began: it is already where it goes. Null when it is the world. */
				std::optional< Base::Math::CartesianFrame< float > > supportStart{std::nullopt};
				/** @brief How what the solver does not move goes, at the point of the joint. */
				Base::Math::RigidMotion< float > supportMotion{};
				uint32_t ownRow{0};
				uint32_t otherRow{0};
			};

			/**
			 * @brief Returns whether two entities are joined by a joint that keeps them from colliding.
			 * @param firstNumber The creation number of an entity.
			 * @param secondNumber The one of the other.
			 * @return bool
			 */
			[[nodiscard]]
			bool isApart (uint64_t firstNumber, uint64_t secondNumber) const noexcept;

			/**
			 * @brief Lets go the joints that lost one of their two sides.
			 * @param jointed A node that has joints.
			 * @param bodies The bodies of the step.
			 * @param entities Their entities.
			 * @return bool False once the node itself is gone.
			 */
			static bool letGo (const Jointed & jointed, std::vector< Body > & bodies, Entities entities) noexcept;

			/**
			 * @brief Adds a joint to the step.
			 * @param held The joint.
			 * @param node The node that owns it.
			 * @param bodies The bodies of the step.
			 * @param entities Their entities.
			 */
			void add (PhysicsJointSet::Held & held, const std::shared_ptr< Node > & node, std::vector< Body > & bodies, Entities entities) noexcept;

			std::vector< Jointed > m_nodes;
			std::vector< Active > m_actives;
			/** @brief The creation numbers of what does not collide with each other, the lower one first, sorted. */
			std::vector< std::pair< uint64_t, uint64_t > > m_apart;
			std::vector< Link > m_links;
			/** @brief The place in m_actives of each of m_links. */
			std::vector< size_t > m_linkSources;
			std::vector< Broken > m_broken;
			uint64_t m_step{0};
	};
}
