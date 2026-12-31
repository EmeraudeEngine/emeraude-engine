/*
 * src/Scenes/PhysicsJointStep.cpp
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

#include "PhysicsJointStep.hpp"

/* STL inclusions. */
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "AbstractEntity.hpp"
#include "Constants.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Quaternion.hpp"
#include "Math/RigidMotion.hpp"
#include "Math/Vector.hpp"
#include "Node.hpp"
#include "Physics/Joint/Abstract.hpp"
#include "Physics/MovableTrait.hpp"
#include "Scenes/PhysicsJointSet.hpp"

namespace EmEn::Scenes
{
	using namespace Base::Math;

	namespace
	{
		using Body = PhysicsJointStep::Body;
		using Entities = PhysicsJointStep::Entities;

		/** @brief Above this speed (m/s, or rad/s) what a body hangs from wakes it up: the one of a platform that touches it. */
		constexpr float WakeSpeed{1.0e-3F};

		/** @brief Returns the row of an entity among the bodies, 0 when it is none of them. */
		[[nodiscard]]
		uint32_t
		rowOf (const AbstractEntity & entity, Entities entities) noexcept
		{
			const auto rows = entities.subspan(1);
			const auto found = std::ranges::lower_bound(rows, entity.creationNumber(), {}, [] (const std::shared_ptr< AbstractEntity > & candidate) {
				return candidate->creationNumber();
			});

			return found != rows.end() && found->get() == &entity ? static_cast< uint32_t >(std::distance(rows.begin(), found) + 1) : 0;
		}

		/** @brief Returns whether the solver moves a body, awake or asleep. */
		[[nodiscard]]
		bool
		isSolved (const Body & body) noexcept
		{
			return body.movable != nullptr;
		}

		/** @brief Returns whether the solver moves a body in this step. */
		[[nodiscard]]
		bool
		isAwake (const Body & body) noexcept
		{
			return body.movable != nullptr && body.dynamic;
		}

		/** @brief Wakes up a body that sleeps. Its island follows, at this step or at the next one. */
		void
		wake (uint32_t row, std::vector< Body > & bodies, Entities entities) noexcept
		{
			auto & body = bodies[row];

			if ( isSolved(body) && !body.dynamic )
			{
				body.dynamic = true;
				body.movable->accountSlowness(false);
				entities[row]->pauseSimulation(false);
			}
		}

		/** @brief Returns where a joint is in the world, from where it is on a thing. */
		[[nodiscard]]
		PhysicsJointSet::Place
		inWorld (const PhysicsJointSet::Place & place, const CartesianFrame< float > & thing) noexcept
		{
			const auto rotation = thing.toQuaternion();

			return {.anchor = thing.position() + rotation.rotatedVector(place.anchor), .frame = rotation * place.frame};
		}
	}

	void
	PhysicsJointStep::take (std::vector< std::weak_ptr< Node > > & nodes) noexcept
	{
		if ( nodes.empty() )
		{
			return;
		}

		for ( auto & requested : nodes )
		{
			if ( const auto node = requested.lock(); node != nullptr )
			{
				m_nodes.push_back({.node = requested, .joints = node->physicsJoints(), .creationNumber = node->creationNumber()});
			}
		}

		nodes.clear();

		std::ranges::sort(m_nodes, {}, &Jointed::creationNumber);
	}

	bool
	PhysicsJointStep::letGo (const Jointed & jointed, std::vector< Body > & bodies, Entities entities) noexcept
	{
		const auto node = jointed.node.lock();
		const auto isNodeGone = node == nullptr || node->isRemovedFromScene();
		auto & list = jointed.joints->list();

		for ( size_t index = 0; index < list.size(); )
		{
			const auto & held = list[index];
			const auto other = held.other.lock();
			const auto isOtherGone = !held.isToWorld && (other == nullptr || other->isRemovedFromScene());

			if ( !isNodeGone && !isOtherGone )
			{
				++index;

				continue;
			}

			/* What is left of the two is held no more: it falls. */
			if ( !isNodeGone )
			{
				wake(rowOf(*node, entities), bodies, entities);
			}
			else if ( !isOtherGone && other != nullptr )
			{
				wake(rowOf(*other, entities), bodies, entities);
			}

			list.erase(std::next(list.begin(), static_cast< std::ptrdiff_t >(index)));
		}

		return !isNodeGone;
	}

	void
	PhysicsJointStep::add (PhysicsJointSet::Held & held, const std::shared_ptr< Node > & node, std::vector< Body > & bodies, Entities entities) noexcept
	{
		Active active{.joint = held.joint, .own = held.own, .there = held.there, .node = node, .other = held.other.lock()};

		active.ownRow = rowOf(*node, entities);
		active.otherRow = active.other != nullptr ? rowOf(*active.other, entities) : 0;

		if ( active.other != nullptr && !held.joint->attachment().isColliding )
		{
			m_apart.emplace_back(std::minmax(node->creationNumber(), active.other->creationNumber()));
		}

		const auto isOwnSolved = isSolved(bodies[active.ownRow]);
		const auto isOtherSolved = isSolved(bodies[active.otherRow]);

		held.isHolding = isOwnSolved || isOtherSolved;

		if ( !held.isHolding )
		{
			held.lastSupport.reset();

			return;
		}

		auto isMoved = held.joint->takeChange();

		if ( isOwnSolved != isOtherSolved && !(isOwnSolved && held.isToWorld) )
		{
			/* One side is moved by something else, or by nothing: its velocity is the one of its last motion. It was moved before this step: the
			 * solver takes it from where it was to where it is, or what hangs from it would run one cycle ahead. */
			const auto place = isOwnSolved ? active.other->getWorldCoordinates() : node->getWorldCoordinates();

			active.supportStart = place;

			if ( held.lastSupport.has_value() && held.lastSupportStep + 1 == m_step )
			{
				active.supportStart = held.lastSupport;
				active.supportMotion = motionBetween(RigidTravel< float >{.from = *held.lastSupport, .to = place}, isOwnSolved ? held.there.anchor : held.own.anchor, WorldPhysicsUpdateCycleDurationS< float >);
				isMoved = isMoved || active.supportMotion.linear.lengthSquared() > WakeSpeed * WakeSpeed || active.supportMotion.angular.lengthSquared() > WakeSpeed * WakeSpeed;
			}

			held.lastSupport = place;
			held.lastSupportStep = m_step;
		}

		if ( isMoved )
		{
			wake(active.ownRow, bodies, entities);
			wake(active.otherRow, bodies, entities);
		}

		m_actives.push_back(std::move(active));
	}

	void
	PhysicsJointStep::begin (std::vector< Body > & bodies, Entities entities) noexcept
	{
		++m_step;

		m_actives.clear();
		m_apart.clear();
		m_links.clear();
		m_linkSources.clear();
		m_broken.clear();

		std::erase_if(m_nodes, [&] (const Jointed & jointed) {
			return !PhysicsJointStep::letGo(jointed, bodies, entities);
		});

		for ( const auto & jointed : m_nodes )
		{
			const auto node = jointed.node.lock();

			if ( node == nullptr )
			{
				continue;
			}

			for ( auto & held : jointed.joints->list() )
			{
				this->add(held, node, bodies, entities);
			}

			jointed.joints->forgetGone();

			for ( const auto & passed : jointed.joints->passed() )
			{
				m_apart.emplace_back(std::minmax(jointed.creationNumber, passed.creationNumber));
			}
		}

		std::ranges::sort(m_apart);
	}

	void
	PhysicsJointStep::spreadWaking (std::vector< Body > & bodies, Entities entities) noexcept
	{
		/* NOTE: From one to the next: each pass wakes at least one more body, or is the last one. */
		for ( auto isSpreading = true; isSpreading; )
		{
			isSpreading = false;

			for ( const auto & active : m_actives )
			{
				const auto isOwnAwake = isAwake(bodies[active.ownRow]);
				const auto isOtherAwake = isAwake(bodies[active.otherRow]);

				if ( isOwnAwake == isOtherAwake )
				{
					continue;
				}

				const auto asleep = isOwnAwake ? active.otherRow : active.ownRow;

				if ( isSolved(bodies[asleep]) )
				{
					wake(asleep, bodies, entities);
					isSpreading = true;
				}
			}
		}
	}

	bool
	PhysicsJointStep::isApart (uint64_t firstNumber, uint64_t secondNumber) const noexcept
	{
		return std::ranges::binary_search(m_apart, std::pair< uint64_t, uint64_t >{std::minmax(firstNumber, secondNumber)});
	}

	std::vector< PhysicsJointStep::Link > &
	PhysicsJointStep::prepare (const std::vector< Body > & bodies) noexcept
	{
		for ( size_t index = 0; index < m_actives.size(); ++index )
		{
			const auto & active = m_actives[index];
			const auto isOwnAwake = isAwake(bodies[active.ownRow]);
			const auto isOtherAwake = isAwake(bodies[active.otherRow]);

			if ( !isOwnAwake && !isOtherAwake )
			{
				continue;
			}

			const auto own = inWorld(active.own, active.supportStart.has_value() && !isSolved(bodies[active.ownRow]) ? *active.supportStart : active.node->getWorldCoordinates());
			const auto there = active.other == nullptr ? active.there : inWorld(active.there, active.supportStart.has_value() && !isSolved(bodies[active.otherRow]) ? *active.supportStart : active.other->getWorldCoordinates());

			Link link{
				.joint = active.joint.get(),
				.bodyA = isOtherAwake ? active.otherRow : Link::Support,
				.bodyB = isOwnAwake ? active.ownRow : Link::Support
			};

			/* NOTE: At the point of the joint: it has no lever there. */
			link.support.position = isOwnAwake ? there.anchor : own.anchor;
			link.support.linearVelocity = active.supportMotion.linear;
			link.support.angularVelocity = active.supportMotion.angular;

			link.joint->beginStep({
				.a = {.lever = isOtherAwake ? there.anchor - bodies[active.otherRow].position : Vector< 3, float >{}, .frame = there.frame},
				.b = {.lever = isOwnAwake ? own.anchor - bodies[active.ownRow].position : Vector< 3, float >{}, .frame = own.frame},
				.gap = own.anchor - there.anchor
			});

			m_links.push_back(link);
			m_linkSources.push_back(index);
		}

		return m_links;
	}

	bool
	PhysicsJointStep::keepsAwake (const Link & link) noexcept
	{
		const auto & support = link.support;

		return link.joint->isDriving() || support.linearVelocity.lengthSquared() > WakeSpeed * WakeSpeed || support.angularVelocity.lengthSquared() > WakeSpeed * WakeSpeed;
	}

	void
	PhysicsJointStep::findBroken () noexcept
	{
		for ( size_t index = 0; index < m_links.size(); ++index )
		{
			if ( m_links[index].joint->isOverloaded() )
			{
				const auto & active = m_actives[m_linkSources[index]];

				m_broken.push_back({.node = active.node, .joint = active.joint});
			}
		}
	}

	void
	PhysicsJointStep::finish () noexcept
	{
		m_actives.clear();
		m_links.clear();
		m_linkSources.clear();
	}
}
