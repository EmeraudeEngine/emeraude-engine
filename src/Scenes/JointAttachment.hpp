/*
 * src/Scenes/JointAttachment.hpp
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
#include <vector>

/* Local inclusions for usages. */
#include "Math/CartesianFrame.hpp"
#include "Math/RigidMotion.hpp"
#include "Math/Vector.hpp"

/* Forward declarations. */
namespace EmEn::Scenes
{
	class AbstractEntity;
	class Node;

	namespace Component
	{
		class Visual;
	}
}

namespace EmEn::Scenes
{
	/**
	 * @brief The size of what follows a joint.
	 */
	enum class JointScale : uint8_t
	{
		/** @brief It keeps its own size, and the offset is in metres: a weapon the application puts in a hand. */
		Own,
		/** @brief It takes the scale of the joint, and the offset is in its unit: an object the file holds under the joint. */
		Joint
	};

	/**
	 * @brief What holds a node to a joint of a skinned entity: Node::attachToJoint().
	 *
	 * The node keeps its place in the scene graph: at every logic cycle, once the poses are evaluated, its frame is computed
	 * again from the joint. The body and the node can have nothing in common in the graph.
	 *
	 * @note LOGIC thread, or the thread that builds the scene.
	 */
	class EMEN_API JointAttachment final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"JointAttachment"};

			/**
			 * @brief What the search of the joint answers.
			 */
			enum class Search : uint8_t
			{
				/** @brief The joint is there. */
				Found,
				/** @brief The body has no skeleton yet: its mesh is still loading. */
				NoSkeleton,
				/** @brief The body has a skeleton, without this joint. */
				NoJoint
			};

			/**
			 * @brief Constructs the attachment to a joint known by its name.
			 * @param body The entity whose visual is skinned.
			 * @param jointName The name of the joint.
			 * @param offset The frame of the node in the one of the joint.
			 * @param scaling The size it takes.
			 * @param ownScale The size of the node in the world, for JointScale::Own.
			 */
			JointAttachment (const std::shared_ptr< AbstractEntity > & body, std::string jointName, const Base::Math::CartesianFrame< float > & offset, JointScale scaling, const Base::Math::Vector< 3, float > & ownScale) noexcept;

			/**
			 * @brief Constructs the attachment to a joint known by its index in the skeleton.
			 * @param body The entity whose visual is skinned.
			 * @param jointIndex The index of the joint.
			 * @param offset The frame of the node in the one of the joint.
			 * @param scaling The size it takes.
			 * @param ownScale The size of the node in the world, for JointScale::Own.
			 */
			JointAttachment (const std::shared_ptr< AbstractEntity > & body, size_t jointIndex, const Base::Math::CartesianFrame< float > & offset, JointScale scaling, const Base::Math::Vector< 3, float > & ownScale) noexcept;

			/**
			 * @brief Returns the entity whose joint is followed.
			 * @return std::shared_ptr< AbstractEntity > Null once it is gone.
			 */
			[[nodiscard]]
			std::shared_ptr< AbstractEntity >
			body () const noexcept
			{
				return m_body.lock();
			}

			/**
			 * @brief Declares that the body and the node hang from a same node of the scene graph, under the root.
			 * @param state The state.
			 */
			void
			setBranchShared (bool state) noexcept
			{
				m_isBranchShared = state;
			}

			/**
			 * @brief Returns whether the node would go on moving with the body once it does not follow the joint any more.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isBranchShared () const noexcept
			{
				return m_isBranchShared;
			}

			/**
			 * @brief Returns whether the entity whose joint was followed is gone, or left the scene.
			 * @return bool
			 */
			[[nodiscard]]
			bool isBodyGone () const noexcept;

			/**
			 * @brief Returns whether the offset can place something.
			 * @return bool
			 */
			[[nodiscard]]
			bool isOffsetFinite () const noexcept;

			/**
			 * @brief Returns what to call the joint in a message: its name, or its index.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string jointLabel () const noexcept;

			/**
			 * @brief Looks for the joint among the skinned visuals of the body, unless it is known already.
			 * @return Search
			 */
			[[nodiscard]]
			Search search () noexcept;

			/**
			 * @brief Returns the frame of the node that follows, in the one of its parent, for the pose of the joint as it is now.
			 * @note A joint the skeleton turns out not to have is reported once.
			 * @param follower The node.
			 * @return std::optional< Base::Math::CartesianFrame< float > > Nothing while there is no such joint.
			 */
			[[nodiscard]]
			std::optional< Base::Math::CartesianFrame< float > > place (const Node & follower) noexcept;

			/**
			 * @brief Records where the node is at the end of a logic cycle, for motion().
			 * @param worldPlace Its frame in the world.
			 */
			void recordPlace (const Base::Math::CartesianFrame< float > & worldPlace) noexcept;

			/**
			 * @brief Returns how the joint was moving the node over the last logic cycle.
			 * @param point The point whose velocity is asked: Base::Math::motionBetween().
			 * @return std::optional< Base::Math::RigidMotion< float > > Nothing before two cycles.
			 */
			[[nodiscard]]
			std::optional< Base::Math::RigidMotion< float > > motion (const Base::Math::Vector< 3, float > & point) const noexcept;

			/**
			 * @brief Returns whether the node was already taken care of at a logic cycle (JointFollowers).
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

			std::weak_ptr< AbstractEntity > m_body;
			/** @brief The visual whose skeleton has the joint, once found. */
			std::weak_ptr< Component::Visual > m_visual;
			/** @brief Empty when the joint was given by its index. */
			std::string m_jointName;
			size_t m_jointIndex{0};
			Base::Math::CartesianFrame< float > m_offset;
			Base::Math::Vector< 3, float > m_ownScale;
			/** @brief Where the node was at the last two logic cycles, the newest last. */
			Base::Math::CartesianFrame< float > m_formerPlace;
			Base::Math::CartesianFrame< float > m_lastPlace;
			size_t m_takenCycle{std::numeric_limits< size_t >::max()};
			uint32_t m_recordedPlaces{0};
			JointScale m_scaling{JointScale::Own};
			bool m_missingJointReported{false};
			bool m_isBranchShared{false};
	};

	/**
	 * @brief Puts the nodes that follow a joint in their place, once all the poses of a logic cycle are evaluated.
	 *
	 * In the right order: the lamp on the helmet of a rider goes after the helmet, itself after the rider on the saddle.
	 *
	 * @note LOGIC thread. The storage is reused from a cycle to the next.
	 */
	class EMEN_API JointFollowers final
	{
		public:

			/**
			 * @brief Takes the nodes that follow a joint of an entity.
			 * @param body The entity.
			 */
			void collect (AbstractEntity & body) noexcept;

			/**
			 * @brief Puts every node taken since the last call in its place.
			 * @param cycle The logic cycle.
			 */
			void place (size_t cycle) noexcept;

		private:

			std::vector< std::shared_ptr< Node > > m_followers;
			/** @brief The nodes waiting for one that goes before them, the next one last. */
			std::vector< std::shared_ptr< Node > > m_pending;
	};
}
