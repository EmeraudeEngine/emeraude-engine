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
#include <memory>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "Any.hpp"
#include "Graphics/RenderableInstance/Abstract.hpp"
#include "ObservableTrait.hpp"
#include "Physics/BodyPhysicalProperties.hpp"
#include "Scenes/Component/Abstract.hpp"
#include "Scenes/Component/ParticlesEmitter.hpp"
#include "Scenes/Scene.hpp"
#include "Scenes/StaticDrawTable.hpp"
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
	StaticEntity::canSettle () const noexcept
	{
		if ( this->hasAnimations() || this->isLastExtentFromCollisionModel() )
		{
			return false;
		}

		bool settled = true;

		/* NOTE: Only what draws counts. An emitter keeps its entity live: the ray-traced list places it like any other
		 * instance, the raster and shadow lists do not. */
		this->forEachComponent([&settled] (const Component::Abstract & component) {
			if ( !settled )
			{
				return;
			}

			if ( component.isComponent< Component::ParticlesEmitter >() )
			{
				settled = false;
			}
			else if ( component.getRenderableInstance() != nullptr )
			{
				settled = !component.needsLogics();
			}
		});

		return settled;
	}

	std::unique_ptr< StaticDrawTable::SettledEntity >
	StaticEntity::describeDrawing (uint32_t stateIndex) noexcept
	{
		auto settled = std::make_unique< StaticDrawTable::SettledEntity >();

		settled->creationNumber = this->creationNumber();
		settled->worldCoordinates = this->getWorldCoordinatesStateForRendering(stateIndex);
		settled->extent = this->publishedRenderExtent(stateIndex);

		m_settledSelectionVersion = 0;

		this->forEachComponent([this, &settled] (const Component::Abstract & component) {
			auto instance = component.getRenderableInstance();

			if ( instance == nullptr )
			{
				return;
			}

			m_settledSelectionVersion += instance->selectionVersion();

			settled->instanceRows.push_back(StaticDrawTable::InstanceRow::of(*instance));
			settled->instances.emplace_back(std::move(instance));
		});

		/* The entity drew nothing in that state: the frames leave it out. */
		if ( settled->extent.kind == RenderExtentKind::None )
		{
			settled->instanceRows.clear();
			settled->instances.clear();
		}

		return settled;
	}

	bool
	StaticEntity::isDrawSelectionOutdated () const noexcept
	{
		if ( m_drawState != DrawState::Settled )
		{
			return false;
		}

		uint32_t version = 0;

		this->forEachComponent([&version] (const Component::Abstract & component) {
			if ( const auto instance = component.getRenderableInstance(); instance != nullptr )
			{
				version += instance->selectionVersion();
			}
		});

		return version != m_settledSelectionVersion;
	}

	void
	StaticEntity::leaveDrawTable (StaticDrawTable & drawTable) noexcept
	{
		if ( m_drawState == DrawState::Unknown )
		{
			return;
		}

		m_drawState = DrawState::Unknown;

		drawTable.forget(this->weak_from_this().lock());
	}

	bool
	StaticEntity::publishAndRest (uint32_t writeStateIndex, StaticDrawTable & drawTable) noexcept
	{
		const auto pendingBefore = m_pendingWork.fetch_and(~(1U << writeStateIndex), std::memory_order_seq_cst);

		/* The slot is about to hold something else than the copy of the table, or may from now on: the frames read the
		 * entity again. */
		if ( m_drawState == DrawState::Unknown || ( m_drawState == DrawState::Settled && ( pendingBefore != 0 || !this->canSettle() ) ) )
		{
			drawTable.follow(this->weak_from_this(), this->creationNumber(), m_drawState == DrawState::Unknown);

			m_drawState = DrawState::Live;
		}

		this->publishStateForRendering(writeStateIndex);

		const auto pendingAfter = m_pendingWork.load(std::memory_order_seq_cst);

		/* Every slot holds the last state. A change made from here on sets the bits again: the next publication follows the
		 * entity anew, whatever the copy caught of it. */
		if ( m_drawState == DrawState::Live && pendingAfter == 0 && this->canSettle() )
		{
			drawTable.settle(this->describeDrawing(writeStateIndex));

			m_drawState = DrawState::Settled;
		}

		if ( pendingAfter != 0 || this->needsLogics() )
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
