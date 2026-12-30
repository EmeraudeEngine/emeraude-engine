/*
 * src/Scenes/Constraint/Abstract.cpp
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

#include "Abstract.hpp"

/* STL inclusions. */
#include <cmath>
#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions. */
#include "Animation/Follower.hpp"
#include "Animation/JointPose.hpp"
#include "Animation/PlaceFollower.hpp"
#include "BlobTrait.hpp"
#include "Space.hpp"
#include "StaticVector.hpp"
#include "Target.hpp"
#include "Tracer.hpp"

namespace EmEn::Scenes::Constraint
{
	using namespace Base::Animation;

	Abstract::Abstract (std::string name, std::vector< Target > targets) noexcept
		: m_name{std::move(name)},
		m_targets{std::move(targets)}
	{

	}

	std::string
	Abstract::fault () const noexcept
	{
		if ( m_name.empty() )
		{
			return "it has no name";
		}

		if ( m_targets.empty() || m_targets.size() > MaxTargets )
		{
			return "it has " + std::to_string(m_targets.size()) + " targets, 1 to " + std::to_string(MaxTargets) + " are possible";
		}

		for ( const auto & target : m_targets )
		{
			if ( target.isGone() )
			{
				return "a target is null, or it left the scene";
			}

			if ( !target.isOffsetFinite() )
			{
				return "the offset from " + target.label() + " is not finite";
			}
		}

		return this->ownFault();
	}

	bool
	Abstract::setWeight (const Fade< float > & fade) noexcept
	{
		/* NOTE: Written so that what is not a number is refused. */
		const auto isInRange = fade.weight >= 0.0F && fade.weight <= 1.0F && fade.seconds >= 0.0F && std::isfinite(fade.seconds);

		if ( !isInRange )
		{
			TraceError{this->kind()} << "The weight of the constraint '" << m_name << "' goes from 0 to 1, in a finite time: " << fade.weight << " in " << fade.seconds << " s is refused !";

			return false;
		}

		m_weight.goTo(fade);

		return true;
	}

	bool
	Abstract::setTargetWeight (size_t index, const Fade< float > & fade) noexcept
	{
		if ( index >= m_targets.size() || !std::isfinite(fade.weight) || fade.weight < 0.0F || !(fade.seconds >= 0.0F) || !std::isfinite(fade.seconds) )
		{
			TraceError{this->kind()} << "The constraint '" << m_name << "' has " << m_targets.size() << " targets, whose weights are finite and not negative: " << fade.weight << " in " << fade.seconds << " s for #" << index << " is refused !";

			return false;
		}

		m_targets[index].weight().goTo(fade);

		return true;
	}

	bool
	Abstract::goToTarget (size_t index, float seconds) noexcept
	{
		if ( !this->setTargetWeight(index, {.weight = 1.0F, .seconds = seconds}) )
		{
			return false;
		}

		for ( auto & target : m_targets )
		{
			if ( &target != &m_targets[index] )
			{
				target.weight().goTo({.weight = 0.0F, .seconds = seconds});
			}
		}

		return true;
	}

	void
	Abstract::apply (const Space & space, Place & place) noexcept
	{
		m_weight.advance(space.seconds());

		for ( auto & target : m_targets )
		{
			target.weight().advance(space.seconds());
		}

		const auto before = place;

		/* NOTE: Solved at weight 0 as well: what follows at its pace goes on following. */
		this->solve(space, place);

		place = mixJointPose(before, place, m_weight.value());

		m_lastPlace = place;
	}

	std::optional< Abstract::Place >
	Abstract::placeOfTargets (const Space & space) noexcept
	{
		Base::StaticVector< WeightedPlace< float >, MaxTargets > places;

		for ( auto & target : m_targets )
		{
			const auto weight = target.weight().value();

			if ( weight <= 0.0F || places.full() )
			{
				continue;
			}

			if ( const auto place = target.placeIn(space); place.has_value() )
			{
				places.push_back({.place = place.value(), .weight = weight});
			}
		}

		return placeBetween(std::span< const WeightedPlace< float > >{places});
	}

	void
	Abstract::describe (Json::Value & object) const noexcept
	{
		object["name"] = m_name;
		object["kind"] = this->kind();
		object["weight"] = static_cast< double >(m_weight.value());

		auto & targets = object["targets"];
		targets = Json::Value{Json::arrayValue};

		for ( const auto & target : m_targets )
		{
			Json::Value described{Json::objectValue};
			described["target"] = target.label();
			described["weight"] = static_cast< double >(target.weight().value());

			targets.append(std::move(described));
		}

		this->describeOwn(object);
	}
}
