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
#include "Physics/BodyInertia.hpp"
#include "Physics/BodyPhysicalProperties.hpp"
#include "Physics/CollisionModelInterface.hpp"
#include "PixelFactory/Types.hpp"
#include "Scenes/AbstractEntity.hpp"
#include "Scenes/Component/Abstract.hpp"
#include "Scenes/Component/AbstractModifier.hpp" // IWYU pragma: keep (used through the generic lambda given to Scene::forEachModifiers())
#include "Scenes/JointAttachment.hpp"
#include "Scenes/Scene.hpp"
#include "Tracer.hpp"
#include "Variant.hpp"
#include "VertexFactory/GridQuad.hpp"

namespace EmEn::Scenes
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Base::PixelFactory;
	using namespace Base::VertexFactory;
	using namespace Graphics;
	using namespace Physics;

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
	Node::attachToJoint (const std::shared_ptr< AbstractEntity > & body, const std::string & jointName, const CartesianFrame< float > & offset, JointScale scaling) noexcept
	{
		if ( jointName.empty() )
		{
			TraceError{ClassId} << "The node '" << this->name() << "' cannot follow a joint without a name !";

			return false;
		}

		return this->follow(std::make_unique< JointAttachment >(body, jointName, offset, scaling, this->getWorldCoordinates().scalingFactor()));
	}

	bool
	Node::attachToJoint (const std::shared_ptr< AbstractEntity > & body, size_t jointIndex, const CartesianFrame< float > & offset, JointScale scaling) noexcept
	{
		return this->follow(std::make_unique< JointAttachment >(body, jointIndex, offset, scaling, this->getWorldCoordinates().scalingFactor()));
	}

	bool
	Node::follow (std::unique_ptr< JointAttachment > attachment) noexcept
	{
		const auto body = attachment->body();

		if ( this->isRoot() || body == nullptr || body->isRemovedFromScene() )
		{
			TraceError{ClassId} << "The node '" << this->name() << "' cannot follow a joint : " << (this->isRoot() ? "it is the root of the scene !" : "there is no body, or it left the scene !");

			return false;
		}

		if ( !attachment->isOffsetFinite() )
		{
			TraceError{ClassId} << "The node '" << this->name() << "' cannot follow a joint of '" << body->name() << "' : the offset is not finite !";

			return false;
		}

		if ( this->leads(body) )
		{
			TraceError{ClassId} << "The node '" << this->name() << "' cannot follow a joint of '" << body->name() << "', whose place depends on it !";

			return false;
		}

		if ( attachment->search() == JointAttachment::Search::NoJoint )
		{
			TraceError{ClassId} << "The node '" << this->name() << "' cannot follow the joint " << attachment->jointLabel() << " of '" << body->name() << "' : its skeleton has none !";

			return false;
		}

		if ( m_jointAttachment != nullptr )
		{
			if ( const auto formerBody = m_jointAttachment->body(); formerBody != nullptr )
			{
				formerBody->removeJointFollower(*this);
			}
		}
		else
		{
			m_wasMovable = this->isMovable();

			this->setMovingAbility(false);
			this->suspendCollision();
		}

		const auto * bodyNode = body->as< Node >();

		attachment->setBranchShared(bodyNode != nullptr && !bodyNode->isRoot() && bodyNode->branch() == this->branch());

		m_jointAttachment = std::move(attachment);

		body->addJointFollower(this->shared_from_this());

		/* At once, for whoever reads its place in this cycle. */
		if ( const auto place = m_jointAttachment->place(*this); place.has_value() )
		{
			this->setLocalCoordinates(place.value());
		}

		return true;
	}

	void
	Node::followJoint () noexcept
	{
		if ( m_jointAttachment == nullptr )
		{
			return;
		}

		const auto place = m_jointAttachment->place(*this);

		if ( !place.has_value() )
		{
			return;
		}

		this->setLocalCoordinates(place.value());

		m_jointAttachment->recordPlace(this->getWorldCoordinates());
	}

	void
	Node::detachFromJoint () noexcept
	{
		if ( m_jointAttachment == nullptr )
		{
			return;
		}

		const auto attachment = std::move(m_jointAttachment);

		if ( const auto body = attachment->body(); body != nullptr )
		{
			body->removeJointFollower(*this);
		}

		if ( attachment->isBranchShared() )
		{
			this->moveUnderRoot();
		}

		this->setMovingAbility(m_wasMovable);
		this->resumeCollision();

		/* The centre of mass from the origin of the node, along its axes. */
		const auto place = this->getWorldCoordinates();
		const auto rotation = place.toQuaternion();
		const auto centerOfMass = rotation.conjugated().rotatedVector(this->getWorldCenterOfMass() - place.position());
		const auto motion = attachment->motion(centerOfMass);

		if ( !motion.has_value() )
		{
			return;
		}

		/* The joint has not moved yet in this cycle, everything else has: one step more, or the node would stop for one frame. */
		this->setWorldCoordinates(afterMotion(place, motion.value(), centerOfMass, WorldPhysicsUpdateCycleDurationS< float >));

		if ( m_wasMovable )
		{
			this->setLinearVelocity(motion->linear);
			this->setAngularVelocity(motion->angular);
		}
	}

	bool
	Node::leads (const std::shared_ptr< const AbstractEntity > & entity) const noexcept
	{
		std::vector< std::shared_ptr< const AbstractEntity > > pending{entity};
		std::unordered_set< const AbstractEntity * > visited;

		while ( !pending.empty() )
		{
			const auto current = std::move(pending.back());
			pending.pop_back();

			if ( current.get() == this )
			{
				return true;
			}

			const auto * node = current != nullptr && visited.insert(current.get()).second ? current->as< Node >() : nullptr;

			if ( node == nullptr )
			{
				continue;
			}

			if ( auto parentNode = node->parent(); parentNode != nullptr )
			{
				pending.push_back(std::move(parentNode));
			}

			if ( node->m_jointAttachment != nullptr )
			{
				pending.push_back(node->m_jointAttachment->body());
			}
		}

		return false;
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
		if ( m_jointAttachment != nullptr && m_jointAttachment->isBodyGone() ) [[unlikely]]
		{
			this->detachFromJoint();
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
		if ( !this->setLocalOrientation(this->animatedAngle(m_logicStateCoordinates.toQuaternion(), axis, value)) )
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
