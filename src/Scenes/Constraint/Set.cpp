/*
 * src/Scenes/Constraint/Set.cpp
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

#include "Set.hpp"

/* STL inclusions. */
#include <algorithm>
#include <bit>
#include <cstdint>
#include <optional>
#include <ranges>
#include <string>
#include <utility>

/* Local inclusions. */
#include "Abstract.hpp"
#include "Constants.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Quaternion.hpp"
#include "Math/RigidMotion.hpp"
#include "Math/Vector.hpp"
#include "Scenes/Node.hpp"
#include "Space.hpp"

namespace EmEn::Scenes::Constraint
{
	using namespace Base::Math;

	namespace
	{
		/**
		 * @brief Returns whether two numbers are the same to the bit: nothing but another writer changes one.
		 * @param present The number read.
		 * @param written The number that was written.
		 * @return bool
		 */
		[[nodiscard]]
		bool
		isUntouched (float present, float written) noexcept
		{
			return std::bit_cast< uint32_t >(present) == std::bit_cast< uint32_t >(written);
		}

		/**
		 * @brief Returns whether two vectors are the same to the bit. The comparison of the vectors has a tolerance: a slow animation is under it.
		 * @param present The vector read.
		 * @param written The vector that was written.
		 * @return bool
		 */
		[[nodiscard]]
		bool
		isUntouched (const Vector< 3, float > & present, const Vector< 3, float > & written) noexcept
		{
			return isUntouched(present[X], written[X]) && isUntouched(present[Y], written[Y]) && isUntouched(present[Z], written[Z]);
		}
	}

	Set::Set (const CartesianFrame< float > & place) noexcept
	{
		this->settleAt(place);
	}

	const Set::Held *
	Set::find (const std::string & name) const noexcept
	{
		const auto * const held = std::ranges::find_if(m_list, [&name] (const Held & candidate) {
			return candidate.constraint->name() == name;
		});

		return held != m_list.end() ? held : nullptr;
	}

	bool
	Set::isCarrying () const noexcept
	{
		return std::ranges::any_of(m_list, [] (const Held & held) {
			return held.constraint->isCarrying();
		});
	}

	bool
	Set::put (Held held, const CartesianFrame< float > & place) noexcept
	{
		auto * const former = std::ranges::find_if(m_list, [&held] (const Held & candidate) {
			return candidate.constraint->name() == held.constraint->name();
		});

		if ( former != m_list.end() )
		{
			/* It goes from where it is: what it follows now may not be known yet. */
			this->settleAt(place);

			*former = std::move(held);

			return true;
		}

		if ( m_list.full() )
		{
			return false;
		}

		if ( m_list.empty() )
		{
			this->settleAt(place);
		}

		m_list.push_back(std::move(held));

		return true;
	}

	std::optional< Set::Held >
	Set::take (const std::string & name, const CartesianFrame< float > & place) noexcept
	{
		auto * const taken = std::ranges::find_if(m_list, [&name] (const Held & candidate) {
			return candidate.constraint->name() == name;
		});

		if ( taken == m_list.end() )
		{
			return std::nullopt;
		}

		this->readOwnPlace(place);

		/* What the first one gave is what the next one started from. Its position: where the node is, whoever gave it. */
		if ( const auto & lastPlace = taken->constraint->lastPlace(); taken == m_list.begin() && lastPlace.has_value() )
		{
			m_ownPlace = lastPlace.value();
		}

		m_ownPlace.translation = place.position();

		auto held = std::move(*taken);

		m_list.erase(taken);

		return held;
	}

	void
	Set::settleAt (const CartesianFrame< float > & place) noexcept
	{
		m_ownPlace = {.translation = place.position(), .rotation = place.toQuaternion(), .scale = place.scalingFactor()};
		m_written = place;
	}

	void
	Set::goOnFrom (const CartesianFrame< float > & place) noexcept
	{
		m_ownPlace.translation = place.position();
		m_written = place;
	}

	void
	Set::readOwnPlace (const CartesianFrame< float > & place) noexcept
	{
		for ( size_t axis = X; axis <= Z; ++axis )
		{
			if ( !isUntouched(place.position()[axis], m_written.position()[axis]) )
			{
				m_ownPlace.translation[axis] = place.position()[axis];
			}
		}

		if ( !isUntouched(place.upwardVector(), m_written.upwardVector()) || !isUntouched(place.backwardVector(), m_written.backwardVector()) )
		{
			m_ownPlace.rotation = place.toQuaternion();
		}

		if ( !isUntouched(place.scalingFactor(), m_written.scalingFactor()) )
		{
			m_ownPlace.scale = place.scalingFactor();
		}

		m_written = place;
	}

	Quaternion< float >
	Set::ownRotation (const CartesianFrame< float > & place) noexcept
	{
		this->readOwnPlace(place);

		return m_ownPlace.rotation;
	}

	std::optional< CartesianFrame< float > >
	Set::solve (const Node & node, float seconds) noexcept
	{
		this->readOwnPlace(node.localCoordinates());

		const auto space = Space::around(node, seconds);

		if ( !space.has_value() )
		{
			return std::nullopt;
		}

		auto place = m_ownPlace;

		for ( const auto & held : m_list )
		{
			held.constraint->apply(space.value(), place);
		}

		m_written = CartesianFrame< float >::fromQuaternion(place.translation, place.rotation, place.scale);

		return m_written;
	}

	void
	Set::recordPlace (const CartesianFrame< float > & worldPlace) noexcept
	{
		m_formerPlace = m_lastPlace;
		m_lastPlace = worldPlace;
		m_recordedPlaces = std::min(m_recordedPlaces + 1U, 2U);
	}

	std::optional< RigidMotion< float > >
	Set::motion (const Vector< 3, float > & point) const noexcept
	{
		if ( m_recordedPlaces < 2U )
		{
			return std::nullopt;
		}

		return motionBetween(RigidTravel< float >{.from = m_formerPlace, .to = m_lastPlace}, point, WorldPhysicsUpdateCycleDurationS< float >);
	}
}
