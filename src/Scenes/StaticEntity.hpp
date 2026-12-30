/*
 * src/Scenes/StaticEntity.hpp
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
#include "Constants.hpp"

/* Project configuration. */
#include "emeraude_config.hpp"

/* STL inclusions. */
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>

/* Local inclusions for inheritances. */
#include "AbstractEntity.hpp"
#include "Animations/AnimatableInterface.hpp"

/* Local inclusions for usages. */
#include "Graphics/Frustum.hpp"
#include "Hash/FNV1a.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Matrix.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Space3D/AACuboid.hpp"
#include "Math/Vector.hpp"
#include "Physics/CollisionModelInterface.hpp"
#include "Scenes/DrawTable.hpp"
#include "Tracer.hpp"

/* Forward declarations. */
namespace EmEn::Base
{
	class Variant;
}

namespace EmEn::Scenes
{
	class Scene;
}

namespace EmEn::Scenes
{
	/**
	 * @class StaticEntity
	 * @brief Represents a static (non-movable) entity in the scene that can be transformed but has no physics simulation.
	 *
	 * A StaticEntity is designed for scene objects that need spatial positioning and orientation but do not require
	 * physics simulation or hierarchical parent-child relationships. These entities are ideal for static scenery,
	 * decorations, landmarks, and other non-interactive environmental elements.
	 *
	 * Key characteristics:
	 * - No physics simulation (hasMovableAbility() returns false)
	 * - No hierarchical children support (unlike Node class)
	 * - Can be transformed (position, rotation, scale)
	 * - Supports animation through AnimatableInterface
	 * - Maintains separate logic and render state coordinates for thread-safe rendering
	 * - Optimized for objects that never move via physics
	 *
	 * Use cases:
	 * - Static environment geometry (buildings, terrain features, rocks)
	 * - Decorative elements (statues, signs, vegetation)
	 * - Non-interactive scenery elements
	 * - Objects that can be animated but don't require physics
	 *
	 * @extends std::enable_shared_from_this A static entity needs to self-replicate its smart pointer.
	 * @extends EmEn::Scenes::AbstractEntity A static entity is an entity of the 3D world.
	 * @extends EmEn::Animations::AnimatableInterface This class can be animated by the engine logics.
	 *
	 * @see Node For entities that support hierarchical parent-child relationships
	 * @see AbstractEntity For the base entity interface
	 *
	 * @version 0.8.35
	 */
	class EMEN_API StaticEntity final : public std::enable_shared_from_this< StaticEntity >, public AbstractEntity, public Animations::AnimatableInterface
	{
		public:

			/** @brief Class identifier string for debugging and type identification. */
			static constexpr auto ClassId{"StaticEntity"};

			/**
			 * @enum AnimationID
			 * @brief Animation channel identifiers for the AnimatableInterface.
			 *
			 * These identifiers specify which property of the static entity should be animated.
			 * Supports both local and world space transformations for position, translation, and rotation.
			 *
			 * @see EmEn::Animations::AnimatableInterface
			 */
			enum EMEN_API AnimationID : uint8_t
			{
				LocalCoordinates,	 ///< Full local coordinate frame
				LocalPosition,		///< Local space position (3D vector)
				LocalXPosition,	   ///< Local space X-axis position
				LocalYPosition,	   ///< Local space Y-axis position
				LocalZPosition,	   ///< Local space Z-axis position
				LocalTranslation,	 ///< Local space translation offset (3D vector)
				LocalXTranslation,	///< Local space X-axis translation
				LocalYTranslation,	///< Local space Y-axis translation
				LocalZTranslation,	///< Local space Z-axis translation
				LocalRotation,		///< Sets the orientation (a quaternion). Same as WorldRotation: a static entity has no parent.
				LocalXRotation,	   ///< TURNS by this value at every logic cycle, about its own X axis (radians): a speed, not an angle (LocalXAngle).
				LocalYRotation,	   ///< TURNS by this value at every logic cycle, about its own Y axis.
				LocalZRotation,	   ///< TURNS by this value at every logic cycle, about its own Z axis.

				WorldPosition,		///< World space position (3D vector)
				WorldXPosition,	   ///< World space X-axis position
				WorldYPosition,	   ///< World space Y-axis position
				WorldZPosition,	   ///< World space Z-axis position
				WorldTranslation,	 ///< World space translation offset (3D vector)
				WorldXTranslation,	///< World space X-axis translation
				WorldYTranslation,	///< World space Y-axis translation
				WorldZTranslation,	///< World space Z-axis translation
				WorldRotation,		///< Sets the orientation in the world (a quaternion).
				WorldXRotation,	   ///< TURNS by this value at every logic cycle, about the X axis of the world.
				WorldYRotation,	   ///< TURNS by this value at every logic cycle, about the Y axis of the world.
				WorldZRotation,		///< TURNS by this value at every logic cycle, about the Z axis of the world.
				LocalXAngle,		///< Sets the angle about its own X axis, in radians (a float): the axis keeps its direction, any number of turns.
				LocalYAngle,		///< Sets the angle about its own Y axis, as LocalXAngle: a door.
				LocalZAngle			///< Sets the angle about its own Z axis, as LocalXAngle: the sails of a windmill.
			};

			/**
			 * @brief Constructs a static entity.
			 *
			 * Creates a new static entity at the specified coordinates within the scene.
			 * The entity is initialized with separate logic and render state coordinate systems
			 * to support thread-safe rendering.
			 *
			 * @param scene A reference to the scene this entity belongs to.
			 * @param name A reference to a string to name the entity in the scene.
			 * @param sceneTimeMS The scene current time in milliseconds.
			 * @param coordinates The initial local coordinate frame of the static entity. Defaults to origin.
			 */
			StaticEntity (const Scene & scene, const std::string & name, uint32_t sceneTimeMS, const Base::Math::CartesianFrame< float > & coordinates = {}) noexcept
				: AbstractEntity{scene, name, sceneTimeMS},
				m_logicStateCoordinates{coordinates}
			{

			}

			/**
			 * @brief Copy constructor (deleted).
			 *
			 * StaticEntity instances cannot be copied to maintain unique ownership semantics
			 * and prevent issues with scene graph integrity.
			 *
			 * @param copy A reference to the copied instance.
			 */
			StaticEntity (const StaticEntity & copy) noexcept = delete;

			/**
			 * @brief Move constructor (deleted).
			 *
			 * StaticEntity instances cannot be moved to maintain unique ownership semantics
			 * and prevent issues with scene graph integrity.
			 *
			 * @param copy A reference to the copied instance.
			 */
			StaticEntity (StaticEntity && copy) noexcept = delete;

			/**
			 * @brief Copy assignment operator (deleted).
			 *
			 * StaticEntity instances cannot be copy-assigned to maintain unique ownership semantics
			 * and prevent issues with scene graph integrity.
			 *
			 * @param copy A reference to the copied instance.
			 * @return StaticEntity &
			 */
			StaticEntity & operator= (const StaticEntity & copy) noexcept = delete;

			/**
			 * @brief Move assignment operator (deleted).
			 *
			 * StaticEntity instances cannot be move-assigned to maintain unique ownership semantics
			 * and prevent issues with scene graph integrity.
			 *
			 * @param copy A reference to the copied instance.
			 * @return StaticEntity &
			 */
			StaticEntity & operator= (StaticEntity && copy) noexcept = delete;

			/**
			 * @brief Destructs the static entity.
			 *
			 * Cleans up all resources associated with this static entity.
			 */
			~StaticEntity () override = default;

			/** @copydoc EmEn::Scenes::LocatableInterface::setPosition(const Base::Math::Vector< 3, float > &, Base::Math::TransformSpace) */
			void
			setPosition (const Base::Math::Vector< 3, float > & position, Base::Math::TransformSpace transformSpace) noexcept override
			{
				if ( transformSpace == Base::Math::TransformSpace::Local )
				{
					m_logicStateCoordinates.setPosition(m_logicStateCoordinates.getRotationMatrix3() * position);
				}
				else
				{
					m_logicStateCoordinates.setPosition(position);
				}

				this->onLocationDataUpdate();
			}

			/** @copydoc EmEn::Scenes::LocatableInterface::setXPosition(float, Base::Math::TransformSpace) */
			void
			setXPosition (float position, Base::Math::TransformSpace transformSpace) noexcept override
			{
				if ( transformSpace == Base::Math::TransformSpace::Local )
				{
					m_logicStateCoordinates.setPosition(m_logicStateCoordinates.rightVector() * position);
				}
				else
				{
					m_logicStateCoordinates.setXPosition(position);
				}

				this->onLocationDataUpdate();
			}

			/** @copydoc EmEn::Scenes::LocatableInterface::setYPosition(float, Base::Math::TransformSpace) */
			void
			setYPosition (float position, Base::Math::TransformSpace transformSpace) noexcept override
			{
				if ( transformSpace == Base::Math::TransformSpace::Local )
				{
					m_logicStateCoordinates.setPosition(m_logicStateCoordinates.localYAxis() * position);
				}
				else
				{
					m_logicStateCoordinates.setYPosition(position);
				}

				this->onLocationDataUpdate();
			}

			/** @copydoc EmEn::Scenes::LocatableInterface::setZPosition(float, Base::Math::TransformSpace) */
			void
			setZPosition (float position, Base::Math::TransformSpace transformSpace) noexcept override
			{
				if ( transformSpace == Base::Math::TransformSpace::Local )
				{
					m_logicStateCoordinates.setPosition(m_logicStateCoordinates.backwardVector() * position);
				}
				else
				{
					m_logicStateCoordinates.setZPosition(position);
				}

				this->onLocationDataUpdate();
			}

			/** @copydoc EmEn::Scenes::LocatableInterface::move(const Base::Math::Vector< 3, float > &, Base::Math::TransformSpace) */
			void
			move (const Base::Math::Vector< 3, float > & distance, Base::Math::TransformSpace transformSpace) noexcept override
			{
				m_logicStateCoordinates.translate(distance, transformSpace == Base::Math::TransformSpace::Local);

				this->onLocationDataUpdate();
			}

			/** @copydoc EmEn::Scenes::LocatableInterface::moveX(float, Base::Math::TransformSpace) */
			void
			moveX (float distance, Base::Math::TransformSpace transformSpace) noexcept override
			{
				m_logicStateCoordinates.translateX(distance, transformSpace == Base::Math::TransformSpace::Local);

				this->onLocationDataUpdate();
			}

			/** @copydoc EmEn::Scenes::LocatableInterface::moveY(float, Base::Math::TransformSpace) */
			void
			moveY (float distance, Base::Math::TransformSpace transformSpace) noexcept override
			{
				m_logicStateCoordinates.translateY(distance, transformSpace == Base::Math::TransformSpace::Local);

				this->onLocationDataUpdate();
			}

			/** @copydoc EmEn::Scenes::LocatableInterface::moveZ(float, Base::Math::TransformSpace) */
			void
			moveZ (float distance, Base::Math::TransformSpace transformSpace) noexcept override
			{
				m_logicStateCoordinates.translateZ(distance, transformSpace == Base::Math::TransformSpace::Local);

				this->onLocationDataUpdate();
			}

			/** @copydoc EmEn::Scenes::LocatableInterface::rotate(float, const Base::Math::Vector< 3, float > &, Base::Math::TransformSpace) */
			void
			rotate (float radian, const Base::Math::Vector< 3, float > & axis, Base::Math::TransformSpace transformSpace) noexcept override
			{
				m_logicStateCoordinates.rotate(radian, axis, transformSpace == Base::Math::TransformSpace::Local);

				this->onLocationDataUpdate();
			}

			/** @copydoc EmEn::Scenes::LocatableInterface::pitch(float, Base::Math::TransformSpace) */
			void
			pitch (float radian, Base::Math::TransformSpace transformSpace) noexcept override
			{
				m_logicStateCoordinates.pitch(radian, transformSpace == Base::Math::TransformSpace::Local);

				this->onLocationDataUpdate();
			}

			/** @copydoc EmEn::Scenes::LocatableInterface::yaw(float, Base::Math::TransformSpace) */
			void
			yaw (float radian, Base::Math::TransformSpace transformSpace) noexcept override
			{
				m_logicStateCoordinates.yaw(radian, transformSpace == Base::Math::TransformSpace::Local);

				this->onLocationDataUpdate();
			}

			/** @copydoc EmEn::Scenes::LocatableInterface::roll(float, Base::Math::TransformSpace) */
			void
			roll (float radian, Base::Math::TransformSpace transformSpace) noexcept override
			{
				m_logicStateCoordinates.roll(radian, transformSpace == Base::Math::TransformSpace::Local);

				this->onLocationDataUpdate();
			}

			/** @copydoc EmEn::Scenes::LocatableInterface::setScalingFactor() */
			void setScalingFactor (const Base::Math::Vector< 3, float > & factor) noexcept override;

			/**
			 * @copydoc EmEn::Scenes::LocatableInterface::scale(const Base::Math::Vector< 3, float > &, Base::Math::TransformSpace)
			 * @warning TransformSpace::Parent and TransformSpace::World are not yet implemented for scaling.
			 *		  Only TransformSpace::Local is currently supported. Using other transform spaces will
			 *		  have no effect on the entity.
			 * @todo Reorient the scale vector to world coordinates for Parent and World transform spaces.
			 */
			void scale (const Base::Math::Vector< 3, float > & factor, Base::Math::TransformSpace transformSpace) noexcept override;

			/**
			 * @copydoc EmEn::Scenes::LocatableInterface::scale(float, Base::Math::TransformSpace)
			 * @warning TransformSpace::Parent and TransformSpace::World are not yet implemented for scaling.
			 *		  Only TransformSpace::Local is currently supported. Using other transform spaces will
			 *		  have no effect on the entity.
			 * @todo Reorient the scale vector to world coordinates for Parent and World transform spaces.
			 */
			void scale (float factor, Base::Math::TransformSpace transformSpace) noexcept override;

			/**
			 * @copydoc EmEn::Scenes::LocatableInterface::scaleX(float, Base::Math::TransformSpace)
			 * @warning TransformSpace::Parent and TransformSpace::World are not yet implemented for scaling.
			 *		  Only TransformSpace::Local is currently supported. Using other transform spaces will
			 *		  have no effect on the entity.
			 * @todo Reorient the scale vector to world coordinates for Parent and World transform spaces.
			 */
			void scaleX (float factor, Base::Math::TransformSpace transformSpace) noexcept override;

			/**
			 * @copydoc EmEn::Scenes::LocatableInterface::scaleY(float, Base::Math::TransformSpace)
			 * @warning TransformSpace::Parent and TransformSpace::World are not yet implemented for scaling.
			 *		  Only TransformSpace::Local is currently supported. Using other transform spaces will
			 *		  have no effect on the entity.
			 * @todo Reorient the scale vector to world coordinates for Parent and World transform spaces.
			 */
			void scaleY (float factor, Base::Math::TransformSpace transformSpace) noexcept override;

			/**
			 * @copydoc EmEn::Scenes::LocatableInterface::scaleZ(float, Base::Math::TransformSpace)
			 * @warning TransformSpace::Parent and TransformSpace::World are not yet implemented for scaling.
			 *		  Only TransformSpace::Local is currently supported. Using other transform spaces will
			 *		  have no effect on the entity.
			 * @todo Reorient the scale vector to world coordinates for Parent and World transform spaces.
			 */
			void scaleZ (float factor, Base::Math::TransformSpace transformSpace) noexcept override;

			/** @copydoc EmEn::Scenes::LocatableInterface::lookAt(const Base::Math::Vector< 3, float > &, bool) */
			void
			lookAt (const Base::Math::Vector< 3, float > & target, bool flipZAxis) noexcept override
			{
				m_logicStateCoordinates.lookAt(target, flipZAxis);

				this->onLocationDataUpdate();
			}

			/**
			 * @copydoc EmEn::Scenes::LocatableInterface::setLocalCoordinates(const Base::Math::CartesianFrame< float > &)
			 * @post Calls onLocationDataUpdate(), like every other mutator: the components follow.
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
			 * @note For StaticEntity, world coordinates are the same as local coordinates since static entities have no parent hierarchy.
			 */
			[[nodiscard]]
			Base::Math::CartesianFrame< float >
			getWorldCoordinates () const noexcept override
			{
				return m_logicStateCoordinates;
			}

			/** @copydoc EmEn::Scenes::LocatableInterface::isVisibleTo(const Graphics::Frustum &) const */
			[[nodiscard]]
			bool
			isVisibleTo (const Graphics::Frustum & frustum) const noexcept override
			{
				/* ⚠️⚠️ THE VISUAL EXTENT DECIDES VISIBILITY — not the collision model, and never the
				 * origin alone. `getWorldRenderBoundingBox()` is the union of what the components
				 * actually draw, and the box the draw table selects the entity on (DrawTable): testing
				 * anything else here would contradict it.
				 *
				 * Symptom when this falls back to the point: an entity vanishes while it still
				 * fills part of the screen. Observed on instanced vegetation — turning the camera
				 * ON THE SPOT made whole cells of plants pop in and out, because the cell's
				 * CENTROID was leaving the frustum while its plants were not. A collidable entity
				 * hid it, since its collision AABB happens to approximate the visual one. */
				if ( const auto renderBox = this->getWorldRenderBoundingBox(); renderBox.isValid() )
				{
					return frustum.isSeeing(renderBox);
				}

				if ( !this->hasCollisionModel() )
				{
					/* Draws nothing measurable and has no collision model: the position is all
					 * there is to test. */
					return frustum.isSeeing(m_logicStateCoordinates.position());
				}

				const auto worldAABB = this->collisionModel()->getAABB(m_logicStateCoordinates);

				return frustum.isSeeing(worldAABB);
			}

			/**
			 * @brief Returns the unique identifier for this class.
			 *
			 * Computes a hash of the class identifier string using the FNV1a algorithm.
			 * This value is cached statically for efficient repeated access.
			 *
			 * @return size_t The unique class identifier hash.
			 *
			 * @note Thread-safe due to static local variable initialization guarantees in C++11 and later.
			 */
			static
			size_t
			getClassUID () noexcept
			{
				return Base::Hash::FNV1a(ClassId);
			}

			/** @copydoc EmEn::Base::ObservableTrait::classUID() const */
			[[nodiscard]]
			size_t
			classUID () const noexcept override
			{
				return getClassUID();
			}

			/** @copydoc EmEn::Base::ObservableTrait::is() const */
			[[nodiscard]]
			bool
			is (size_t classUID) const noexcept override
			{
				return classUID == getClassUID();
			}

			/**
			 * @copydoc EmEn::Scenes::AbstractEntity::hasMovableAbility() const
			 * @return Always returns false for StaticEntity as it has no physics simulation.
			 */
			[[nodiscard]]
			bool
			hasMovableAbility () const noexcept override
			{
				return false;
			}

			/**
			 * @copydoc EmEn::Scenes::AbstractEntity::isMoving() const
			 * @return Always returns false for StaticEntity as it has no physics simulation.
			 */
			[[nodiscard]]
			bool
			isMoving () const noexcept override
			{
				return false;
			}

			/**
			 * @copydoc EmEn::Scenes::AbstractEntity::onPublishStateForRendering(uint32_t)
			 * @note Publishes the current logic state coordinates to the specified render state buffer for thread-safe access by the rendering system.
			 */
			void
			onPublishStateForRendering (uint32_t writeStateIndex) noexcept override
			{
				if constexpr ( IsDebug )
				{
					if ( writeStateIndex >= m_renderStateCoordinates.size() ) [[unlikely]]
					{
						Tracer::error(ClassId, "Index overflow !");

						return;
					}
				}

				m_renderStateCoordinates[writeStateIndex] = m_logicStateCoordinates;
			}

			/**
			 * @copydoc EmEn::Scenes::AbstractEntity::getWorldCoordinatesStateForRendering(uint32_t) const
			 * @note Retrieves the coordinates from the specified render state buffer for rendering.
			 */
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
			 * @copydoc EmEn::Scenes::AbstractEntity::getMovableTrait()
			 * @return Always returns nullptr for StaticEntity as it has no physics trait.
			 */
			[[nodiscard]]
			Physics::MovableTrait *
			getMovableTrait () noexcept override
			{
				return nullptr;
			}

			/**
			 * @copydoc EmEn::Scenes::AbstractEntity::getMovableTrait() const
			 * @return Always returns nullptr for StaticEntity as it has no physics trait.
			 */
			[[nodiscard]]
			const Physics::MovableTrait *
			getMovableTrait () const noexcept override
			{
				return nullptr;
			}

			/**
			 * @brief Returns the model transformation matrix.
			 *
			 * Computes the 4x4 model matrix that transforms from local object space to world space.
			 * This matrix includes position, rotation, and scaling transformations.
			 *
			 * @return Base::Math::Matrix< 4, float > The 4x4 model transformation matrix.
			 *
			 * @see Base::Math::CartesianFrame::getModelMatrix()
			 */
			[[nodiscard]]
			Base::Math::Matrix< 4, float >
			getModelMatrix () const noexcept
			{
				return m_logicStateCoordinates.getModelMatrix();
			}

			/**
			 * @brief Returns the view transformation matrix.
			 *
			 * Computes the 4x4 view matrix that transforms from world space to camera/view space.
			 * For StaticEntity, this is derived directly from the local coordinates since there
			 * is no parent hierarchy.
			 *
			 * @return Base::Math::Matrix< 4, float > The 4x4 view transformation matrix.
			 *
			 * @see Base::Math::CartesianFrame::getViewMatrix()
			 */
			[[nodiscard]]
			Base::Math::Matrix< 4, float >
			getViewMatrix () const noexcept
			{
				return m_logicStateCoordinates.getViewMatrix();
			}

			/**
			 * @brief Returns the infinity view transformation matrix.
			 *
			 * Computes the 4x4 view matrix with translation removed, commonly used for skyboxes
			 * and other objects that should appear infinitely far away. The rotation is preserved
			 * while the position component is zeroed.
			 *
			 * @return Base::Math::Matrix< 4, float > The 4x4 infinity view transformation matrix.
			 *
			 * @see Base::Math::CartesianFrame::getInfinityViewMatrix()
			 */
			[[nodiscard]]
			Base::Math::Matrix< 4, float >
			getInfinityViewMatrix () const noexcept
			{
				return m_logicStateCoordinates.getInfinityViewMatrix();
			}

			/**
			 * @copydoc EmEn::Scenes::AbstractEntity::requestLogics() const
			 * @details A static entity that has nothing to do is AT REST: the scene leaves it out of its logic cycle and of
			 * its publication, the three render state slots hold its state (runLogicCycle(), publishAndRest()). Everything that
			 * changes it calls this method: its coordinates, its components, their content or their bounds, an animation.
			 * @note Lock-free when the entity is already active.
			 */
			void requestLogics () const noexcept override;

			/**
			 * @brief Returns whether the scene visits the entity at every logic cycle, or is about to.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isActive () const noexcept
			{
				return m_active.load(std::memory_order_acquire);
			}

			/**
			 * @brief Returns whether the entity has work of its own at every logic cycle, whatever changed: an animation, a
			 * component that needs it, or an extent taken from a collision model (its shape changes without notice).
			 * @note LOGIC thread.
			 * @return bool
			 */
			[[nodiscard]]
			bool needsLogics () const noexcept;

			/**
			 * @brief Runs one logic cycle of the entity, answering the request that brought it.
			 * @note LOGIC thread, the scene only (Scene::processLogics()).
			 * @param scene A reference to the scene.
			 * @param engineCycle The current engine cycle.
			 * @return bool True when the entity has moved (AbstractEntity::processLogics()).
			 */
			bool runLogicCycle (const Scene & scene, size_t engineCycle) noexcept;

			/**
			 * @brief Publishes the entity into a render state slot, then lays it at rest when nothing is left to do.
			 * @note Gives the draw table its row in that slot, or what it draws once and for all when it has settled. The two are
			 * apart: an entity that holds a light needs every cycle, the lamp it draws does not change.
			 * @note LOGIC thread, the scene only (Scene::publishStateForRendering()).
			 * @param writeStateIndex The slot to write to.
			 * @param drawTable The scene's table of what its entities draw.
			 * @return bool True when the scene must take the entity out of its active list: at rest, or asked for again
			 * meanwhile by another thread, which has put it in the scene's requests.
			 */
			[[nodiscard]]
			bool publishAndRest (uint32_t writeStateIndex, DrawTable & drawTable) noexcept;

			/**
			 * @brief Returns whether a setting the render lists select on was changed, on an instance the entity draws, since the
			 * draw table took its copy.
			 * @note LOGIC thread, a check of the entities (Scene::patrolStaticEntities()). An entity that has not settled is read
			 * again at every publication.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isSettledDrawingOutdated () const noexcept
			{
				return m_isDrawingSettled && this->isDrawingOutdated();
			}

			/**
			 * @brief Takes the entity out of the scene's draw table.
			 * @note ANY thread, the scene only (Scene::removeStaticEntity()): under the lock of the static entities, once the
			 * logic thread cannot reach the entity any more.
			 * @param drawTable The scene's table.
			 */
			void leaveDrawTable (DrawTable & drawTable) noexcept;

			/**
			 * @brief Returns whether every render state slot holds the current coordinates of the entity.
			 * @note LOGIC thread, a check of the entities at rest (Scene::patrolStaticEntities()).
			 * @return bool
			 */
			[[nodiscard]]
			bool isPublicationCurrent () const noexcept;

		private:

			/** @brief One bit per render state slot that does not hold the last state of the entity. */
			static constexpr uint32_t EverySlotPending{(1U << RenderStateSlotCount) - 1U};

			/** @brief The bit of a logic cycle asked for. */
			static constexpr uint32_t LogicsPending{1U << RenderStateSlotCount};

			/**
			 * @brief Returns whether nothing the entity draws changes by itself.
			 * @note LOGIC thread.
			 * @return bool
			 */
			[[nodiscard]]
			bool canSettle () const noexcept;

			/**
			 * @brief Copies what the entity draws, for the draw table.
			 * @note LOGIC thread, once every slot holds the state of the one given.
			 * @param stateIndex A slot just written.
			 * @return std::unique_ptr< DrawTable::SettledEntity >
			 */
			[[nodiscard]]
			std::unique_ptr< DrawTable::SettledEntity > describeSettled (uint32_t stateIndex) noexcept;

			/** @brief Called when an animation was added to the entity: it needs every cycle. */
			void
			onAnimationAdded () noexcept override
			{
				this->requestLogics();
			}

			/** @copydoc EmEn::Scenes::AbstractEntity::onUnhandledNotification() */
			bool onUnhandledNotification (const ObservableTrait * observable, int notificationCode, const Base::Any & data) noexcept override;

			/**
			 * @copydoc EmEn::Scenes::AbstractEntity::onLocationDataUpdate()
			 * @note Dispatches location changes to all attached components.
			 */
			void
			onLocationDataUpdate () noexcept override
			{
				/* Dispatch the movement to every component of the node. */
				this->onContainerMove(m_logicStateCoordinates);

				this->requestLogics();
			}

			/** @copydoc EmEn::Animations::AnimatableInterface::playAnimation() */
			bool playAnimation (uint8_t animationID, const Base::Variant & value, size_t cycle) noexcept override;

			/**
			 * @brief Sets the orientation in the world. The position and the scale stay.
			 * @param orientation The orientation. Nothing: the animation gave none.
			 * @return bool False when there is none.
			 */
			bool setOrientation (const std::optional< Base::Math::Quaternion< float > > & orientation) noexcept;

			/**
			 * @brief Sets the angle about one of its own axes. The axis keeps its direction, however long it turns.
			 * @param axis The own axis: Base::Math::X, Y or Z.
			 * @param value The value of the animation.
			 * @return bool False when the value is no angle.
			 */
			bool setLocalAngle (size_t axis, const Base::Variant & value) noexcept;

			/** @copydoc EmEn::Scenes::AbstractEntity::onProcessLogics() */
			bool onProcessLogics (const Scene & scene) noexcept override;

			/** @copydoc EmEn::Scenes::AbstractEntity::onContentModified() */
			void onContentModified () noexcept override;

			/**
			 * @brief Current coordinate frame used by the logic system.
			 *
			 * Stores the position, rotation, and scale of the static entity in the scene.
			 * This is the authoritative state modified by transformation methods and used
			 * during logic updates.
			 */
			Base::Math::CartesianFrame< float > m_logicStateCoordinates;

			/**
			 * @brief Published coordinate frames, one per render state slot.
			 *
			 * Lets the logic system and the rendering system operate independently without locking:
			 * the logic publishes into one slot while the renderer reads another (triple buffer, see
			 * RenderStateSlotCount — two slots were NOT enough, the logic lapped the renderer).
			 */
			std::array< Base::Math::CartesianFrame< float >, RenderStateSlotCount > m_renderStateCoordinates{};

			/** @brief What is left to do since the last change (EverySlotPending, LogicsPending). Set by the author of a change,
			 * AFTER it; each bit cleared by the logic thread BEFORE the work it stands for. */
			mutable std::atomic< uint32_t > m_pendingWork{EverySlotPending | LogicsPending};

			/** @brief The entity is in the scene's active list, or in its requests: whoever turns it on queues the entity. */
			mutable std::atomic< bool > m_active{false};

			/** @brief The draw table was told at least once what the entity draws. Under the scene's lock of the static entities,
			 * like the state below. */
			bool m_isKnownToDrawTable{false};
			/** @brief The draw table holds the last state of what the entity draws: no publication gives it a row. */
			bool m_isDrawingSettled{false};
	};
}
