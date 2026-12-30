/*
 * src/Scenes/Constraint/Target.cpp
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

#include "Target.hpp"

/* STL inclusions. */
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>

/* Local inclusions. */
#include "Animation/JointPose.hpp"
#include "Animations/SkeletalAnimator.hpp"
#include "BlobTrait.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Matrix.hpp"
#include "Math/Quaternion.hpp"
#include "Math/TransformUtils.hpp"
#include "Math/Vector.hpp"
#include "Scenes/AbstractEntity.hpp"
#include "Scenes/Component/Visual.hpp"
#include "Scenes/Node.hpp"
#include "Space.hpp"
#include "StaticVector.hpp"
#include "Tracer.hpp"

namespace EmEn::Scenes::Constraint
{
	using namespace Base::Math;
	using Base::Animation::JointPose;

	namespace
	{
		/**
		 * @brief Returns whether every number of a frame is finite.
		 * @param frame The frame.
		 * @return bool
		 */
		[[nodiscard]]
		bool
		isFinite (const CartesianFrame< float > & frame) noexcept
		{
			const auto matrix = frame.getModelMatrix();

			return std::ranges::all_of(std::span< const float >{matrix.data(), 16}, [] (float value) { return std::isfinite(value); });
		}
	}

	Target::Target (const std::shared_ptr< AbstractEntity > & entity, const CartesianFrame< float > & offset) noexcept
		: m_entity{entity},
		m_offset{offset}
	{

	}

	Target::Target (const std::shared_ptr< AbstractEntity > & entity, std::string jointName, const CartesianFrame< float > & offset) noexcept
		: m_entity{entity},
		m_jointName{std::move(jointName)},
		m_offset{offset}
	{

	}

	Target::Target (const std::shared_ptr< AbstractEntity > & entity, size_t jointIndex, const CartesianFrame< float > & offset) noexcept
		: m_entity{entity},
		m_jointIndex{jointIndex},
		m_offset{offset}
	{

	}

	bool
	Target::isGone () const noexcept
	{
		const auto entity = m_entity.lock();

		return entity == nullptr || entity->isRemovedFromScene();
	}

	bool
	Target::isOffsetFinite () const noexcept
	{
		return isFinite(m_offset);
	}

	std::string
	Target::label () const noexcept
	{
		const auto entity = m_entity.lock();

		auto text = entity != nullptr ? '\'' + entity->name() + '\'' : std::string{"what is gone"};

		if ( !m_jointName.empty() )
		{
			text += ", joint '" + m_jointName + '\'';
		}
		else if ( m_jointIndex.has_value() )
		{
			text += ", joint #" + std::to_string(*m_jointIndex);
		}

		return text;
	}

	bool
	Target::setOffset (const CartesianFrame< float > & offset) noexcept
	{
		if ( !isFinite(offset) )
		{
			TraceError{ClassId} << "The offset from " << this->label() << " is not finite: it is left as it was !";

			return false;
		}

		m_offset = offset;

		return true;
	}

	Target::Search
	Target::search () noexcept
	{
		if ( !this->isJoint() || !m_visual.expired() )
		{
			return Search::Found;
		}

		const auto entity = m_entity.lock();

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

			const auto jointIndex = m_jointName.empty() ? m_jointIndex : animator->findJoint(m_jointName);

			if ( !jointIndex.has_value() || animator->jointMatrix(*jointIndex) == nullptr )
			{
				continue;
			}

			m_jointIndex = jointIndex;
			m_visual = visual;

			return Search::Found;
		}

		return answer;
	}

	std::optional< Matrix< 4, float > >
	Target::jointInEntity () noexcept
	{
		if ( const auto answer = this->search(); answer != Search::Found )
		{
			if ( answer == Search::NoJoint && !m_missingJointReported )
			{
				m_missingJointReported = true;

				TraceError{ClassId} << "Nothing can refer to " << this->label() << " : the skeleton has no such joint ! What was to follow it stays where it is.";
			}

			return std::nullopt;
		}

		const auto visual = m_visual.lock();

		return visual != nullptr ? visual->jointPlace(m_jointIndex.value_or(0)) : std::nullopt;
	}

	std::optional< Matrix< 4, float > >
	Target::matrixIn (const Space & space) noexcept
	{
		const auto entity = m_entity.lock();

		if ( entity == nullptr || entity->isRemovedFromScene() )
		{
			return std::nullopt;
		}

		if ( !this->isJoint() )
		{
			return space.matrixOf(*entity);
		}

		const auto joint = this->jointInEntity();

		if ( !joint.has_value() )
		{
			return std::nullopt;
		}

		return space.matrixOf(*entity) * joint.value();
	}

	std::optional< JointPose< float > >
	Target::placeIn (const Space & space) noexcept
	{
		const auto matrix = this->matrixIn(space);

		if ( !matrix.has_value() )
		{
			return std::nullopt;
		}

		const auto parts = decomposeTRS(matrix.value());

		return JointPose< float >{
			.translation = parts.translation + (parts.rotation.rotatedVector(m_offset.position()) * space.perMetre()),
			.rotation = parts.rotation * m_offset.toQuaternion()
		};
	}

	std::optional< Quaternion< float > >
	Target::ownRotation () noexcept
	{
		const auto entity = m_entity.lock();

		if ( entity == nullptr || entity->isRemovedFromScene() )
		{
			return std::nullopt;
		}

		if ( this->isJoint() )
		{
			const auto joint = this->jointInEntity();

			return joint.has_value() ? std::optional{decomposeTRS(joint.value()).rotation} : std::nullopt;
		}

		const auto * node = entity->as< Node >();

		return (node != nullptr ? node->localCoordinates() : entity->getWorldCoordinates()).toQuaternion();
	}
}
