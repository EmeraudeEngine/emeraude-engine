/*
 * src/Scenes/Node.hpp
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
#include "Constants.hpp"
#include "emeraude_config.hpp"
#include "emeraude_export.hpp"

/* STL inclusions. */
#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>

/* Local inclusions for inheritances. */
#include "AbstractEntity.hpp"
#include "Physics/MovableTrait.hpp"
#include "Animations/AnimatableInterface.hpp"

/* Local inclusions for usages. */
#include "Any.hpp"
#include "Constraint/FollowScale.hpp"
#include "Hash/FNV1a.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Matrix.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"
#include "Physics/Physics.hpp"
#include "Tracer.hpp"

/* Forward declarations. */
namespace EmEn::Base
{
	class Variant;
}

namespace EmEn::Scenes
{
	class PhysicsJointSet;
	class Ragdoll;
	class Scene;
	struct RagdollFall;

	namespace Constraint
	{
		class Abstract;
		class Set;
		class Target;
	}
}

namespace EmEn::Physics::Joint
{
	class Abstract;
}

namespace EmEn::Scenes
{
	/**
	 * @class Node
	 * @brief The key element for building the hierarchical scene graph.
	 *
	 * Nodes form a tree structure starting from a single root node. Each node maintains:
	 * - A local coordinate frame (position, rotation, scale) relative to its parent
	 * - A list of child nodes
	 * - Components attached to it (visuals, physics bodies, audio sources, etc.)
	 * - Physics simulation state via MovableTrait
	 *
	 * The root node is special: it has no parent, cannot be moved, and represents the world origin.
	 * All world coordinates are computed by traversing the tree from root to node.
	 *
	 * @par Coordinate System
	 * Uses the engine world convention: right-handed Y-UP (+X right, +Y up, -Z forward), see
	 * docs/coordinate-system.md. Node translates along its local Y through
	 * CartesianFrame::localYAxis(), the orientation-neutral accessor — prefer it to
	 * upwardVector()/downwardVector() for any structural read of the basis.
	 *
	 * @par Observable Notifications
	 * Nodes emit notifications for lifecycle events:
	 * - SubNodeCreating/SubNodeCreated: When a child node is added
	 * - SubNodeDeleting/SubNodeDeleted: When a child node is removed
	 * - NodeCollision: When physics detects a collision (via onHit)
	 *
	 * @par Thread Safety
	 * Most methods are NOT thread-safe. Only discard() is explicitly thread-safe.
	 * Scene graph modifications should happen on the main/logic thread.
	 *
	 * @par Known Limitations
	 * - TransformSpace::World is incomplete for nodes deeper than level 1 (direct children of root)
	 *   in methods: setPosition, setXPosition, setYPosition, setZPosition, move, moveX, moveY, moveZ
	 * - TransformSpace::Parent and TransformSpace::World are not implemented for scaling operations
	 *
	 * @note [OBS][SHARED-OBSERVABLE] This class is observable and uses shared_ptr for self-reference.
	 * @extends std::enable_shared_from_this A node needs to self-replicate its smart pointer.
	 * @extends EmEn::Scenes::AbstractEntity A node is an entity of the 3D world.
	 * @extends EmEn::Physics::MovableTrait A node is a movable entity in the 3D world.
	 * @extends EmEn::Animations::AnimatableInterface A node can be animated by the engine logics.
	 * @see Scene, AbstractEntity, Component::Abstract
	 * @version 0.8.35
	 */
	class EMEN_LEAN_API Node final : public std::enable_shared_from_this< Node >, public AbstractEntity, public Physics::MovableTrait, public Animations::AnimatableInterface
	{
		public:

			/** @brief Class identifier used for runtime type identification. */
			static constexpr auto ClassId{"Node"};

			/**
			 * @enum NotificationCode
			 * @brief Observable notification codes emitted during node lifecycle events.
			 *
			 * Extends AbstractEntity notification codes. Observers can subscribe to these
			 * notifications to react to scene graph changes.
			 */
			enum NotificationCode : std::uint8_t
			{
				SubNodeCreating = AbstractEntity::MaxEnum, ///< Emitted before a child node is created. Data: parent shared_ptr.
				SubNodeCreated,							 ///< Emitted after a child node is created. Data: child shared_ptr.
				SubNodeDeleting,							///< Emitted before a child node is destroyed. Data: child shared_ptr.
				SubNodeDeleted,							 ///< Emitted after a child node is destroyed. Data: parent shared_ptr.
				NodeCollision,							  ///< Emitted when physics detects a collision. Data: impact force (float).
				PhysicsJointBroken,						 ///< Emitted once a physics joint of this node gave way and is gone. Data: its name (std::string).
				/* Enumeration boundary. */
				MaxEnum									 ///< Marks the end of the enumeration range.
			};

			/**
			 * @enum AnimationID
			 * @brief Animation keys for the AnimatableInterface.
			 *
			 * Defines which node properties can be animated by the animation system.
			 * Organized in three coordinate space groups: Local, Parent, and World.
			 * Each group supports position, translation, and rotation animations.
			 */
			enum AnimationID : uint8_t
			{
				LocalCoordinates,	///< Animates the entire local coordinate frame.
				LocalPosition,	   ///< Animates position in local space (absolute).
				LocalXPosition,	  ///< Animates X position in local space.
				LocalYPosition,	  ///< Animates Y position in local space.
				LocalZPosition,	  ///< Animates Z position in local space.
				LocalTranslation,	///< Animates translation in local space (relative).
				LocalXTranslation,   ///< Animates X translation in local space.
				LocalYTranslation,   ///< Animates Y translation in local space.
				LocalZTranslation,   ///< Animates Z translation in local space.
				LocalRotation,	   ///< Sets the orientation in the frame of the parent (a quaternion). Same as ParentRotation.
				LocalXRotation,	  ///< TURNS by this value at every logic cycle, about its own X axis (radians): a speed, not an angle (LocalXAngle).
				LocalYRotation,	  ///< TURNS by this value at every logic cycle, about its own Y axis.
				LocalZRotation,	  ///< TURNS by this value at every logic cycle, about its own Z axis.

				ParentPosition,	  ///< Animates position in parent space (absolute).
				ParentXPosition,	 ///< Animates X position in parent space.
				ParentYPosition,	 ///< Animates Y position in parent space.
				ParentZPosition,	 ///< Animates Z position in parent space.
				ParentTranslation,   ///< Animates translation in parent space (relative).
				ParentXTranslation,  ///< Animates X translation in parent space.
				ParentYTranslation,  ///< Animates Y translation in parent space.
				ParentZTranslation,  ///< Animates Z translation in parent space.
				ParentRotation,	  ///< Sets the orientation in the frame of the parent (a quaternion).
				ParentXRotation,	 ///< TURNS by this value at every logic cycle, about the X axis of the parent.
				ParentYRotation,	 ///< TURNS by this value at every logic cycle, about the Y axis of the parent.
				ParentZRotation,	 ///< TURNS by this value at every logic cycle, about the Z axis of the parent.

				WorldPosition,	   ///< Animates position in world space (absolute).
				WorldXPosition,	  ///< Animates X position in world space.
				WorldYPosition,	  ///< Animates Y position in world space.
				WorldZPosition,	  ///< Animates Z position in world space.
				WorldTranslation,	///< Animates translation in world space (relative).
				WorldXTranslation,   ///< Animates X translation in world space.
				WorldYTranslation,   ///< Animates Y translation in world space.
				WorldZTranslation,   ///< Animates Z translation in world space.
				WorldRotation,	   ///< Sets the orientation in the world (a quaternion).
				WorldXRotation,	  ///< TURNS by this value at every logic cycle, about the X axis of the world.
				WorldYRotation,	  ///< TURNS by this value at every logic cycle, about the Y axis of the world.
				WorldZRotation,	   ///< TURNS by this value at every logic cycle, about the Z axis of the world.
				LocalXAngle,	   ///< Sets the angle about its own X axis, in radians (a float): the axis keeps its direction, any number of turns.
				LocalYAngle,	   ///< Sets the angle about its own Y axis, as LocalXAngle: a door.
				LocalZAngle		   ///< Sets the angle about its own Z axis, as LocalXAngle: the sails of a windmill.
			};

			/**
			 * @brief Reserved name for the root node.
			 *
			 * Child nodes cannot use this name. Attempting to create a child with
			 * this name will fail and return nullptr.
			 */
			static constexpr auto Root{"root"};

			/**
			 * @brief The deepest a node may sit under the root (owner decision 2026-09-30, plan Ave Robustus).
			 * @note Every walk of the graph and the notification climb (a child's notification is relayed hop by hop to
			 * the scene) recurses once per level: an unbounded depth was a stack overflow — reproduced with a dropped
			 * 200 000-level glTF. The deepest real asset measured is 30 levels (349 assets): 256 leaves 8× headroom.
			 * createChild() refuses a node beyond it.
			 */
			static constexpr uint32_t MaxDepth{256};

			/**
			 * @brief Constructs the root node.
			 *
			 * Creates the special root node that serves as the world origin.
			 * The root node has no parent, cannot be moved, and has movement ability
			 * disabled by default.
			 *
			 * @param scene Reference to the scene this node belongs to.
			 * @post The node is marked as root (m_parent is nullptr).
			 * @post Movement ability is disabled.
			 * @see isRoot()
			 */
			explicit
			Node (const Scene & scene) noexcept;

			/**
			 * @brief Constructs a child node.
			 *
			 * Creates a new node as a child of the specified parent. The node inherits
			 * the parent's scene and initializes with the provided local coordinates.
			 *
			 * @param name Unique name for this node within its parent's children. Name is moved.
			 * @param parent Shared pointer to the parent node.
			 * @param sceneTimeMS Scene timestamp at creation, used for lifetime tracking.
			 * @param coordinates Initial local coordinate frame relative to parent. Defaults to origin.
			 * @pre Parent must not be nullptr.
			 * @pre Name must be unique among siblings.
			 * @post The node is added to the parent's observer list.
			 * @see createChild()
			 */
			Node (std::string name, const std::shared_ptr< Node > & parent, uint32_t sceneTimeMS, const Base::Math::CartesianFrame< float > & coordinates = {}) noexcept;

			/**
			 * @brief Copy constructor (deleted).
			 *
			 * Nodes cannot be copied due to their unique scene graph position and
			 * observer relationships.
			 *
			 * @param copy Reference to the node to copy.
			 */
			Node (const Node & copy) noexcept = delete;

			/**
			 * @brief Move constructor (deleted).
			 *
			 * Nodes cannot be moved due to their embedded position in the scene graph
			 * and shared_ptr ownership semantics.
			 *
			 * @param copy Reference to the node to move.
			 */
			Node (Node && copy) noexcept = delete;

			/**
			 * @brief Copy assignment operator (deleted).
			 * @param copy Reference to the node to copy.
			 * @return Node reference.
			 */
			Node & operator= (const Node & copy) noexcept = delete;

			/**
			 * @brief Move assignment operator (deleted).
			 * @param copy Reference to the node to move.
			 * @return Node reference.
			 */
			Node & operator= (Node && copy) noexcept = delete;

			/**
			 * @brief Destructs the node.
			 *
			 * Automatically unregisters from the parent's observer list if this is not
			 * the root node. Child nodes and components are destroyed by their shared_ptr
			 * destructors.
			 *
			 * @post Node is removed from parent's observer list.
			 */
			~Node () noexcept override;

			/**
			 * @copydoc EmEn::Scenes::LocatableInterface::setPosition(const Base::Math::Vector< 3, float > &, Base::Math::TransformSpace)
			 * @note Does nothing if called on root node.
			 * @warning TransformSpace::World is incomplete for nodes deeper than level 1. Currently only works correctly for direct children of root.
			 */
			void setPosition (const Base::Math::Vector< 3, float > & position, Base::Math::TransformSpace transformSpace) noexcept override;

			/**
			 * @copydoc EmEn::Scenes::LocatableInterface::setXPosition(float, Base::Math::TransformSpace)
			 * @note Does nothing if called on root node.
			 * @warning TransformSpace::World is incomplete for nodes deeper than level 1. Currently only works correctly for direct children of root.
			 */
			void setXPosition (float position, Base::Math::TransformSpace transformSpace) noexcept override;

			/**
			 * @copydoc EmEn::Scenes::LocatableInterface::setYPosition(float, Base::Math::TransformSpace)
			 * @note Does nothing if called on root node.
			 * @warning TransformSpace::World is incomplete for nodes deeper than level 1. Currently only works correctly for direct children of root.
			 */
			void setYPosition (float position, Base::Math::TransformSpace transformSpace) noexcept override;

			/**
			 * @copydoc EmEn::Scenes::LocatableInterface::setZPosition(float, Base::Math::TransformSpace)
			 * @note Does nothing if called on root node.
			 * @warning TransformSpace::World is incomplete for nodes deeper than level 1. Currently only works correctly for direct children of root.
			 */
			void setZPosition (float position, Base::Math::TransformSpace transformSpace) noexcept override;

			/**
			 * @copydoc EmEn::Scenes::LocatableInterface::move(const Base::Math::Vector< 3, float > &, Base::Math::TransformSpace)
			 * @note Does nothing if called on root node.
			 * @warning TransformSpace::World is incomplete for nodes deeper than level 1. Currently only works correctly for direct children of root.
			 */
			void move (const Base::Math::Vector< 3, float > & distance, Base::Math::TransformSpace transformSpace) noexcept override;

			/**
			 * @copydoc EmEn::Scenes::LocatableInterface::moveX(float, Base::Math::TransformSpace)
			 * @note Does nothing if called on root node.
			 * @warning TransformSpace::World is incomplete for nodes deeper than level 1. Currently only works correctly for direct children of root.
			 */
			void moveX (float distance, Base::Math::TransformSpace transformSpace) noexcept override;

			/**
			 * @copydoc EmEn::Scenes::LocatableInterface::moveY(float, Base::Math::TransformSpace)
			 * @note Does nothing if called on root node.
			 * @warning TransformSpace::World is incomplete for nodes deeper than level 1. Currently only works correctly for direct children of root.
			 */
			void moveY (float distance, Base::Math::TransformSpace transformSpace) noexcept override;

			/**
			 * @copydoc EmEn::Scenes::LocatableInterface::moveZ(float, Base::Math::TransformSpace)
			 * @note Does nothing if called on root node.
			 * @warning TransformSpace::World is incomplete for nodes deeper than level 1. Currently only works correctly for direct children of root.
			 */
			void moveZ (float distance, Base::Math::TransformSpace transformSpace) noexcept override;

			/**
			 * @copydoc EmEn::Scenes::LocatableInterface::rotate(float, const Base::Math::Vector< 3, float > &, Base::Math::TransformSpace)
			 * @note Does nothing if called on root node.
			 */
			void rotate (float radian, const Base::Math::Vector< 3, float > & axis, Base::Math::TransformSpace transformSpace) noexcept override;

			/**
			 * @copydoc EmEn::Scenes::LocatableInterface::pitch(float, Base::Math::TransformSpace)
			 * @note Does nothing if called on root node.
			 */
			void pitch (float radian, Base::Math::TransformSpace transformSpace) noexcept override;

			/**
			 * @copydoc EmEn::Scenes::LocatableInterface::yaw(float, Base::Math::TransformSpace)
			 * @note Does nothing if called on root node.
			 */
			void yaw (float radian, Base::Math::TransformSpace transformSpace) noexcept override;

			/**
			 * @copydoc EmEn::Scenes::LocatableInterface::roll(float, Base::Math::TransformSpace)
			 * @note Does nothing if called on root node.
			 */
			void roll (float radian, Base::Math::TransformSpace transformSpace) noexcept override;

			/** @copydoc EmEn::Scenes::LocatableInterface::setScalingFactor() */
			void setScalingFactor (const Base::Math::Vector< 3, float > & factor) noexcept override;

			/**
			 * @copydoc EmEn::Scenes::LocatableInterface::scale(const Base::Math::Vector< 3, float > &, Base::Math::TransformSpace)
			 * @note Does nothing if called on root node.
			 * @warning TransformSpace::Parent and TransformSpace::World are not implemented. Only TransformSpace::Local is supported.
			 */
			void scale (const Base::Math::Vector< 3, float > & factor, Base::Math::TransformSpace transformSpace) noexcept override;

			/**
			 * @copydoc EmEn::Scenes::LocatableInterface::scale(float, Base::Math::TransformSpace)
			 * @note Does nothing if called on root node.
			 * @warning TransformSpace::Parent and TransformSpace::World are not implemented. Only TransformSpace::Local is supported.
			 */
			void scale (float factor, Base::Math::TransformSpace transformSpace) noexcept override;

			/**
			 * @copydoc EmEn::Scenes::LocatableInterface::scaleX(float, Base::Math::TransformSpace)
			 * @note Does nothing if called on root node.
			 * @warning TransformSpace::Parent and TransformSpace::World are not implemented. Only TransformSpace::Local is supported.
			 */
			void scaleX (float factor, Base::Math::TransformSpace transformSpace) noexcept override;

			/**
			 * @copydoc EmEn::Scenes::LocatableInterface::scaleY(float, Base::Math::TransformSpace)
			 * @note Does nothing if called on root node.
			 * @warning TransformSpace::Parent and TransformSpace::World are not implemented. Only TransformSpace::Local is supported.
			 */
			void scaleY (float factor, Base::Math::TransformSpace transformSpace) noexcept override;

			/**
			 * @copydoc EmEn::Scenes::LocatableInterface::scaleZ(float, Base::Math::TransformSpace)
			 * @note Does nothing if called on root node.
			 * @warning TransformSpace::Parent and TransformSpace::World are not implemented. Only TransformSpace::Local is supported.
			 */
			void scaleZ (float factor, Base::Math::TransformSpace transformSpace) noexcept override;

			/**
			 * @copydoc EmEn::Scenes::LocatableInterface::lookAt(const Base::Math::Vector< 3, float > &, bool)
			 * @post Calls onLocationDataUpdate() to propagate changes to children and components.
			 */
			void
			lookAt (const Base::Math::Vector< 3, float > & target, bool flipZAxis) noexcept override
			{
				m_logicStateCoordinates.lookAt(target, flipZAxis);

				this->onLocationDataUpdate();
			}

			/**
			 * @copydoc EmEn::Scenes::LocatableInterface::setLocalCoordinates(const Base::Math::CartesianFrame< float > &)
			 * @post Calls onLocationDataUpdate(), like every other mutator: the components and the sub-nodes follow.
			 */
			void
			setLocalCoordinates (const Base::Math::CartesianFrame< float > & coordinates) noexcept override
			{
				m_logicStateCoordinates = coordinates;

				this->onLocationDataUpdate();
			}

			/** @copydoc EmEn::Scenes::LocatableInterface::localCoordinates() const */
			[[nodiscard]]
			const Base::Math::CartesianFrame< float > &
			localCoordinates () const noexcept override
			{
				return m_logicStateCoordinates;
			}

			/** @copydoc EmEn::Scenes::LocatableInterface::localCoordinates() */
			[[nodiscard]]
			Base::Math::CartesianFrame< float > &
			localCoordinates () noexcept override
			{
				return m_logicStateCoordinates;
			}

			/**
			 * @copydoc EmEn::Scenes::LocatableInterface::getWorldCoordinates() const
			 * @note Traverses the scene graph from this node to root to compute world transform.
			 * @note For root node or direct children of root, returns local coordinates directly.
			 */
			[[nodiscard]]
			Base::Math::CartesianFrame< float > getWorldCoordinates () const noexcept override;

			/**
			 * @copydoc EmEn::Scenes::LocatableInterface::isVisibleTo(const Graphics::Frustum &) const
			 * @note The render bounding box decides, else the collision model's box, else the position — the same
			 * order as the extent a frame culls on (AbstractEntity::publishRenderExtent()), read here from the LOGIC
			 * state.
			 */
			[[nodiscard]]
			bool isVisibleTo (const Graphics::Frustum & frustum) const noexcept override;

			/**
			 * @brief Returns the unique identifier for this class.
			 *
			 * Computes a compile-time hash of the ClassId string. Used for runtime
			 * type identification without RTTI.
			 *
			 * @return Unique 64-bit hash identifying the Node class.
			 * @note Thread-safe. Uses static local variable initialized once.
			 * @see classUID(), is()
			 */
			static
			size_t
			getClassUID () noexcept
			{
				return Base::Hash::FNV1a(ClassId);
			}

			/** @copydoc EmEn::Base::ObservableTrait::classUID() const noexcept */
			[[nodiscard]]
			size_t
			classUID () const noexcept override
			{
				return getClassUID();
			}

			/** @copydoc EmEn::Base::ObservableTrait::is() const noexcept */
			[[nodiscard]]
			bool
			is (size_t classUID) const noexcept override
			{
				return classUID == getClassUID();
			}

			/**
			 * @copydoc EmEn::Scenes::AbstractEntity::hasMovableAbility() const noexcept
			 * @return Always true. Nodes always have physics capability.
			 */
			[[nodiscard]]
			bool
			hasMovableAbility () const noexcept override
			{
				return true;
			}

			/**
			 * @copydoc EmEn::Scenes::AbstractEntity::isMoving() const noexcept
			 * @return True if the node has non-zero velocity.
			 */
			[[nodiscard]]
			bool
			isMoving () const noexcept override
			{
				return this->hasVelocity();
			}

			/**
			 * @copydoc EmEn::Scenes::AbstractEntity::onPublishStateForRendering(uint32_t) noexcept
			 * @note Computes world coordinates and stores them in the render state slot (triple buffer, see RenderStateSlotCount).
			 */
			void onPublishStateForRendering (uint32_t writeStateIndex) noexcept override;

			/** @copydoc EmEn::Scenes::AbstractEntity::getWorldCoordinatesStateForRendering(uint32_t) const noexcept */
			[[nodiscard]]
			const Base::Math::CartesianFrame< float > &
			getWorldCoordinatesStateForRendering (uint32_t readStateIndex) const noexcept override
			{
				/* NOTE: a per-instance, per-frame path — @pre readStateIndex < RenderStateSlotCount, checked in Debug only
				 * like the write side (plan Ave Robustus, the two-level rule). */
				if constexpr ( IsDebug )
				{
					if ( readStateIndex >= m_renderStateCoordinates.size() ) [[unlikely]]
					{
						Tracer::error(ClassId, "Index overflow !");

						return m_renderStateCoordinates[0];
					}
				}

				return m_renderStateCoordinates[readStateIndex];
			}

			/**
			 * @copydoc EmEn::Scenes::AbstractEntity::getMovableTrait() noexcept
			 * @return Pointer to this node's MovableTrait interface.
			 */
			[[nodiscard]]
			MovableTrait *
			getMovableTrait () noexcept override
			{
				return this;
			}

			/**
			 * @copydoc EmEn::Scenes::AbstractEntity::getMovableTrait() const noexcept
			 * @return Const pointer to this node's MovableTrait interface.
			 */
			[[nodiscard]]
			const MovableTrait *
			getMovableTrait () const noexcept override
			{
				return this;
			}

			/**
			 * @copydoc EmEn::Physics::MovableTrait::getWorldVelocity() const noexcept
			 * @note Accumulates velocities from this node and all parent nodes up to root.
			 */
			[[nodiscard]]
			Base::Math::Vector< 3, float > getWorldVelocity () const noexcept override;

			/**
			 * @copydoc EmEn::Physics::MovableTrait::getWorldCenterOfMass() const noexcept
			 * @return World origin if called on root node.
			 */
			[[nodiscard]]
			Base::Math::Vector< 3, float > getWorldCenterOfMass () const noexcept override;

			/**
			 * @copydoc EmEn::Physics::MovableTrait::getBodyPhysicalProperties() const noexcept
			 */
			[[nodiscard]]
			const Physics::BodyPhysicalProperties &
			getBodyPhysicalProperties () const noexcept override
			{
				/* NOTE: Returns the physical object properties from the abstract entity. */
				return this->bodyPhysicalProperties();
			}

			/**
			 * @copydoc EmEn::Physics::MovableTrait::onCollision() noexcept
			 * @post Emits NodeCollision notification with impact force as data.
			 */
			void
			onCollision (float impactForce) noexcept override
			{
				this->notify(NodeCollision, impactForce);
			}

			/**
			 * @copydoc EmEn::Physics::MovableTrait::onImpulse() noexcept
			 * @post Resumes physics simulation for this node.
			 */
			void
			onImpulse () noexcept override
			{
				this->pauseSimulation(false);
			}

			/**
			 * @brief Makes this node follow a joint of a skinned entity: a sword a hand, a lamp a helmet.
			 *
			 * From then on the skeleton gives the node its place, at every logic cycle, once the poses are evaluated: whatever it
			 * carries (visuals, lights, sounds, other nodes) is drawn with the pose of the same cycle. It keeps its place in the
			 * scene graph, and may have nothing in common with the body there. While it is held, it is not a body the physics moves
			 * and it is not solid; setCollidable(true) after this call makes it so: it then pushes what it touches.
			 *
			 * @note LOGIC thread, or the thread that builds the scene.
			 * @note A node that follows a joint already leaves it for this one: from a hand to the other, or to another character.
			 * @note While the mesh of the body is still loading, the node waits where it is.
			 * @note Unreal Engine 5: AttachToComponent() to a socket. Unity: a child of the bone.
			 * @param body The entity whose visual is skinned, a node or a static one.
			 * @param jointName The name of the joint: Animations::SkeletalAnimator::jointNames().
			 * @param offset The frame of this node in the one of the joint, the scale left out for FollowScale::Own. Default the joint.
			 * @param scaling Default FollowScale::Own: the node keeps its size and the offset is in metres.
			 * @return bool False, with an error traced, and nothing changes: the root node, no body, no name, a skeleton without that
			 * joint, an offset that is not finite, a body whose place depends on this node.
			 */
			bool attachToJoint (const std::shared_ptr< AbstractEntity > & body, const std::string & jointName, const Base::Math::CartesianFrame< float > & offset = {}, Constraint::FollowScale scaling = Constraint::FollowScale::Own) noexcept;

			/**
			 * @brief Makes this node follow a joint given by its index in the skeleton: the names of a file may be missing, or used twice.
			 * @param body The entity whose visual is skinned, a node or a static one.
			 * @param jointIndex The index of the joint.
			 * @param offset The frame of this node in the one of the joint.
			 * @param scaling The size it takes.
			 * @return bool As above.
			 */
			bool attachToJoint (const std::shared_ptr< AbstractEntity > & body, size_t jointIndex, const Base::Math::CartesianFrame< float > & offset, Constraint::FollowScale scaling) noexcept;

			/**
			 * @brief Lets this node go from the joint it follows: it stays where the joint would have taken it in this cycle, and it
			 * keeps the velocity the joint gave it.
			 *
			 * It is again a body the physics moves, and solid, as far as it was before: a node with a mass and a collision shape
			 * falls and rolls on. The velocity is the one of the last logic cycle, at its centre of mass.
			 *
			 * @note LOGIC thread. A node that follows nothing is left alone.
			 * @note A node that hangs from what the body hangs from (an object of the character's file) goes under the root, or it would
			 * go on following the character. It takes another name there if its own is used.
			 * @note It happens by itself when the body is destroyed.
			 */
			void detachFromJoint () noexcept;

			/**
			 * @brief Returns whether this node follows a joint: attachToJoint().
			 * @return bool
			 */
			[[nodiscard]]
			bool isAttachedToJoint () const noexcept;

			/**
			 * @brief Gives this node a constraint: something else of the scene gives it its place, its orientation, or a part of them.
			 *
			 * The constraints of a node apply in the order they were given, each one from the place the one before it gives, at every logic cycle, once
			 * the poses are evaluated and in the right order between the nodes. The node keeps its own place, which the application and the animations go on
			 * moving: it takes it back as the weight of its constraints goes to 0.
			 *
			 * What gives the position carries the node, as attachToJoint(), which is one of them: it is no body the physics moves any more, nor solid.
			 *
			 * @note LOGIC thread, or the thread that builds the scene.
			 * @note One that has the name of another takes its place in the order, from where the node is.
			 * @note It leaves by itself once everything it refers to is gone.
			 * @note Unity: the constraint components, which no weight brings back without a rest pose, and whose loops are not refused.
			 * @param constraint The constraint [std::move]: Constraint::Follow, Constraint::Aim, Constraint::CopyAngle.
			 * @return bool False, with an error that tells why, and nothing changes: the root node, a target that depends on this node (the error names
			 * the objects in between), a target of another scene, a joint that does not exist, a setting that means nothing, more than
			 * Constraint::Set::MaxConstraints.
			 */
			bool constrain (std::unique_ptr< Constraint::Abstract > constraint) noexcept;

			/**
			 * @brief Takes a constraint away. The node stays where it is; nothing carrying it any more, it keeps its velocity, as detachFromJoint().
			 * @note LOGIC thread. For the node to go back to its own place: send the weight of the constraint to 0 first.
			 * @param name The name of the constraint.
			 * @return bool False when there is none.
			 */
			bool releaseConstraint (const std::string & name) noexcept;

			/**
			 * @brief Returns a constraint of this node, to change its weight or its targets.
			 * @note LOGIC thread. Never kept: the constraint may leave at the next cycle.
			 * @param name The name of the constraint.
			 * @return Constraint::Abstract * Null when there is none.
			 */
			[[nodiscard]]
			Constraint::Abstract * constraint (const std::string & name) const noexcept;

			/**
			 * @brief Returns the constraints of this node.
			 * @note LOGIC thread.
			 * @return Constraint::Set * Null when it never had one. It may be empty.
			 */
			[[nodiscard]]
			Constraint::Set *
			constraints () const noexcept
			{
				return m_constraints.get();
			}

			/**
			 * @brief Puts this node where its constraints want it, at the end of a logic cycle: Constraint::Solver.
			 * @note LOGIC thread.
			 * @param seconds The time elapsed since the last time.
			 */
			void solveConstraints (float seconds) noexcept;

			/**
			 * @brief Joins this node to something else by a joint of the physics: a door to its frame, a link of a chain to the next one.
			 *
			 * It is made where the two are now: there its angles, or its length, are 0. Both stay bodies of their own, which the physics moves; at least
			 * one has to be, the other may be a static entity, a platform something else moves, or the world. From then on they do not collide
			 * with each other, unless the joint says so.
			 *
			 * @note LOGIC thread, or the thread that builds the scene.
			 * @note One that has the name of another takes its place.
			 * @note It leaves by itself once one of the two is gone, or once it gives way: PhysicsJointBroken is then emitted.
			 * @note A body has a collision shape and is collidable: a joint waits for one of its two sides to be one.
			 * @param joint The joint [std::move]: Physics::Joint::Hinge, Slider, Ball, Fixed.
			 * @param other What it is joined to. Null: the world.
			 * @return bool False, with an error that tells why, and nothing changes: the root node, a setting that means nothing, something of
			 * another scene, two things the physics never moves, one that hangs from the other in the scene graph, more than
			 * PhysicsJointSet::MaxJoints.
			 */
			bool join (std::unique_ptr< Physics::Joint::Abstract > joint, const std::shared_ptr< AbstractEntity > & other = nullptr) noexcept;

			/**
			 * @brief Takes a physics joint away: the two bodies go on from there.
			 * @note LOGIC thread.
			 * @param name The name of the joint.
			 * @return bool False when there is none.
			 */
			bool releasePhysicsJoint (const std::string & name) noexcept;

			/**
			 * @brief Tells whether this node and something else go through each other, though no joint holds them: two parts of one body.
			 * @note LOGIC thread, or the thread that builds the scene.
			 * @note Forgotten by itself once one of the two is gone.
			 * @note Unity: Physics.IgnoreCollision(). Unreal Engine 5: the pairs a Physics Asset disables.
			 * @param other The other one. Told once, from either side.
			 * @param isPassed Whether they do.
			 * @return bool False, with an error that tells why, and nothing changes: no other, the root node, itself, something of another scene.
			 */
			bool setPassingThrough (const std::shared_ptr< AbstractEntity > & other, bool isPassed) noexcept;

			/**
			 * @brief Leaves the character of this node to the physics: it falls from the pose and with the speed it has, and its clips are heard no more. At once, or while
			 * the clip of its death plays (RagdollFall::clipCycles).
			 *
			 * Its skeleton file says which parts of it are bodies, their weights and how far they turn (Animations::SkeletonDescriptionResource), their sizes
			 * are measured on its meshes (Animations::RagdollResource). From then on the node is no obstacle any more, and it follows its bodies. They take part in the
			 * physics of the scene, the living characters excepted, who walk through them.
			 *
			 * @note LOGIC thread. For good: nothing makes it stand up.
			 * @note The scene keeps the bodies of a bounded number of characters (setting `Core/Physics/MaxRagdolls`): beyond it, those that have been lying the longest keep their pose
			 * and lose their bodies.
			 * @param fall How it falls.
			 * @return bool False, with an error that tells why, and nothing changes: the root node, no mesh with described bodies, or still loading, one that already fell, a weight or a blast that
			 * means nothing.
			 */
			bool letFall (const RagdollFall & fall) noexcept;

			/**
			 * @brief Returns the bodies of the character, once it was left to fall.
			 * @note LOGIC thread.
			 * @return Ragdoll * Null when it was not.
			 */
			[[nodiscard]]
			Ragdoll *
			ragdoll () const noexcept
			{
				return m_ragdoll.get();
			}

			/**
			 * @brief Returns a physics joint of this node, to change its motor, its limits.
			 * @note LOGIC thread. Never kept: the joint may leave at the next cycle.
			 * @param name The name of the joint.
			 * @return Physics::Joint::Abstract * Null when there is none.
			 */
			[[nodiscard]]
			Physics::Joint::Abstract * physicsJoint (const std::string & name) const noexcept;

			/**
			 * @brief Returns the physics joints this node owns.
			 * @note LOGIC thread.
			 * @return const std::shared_ptr< PhysicsJointSet > & Null when it never had one. It may be empty.
			 */
			[[nodiscard]]
			const std::shared_ptr< PhysicsJointSet > &
			physicsJoints () const noexcept
			{
				return m_physicsJoints;
			}

			/**
			 * @brief Takes away a physics joint that gave way, and tells it.
			 * @note Called by the scene, once the physics step is over.
			 * @note Nothing happens when it left meanwhile, or when another one took its name.
			 * @param joint The joint. The caller keeps it alive.
			 */
			void breakPhysicsJoint (const Physics::Joint::Abstract & joint) noexcept;

			/**
			 * @brief Returns the level of this node under the root (the root is 0, its children 1, …).
			 * @note Bounded by MaxDepth: createChild() refuses deeper.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			depth () const noexcept
			{
				return m_depth;
			}

			/**
			 * @brief Returns whether this node is the root of the scene graph.
			 *
			 * The root node has no parent (m_parent is expired weak_ptr) and represents
			 * the world origin.
			 *
			 * @return True if this is the root node, false otherwise.
			 * @see getRoot(), parent()
			 */
			[[nodiscard]]
			bool
			isRoot () const noexcept
			{
				return m_parent.expired();
			}

			/**
			 * @brief Returns whether this node has any children.
			 * @return True if the node has no children, false otherwise.
			 * @see children()
			 */
			[[nodiscard]]
			bool
			isLeaf () const noexcept
			{
				return m_children.empty();
			}

			/**
			 * @brief Computes the depth of this node in the scene graph.
			 *
			 * Traverses from this node to root counting levels.
			 * Root node has depth 0, direct children have depth 1, etc.
			 *
			 * @return Depth level. Root returns 0.
			 */
			[[nodiscard]]
			size_t getDepth () const noexcept;

			/**
			 * @brief Returns the parent node.
			 * @return Shared pointer to parent, or nullptr if this is the root node.
			 * @warning Check for nullptr before dereferencing.
			 * @see isRoot()
			 */
			[[nodiscard]]
			std::shared_ptr< Node >
			parent () noexcept
			{
				return m_parent.lock();
			}

			/**
			 * @brief Returns the parent node (const version).
			 * @return Const shared pointer to parent, or nullptr if this is the root node.
			 * @warning Check for nullptr before dereferencing.
			 * @see isRoot()
			 */
			[[nodiscard]]
			std::shared_ptr< const Node >
			parent () const noexcept
			{
				return m_parent.lock();
			}

			/**
			 * @brief Returns the map of child nodes indexed by name.
			 * @return Const reference to the children map.
			 * @note Uses heterogeneous lookup (std::less<>) for efficient string_view searches.
			 * @see createChild(), destroyChild()
			 */
			[[nodiscard]]
			const std::map< std::string, std::shared_ptr< Node >, std::less<> > &
			children () const noexcept
			{
				return m_children;
			}

			/**
			 * @brief Returns the map of child nodes indexed by name (mutable version).
			 * @return Reference to the children map.
			 * @note Uses heterogeneous lookup (std::less<>) for efficient string_view searches.
			 * @see createChild(), destroyChild()
			 */
			[[nodiscard]]
			std::map< std::string, std::shared_ptr< Node >, std::less<> > &
			children () noexcept
			{
				return m_children;
			}

			/**
			 * @brief Traverses to the root node of the scene graph.
			 *
			 * Walks up the parent chain until reaching the root. If called on root,
			 * returns itself.
			 *
			 * @return Shared pointer to the root node.
			 * @post Result is never nullptr.
			 */
			[[nodiscard]]
			std::shared_ptr< Node > getRoot () noexcept;

			/**
			 * @brief Traverses to the root node of the scene graph (const version).
			 * @return Const shared pointer to the root node.
			 * @post Result is never nullptr.
			 */
			[[nodiscard]]
			std::shared_ptr< const Node > getRoot () const noexcept;

			/**
			 * @brief Creates a child node with specified coordinates.
			 *
			 * Creates a new node as a child of this node. The new node inherits the scene
			 * and starts observing this parent. Notifies observers with SubNodeCreating
			 * before creation and SubNodeCreated after.
			 *
			 * @param name Unique name for the child (must not be "root" or already exist at this level).
			 * @param coordinates Initial local coordinates relative to this node.
			 * @param sceneTimeMS Scene timestamp for creation (affects lifetime tracking). Default 0.
			 * @return The created node, or nullptr if name is "root" or already exists.
			 * @note Emits SubNodeCreating and SubNodeCreated notifications.
			 * @warning The name "root" is reserved and will cause this method to fail.
			 * @see destroyChild(), findChild()
			 */
			[[nodiscard]]
			std::shared_ptr< Node > createChild (const std::string & name, const Base::Math::CartesianFrame< float > & coordinates, uint32_t sceneTimeMS = 0) noexcept;

			/**
			 * @brief Creates a child node at the origin with default timestamp.
			 *
			 * Convenience overload that creates a child with identity coordinates
			 * and zero timestamp.
			 *
			 * @param name Unique name for the child.
			 * @return Shared pointer to created node, or nullptr if name is invalid or already exists.
			 * @see createChild(const std::string&, const Base::Math::CartesianFrame<float>&, uint32_t)
			 */
			[[nodiscard]]
			std::shared_ptr< Node >
			createChild (const std::string & name) noexcept
			{
				return this->createChild(name, Base::Math::CartesianFrame(), 0);
			}

			/**
			 * @brief Searches for a child node by name.
			 *
			 * Performs a map lookup in the children collection. Only searches direct
			 * children, not descendants.
			 *
			 * @param name Name of the child to find.
			 * @return Shared pointer to the child if found, nullptr otherwise.
			 * @note Uses heterogeneous lookup, so string_view can be passed efficiently.
			 * @see createChild(), children()
			 */
			[[nodiscard]]
			std::shared_ptr< Node > findChild (const std::string & name) const noexcept;

			/**
			 * @brief Removes and destroys a child node by name.
			 *
			 * Same teardown as trimTree() applies to a discarded node: emits SubNodeDeleting
			 * with the child, tears the subtree down with destroyTree() (every descendant
			 * announces its own removal and runs clearComponents()), removes the child from
			 * the children map, then emits SubNodeDeleted. The scene erases each announced
			 * node from its physics octree on SubNodeDeleting.
			 *
			 * @warning Never reduce this to a bare map erase: the physics octree holds the subtree, and the
			 * registries hold its components (until 2026-09-26, a removed node stayed drawn and traced for the
			 * rest of the session).
			 * @param name Name of the child to destroy.
			 * @return True if the child existed and was removed, false if not found.
			 * @post If true, the child is no longer in the children map.
			 * @note For deferred destruction, use discard() on the child instead.
			 * @see discard(), destroyChildren(), trimTree()
			 */
			bool destroyChild (const std::string & name) noexcept;

			/**
			 * @brief Immediately removes all child nodes, tearing down each subtree.
			 *
			 * Recurses into every child with destroyTree() BEFORE clearing the map, so
			 * each descendant runs clearComponents() and emits its component
			 * *Destroyed notifications (PointLightDestroyed, CameraDestroyed, ...).
			 * This is mandatory: registries that hold a shared_ptr to a component
			 * (e.g. LightSet, AVConsoleManager) only release it on that notification.
			 * Relying on the destructors alone would leak those components as zombies
			 * whose m_parentEntity dangles after the node is freed — a use-after-free
			 * read from the rendering thread (LightSet::updateVideoMemory).
			 *
			 * Each child is announced with SubNodeDeleting BEFORE its teardown, so every
			 * descendant — not only the top of a removed subtree — leaves the scene's
			 * physics octree. The ancestors relay a child's notification only while it is still
			 * in their children map, which is why the map is cleared last. Emits one
			 * SubNodeDeleted once the map is empty (nothing when there was no child).
			 *
			 * @post children() returns an empty map.
			 * @see destroyTree(), destroyChild()
			 */
			void destroyChildren () noexcept;

			/**
			 * @brief Returns how long this node has existed.
			 *
			 * Lifetime is accumulated during logic updates (onProcessLogics).
			 * Incremented by WorldPhysicsUpdateCycleDurationUS each cycle.
			 *
			 * @return Lifetime in microseconds since creation.
			 * @see onProcessLogics()
			 */
			[[nodiscard]]
			uint64_t
			lifeTime () const noexcept
			{
				return m_lifetime;
			}

			/**
			 * @brief Marks this node for deferred destruction.
			 *
			 * The node will be destroyed during the next trimTree() call, typically
			 * at the end of the logic cycle. This allows safe removal during iteration.
			 *
			 * @note Logic thread only (the thread of trimTree()): it sets a bit of the node's flag set, which is not atomic.
			 * Documented "thread-safe, any thread" until 2026-10-17; every caller (the actors) runs on the logic thread.
			 * @warning Cannot discard the root node (will log error and do nothing).
			 * @see trimTree(), isDiscardable()
			 */
			void discard () noexcept;

			/**
			 * @brief Returns whether the Node will be destroyed in the next cycle processLogics.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isDiscardable () const noexcept
			{
				return this->isFlagEnabled(IsDiscardable);
			}

			/**
			 * @brief Directly removes all sub nodes below this node.
			 */
			void destroyTree () noexcept;

			/**
			 * @brief Recursively removes all nodes marked for destruction.
			 *
			 * Traverses the subtree depth-first and removes any node where isDiscardable()
			 * returns true. For each removed node, emits SubNodeDeleting before removal
			 * and SubNodeDeleted after. Also calls destroyTree() on discarded nodes.
			 *
			 * @note Called automatically by Scene at the end of each logic cycle.
			 * @see discard(), isDiscardable(), destroyTree()
			 */
			void trimTree () noexcept;

			/**
			 * @brief Applies a forward force to accelerate the node.
			 *
			 * Convenience method that adds a force along the node's forward vector
			 * (local Z axis, negative direction). Uses world coordinates for physics.
			 *
			 * @param power Force magnitude. Positive moves forward, negative moves backward.
			 * @note Does nothing on root node.
			 * @see MovableTrait::addForce()
			 */
			void accelerate (float power) noexcept;

			/**
			 * @brief Computes the Euclidean distance between two nodes in world space.
			 * @param nodeA First node.
			 * @param nodeB Second node.
			 * @return Distance in world units. Returns 0 if both references point to the same node.
			 */
			[[nodiscard]]
			static
			float
			getDistance (const Node & nodeA, const Node & nodeB) noexcept
			{
				if ( &nodeA == &nodeB )
				{
					return 0.0F;
				}

				return Base::Math::Vector< 3, float >::distance(nodeA.getWorldCoordinates().position(), nodeB.getWorldCoordinates().position());
			}

		private:

			/** @copydoc EmEn::Physics::MovableTrait::getWorldPosition() */
			[[nodiscard]]
			Base::Math::Vector< 3, float >
			getWorldPosition () const noexcept override
			{
				return this->getWorldCoordinates().position();
			}

			/**
			 * @copydoc EmEn::Physics::MovableTrait::moveFromPhysics()
			 * @note Called by physics engine to update node position based on simulation.
			 * @note If simulation was paused and movement is below threshold, stays paused.
			 */
			void
			moveFromPhysics (const Base::Math::Vector< 3, float > & positionDelta) noexcept override
			{
				const bool wasSimulationPaused = this->isSimulationPaused();

				this->move(positionDelta, Base::Math::TransformSpace::World);

				/* If simulation was paused and movement is not significant
				 * and the entity is not spinning, stay paused. */
				if ( wasSimulationPaused && positionDelta.length() < Physics::SI::centimeters(2.0F) && !this->isSpinning() )
				{
					this->pauseSimulation(true);
				}
			}

			/**
			 * @copydoc EmEn::Physics::MovableTrait::rotateFromPhysics()
			 * @note The axis is a WORLD direction (the solver's angular velocity); the node turns about its own origin.
			 * ⚠️ It was applied as a LOCAL axis until 2026-10-01, so an already rotated body spun about the wrong axis —
			 * proven by collision-debug's BenchSpinner (docs/physics-overhaul.md § 6). The world axis is now expressed in
			 * the node's local frame (the inverse of its world rotation) before the local rotation.
			 */
			void
			rotateFromPhysics (float radianAngle, const Base::Math::Vector< 3, float > & worldDirection) noexcept override
			{
				auto toLocal = this->getWorldCoordinates().getRotationMatrix3();

				toLocal.transpose();

				this->rotate(radianAngle, toLocal * worldDirection, Base::Math::TransformSpace::Local);
			}

			/**
			 * @copydoc EmEn::Scenes::AbstractEntity::onUnhandledNotification()
			 * @note Handles notifications from child nodes, components, and physical properties.
			 */
			bool onUnhandledNotification (const ObservableTrait * observable, int notificationCode, const Base::Any & data) noexcept override;

			/**
			 * @copydoc EmEn::Animations::AnimatableInterface::playAnimation()
			 * @note Supports all AnimationID values for transforming node coordinates.
			 */
			bool playAnimation (uint8_t animationID, const Base::Variant & value, size_t cycle) noexcept override;

			/**
			 * @copydoc EmEn::Scenes::AbstractEntity::onLocationDataUpdate()
			 * @note Propagates location changes to all components and child nodes recursively.
			 * @post Resumes physics simulation (pauseSimulation(false)).
			 */
			void onLocationDataUpdate () noexcept override;

			/**
			 * @copydoc EmEn::Scenes::AbstractEntity::onProcessLogics()
			 * @note Updates animations, increments lifetime, applies scene modifiers, and runs physics simulation.
			 */
			bool onProcessLogics (const Scene & scene) noexcept override;

			/**
			 * @copydoc EmEn::Scenes::AbstractEntity::onContentModified()
			 * @note Emits EntityContentModified notification.
			 */
			void onContentModified () noexcept override;

			/** @brief The name of the constraint of attachToJoint(). */
			static constexpr auto JointConstraint{"Joint"};

			/**
			 * @brief Makes this node follow a joint: the two attachToJoint().
			 * @param joint The joint.
			 * @param scaling The size it takes.
			 * @return bool
			 */
			bool followJoint (const Constraint::Target & joint, Constraint::FollowScale scaling) noexcept;

			/**
			 * @brief Returns why this node cannot have a constraint.
			 * @param constraint The constraint. Its joints are looked for.
			 * @return std::string Empty when it can.
			 */
			[[nodiscard]]
			std::string refusalOf (Constraint::Abstract & constraint) const noexcept;

			/**
			 * @brief Returns why this node cannot be joined to something.
			 * @param joint The joint.
			 * @param other What it would be joined to. Null: the world.
			 * @return std::string Empty when it can.
			 */
			[[nodiscard]]
			std::string refusalOf (const Physics::Joint::Abstract & joint, const std::shared_ptr< AbstractEntity > & other) const noexcept;

			/**
			 * @brief Returns how the place of an entity depends on the one of this node, by the scene graph or by the constraints.
			 * @param entity The entity.
			 * @return std::string The names of the objects, from the entity to this node, the shortest way. Empty when it does not depend on it.
			 */
			[[nodiscard]]
			std::string dependencyOf (const std::shared_ptr< const AbstractEntity > & entity) const noexcept;

			/**
			 * @brief Lets this node go from what carried it: it goes on from there, with its velocity.
			 * @param isBranchShared Whether it would go on moving with what carried it: it then goes under the root.
			 */
			void letGo (bool isBranchShared) noexcept;

			/**
			 * @brief Takes away the constraints whose targets are all gone.
			 */
			void releaseOrphanConstraints () noexcept;

			/**
			 * @brief Returns the node right under the root this one hangs from, itself when it is that one.
			 * @pre This is not the root.
			 * @return const Node *
			 */
			[[nodiscard]]
			const Node * branch () const noexcept;

			/**
			 * @brief Moves this node under the root of the scene graph, with everything under it, without moving it in the world.
			 * @note Nothing is notified: for the scene the same entities are there.
			 */
			void moveUnderRoot () noexcept;

			/**
			 * @brief Moves this node to a place given in the world.
			 * @param worldPlace The frame, its scale included.
			 */
			void setWorldCoordinates (const Base::Math::CartesianFrame< float > & worldPlace) noexcept;

			/**
			 * @brief Returns what this node shares with the physics of the scene, made the first time.
			 * @return PhysicsJointSet &
			 */
			[[nodiscard]]
			PhysicsJointSet & ownPhysicsJoints () noexcept;

			/**
			 * @brief Sets the orientation in the frame of the parent. The position and the scale stay.
			 * @param orientation The orientation. Nothing: the animation gave none.
			 * @return bool False when there is none.
			 */
			bool setLocalOrientation (const std::optional< Base::Math::Quaternion< float > > & orientation) noexcept;

			/**
			 * @brief Sets the angle about one of its own axes. The axis keeps its direction, however long it turns.
			 * @param axis The own axis: Base::Math::X, Y or Z.
			 * @param value The value of the animation.
			 * @return bool False when the value is no angle.
			 */
			bool setLocalAngle (size_t axis, const Base::Variant & value) noexcept;

			static constexpr auto IsDiscardable{NextFlag + 0UL};

			std::weak_ptr< Node > m_parent;
			std::map< std::string, std::shared_ptr< Node >, std::less<> > m_children;
			Base::Math::CartesianFrame< float > m_logicStateCoordinates;
			std::array< Base::Math::CartesianFrame< float >, RenderStateSlotCount > m_renderStateCoordinates{};
			uint64_t m_lifetimeCycles{0}; /**< Logic cycles since creation: the clock of m_lifetime. */
			uint64_t m_lifetime{0}; /**< Microseconds since creation, DERIVED from m_lifetimeCycles. */
			/** @brief What gives this node its place, null when it never had a constraint (logic thread only). */
			std::unique_ptr< Constraint::Set > m_constraints;
			/** @brief The physics joints it owns, null when it never had one (logic thread only). */
			std::shared_ptr< PhysicsJointSet > m_physicsJoints;
			/** @brief Its bodies once it was left to fall, null before (logic thread only). */
			std::unique_ptr< Ragdoll > m_ragdoll;
			/** @brief The level under the root (the root is 0). Only moveUnderRoot() changes it: it can only get lower. */
			uint32_t m_depth{0};
			/** @brief isMovable() before something carried the node. */
			bool m_wasMovable{false};
	};
}
