/*
 * src/Scenes/Ragdoll.hpp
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
#include <bitset>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>

/* Local inclusions for usages. */
#include "Animation/RagdollRig.hpp"
#include "Math/Space3D/AACuboid.hpp"
#include "Physics/Blast.hpp"
#include "StaticVector.hpp"

/* Forward declarations. */
namespace EmEn::Physics
{
	class CollisionModelInterface;
}

namespace EmEn::Scenes
{
	class Node;
}

namespace EmEn::Scenes
{
	/**
	 * @brief How a character is left to fall.
	 */
	struct RagdollFall final
	{
		/** @brief Its weight, in kilograms. 0: the one of its node. */
		float mass{0.0F};
		/** @brief What throws it. Nothing: it goes on with the speed it had. */
		std::optional< Physics::Blast > blast{std::nullopt};
		/**
		 * @brief How many logic cycles its clips lead it for before that, at most: its death is played, and the body gives up during the fall. 0: at once.
		 * @note Sooner when a blast strikes it, or when a part of it is about to enter a wall: a clip knows no wall. A blast above: at once.
		 */
		uint32_t clipCycles{0};
	};

	/**
	 * @brief A character left to the physics: one body for each part its skeleton file names, held together by joints. Its meshes take the pose of the bodies.
	 *
	 * It starts from the pose its clips give it in the cycle, with the speed they give to each part and the one the character has. The bodies are nodes of their own, under the
	 * root of the scene: the physics makes them fall, sleep and wake up as any other. The node of the character follows them, on the ground under the pelvis.
	 *
	 * @note Owned by the node of the character (Node::letFall()): the bodies leave the scene with it. LOGIC thread only.
	 * @note The scene moves it on, around the evaluation of the poses (RagdollKeeper).
	 * @note Unreal Engine 5: a skeletal mesh that simulates its Physics Asset. Unity: the bodies of its Ragdoll Wizard, on the bones themselves.
	 */
	class EMEN_API Ragdoll final
	{
		public:

			using Rig = Base::Animation::RagdollRig< float >;
			using Place = Base::Animation::PartPlace< float >;

			/** @brief What it is doing. */
			enum class State : uint8_t
			{
				/** @brief Its clips lead it still (RagdollFall::clipCycles). */
				Playing,
				/** @brief It was just asked for: its clips still give its pose, for the last time. */
				Starting,
				/** @brief The physics moves it. */
				Falling,
				/** @brief All of its bodies sleep: something that touches them, or a blast, wakes them up. */
				Resting,
				/** @brief It has no body any more: it keeps its last pose. */
				Frozen
			};

			/**
			 * @brief Constructs the fall of a character.
			 * @param rig Its bodies. Not null.
			 * @param fall How it falls.
			 */
			Ragdoll (std::shared_ptr< const Rig > rig, const RagdollFall & fall) noexcept;

			Ragdoll (const Ragdoll & copy) noexcept = delete;
			Ragdoll (Ragdoll && copy) noexcept = delete;
			Ragdoll & operator= (const Ragdoll & copy) noexcept = delete;
			Ragdoll & operator= (Ragdoll && copy) noexcept = delete;

			/**
			 * @brief Destructs it: the bodies leave the scene.
			 */
			~Ragdoll ();

			/**
			 * @brief Finds the bodies described for a character, on one of its meshes.
			 * @param character Its node. The meshes may be on nodes that hang from it.
			 * @return std::shared_ptr< const Rig > Null when none has any, or as long as its meshes are loading.
			 */
			[[nodiscard]]
			static std::shared_ptr< const Rig > findRig (Node & character) noexcept;

			/**
			 * @brief Returns what it is doing.
			 * @return State
			 */
			[[nodiscard]]
			State
			state () const noexcept
			{
				return m_state;
			}

			/**
			 * @brief Returns whether the bodies give the pose, in place of the clips.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isPosing () const noexcept
			{
				return m_state != State::Playing && m_state != State::Starting;
			}

			/**
			 * @brief Returns whether the pose is another one than in the last cycle.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasMoved () const noexcept
			{
				return m_hasMoved;
			}

			/**
			 * @brief Returns what its bodies are.
			 * @return const Rig &
			 */
			[[nodiscard]]
			const Rig &
			rig () const noexcept
			{
				return *m_rig;
			}

			/**
			 * @brief Returns where the bodies are in the world, one for each part of the rig.
			 * @return std::span< const Place >
			 */
			[[nodiscard]]
			std::span< const Place >
			places () const noexcept
			{
				return {m_places.data(), m_places.size()};
			}

			/**
			 * @brief Returns the body of a part, to follow it, or to push it.
			 * @param part The part, in the order of the rig: the pelvis is the first one.
			 * @return std::shared_ptr< Node > Null as long as its clips lead it, once it is frozen, and for a part that does not exist.
			 */
			[[nodiscard]]
			std::shared_ptr< Node > body (size_t part) const noexcept;

			/**
			 * @brief Throws it: the whole of it with one speed, that of its weight under what all of its parts receive, and each part a little more or less than the others.
			 * @param blast The explosion. Its fault() is empty.
			 * @return size_t How many bodies were thrown. 0 when it has none, or is out of reach.
			 */
			[[nodiscard]]
			size_t feelBlast (const Physics::Blast & blast) const noexcept;

			/**
			 * @brief Lets an explosion end the clips of a character they still lead: it is thrown in this cycle.
			 * @param character Its node.
			 * @param blast The explosion. Its fault() is empty. Nothing happens when the character is out of its reach, or has bodies already (feelBlast()).
			 */
			void interrupt (const Node & character, const Physics::Blast & blast) noexcept;

			/**
			 * @brief Reads where the bodies are, before the poses are evaluated, and puts the node of the character under them.
			 * @note Called by the scene.
			 * @param character Its node.
			 */
			void follow (Node & character) noexcept;

			/**
			 * @brief Makes the bodies where the parts are, once the pose is evaluated, and lets them fall. As long as its clips lead it, tells first whether they still do.
			 * @note Called by the scene. Nothing happens once it has bodies.
			 * @pre follow() ran in the same cycle.
			 * @param character Its node.
			 */
			void start (Node & character) noexcept;

			/**
			 * @brief Takes the bodies away. The character keeps its pose for good, and what rested on it its place: it is still seen there.
			 */
			void freeze () noexcept;

			/**
			 * @brief Returns the world box of the bodies it had when it was frozen: what rested there falls once the character leaves the scene.
			 * @return const std::optional< Base::Math::Space3D::AACuboid< float > > & Nothing as long as it is not frozen, or when it had no body.
			 */
			[[nodiscard]]
			const std::optional< Base::Math::Space3D::AACuboid< float > > &
			frozenBounds () const noexcept
			{
				return m_frozenBounds;
			}

		private:

			using Places = Base::StaticVector< Place, Rig::MaxParts >;

			/**
			 * @brief Returns whether the clips led it long enough, and counts the cycle.
			 * @param character Its node.
			 * @param places Where its parts are in the pose of the cycle.
			 * @param metresPerUnit How long a unit of the skeleton is.
			 * @return bool
			 */
			[[nodiscard]]
			bool isClipOver (const Node & character, const Places & places, float metresPerUnit) noexcept;

			/**
			 * @brief Returns whether a part is about to enter a wall: it is clear of it, and touches it in this pose or in the next one, if it goes on as it does.
			 * @note One that was in a wall when the clip began (a sword, a shield) does not count, unless its middle is about to go through: beyond, the physics would push it out
			 * on the other side. One whose middle was through already never counts: it is too late for it.
			 * @pre follow() ran in the same cycle, and look() gave the places: both hold one place for each part of the rig.
			 * @param character Its node.
			 * @param places Where its parts are in the pose of the cycle.
			 * @param metresPerUnit How long a unit of the skeleton is.
			 * @return bool
			 */
			[[nodiscard]]
			bool isEnteringWall (const Node & character, const Places & places, float metresPerUnit) noexcept;

			/**
			 * @brief Returns where the parts are in the pose the character has.
			 * @param character Its node.
			 * @param places Receives them.
			 * @return std::optional< float > How long a unit of the skeleton is, in metres. Nothing when the character has no such mesh any more.
			 */
			[[nodiscard]]
			std::optional< float > look (Node & character, Places & places) const noexcept;

			/**
			 * @brief Makes the body of a part, moving as the part did.
			 * @param character The node of the character.
			 * @param part The part.
			 * @param place Where it is now.
			 * @param metresPerUnit How long a unit of the skeleton is.
			 * @return std::shared_ptr< Node > Null when the scene refuses it.
			 */
			[[nodiscard]]
			std::shared_ptr< Node > makeBody (Node & character, size_t part, const Place & place, float metresPerUnit) const noexcept;

			/**
			 * @brief Joins the body of a part to the one it hangs from.
			 * @param body The body.
			 * @param described Its part. Not the first one, which hangs from nothing.
			 * @param metresPerUnit How long a unit of the skeleton is.
			 */
			void joinToParent (Node & body, const Rig::Part & described, float metresPerUnit) const noexcept;

			/**
			 * @brief Puts the node of the character on the ground, under the pelvis.
			 * @param character The node.
			 * @param lowest The height of the lowest of the bodies.
			 */
			void carry (Node & character, float lowest) const noexcept;

			std::shared_ptr< const Rig > m_rig;
			RagdollFall m_fall;
			/** @brief Where the bodies are. Before it has any: where the parts were in the pose of the last cycle. */
			Places m_places;
			/** @brief Owned by the scene graph, one for each part. */
			Base::StaticVector< std::weak_ptr< Node >, Rig::MaxParts > m_bodies;
			/** @brief Where they were when it was frozen. */
			std::optional< Base::Math::Space3D::AACuboid< float > > m_frozenBounds;
			/** @brief The shapes of its parts, as long as its clips lead it. */
			Base::StaticVector< std::unique_ptr< Physics::CollisionModelInterface >, Rig::MaxParts > m_shapes;
			/** @brief The parts that are in a wall since the clip began. */
			std::bitset< Rig::MaxParts > m_inWall;
			/** @brief Among them, those whose middle was through it already. */
			std::bitset< Rig::MaxParts > m_throughWall;
			State m_state;
			bool m_hasMoved{false};
	};
}
