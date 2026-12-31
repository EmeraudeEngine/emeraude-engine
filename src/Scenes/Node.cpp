/*
 * src/Scenes/Node.cpp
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

#include "Node.hpp"

/* STL inclusions. */
#include <algorithm>
#include <cmath>
#include <iterator>
#include <memory>
#include <ranges>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/Frustum.hpp"
#include "Math/Quaternion.hpp"
#include "Math/RigidMotion.hpp"
#include "Math/Space3D/AACuboid.hpp"
#include "Math/TransformUtils.hpp"
#include "ObservableTrait.hpp"
#include "Physics/Blast.hpp"
#include "Physics/BodyInertia.hpp"
#include "Physics/BodyPhysicalProperties.hpp"
#include "Physics/CollisionModelInterface.hpp"
#include "Physics/Joint/Abstract.hpp"
#include "PhysicsJointSet.hpp"
#include "PixelFactory/Types.hpp"
#include "Scenes/AbstractEntity.hpp"
#include "Scenes/Component/Abstract.hpp"
#include "Scenes/Component/AbstractModifier.hpp" // IWYU pragma: keep (used through the generic lambda given to Scene::forEachModifiers())
#include "Scenes/Constraint/Abstract.hpp"
#include "Scenes/Constraint/Follow.hpp"
#include "Scenes/Constraint/Set.hpp"
#include "Scenes/Constraint/Target.hpp"
#include "Scenes/Ragdoll.hpp"
#include "Scenes/Scene.hpp"
#include "Tracer.hpp"
#include "Variant.hpp"
#include "VertexFactory/GridQuad.hpp"

/* Forward declarations. */
namespace EmEn::Scenes::Constraint
{
	enum class FollowScale : uint8_t;
}

namespace EmEn::Scenes
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Base::PixelFactory;
	using namespace Base::VertexFactory;
	using namespace Graphics;
	using namespace Physics;

	namespace
	{
		/**
		 * @brief Returns whether a node hangs from another one in the scene graph, at any level.
		 * @param node The node.
		 * @param other The other one.
		 * @return bool
		 */
		[[nodiscard]]
		bool
		hangsFrom (const Node & node, const Node * other) noexcept
		{
			for ( auto above = node.parent(); above != nullptr; above = above->parent() )
			{
				if ( above.get() == other )
				{
					return true;
				}
			}

			return false;
		}

		/**
		 * @brief Wakes up an entity the physics put to sleep.
		 * @param entity The entity.
		 */
		void
		wakeUp (AbstractEntity & entity) noexcept
		{
			entity.pauseSimulation(false);

			if ( auto * movable = entity.getMovableTrait(); movable != nullptr )
			{
				movable->accountSlowness(false);
			}
		}
	}

	Node::Node (const Scene & scene) noexcept
		: AbstractEntity{scene, Root, 0}
	{
		this->setMovingAbility(false);
	}

	Node::Node (std::string name, const std::shared_ptr< Node > & parent, uint32_t sceneTimeMS, const CartesianFrame< float > & coordinates) noexcept
		: AbstractEntity{parent->parentScene(), std::move(name), sceneTimeMS},
		m_parent{parent},
		m_logicStateCoordinates{coordinates},
		m_depth{parent->m_depth + 1}
	{

	}

	Node::~Node () noexcept
	{
		const auto parentNode = m_parent.lock();

		if ( parentNode != nullptr )
		{
			parentNode->forget(this);
		}
	}

	void
	Node::setPosition (const Vector< 3, float > & position, TransformSpace transformSpace) noexcept
	{
		if ( this->isRoot() ) [[unlikely]]
		{
			return;
		}

		switch ( transformSpace )
		{
			case TransformSpace::Local :
				m_logicStateCoordinates.setPosition(m_logicStateCoordinates.getRotationMatrix3() * position);
				break;

			case TransformSpace::Parent :
			{
				const auto parentNode = m_parent.lock();

				if ( parentNode->isRoot() )
				{
					m_logicStateCoordinates.setPosition(position);
				}
				else
				{
					m_logicStateCoordinates.setPosition(parentNode->m_logicStateCoordinates.getRotationMatrix3() * position);
				}
			}
				break;

			case TransformSpace::World :
			{
				const auto parentNode = m_parent.lock();

				if ( parentNode->isRoot() )
				{
					m_logicStateCoordinates.setPosition(position);
				}
				else
				{
					/* Convert world position to local position using inverse of parent's world matrix. */
					const auto parentWorldMatrix = parentNode->getWorldCoordinates().getModelMatrix();
					const auto invParentMatrix = parentWorldMatrix.inverse();
					const auto localPos = invParentMatrix * Vector< 4, float >{position, 1.0F};
					m_logicStateCoordinates.setPosition(Vector< 3, float >{localPos[X], localPos[Y], localPos[Z]});
				}
			}
				break;
		}

		this->onLocationDataUpdate();
	}

	void
	Node::setXPosition (float position, TransformSpace transformSpace) noexcept
	{
		if ( this->isRoot() ) [[unlikely]]
		{
			return;
		}

		switch ( transformSpace )
		{
			case TransformSpace::Local :
				m_logicStateCoordinates.setPosition(m_logicStateCoordinates.rightVector() * position);
				break;

			case TransformSpace::Parent :
			{
				const auto parentNode = m_parent.lock();

				if ( parentNode->isRoot() )
				{
					m_logicStateCoordinates.setXPosition(position);
				}
				else
				{
					m_logicStateCoordinates.setPosition(parentNode->m_logicStateCoordinates.rightVector() * position);
				}
			}
				break;

			case TransformSpace::World :
			{
				const auto parentNode = m_parent.lock();

				if ( parentNode->isRoot() )
				{
					m_logicStateCoordinates.setXPosition(position);
				}
				else
				{
					/* Get current world position, modify X, convert back to local. */
					auto worldPos = this->getWorldCoordinates().position();
					worldPos[X] = position;
					const auto parentWorldMatrix = parentNode->getWorldCoordinates().getModelMatrix();
					const auto invParentMatrix = parentWorldMatrix.inverse();
					const auto localPos = invParentMatrix * Vector< 4, float >{worldPos, 1.0F};
					m_logicStateCoordinates.setPosition(Vector< 3, float >{localPos[X], localPos[Y], localPos[Z]});
				}
			}
				break;
		}

		this->onLocationDataUpdate();
	}

	void
	Node::setYPosition (float position, TransformSpace transformSpace) noexcept
	{
		if ( this->isRoot() ) [[unlikely]]
		{
			return;
		}

		switch ( transformSpace )
		{
			case TransformSpace::Local :
				m_logicStateCoordinates.setPosition(m_logicStateCoordinates.localYAxis() * position);
				break;

			case TransformSpace::Parent :
			{
				const auto parentNode = m_parent.lock();

				if ( parentNode->isRoot() )
				{
					m_logicStateCoordinates.setYPosition(position);
				}
				else
				{
					m_logicStateCoordinates.setPosition(parentNode->m_logicStateCoordinates.localYAxis() * position);
				}
			}
				break;

			case TransformSpace::World :
			{
				const auto parentNode = m_parent.lock();

				if ( parentNode->isRoot() )
				{
					m_logicStateCoordinates.setYPosition(position);
				}
				else
				{
					/* Get current world position, modify Y, convert back to local. */
					auto worldPos = this->getWorldCoordinates().position();
					worldPos[Y] = position;
					const auto parentWorldMatrix = parentNode->getWorldCoordinates().getModelMatrix();
					const auto invParentMatrix = parentWorldMatrix.inverse();
					const auto localPos = invParentMatrix * Vector< 4, float >{worldPos, 1.0F};
					m_logicStateCoordinates.setPosition(Vector< 3, float >{localPos[X], localPos[Y], localPos[Z]});
				}
			}
				break;
		}

		this->onLocationDataUpdate();
	}

	void
	Node::setZPosition (float position, TransformSpace transformSpace) noexcept
	{
		if ( this->isRoot() ) [[unlikely]]
		{
			return;
		}

		switch ( transformSpace )
		{
			case TransformSpace::Local :
				m_logicStateCoordinates.setPosition(m_logicStateCoordinates.backwardVector() * position);
				break;

			case TransformSpace::Parent :
			{
				const auto parentNode = m_parent.lock();

				if ( parentNode->isRoot() )
				{
					m_logicStateCoordinates.setZPosition(position);
				}
				else
				{
					m_logicStateCoordinates.setPosition(parentNode->m_logicStateCoordinates.backwardVector() * position);
				}
			}
				break;

			case TransformSpace::World :
			{
				const auto parentNode = m_parent.lock();

				if ( parentNode->isRoot() )
				{
					m_logicStateCoordinates.setZPosition(position);
				}
				else
				{
					/* Get current world position, modify Z, convert back to local. */
					auto worldPos = this->getWorldCoordinates().position();
					worldPos[Z] = position;
					const auto parentWorldMatrix = parentNode->getWorldCoordinates().getModelMatrix();
					const auto invParentMatrix = parentWorldMatrix.inverse();
					const auto localPos = invParentMatrix * Vector< 4, float >{worldPos, 1.0F};
					m_logicStateCoordinates.setPosition(Vector< 3, float >{localPos[X], localPos[Y], localPos[Z]});
				}
			}
				break;
		}

		this->onLocationDataUpdate();
	}

	void
	Node::move (const Vector< 3, float > & distance, TransformSpace transformSpace) noexcept
	{
		if ( this->isRoot() ) [[unlikely]]
		{
			return;
		}

		switch ( transformSpace )
		{
			case TransformSpace::Local :
				m_logicStateCoordinates.translate(distance, true);
				break;

			case TransformSpace::Parent :
			{
				const auto parentNode = m_parent.lock();

				if ( parentNode->isRoot() )
				{
					m_logicStateCoordinates.translate(distance, false);
				}
				else
				{
					m_logicStateCoordinates.translate(distance, parentNode->localCoordinates());
				}
			}
				break;

			case TransformSpace::World :
			{
				const auto parentNode = m_parent.lock();

				if ( parentNode->isRoot() )
				{
					m_logicStateCoordinates.translate(distance, false);
				}
				else
				{
					/* Calculate new world position and convert to local. */
					const auto newWorldPos = this->getWorldCoordinates().position() + distance;
					const auto parentWorldMatrix = parentNode->getWorldCoordinates().getModelMatrix();
					const auto invParentMatrix = parentWorldMatrix.inverse();
					const auto localPos = invParentMatrix * Vector< 4, float >{newWorldPos, 1.0F};
					m_logicStateCoordinates.setPosition(Vector< 3, float >{localPos[X], localPos[Y], localPos[Z]});
				}
			}
				break;
		}

		this->onLocationDataUpdate();
	}

	void
	Node::moveX (float distance, TransformSpace transformSpace) noexcept
	{
		if ( this->isRoot() ) [[unlikely]]
		{
			return;
		}

		switch ( transformSpace )
		{
			case TransformSpace::Local :
				m_logicStateCoordinates.translateX(distance, true);
				break;

			case TransformSpace::Parent :
			{
				const auto parentNode = m_parent.lock();

				if ( parentNode->isRoot() )
				{
					m_logicStateCoordinates.translateX(distance, false);
				}
				else
				{
					m_logicStateCoordinates.translateX(distance, parentNode->localCoordinates());
				}
			}
				break;

			case TransformSpace::World :
			{
				const auto parentNode = m_parent.lock();

				if ( parentNode->isRoot() )
				{
					m_logicStateCoordinates.translateX(distance, false);
				}
				else
				{
					/* Move along world X axis, convert result to local. */
					auto newWorldPos = this->getWorldCoordinates().position();
					newWorldPos[X] += distance;
					const auto parentWorldMatrix = parentNode->getWorldCoordinates().getModelMatrix();
					const auto invParentMatrix = parentWorldMatrix.inverse();
					const auto localPos = invParentMatrix * Vector< 4, float >{newWorldPos, 1.0F};
					m_logicStateCoordinates.setPosition(Vector< 3, float >{localPos[X], localPos[Y], localPos[Z]});
				}
			}
				break;
		}

		this->onLocationDataUpdate();
	}

	void
	Node::moveY (float distance, TransformSpace transformSpace) noexcept
	{
		if ( this->isRoot() ) [[unlikely]]
		{
			return;
		}

		switch ( transformSpace )
		{
			case TransformSpace::Local :
				m_logicStateCoordinates.translateY(distance, true);
				break;

			case TransformSpace::Parent :
			{
				const auto parentNode = m_parent.lock();

				if ( parentNode->isRoot() )
				{
					m_logicStateCoordinates.translateY(distance, false);
				}
				else
				{
					m_logicStateCoordinates.translateY(distance, parentNode->localCoordinates());
				}
			}
				break;

			case TransformSpace::World :
			{
				const auto parentNode = m_parent.lock();

				if ( parentNode->isRoot() )
				{
					m_logicStateCoordinates.translateY(distance, false);
				}
				else
				{
					/* Move along world Y axis, convert result to local. */
					auto newWorldPos = this->getWorldCoordinates().position();
					newWorldPos[Y] += distance;
					const auto parentWorldMatrix = parentNode->getWorldCoordinates().getModelMatrix();
					const auto invParentMatrix = parentWorldMatrix.inverse();
					const auto localPos = invParentMatrix * Vector< 4, float >{newWorldPos, 1.0F};
					m_logicStateCoordinates.setPosition(Vector< 3, float >{localPos[X], localPos[Y], localPos[Z]});
				}
			}
				break;
		}

		this->onLocationDataUpdate();
	}

	void
	Node::moveZ (float distance, TransformSpace transformSpace) noexcept
	{
		if ( this->isRoot() ) [[unlikely]]
		{
			return;
		}

		switch ( transformSpace )
		{
			case TransformSpace::Local :
				m_logicStateCoordinates.translateZ(distance, true);
				break;

			case TransformSpace::Parent :
			{
				const auto parentNode = m_parent.lock();

				if ( parentNode->isRoot() )
				{
					m_logicStateCoordinates.translateZ(distance, false);
				}
				else
				{
					m_logicStateCoordinates.translateZ(distance, parentNode->localCoordinates());
				}
			}
				break;

			case TransformSpace::World :
			{
				const auto parentNode = m_parent.lock();

				if ( parentNode->isRoot() )
				{
					m_logicStateCoordinates.translateZ(distance, false);
				}
				else
				{
					/* Move along world Z axis, convert result to local. */
					auto newWorldPos = this->getWorldCoordinates().position();
					newWorldPos[Z] += distance;
					const auto parentWorldMatrix = parentNode->getWorldCoordinates().getModelMatrix();
					const auto invParentMatrix = parentWorldMatrix.inverse();
					const auto localPos = invParentMatrix * Vector< 4, float >{newWorldPos, 1.0F};
					m_logicStateCoordinates.setPosition(Vector< 3, float >{localPos[X], localPos[Y], localPos[Z]});
				}
			}
				break;
		}

		this->onLocationDataUpdate();
	}

	void
	Node::rotate (float radian, const Vector< 3, float > & axis, TransformSpace transformSpace) noexcept
	{
		if ( this->isRoot() ) [[unlikely]]
		{
			return;
		}

		switch ( transformSpace )
		{
			case TransformSpace::Local :
				m_logicStateCoordinates.rotate(radian, axis, true);
				break;

			case TransformSpace::Parent :
				m_logicStateCoordinates.rotate(radian, axis, m_parent.lock()->localCoordinates());
				break;

			case TransformSpace::World :
				m_logicStateCoordinates.rotate(radian, axis, false);
				break;
		}

		this->onLocationDataUpdate();
	}

	void
	Node::pitch (float radian, TransformSpace transformSpace) noexcept
	{
		if ( this->isRoot() ) [[unlikely]]
		{
			return;
		}

		switch ( transformSpace )
		{
			case TransformSpace::Local :
				m_logicStateCoordinates.pitch(radian, true);
				break;

			case TransformSpace::Parent :
				m_logicStateCoordinates.pitch(radian, m_parent.lock()->localCoordinates());
				break;

			case TransformSpace::World :
				m_logicStateCoordinates.pitch(radian, false);
				break;
		}

		this->onLocationDataUpdate();
	}

	void
	Node::yaw (float radian, TransformSpace transformSpace) noexcept
	{
		if ( this->isRoot() ) [[unlikely]]
		{
			return;
		}

		switch ( transformSpace )
		{
			case TransformSpace::Local :
				m_logicStateCoordinates.yaw(radian, true);
				break;

			case TransformSpace::Parent :
				m_logicStateCoordinates.yaw(radian, m_parent.lock()->localCoordinates());
				break;

			case TransformSpace::World :
				m_logicStateCoordinates.yaw(radian, false);
				break;
		}

		this->onLocationDataUpdate();
	}

	void
	Node::roll (float radian, TransformSpace transformSpace) noexcept
	{
		if ( this->isRoot() ) [[unlikely]]
		{
			return;
		}

		switch ( transformSpace )
		{
			case TransformSpace::Local :
				m_logicStateCoordinates.roll(radian, true);
				break;

			case TransformSpace::Parent :
				m_logicStateCoordinates.roll(radian, m_parent.lock()->localCoordinates());
				break;

			case TransformSpace::World :
				m_logicStateCoordinates.roll(radian, false);
				break;
		}

		this->onLocationDataUpdate();
	}

	void
	Node::setScalingFactor (const Vector< 3, float > & factor) noexcept
	{
		if ( this->isRoot() ) [[unlikely]]
		{
			return;
		}

		m_logicStateCoordinates.setScalingFactor(factor);

		this->onLocationDataUpdate();
	}

	void
	Node::scale (const Vector< 3, float > & factor, TransformSpace transformSpace) noexcept
	{
		if ( this->isRoot() ) [[unlikely]]
		{
			return;
		}

		switch ( transformSpace )
		{
			case TransformSpace::Local :
				m_logicStateCoordinates.setScalingFactor(factor);
				break;

			case TransformSpace::Parent :
			case TransformSpace::World :
				/* TODO: Reorient the scale vector to world. */
				break;
		}

		this->onLocationDataUpdate();
	}

	void
	Node::scale (float factor, TransformSpace transformSpace) noexcept
	{
		if ( this->isRoot() ) [[unlikely]]
		{
			return;
		}

		switch ( transformSpace )
		{
			case TransformSpace::Local :
				m_logicStateCoordinates.setScalingFactor(factor);
				break;

			case TransformSpace::Parent :
			case TransformSpace::World :
				/* TODO: Reorient the scale vector to world. */
				break;
		}

		this->onLocationDataUpdate();
	}

	void
	Node::scaleX (float factor, TransformSpace transformSpace) noexcept
	{
		if ( this->isRoot() ) [[unlikely]]
		{
			return;
		}

		switch ( transformSpace )
		{
			case TransformSpace::Local :
				m_logicStateCoordinates.setScalingXFactor(factor);
				break;

			case TransformSpace::Parent :
			case TransformSpace::World :
				/* TODO: Reorient the scale vector to world. */
				break;
		}

		this->onLocationDataUpdate();
	}

	void
	Node::scaleY (float factor, TransformSpace transformSpace) noexcept
	{
		if ( this->isRoot() ) [[unlikely]]
		{
			return;
		}

		switch ( transformSpace )
		{
			case TransformSpace::Local :
				m_logicStateCoordinates.setScalingYFactor(factor);
				break;

			case TransformSpace::Parent :
			case TransformSpace::World :
				/* TODO: Reorient the scale vector to world. */
				break;
		}

		this->onLocationDataUpdate();
	}

	void
	Node::scaleZ (float factor, TransformSpace transformSpace) noexcept
	{
		if ( this->isRoot() ) [[unlikely]]
		{
			return;
		}

		switch ( transformSpace )
		{
			case TransformSpace::Local :
				m_logicStateCoordinates.setScalingZFactor(factor);
				break;

			case TransformSpace::Parent :
			case TransformSpace::World :
				/* TODO: Reorient the scale vector to world. */
				break;
		}

		this->onLocationDataUpdate();
	}

	CartesianFrame< float >
	Node::getWorldCoordinates () const noexcept
	{
		/* NOTE: As root, return the origin! */
		if ( this->isRoot() )
		{
			return m_logicStateCoordinates;
		}

		/* Check if parent is root without creating shared_ptr twice. */
		{
			const auto parentNode = m_parent.lock();

			if ( parentNode->isRoot() )
			{
				return m_logicStateCoordinates;
			}
		}

		/* Use vector instead of stack - better cache locality.
		 * Store pointers to avoid copying CartesianFrame objects.
		 * Most scene graphs are shallow (depth < 8). */
		std::vector< const CartesianFrame< float > * > frames;
		frames.reserve(8);

		const auto * node = this;

		while ( node != nullptr && !node->isRoot() )
		{
			frames.push_back(&node->m_logicStateCoordinates);
			node = node->m_parent.lock().get();
		}

		Matrix< 4, float > matrix;
		Vector< 3, float > scalingVector{1.0F, 1.0F, 1.0F};

		/* Traverse in reverse (root to leaf). */
		for ( auto & frame : std::ranges::reverse_view(frames) )
		{
			matrix *= frame->getModelMatrix();
			scalingVector *= frame->scalingFactor();
		}

		return CartesianFrame< float >{matrix, scalingVector};
	}

	bool
	Node::isVisibleTo (const Frustum & frustum) const noexcept
	{
		/* ⚠️⚠️ THE VISUAL EXTENT DECIDES VISIBILITY — see StaticEntity::isVisibleTo() for the full
		 * reasoning and the symptom this caused on instanced vegetation. Culling a node on its
		 * ORIGIN makes it disappear while it still covers the screen. */
		if ( const auto renderBox = this->getWorldRenderBoundingBox(); renderBox.isValid() )
		{
			return frustum.isSeeing(renderBox);
		}

		if ( !this->hasCollisionModel() )
		{
			/* Draws nothing measurable and has no collision model: the position is all there is
			 * to test. */
			return frustum.isSeeing(this->getWorldPosition());
		}

		const auto worldCoords = this->getWorldCoordinates();
		const auto worldAABB = this->collisionModel()->getAABB(worldCoords);

		return frustum.isSeeing(worldAABB);
	}

	void
	Node::onPublishStateForRendering (uint32_t writeStateIndex) noexcept
	{
		if constexpr ( IsDebug )
		{
			if ( writeStateIndex >= m_renderStateCoordinates.size() )
			{
				Tracer::error(ClassId, "Index overflow !");

				return;
			}
		}

		m_renderStateCoordinates[writeStateIndex] = this->getWorldCoordinates();
	}

	std::shared_ptr< Node >
	Node::createChild (const std::string & name, const CartesianFrame< float > & coordinates, uint32_t sceneTimeMS) noexcept
	{
		if ( name == Root )
		{
			TraceError{ClassId} << "The node name '" << Root << "' is reserved !";

			return nullptr;
		}

		if ( m_children.contains(name) )
		{
			TraceError{ClassId} << "The node name '" << name << "' is already used at this level !";

			return nullptr;
		}

		if ( m_depth >= MaxDepth ) [[unlikely]]
		{
			TraceError{ClassId} << "The node '" << name << "' would sit " << m_depth + 1 << " levels under the root, beyond the " << MaxDepth << " allowed : refused !";

			return nullptr;
		}

		this->notify(SubNodeCreating, this->shared_from_this());

		auto subNode = m_children.emplace(name, std::make_shared< Node >(name, this->shared_from_this(), sceneTimeMS, coordinates)).first->second;

		this->observe(subNode.get());

		this->notify(SubNodeCreated, subNode);

		return subNode;
	}

	void
	Node::onLocationDataUpdate () noexcept
	{
		if ( this->isRoot() )
		{
			Tracer::warning(ClassId, "The root node cannot changes its location !");

			return;
		}

		/* Dispatch the movement to every component. */
		if ( this->parent()->isRoot() )
		{
			this->onContainerMove(m_logicStateCoordinates);
		}
		else
		{
			this->onContainerMove(this->getWorldCoordinates());
		}

		/* Dispatch the movement to every sub node. */
		for ( const auto & subNode : m_children | std::views::values )
		{
			subNode->onLocationDataUpdate();
		}

		/* The location has been changed, so the physics simulation must be relaunched. */
		this->pauseSimulation(false);
	}

	bool
	Node::attachToJoint (const std::shared_ptr< AbstractEntity > & body, const std::string & jointName, const CartesianFrame< float > & offset, Constraint::FollowScale scaling) noexcept
	{
		if ( jointName.empty() )
		{
			TraceError{ClassId} << "The node '" << this->name() << "' cannot follow a joint without a name !";

			return false;
		}

		return this->followJoint(Constraint::Target{body, jointName, offset}, scaling);
	}

	bool
	Node::attachToJoint (const std::shared_ptr< AbstractEntity > & body, size_t jointIndex, const CartesianFrame< float > & offset, Constraint::FollowScale scaling) noexcept
	{
		return this->followJoint(Constraint::Target{body, jointIndex, offset}, scaling);
	}

	bool
	Node::followJoint (const Constraint::Target & joint, Constraint::FollowScale scaling) noexcept
	{
		return this->constrain(std::make_unique< Constraint::Follow >(JointConstraint, std::vector< Constraint::Target >{joint}, Constraint::FollowSettings{.scaling = scaling}));
	}

	void
	Node::detachFromJoint () noexcept
	{
		this->releaseConstraint(JointConstraint);
	}

	bool
	Node::isAttachedToJoint () const noexcept
	{
		return this->constraint(JointConstraint) != nullptr;
	}

	Constraint::Abstract *
	Node::constraint (const std::string & name) const noexcept
	{
		const auto * held = m_constraints != nullptr ? m_constraints->find(name) : nullptr;

		return held != nullptr ? held->constraint.get() : nullptr;
	}

	std::string
	Node::refusalOf (Constraint::Abstract & constraint) const noexcept
	{
		if ( this->isRoot() )
		{
			return "it is the root of the scene";
		}

		if ( auto fault = constraint.fault(); !fault.empty() )
		{
			return fault;
		}

		if ( m_constraints != nullptr && m_constraints->list().full() && m_constraints->find(constraint.name()) == nullptr )
		{
			return "it has " + std::to_string(Constraint::Set::MaxConstraints) + " constraints already, the most a node can have";
		}

		for ( auto & target : constraint.targets() )
		{
			const auto entity = target.entity();

			if ( entity == nullptr || &entity->parentScene() != &this->parentScene() )
			{
				return target.label() + " is not in the same scene";
			}

			if ( const auto way = this->dependencyOf(entity); !way.empty() )
			{
				return "the place of '" + entity->name() + "' depends on its own (" + way + ')';
			}

			if ( target.search() == Constraint::Target::Search::NoJoint )
			{
				return "there is no " + target.label() + ", its skeleton has no such joint";
			}
		}

		return {};
	}

	bool
	Node::constrain (std::unique_ptr< Constraint::Abstract > constraint) noexcept
	{
		if ( constraint == nullptr )
		{
			TraceError{ClassId} << "The node '" << this->name() << "' was given a null constraint !";

			return false;
		}

		if ( const auto refusal = this->refusalOf(*constraint); !refusal.empty() )
		{
			TraceError{ClassId} << "The node '" << this->name() << "' cannot have the constraint '" << constraint->name() << "' (" << constraint->kind() << ") : " << refusal << " !";

			return false;
		}

		if ( m_constraints == nullptr )
		{
			m_constraints = std::make_unique< Constraint::Set >(m_logicStateCoordinates);

			this->parentScene().requestConstraintSolving(this->weak_from_this());
		}

		const auto wasCarried = m_constraints->isCarrying();
		const auto * former = m_constraints->find(constraint->name());
		const auto wasBranchShared = former != nullptr && former->isBranchShared;

		const auto isBranchShared = constraint->isCarrying() && std::ranges::any_of(constraint->targets(), [this] (const Constraint::Target & target) {
			const auto entity = target.entity();
			const auto * node = entity != nullptr ? entity->as< Node >() : nullptr;

			return node != nullptr && !node->isRoot() && node->branch() == this->branch();
		});

		if ( !m_constraints->put({.constraint = std::move(constraint), .isBranchShared = isBranchShared}, m_logicStateCoordinates) )
		{
			return false;
		}

		if ( const auto isCarriedNow = m_constraints->isCarrying(); isCarriedNow && !wasCarried )
		{
			m_wasMovable = this->isMovable();

			this->setMovingAbility(false);
			this->suspendCollision();
		}
		else if ( wasCarried && !isCarriedNow )
		{
			this->letGo(wasBranchShared);
		}

		/* At once, for whoever reads its place in this cycle. */
		if ( const auto place = m_constraints->solve(*this, 0.0F); place.has_value() )
		{
			this->setLocalCoordinates(place.value());
		}

		return true;
	}

	bool
	Node::releaseConstraint (const std::string & name) noexcept
	{
		if ( m_constraints == nullptr )
		{
			return false;
		}

		const auto wasCarried = m_constraints->isCarrying();
		const auto held = m_constraints->take(name, m_logicStateCoordinates);

		if ( !held.has_value() )
		{
			return false;
		}

		if ( wasCarried && !m_constraints->isCarrying() )
		{
			this->letGo(held->isBranchShared);
		}

		return true;
	}

	std::string
	Node::refusalOf (const Physics::Joint::Abstract & joint, const std::shared_ptr< AbstractEntity > & other) const noexcept
	{
		if ( this->isRoot() )
		{
			return "it is the root of the scene";
		}

		if ( auto fault = joint.fault(); !fault.empty() )
		{
			return fault;
		}

		if ( m_physicsJoints != nullptr && m_physicsJoints->list().full() && m_physicsJoints->find(joint.name()) == nullptr )
		{
			return "it has " + std::to_string(PhysicsJointSet::MaxJoints) + " joints already, the most a node can own";
		}

		const auto * node = other != nullptr ? other->as< Node >() : nullptr;

		if ( !this->isMovable() && (node == nullptr || !node->isMovable()) )
		{
			return other != nullptr ? "the physics moves neither it nor '" + other->name() + '\'' : std::string{"the physics does not move it"};
		}

		if ( other == nullptr )
		{
			return {};
		}

		if ( other->isRemovedFromScene() || &other->parentScene() != &this->parentScene() )
		{
			return '\'' + other->name() + "' is not in the same scene";
		}

		if ( node == this )
		{
			return "it would be joined to itself";
		}

		if ( node != nullptr && (hangsFrom(*node, this) || hangsFrom(*this, node)) )
		{
			return "one hangs from the other ('" + other->name() + "') in the scene graph, which would move it twice: put both under the root";
		}

		return {};
	}

	bool
	Node::join (std::unique_ptr< Physics::Joint::Abstract > joint, const std::shared_ptr< AbstractEntity > & other) noexcept
	{
		if ( joint == nullptr )
		{
			TraceError{ClassId} << "The node '" << this->name() << "' was given a null joint !";

			return false;
		}

		if ( const auto refusal = this->refusalOf(*joint, other); !refusal.empty() )
		{
			TraceError{ClassId} << "The node '" << this->name() << "' cannot have the joint '" << joint->name() << "' (" << joint->kind() << ") : " << refusal << " !";

			return false;
		}

		/* The axes of the joint: its X along the axis that was given, the two others wherever they fall. */
		PhysicsJointSet::Place own{.anchor = joint->attachment().anchor};
		own.frame.rotationFromTo(Vector< 3, float >::positiveX(), joint->attachment().axis);

		const auto place = this->getWorldCoordinates();
		const auto rotation = place.toQuaternion();
		const auto point = place.position() + rotation.rotatedVector(own.anchor);
		const auto frame = rotation * own.frame;
		PhysicsJointSet::Place there{.anchor = point, .frame = frame};

		if ( other != nullptr )
		{
			const auto otherPlace = other->getWorldCoordinates();
			const auto back = otherPlace.toQuaternion().conjugated();

			there = {.anchor = back.rotatedVector(point - otherPlace.position()), .frame = back * frame};
		}

		if ( const auto & rest = joint->attachment().rest; rest.has_value() )
		{
			there.frame = rest->normalized() * own.frame;
		}

		const auto isPut = this->ownPhysicsJoints().put({.joint = std::move(joint), .other = other, .own = own, .there = there, .isToWorld = other == nullptr});

		if ( isPut )
		{
			wakeUp(*this);

			if ( other != nullptr )
			{
				wakeUp(*other);
			}
		}

		return isPut;
	}

	PhysicsJointSet &
	Node::ownPhysicsJoints () noexcept
	{
		if ( m_physicsJoints == nullptr )
		{
			m_physicsJoints = std::make_shared< PhysicsJointSet >();

			this->parentScene().requestPhysicsJoints(this->weak_from_this());
		}

		return *m_physicsJoints;
	}

	bool
	Node::setPassingThrough (const std::shared_ptr< AbstractEntity > & other, bool isPassed) noexcept
	{
		if ( other == nullptr || other.get() == this || this->isRoot() || other->isRemovedFromScene() || &other->parentScene() != &this->parentScene() )
		{
			TraceError{ClassId} << "The node '" << this->name() << "' cannot go through " << (other != nullptr ? '\'' + other->name() + '\'' : std::string{"nothing"}) << " : the two are different objects of one scene, and none is its root !";

			return false;
		}

		this->ownPhysicsJoints().setPassed(other, isPassed);

		return true;
	}

	bool
	Node::letFall (const RagdollFall & fall) noexcept
	{
		std::string fault;
		std::shared_ptr< const Ragdoll::Rig > rig;

		if ( this->isRoot() )
		{
			fault = "it is the root of the scene";
		}
		else if ( m_ragdoll != nullptr )
		{
			fault = "it already fell";
		}
		else if ( const auto mass = fall.mass > 0.0F ? fall.mass : this->getBodyPhysicalProperties().mass(); !std::isfinite(fall.mass) || fall.mass < 0.0F || !(mass > 0.0F) )
		{
			fault = "it has no weight";
		}
		else if ( fall.blast.has_value() && !fall.blast->fault().empty() )
		{
			fault = "of the blast: " + std::string{fall.blast->fault()};
		}
		else
		{
			rig = Ragdoll::findRig(*this);

			if ( rig == nullptr )
			{
				fault = "no body is described for its meshes, or they are not loaded";
			}
		}

		if ( rig == nullptr )
		{
			TraceError{ClassId} << "The character of the node '" << this->name() << "' cannot be left to fall : " << fault << " !";

			return false;
		}

		m_ragdoll = std::make_unique< Ragdoll >(std::move(rig), fall);

		this->parentScene().requestRagdoll(this->weak_from_this());

		return true;
	}

	bool
	Node::releasePhysicsJoint (const std::string & name) noexcept
	{
		const auto held = m_physicsJoints != nullptr ? m_physicsJoints->take(name) : std::nullopt;

		if ( !held.has_value() )
		{
			return false;
		}

		wakeUp(*this);

		if ( const auto other = held->other.lock(); other != nullptr )
		{
			wakeUp(*other);
		}

		return true;
	}

	Physics::Joint::Abstract *
	Node::physicsJoint (const std::string & name) const noexcept
	{
		const auto * held = m_physicsJoints != nullptr ? m_physicsJoints->find(name) : nullptr;

		return held != nullptr ? held->joint.get() : nullptr;
	}

	void
	Node::breakPhysicsJoint (const Physics::Joint::Abstract & joint) noexcept
	{
		if ( this->physicsJoint(joint.name()) == &joint && this->releasePhysicsJoint(joint.name()) )
		{
			this->notify(PhysicsJointBroken, joint.name());
		}
	}

	void
	Node::releaseOrphanConstraints () noexcept
	{
		/* NOTE: One at a time: taking one out moves the others. */
		for ( size_t count = m_constraints->list().size(); count > 0; --count )
		{
			const auto & list = m_constraints->list();

			const auto * const orphan = std::ranges::find_if(list, [] (const Constraint::Set::Held & held) {
				return std::ranges::all_of(std::as_const(*held.constraint).targets(), &Constraint::Target::isGone);
			});

			if ( orphan == list.end() )
			{
				return;
			}

			/* NOTE: A copy: the constraint goes with its name. */
			const auto name = orphan->constraint->name();

			this->releaseConstraint(name);
		}
	}

	void
	Node::solveConstraints (float seconds) noexcept
	{
		if ( m_constraints == nullptr || m_constraints->list().empty() )
		{
			return;
		}

		if ( const auto place = m_constraints->solve(*this, seconds); place.has_value() )
		{
			this->setLocalCoordinates(place.value());
		}

		if ( m_constraints->isCarrying() )
		{
			m_constraints->recordPlace(this->getWorldCoordinates());
		}
	}

	void
	Node::letGo (bool isBranchShared) noexcept
	{
		if ( isBranchShared )
		{
			this->moveUnderRoot();

			m_constraints->settleAt(m_logicStateCoordinates);
		}

		this->setMovingAbility(m_wasMovable);
		this->resumeCollision();

		/* The centre of mass from the origin of the node, along its axes. */
		const auto place = this->getWorldCoordinates();
		const auto rotation = place.toQuaternion();
		const auto centerOfMass = rotation.conjugated().rotatedVector(this->getWorldCenterOfMass() - place.position());

		if ( const auto motion = m_constraints->motion(centerOfMass); motion.has_value() )
		{
			/* What carried it has not moved yet in this cycle, everything else has: one step more, or the node would stop for one frame. */
			this->setWorldCoordinates(afterMotion(place, motion.value(), centerOfMass, WorldPhysicsUpdateCycleDurationS< float >));

			if ( m_wasMovable )
			{
				this->setLinearVelocity(motion->linear);
				this->setAngularVelocity(motion->angular);
			}
		}

		m_constraints->goOnFrom(m_logicStateCoordinates);
	}

	std::string
	Node::dependencyOf (const std::shared_ptr< const AbstractEntity > & entity) const noexcept
	{
		/** @brief An object the entity depends on, and the one that depends on it: its place in the list. */
		struct Step
		{
			std::shared_ptr< const AbstractEntity > entity;
			size_t from{0};
		};

		std::vector< Step > steps{{.entity = entity, .from = 0}};
		std::unordered_set< const AbstractEntity * > visited{entity.get()};

		const auto visit = [&steps, &visited] (std::shared_ptr< const AbstractEntity > next, size_t from) {
			if ( next != nullptr && visited.insert(next.get()).second )
			{
				steps.push_back({.entity = std::move(next), .from = from});
			}
		};

		/* NOTE: The list grows as it is read: the nearest objects first. It ends: each entity is visited once. */
		for ( size_t index = 0; index < steps.size(); ++index )
		{
			const auto current = steps[index].entity;

			if ( current.get() == this )
			{
				auto names = '\'' + current->name() + '\'';

				for ( auto step = index; step != 0; step = steps[step].from )
				{
					names.insert(0, '\'' + steps[steps[step].from].entity->name() + "' -> ");
				}

				return names;
			}

			const auto * node = current->as< Node >();

			if ( node == nullptr || node->isRoot() )
			{
				continue;
			}

			visit(node->parent(), index);

			if ( node->m_constraints == nullptr )
			{
				continue;
			}

			for ( const auto & held : node->m_constraints->list() )
			{
				for ( const auto & target : std::as_const(*held.constraint).targets() )
				{
					visit(target.entity(), index);
				}
			}
		}

		return {};
	}

	const Node *
	Node::branch () const noexcept
	{
		const auto * node = this;

		for ( auto parentNode = this->parent(); parentNode != nullptr && !parentNode->isRoot(); parentNode = parentNode->parent() )
		{
			node = parentNode.get();
		}

		return node;
	}

	void
	Node::moveUnderRoot () noexcept
	{
		const auto self = this->shared_from_this();
		const auto formerParent = m_parent.lock();
		const auto root = this->getRoot();

		if ( formerParent == nullptr || root == nullptr || formerParent == root )
		{
			return;
		}

		const auto worldPlace = this->getWorldCoordinates();

		/* NOTE: The former parent relays the notifications of its children by their names: out of both before any change. */
		formerParent->forget(this);
		formerParent->m_children.erase(this->name());

		if ( root->m_children.contains(this->name()) )
		{
			auto freeName = this->name();

			while ( root->m_children.contains(freeName) )
			{
				freeName += '-' + std::to_string(this->creationNumber());
			}

			TraceInfo{ClassId} << "The node '" << this->name() << "' is '" << freeName << "' under the root, where its name is used.";

			this->rename(std::move(freeName));
		}

		root->m_children.emplace(this->name(), self);
		root->observe(this);

		m_parent = root;
		m_logicStateCoordinates = worldPlace;

		/* The levels of everything it carries. */
		const auto levels = m_depth - 1U;

		std::vector< Node * > pending{this};

		while ( !pending.empty() )
		{
			auto * node = pending.back();
			pending.pop_back();

			node->m_depth -= levels;

			for ( const auto & subNode : node->m_children | std::views::values )
			{
				pending.push_back(subNode.get());
			}
		}
	}

	void
	Node::setWorldCoordinates (const CartesianFrame< float > & worldPlace) noexcept
	{
		const auto parentNode = m_parent.lock();

		if ( parentNode == nullptr )
		{
			return;
		}

		if ( parentNode->isRoot() )
		{
			this->setLocalCoordinates(worldPlace);

			return;
		}

		/* NOTE: Nothing under a parent of null size can be placed. */
		if ( const auto worldInParent = parentNode->getWorldCoordinates().getModelMatrix().tryInverse(); worldInParent.has_value() )
		{
			const auto parts = decomposeTRS(worldInParent.value() * worldPlace.getModelMatrix());

			this->setLocalCoordinates(CartesianFrame< float >::fromQuaternion(parts.translation, parts.rotation, parts.scale));
		}
	}

	bool
	Node::onProcessLogics (const Scene & scene) noexcept
	{
		/* What held it is gone: it falls from there. */
		if ( m_constraints != nullptr ) [[unlikely]]
		{
			this->releaseOrphanConstraints();
		}

		this->updateAnimations(scene.cycle());

		/* NOTE: Counted in cycles, the microseconds derived (the integer 16666 µs step lost 40 µs per second). */
		++m_lifetimeCycles;
		m_lifetime = logicCyclesToMicroseconds(m_lifetimeCycles);

		/* NOTE: Check if the node has disabled its ability to move. */
		/* A withdrawn collision model (setCollisionModel(nullptr)) is NO body at all: integrated here without a model it
		 * free-fell through the ground (a paladin's corpse, 2026-10-07). It stays where it is until a model is set. */
		if ( !this->isMovable() || !this->isCollidable() || this->isCollisionModelWithdrawn() )
		{
			/* A kinematic character that is no body any more is no longer stepped by its controller: the velocity that
			 * mirrored its last motion (Scene::resolveCollisions(), step 0) would say it still moves, for ever. */
			if ( this->hasVelocity() && this->characterController() != nullptr )
			{
				this->setKinematicLinearVelocity({});
			}

			return false;
		}

		/* NOTE: Apply scene modifiers to modify acceleration vectors.
		 * This can resume the physics simulation. */
		scene.forEachModifiers([this] (const auto & modifier) {
			/* NOTE: Avoid working on the same Node. */
			if ( this == &modifier.parentEntity() )
			{
				return;
			}

			const auto modifierForce = modifier.getForceAppliedTo(*this);

			this->addForce(modifierForce);
		});

		/* NOTE: If the physics engine has determined that the entity
		 * does not need physics calculation, we stop here. */
		if ( this->isSimulationPaused() )
		{
			return false;
		}

		/* A body with a collision model is in the physics octree: the scene's physics step integrates it, and its
		 * islands put it to sleep (P5). */
		return this->updateSimulation(scene.physicalEnvironmentProperties(), this->hasCollisionModel());
	}

	void
	Node::onContentModified () noexcept
	{
		/* Not yet owned by a shared pointer (still being built): no scene observes it yet. shared_from_this() would
		 * abort (-fno-exceptions). */
		if ( const auto self = this->weak_from_this().lock(); self != nullptr )
		{
			this->notify(EntityContentModified, self);
		}
	}

	std::shared_ptr< Node >
	Node::getRoot () noexcept
	{
		auto currentNode = this->shared_from_this();

		while ( !currentNode->isRoot() )
		{
			currentNode = currentNode->m_parent.lock();
		}

		return currentNode;
	}

	std::shared_ptr< const Node >
	Node::getRoot () const noexcept
	{
		auto currentNode = this->shared_from_this();

		while ( !currentNode->isRoot() )
		{
			currentNode = currentNode->m_parent.lock();
		}

		return currentNode;
	}

	std::shared_ptr< Node >
	Node::findChild (const std::string & name) const noexcept
	{
		const auto nodeIt = m_children.find(name);

		return nodeIt != m_children.cend() ? nodeIt->second : nullptr;
	}

	bool
	Node::destroyChild (const std::string & name) noexcept
	{
		const auto nodeIt = m_children.find(name);

		if ( nodeIt == m_children.end() )
		{
			return false;
		}

		/* ⚠️ Same teardown as trimTree(), never a bare erase: the scene erases a node from its
		 * physics octree on SubNodeDeleting, and the registries holding a component (LightSet,
		 * AVConsoleManager) release it on the *Destroyed notifications destroyTree() emits.
		 * A bare erase leaves the subtree in that octree, and its components registered: a retired
		 * explosion sprite once stayed drawn and traced for the rest of the session, frozen on its
		 * last frame. The copy keeps the child alive until its teardown is over. */
		const auto subNode = nodeIt->second;

		/* NOTE: Said gone BEFORE the scene erases it: from then on nothing files it in the physics octree again. */
		subNode->declareRemovedFromScene();

		this->notify(SubNodeDeleting, subNode);

		subNode->destroyTree();

		m_children.erase(name);

		this->notify(SubNodeDeleted, this->shared_from_this());

		return true;
	}

	void
	Node::destroyChildren () noexcept
	{
		if ( m_children.empty() )
		{
			return;
		}

		/* ⚠️ Every descendant announces its own removal, not only the subtree's top: the scene
		 * erases from its physics octree exactly the node carried by SubNodeDeleting, so a child left
		 * unannounced stays there as an orphan. The notification reaches the
		 * scene through each ancestor's forwarding, which only relays a node still present in
		 * its parent's children — hence announce and tear down BEFORE clearing the map. */
		for ( const auto & [name, child] : m_children )
		{
			child->declareRemovedFromScene();

			this->notify(SubNodeDeleting, child);

			child->destroyTree();
		}

		m_children.clear();

		this->notify(SubNodeDeleted, this->shared_from_this());
	}

	void
	Node::discard () noexcept
	{
		if ( this->isRoot() )
		{
			Tracer::error(ClassId, "You cannot discard the root Node !");

			return;
		}

		this->enableFlag(IsDiscardable);
	}

	void
	Node::destroyTree () noexcept
	{
		this->declareRemovedFromScene();

		this->clearComponents();

		this->destroyChildren();
	}

	void
	Node::trimTree () noexcept
	{
		auto nodeIt = std::begin(m_children);

		while ( nodeIt != std::end(m_children) )
		{
			const auto & subNode = nodeIt->second;

			if ( subNode->isDiscardable() )
			{
				subNode->declareRemovedFromScene();

				this->notify(SubNodeDeleting, subNode);

				subNode->destroyTree();

				nodeIt = m_children.erase(nodeIt);

				this->notify(SubNodeDeleted, this->shared_from_this());
			}
			else
			{
				/* NOTE: We go deeper in this node. */
				subNode->trimTree();

				++nodeIt;
			}
		}
	}

	size_t
	Node::getDepth () const noexcept
	{
		if ( this->isRoot() )
		{
			return 0;
		}

		size_t depth = 0;

		auto parent = m_parent.lock();

		while ( !parent->isRoot() )
		{
			depth++;

			parent = parent->m_parent.lock();
		}

		return depth;
	}

	void
	Node::accelerate (float power) noexcept
	{
		if ( this->isRoot() )
		{
			Tracer::warning(ClassId, "You can't set impulse to the root node !");

			return;
		}

		if ( this->parent()->isRoot() )
		{
			this->addForce(m_logicStateCoordinates.forwardVector().scale(power));
		}
		else
		{
			this->addForce(this->getWorldCoordinates().forwardVector().scale(power));
		}
	}
	
	Vector< 3, float >
	Node::getWorldVelocity () const noexcept
	{
		auto velocity = this->linearVelocity();

		auto parent = m_parent.lock();

		while ( parent != nullptr )
		{
			velocity += parent->linearVelocity();

			parent = parent->m_parent.lock();
		}

		return velocity;
	}

	Vector< 3, float >
	Node::getWorldCenterOfMass () const noexcept
	{
		if ( this->isRoot() )
		{
			/* NOTE: Returns the origin. */
			return {};
		}

		const auto worldFrame = this->parent()->isRoot() ? m_logicStateCoordinates : this->getWorldCoordinates();

		/* The explicit centre of mass, else the centroid of the collision shape (P3, decision 8b): the point the physics
		 * turns the body about. */
		const auto * model = this->hasCollisionModel() ? this->collisionModel() : nullptr;

		return worldFrame.position() + (worldFrame.getRotationMatrix3() * Physics::localCenterOfMass(this->getBodyPhysicalProperties(), model, worldFrame.scalingFactor()));
	}

	bool
	Node::onUnhandledNotification (const ObservableTrait * observable, int notificationCode, const Base::Any & data) noexcept
	{
		if ( observable->is(Component::Abstract::getClassUID()) || observable->is(BodyPhysicalProperties::getClassUID()) )
		{
			/* NOTE: Avoid an automatic observer release. */
			return true;
		}

		if ( observable->is(Node::getClassUID()) )
		{
			/* Found by its name, the key of the children, which never changes: walking them cost 43 ms per logic cycle under a
			 * root of 10 000 balls, each impact being a notification (2026-12-26). ⚠️ Asking the emitter for its parent is NOT the
			 * same question: a node taken out of the children keeps its parent as long as something holds it, and must no longer be
			 * relayed to the scene. */
			const auto * const emitter = static_cast< const Node * >(observable);

			if ( const auto childIt = m_children.find(emitter->name()); childIt != m_children.end() && childIt->second.get() == emitter )
			{
				this->notify(notificationCode, data);

				return true;
			}
		}

		/* NOTE: Don't know what it is, goodbye! */
		TraceDebug{ClassId} <<
			"Received an unhandled notification (Code:" << notificationCode << ") from observable (UID:" << observable->classUID() << ")  ! "
			"Forgetting it ...";

		return false;
	}

	bool
	Node::setLocalOrientation (const std::optional< Quaternion< float > > & orientation) noexcept
	{
		if ( !orientation.has_value() )
		{
			return false;
		}

		this->setLocalCoordinates(CartesianFrame< float >::fromQuaternion(m_logicStateCoordinates.position(), orientation.value(), m_logicStateCoordinates.scalingFactor()));

		return true;
	}

	bool
	Node::setLocalAngle (size_t axis, const Variant & value) noexcept
	{
		/* What the animation turns is the node without its constraints: they are applied to it at the end of the cycle. */
		const auto orientation = m_constraints != nullptr ? m_constraints->ownRotation(m_logicStateCoordinates) : m_logicStateCoordinates.toQuaternion();

		if ( !this->setLocalOrientation(this->animatedAngle(orientation, axis, value)) )
		{
			return false;
		}

		this->angleWasSet(m_logicStateCoordinates.toQuaternion());

		return true;
	}

	bool
	Node::playAnimation (uint8_t animationID, const Variant & value, size_t /*cycle*/) noexcept
	{
		switch ( animationID )
		{
			case LocalCoordinates :
				this->setLocalCoordinates(value.asCartesianFrameFloat());
				return true;

			case LocalPosition :
				this->setPosition(value.asVector3Float(), TransformSpace::Local);
				return true;

			case LocalXPosition :
				this->setXPosition(value.asFloat(), TransformSpace::Local);
				return true;

			case LocalYPosition :
				this->setYPosition(value.asFloat(), TransformSpace::Local);
				return true;

			case LocalZPosition :
				this->setZPosition(value.asFloat(), TransformSpace::Local);
				return true;

			case LocalTranslation :
				this->move(value.asVector3Float(), TransformSpace::Local);
				return true;

			case LocalXTranslation :
				this->moveX(value.asFloat(), TransformSpace::Local);
				return true;

			case LocalYTranslation :
				this->moveY(value.asFloat(), TransformSpace::Local);
				return true;

			case LocalZTranslation :
				this->moveZ(value.asFloat(), TransformSpace::Local);
				return true;

			case LocalRotation :
				return this->setLocalOrientation(AbstractEntity::animatedOrientation(value));

			case LocalXRotation :
				this->pitch(value.asFloat(), TransformSpace::Local);
				return true;

			case LocalYRotation :
				this->yaw(value.asFloat(), TransformSpace::Local);
				return true;

			case LocalZRotation :
				this->roll(value.asFloat(), TransformSpace::Local);
				return true;

			case ParentPosition :
				this->setPosition(value.asVector3Float(), TransformSpace::Parent);
				return true;

			case ParentXPosition :
				this->setXPosition(value.asFloat(), TransformSpace::Parent);
				return true;

			case ParentYPosition :
				this->setYPosition(value.asFloat(), TransformSpace::Parent);
				return true;

			case ParentZPosition :
				this->setZPosition(value.asFloat(), TransformSpace::Parent);
				return true;

			case ParentTranslation :
				this->move(value.asVector3Float(), TransformSpace::Parent);
				return true;

			case ParentXTranslation :
				this->moveX(value.asFloat(), TransformSpace::Parent);
				return true;

			case ParentYTranslation :
				this->moveY(value.asFloat(), TransformSpace::Parent);
				return true;

			case ParentZTranslation :
				this->moveZ(value.asFloat(), TransformSpace::Parent);
				return true;

			case ParentRotation :
				return this->setLocalOrientation(AbstractEntity::animatedOrientation(value));

			case ParentXRotation :
				this->pitch(value.asFloat(), TransformSpace::Parent);
				return true;

			case ParentYRotation :
				this->yaw(value.asFloat(), TransformSpace::Parent);
				return true;

			case ParentZRotation :
				this->roll(value.asFloat(), TransformSpace::Parent);
				return true;

			case WorldPosition :
				this->setPosition(value.asVector3Float(), TransformSpace::World);
				return true;

			case WorldXPosition :
				this->setXPosition(value.asFloat(), TransformSpace::World);
				return true;

			case WorldYPosition :
				this->setYPosition(value.asFloat(), TransformSpace::World);
				return true;

			case WorldZPosition :
				this->setZPosition(value.asFloat(), TransformSpace::World);
				return true;

			case WorldTranslation :
				this->move(value.asVector3Float(), TransformSpace::World);
				return true;

			case WorldXTranslation :
				this->moveX(value.asFloat(), TransformSpace::World);
				return true;

			case WorldYTranslation :
				this->moveY(value.asFloat(), TransformSpace::World);
				return true;

			case WorldZTranslation :
				this->moveZ(value.asFloat(), TransformSpace::World);
				return true;

			case WorldRotation :
			{
				auto orientation = AbstractEntity::animatedOrientation(value);

				if ( const auto parentNode = this->parent(); orientation.has_value() && parentNode != nullptr && !parentNode->isRoot() )
				{
					orientation = parentNode->getWorldCoordinates().toQuaternion().conjugated() * orientation.value();
				}

				return this->setLocalOrientation(orientation);
			}

			case WorldXRotation :
				this->pitch(value.asFloat(), TransformSpace::World);
				return true;

			case WorldYRotation :
				this->yaw(value.asFloat(), TransformSpace::World);
				return true;

			case WorldZRotation :
				this->roll(value.asFloat(), TransformSpace::World);
				return true;

			case LocalXAngle :
				return this->setLocalAngle(X, value);

			case LocalYAngle :
				return this->setLocalAngle(Y, value);

			case LocalZAngle :
				return this->setLocalAngle(Z, value);

			default:
				break;
		}

		return false;
	}
}
