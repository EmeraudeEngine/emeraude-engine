/*
 * src/Scenes/JointAttachment.cpp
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

#include "JointAttachment.hpp"

/* STL inclusions. */
#include <algorithm>
#include <cmath>
#include <utility>

/* Local inclusions. */
#include "Animations/SkeletalAnimator.hpp"
#include "BlobTrait.hpp"
#include "Constants.hpp"
#include "Math/Matrix.hpp"
#include "Math/Quaternion.hpp"
#include "Math/TransformUtils.hpp"
#include "Scenes/AbstractEntity.hpp"
#include "Scenes/Component/Visual.hpp"
#include "Scenes/Node.hpp"
#include "StaticVector.hpp"
#include "Tracer.hpp"

namespace EmEn::Scenes
{
	using namespace Base::Math;

	JointAttachment::JointAttachment (const std::shared_ptr< AbstractEntity > & body, std::string jointName, const CartesianFrame< float > & offset, JointScale scaling, const Vector< 3, float > & ownScale) noexcept
		: m_body{body},
		m_jointName{std::move(jointName)},
		m_offset{offset},
		m_ownScale{ownScale},
		m_scaling{scaling}
	{

	}

	JointAttachment::JointAttachment (const std::shared_ptr< AbstractEntity > & body, size_t jointIndex, const CartesianFrame< float > & offset, JointScale scaling, const Vector< 3, float > & ownScale) noexcept
		: m_body{body},
		m_jointIndex{jointIndex},
		m_offset{offset},
		m_ownScale{ownScale},
		m_scaling{scaling}
	{

	}

	bool
	JointAttachment::isOffsetFinite () const noexcept
	{
		const auto matrix = m_offset.getModelMatrix();

		for ( size_t index = 0; index < 16; ++index )
		{
			if ( !std::isfinite(matrix[index]) )
			{
				return false;
			}
		}

		return true;
	}

	bool
	JointAttachment::isBodyGone () const noexcept
	{
		const auto entity = m_body.lock();

		return entity == nullptr || entity->isRemovedFromScene();
	}

	std::string
	JointAttachment::jointLabel () const noexcept
	{
		return m_jointName.empty() ? '#' + std::to_string(m_jointIndex) : '\'' + m_jointName + '\'';
	}

	JointAttachment::Search
	JointAttachment::search () noexcept
	{
		if ( !m_visual.expired() )
		{
			return Search::Found;
		}

		const auto entity = m_body.lock();

		if ( entity == nullptr )
		{
			return Search::NoSkeleton;
		}

		auto answer = Search::NoSkeleton;

		for ( const auto & visual : entity->getComponentsOfType< Component::Visual >() )
		{
			const auto * animator = visual->skeletalAnimator();

			if ( animator == nullptr )
			{
				continue;
			}

			answer = Search::NoJoint;

			if ( m_jointName.empty() )
			{
				if ( animator->jointMatrix(m_jointIndex) == nullptr )
				{
					continue;
				}
			}
			else if ( const auto jointIndex = animator->findJoint(m_jointName); jointIndex.has_value() )
			{
				m_jointIndex = jointIndex.value();
			}
			else
			{
				continue;
			}

			m_visual = visual;

			return Search::Found;
		}

		return answer;
	}

	std::optional< CartesianFrame< float > >
	JointAttachment::place (const Node & follower) noexcept
	{
		if ( const auto answer = this->search(); answer != Search::Found )
		{
			if ( answer == Search::NoJoint && !m_missingJointReported )
			{
				m_missingJointReported = true;

				TraceError{ClassId} << "The node '" << follower.name() << "' cannot follow the joint " << this->jointLabel() << " : the skeleton has none ! It stays where it is.";
			}

			return std::nullopt;
		}

		const auto entity = m_body.lock();
		const auto visual = m_visual.lock();
		const auto parent = follower.parent();

		if ( entity == nullptr || visual == nullptr || parent == nullptr )
		{
			return std::nullopt;
		}

		const auto jointInBody = visual->jointPlace(m_jointIndex);

		if ( !jointInBody.has_value() )
		{
			return std::nullopt;
		}

		/* From the space of the body to the one of the parent of the node: nothing to do, and nothing to lose in the digits,
		 * when they are the same. */
		Matrix< 4, float > bodyInParent;
		Vector< 3, float > parentScale{1.0F, 1.0F, 1.0F};

		if ( !parent->isRoot() )
		{
			parentScale = parent->getWorldCoordinates().scalingFactor();
		}

		if ( static_cast< const AbstractEntity * >(parent.get()) != entity.get() )
		{
			bodyInParent = entity->getWorldCoordinates().getModelMatrix();

			if ( !parent->isRoot() )
			{
				const auto worldInParent = parent->getWorldCoordinates().getModelMatrix().tryInverse();

				/* NOTE: A parent of null size: whatever is under it cannot be seen. */
				if ( !worldInParent.has_value() )
				{
					return std::nullopt;
				}

				bodyInParent = worldInParent.value() * bodyInParent;
			}
		}

		const auto jointInParent = bodyInParent * jointInBody.value();

		if ( m_scaling == JointScale::Joint )
		{
			const auto parts = decomposeTRS(jointInParent * m_offset.getModelMatrix());

			return CartesianFrame< float >::fromQuaternion(parts.translation, parts.rotation, parts.scale);
		}

		const auto joint = decomposeTRS(jointInParent);

		/* A size and an offset in metres, in the unit of the parent. */
		const Vector< 3, float > perMetre{
			parentScale[X] > 0.0F ? 1.0F / parentScale[X] : 1.0F,
			parentScale[Y] > 0.0F ? 1.0F / parentScale[Y] : 1.0F,
			parentScale[Z] > 0.0F ? 1.0F / parentScale[Z] : 1.0F
		};

		return CartesianFrame< float >::fromQuaternion(
			joint.translation + (joint.rotation.rotatedVector(m_offset.position()) * perMetre),
			joint.rotation * m_offset.toQuaternion(),
			m_ownScale * perMetre
		);
	}

	void
	JointAttachment::recordPlace (const CartesianFrame< float > & worldPlace) noexcept
	{
		m_formerPlace = m_lastPlace;
		m_lastPlace = worldPlace;
		m_recordedPlaces = std::min(m_recordedPlaces + 1U, 2U);
	}

	std::optional< RigidMotion< float > >
	JointAttachment::motion (const Vector< 3, float > & point) const noexcept
	{
		if ( m_recordedPlaces < 2U )
		{
			return std::nullopt;
		}

		return motionBetween(RigidTravel< float >{.from = m_formerPlace, .to = m_lastPlace}, point, WorldPhysicsUpdateCycleDurationS< float >);
	}

	void
	JointFollowers::collect (AbstractEntity & body) noexcept
	{
		body.collectJointFollowers(m_followers);
	}

	namespace
	{
		/**
		 * @brief Returns the nearest node that follows a joint and was not taken care of yet, from an entity up to the root.
		 * @param entity The entity to start from, itself included.
		 * @param cycle The logic cycle.
		 * @return std::shared_ptr< Node > Null when there is none.
		 */
		[[nodiscard]]
		std::shared_ptr< Node >
		nearestFollowerToPlace (const std::shared_ptr< AbstractEntity > & entity, size_t cycle) noexcept
		{
			auto * start = entity != nullptr ? entity->as< Node >() : nullptr;

			for ( auto node = start != nullptr ? start->shared_from_this() : nullptr; node != nullptr && !node->isRoot(); node = node->parent() )
			{
				if ( const auto * attachment = node->jointAttachment(); attachment != nullptr && !attachment->isTakenAt(cycle) )
				{
					return node;
				}
			}

			return nullptr;
		}
	}

	void
	JointFollowers::place (size_t cycle) noexcept
	{
		for ( const auto & follower : m_followers )
		{
			if ( const auto * attachment = follower->jointAttachment(); attachment == nullptr || attachment->isTakenAt(cycle) )
			{
				continue;
			}

			m_pending.push_back(follower);

			/* NOTE: Each node is taken once: it ends, however they hang from one another. */
			while ( !m_pending.empty() )
			{
				const auto node = m_pending.back();
				auto * attachment = node->jointAttachment();

				if ( attachment == nullptr )
				{
					m_pending.pop_back();

					continue;
				}

				attachment->takeAt(cycle);

				/* What it hangs from goes first: the body it follows, then its own parent. */
				auto first = nearestFollowerToPlace(attachment->body(), cycle);

				if ( first == nullptr )
				{
					first = nearestFollowerToPlace(node->parent(), cycle);
				}

				if ( first != nullptr )
				{
					m_pending.push_back(std::move(first));

					continue;
				}

				node->followJoint();

				m_pending.pop_back();
			}
		}

		m_followers.clear();
	}
}
