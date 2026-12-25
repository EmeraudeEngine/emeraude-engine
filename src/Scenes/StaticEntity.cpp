/*
 * src/Scenes/StaticEntity.cpp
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

#include "StaticEntity.hpp"

/* STL inclusions. */
#include <algorithm>
#include <atomic>
#include <utility>

/* Local inclusions. */
#include "Any.hpp"
#include "ObservableTrait.hpp"
#include "Physics/BodyPhysicalProperties.hpp"
#include "Scenes/Component/Abstract.hpp"
#include "Scenes/Scene.hpp"
#include "Variant.hpp"

namespace EmEn::Scenes
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Physics;

	void
	StaticEntity::setScalingFactor (const Vector< 3, float > & factor) noexcept
	{
		m_logicStateCoordinates.setScalingFactor(factor);

		this->onLocationDataUpdate();
	}

	void
	StaticEntity::scale (const Vector< 3, float > & factor, TransformSpace transformSpace) noexcept
	{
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
	StaticEntity::scale (float factor, TransformSpace transformSpace) noexcept
	{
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
	StaticEntity::scaleX (float factor, TransformSpace transformSpace) noexcept
	{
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
	StaticEntity::scaleY (float factor, TransformSpace transformSpace) noexcept
	{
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
	StaticEntity::scaleZ (float factor, TransformSpace transformSpace) noexcept
	{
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

	bool
	StaticEntity::onProcessLogics (const Scene & scene) noexcept
	{
		this->updateAnimations(scene.cycle());

		return false;
	}

	void
	StaticEntity::onContentModified () noexcept
	{
		/* Not yet owned by a shared pointer (still being built): no scene observes it yet. shared_from_this() would
		 * abort (-fno-exceptions). */
		if ( const auto self = this->weak_from_this().lock(); self != nullptr )
		{
			this->notify(EntityContentModified, self);
		}

		this->requestLogics();
	}

	void
	StaticEntity::requestLogics () const noexcept
	{
		/* NOTE: Null while the entity is being built (the scene asks once it holds it) and while it is being destroyed. */
		auto self = this->weak_from_this();

		if ( self.expired() )
		{
			return;
		}

		/* The total order of these operations and of publishAndRest()'s is what makes a request impossible to lose: either
		 * the entity is seen at rest here, and queued, or the logic thread sees the request before it leaves the entity. */
		m_pendingWork.fetch_or(EverySlotPending | LogicsPending, std::memory_order_seq_cst);

		if ( !m_active.exchange(true, std::memory_order_seq_cst) )
		{
			this->parentScene().requestStaticEntityLogics(std::move(self));
		}
	}

	bool
	StaticEntity::needsLogics () const noexcept
	{
		if ( this->hasAnimations() || this->isLastExtentFromCollisionModel() )
		{
			return true;
		}

		bool needed = false;

		this->forEachComponent([&needed] (const Component::Abstract & component) {
			needed = needed || component.needsLogics();
		});

		return needed;
	}

	bool
	StaticEntity::runLogicCycle (const Scene & scene, size_t engineCycle) noexcept
	{
		m_pendingWork.fetch_and(~LogicsPending, std::memory_order_seq_cst);

		return this->processLogics(scene, engineCycle);
	}

	bool
	StaticEntity::publishAndRest (uint32_t writeStateIndex) noexcept
	{
		m_pendingWork.fetch_and(~(1U << writeStateIndex), std::memory_order_seq_cst);

		this->publishStateForRendering(writeStateIndex);

		if ( m_pendingWork.load(std::memory_order_seq_cst) != 0 || this->needsLogics() )
		{
			return false;
		}

		m_active.store(false, std::memory_order_seq_cst);

		if ( m_pendingWork.load(std::memory_order_seq_cst) == 0 )
		{
			return true;
		}

		/* A change came in between. Its author has queued the entity (it is active again: leave it to the requests), or saw
		 * it still active and relies on this list: it stays. */
		return m_active.exchange(true, std::memory_order_seq_cst);
	}

	bool
	StaticEntity::isPublicationCurrent () const noexcept
	{
		return std::ranges::all_of(m_renderStateCoordinates, [this] (const CartesianFrame< float > & published) {
			return
				published.position() == m_logicStateCoordinates.position() &&
				published.downwardVector() == m_logicStateCoordinates.downwardVector() &&
				published.backwardVector() == m_logicStateCoordinates.backwardVector() &&
				published.scalingFactor() == m_logicStateCoordinates.scalingFactor();
		});
	}

	bool
	StaticEntity::onUnhandledNotification (const ObservableTrait * observable, int notificationCode, const Base::Any & /*data*/) noexcept
	{
		if ( observable->is(BodyPhysicalProperties::getClassUID()) ) [[likely]]
		{
			return true;
		}

		/* NOTE: Don't know what it is, goodbye! */
		TraceDebug{ClassId} <<
			"Received an unhandled notification (Code:" << notificationCode << ") from observable (UID:" << observable->classUID() << ")  ! "
			"Forgetting it ...";

		return false;
	}

	bool
	StaticEntity::playAnimation (uint8_t animationID, const Variant & value, size_t /*cycle*/) noexcept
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
				// ...
				return true;

			case LocalXRotation :
				this->pitch(value.asFloat(), TransformSpace::Local);
				return true;

			case LocalYRotation :
				this->yaw(value.asFloat(), TransformSpace::Local);
				return true;

			case LocalZRotation :
				this->roll(value.asFloat(), TransformSpace::Local);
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
				// ...
				return true;

			case WorldXRotation :
				this->pitch(value.asFloat(), TransformSpace::World);
				return true;

			case WorldYRotation :
				this->yaw(value.asFloat(), TransformSpace::World);
				return true;

			case WorldZRotation :
				this->roll(value.asFloat(), TransformSpace::World);
				return true;

			default:
				break;
		}

		return false;
	}
}
