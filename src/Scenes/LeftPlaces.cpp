/*
 * src/Scenes/LeftPlaces.cpp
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

#include "LeftPlaces.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <utility>

/* Local inclusions. */
#include "Math/CartesianFrame.hpp"
#include "Math/Space3D/AACuboid.hpp"
#include "Math/Space3D/Contacts/ContactManifold.hpp"
#include "Math/Space3D/Triangle.hpp"
#include "Math/Vector.hpp"
#include "Physics/CollisionModelInterface.hpp"
#include "Physics/NarrowPhase.hpp"
#include "Physics/SoftStepSolver.hpp"
#include "Physics/TriangleMeshCollisionModel.hpp"
#include "Scenes/AbstractEntity.hpp"

/* Forward declarations. */
namespace EmEn::Physics
{
	class TriangleSurroundingsInterface;
}

namespace EmEn::Scenes
{
	using namespace Base::Math;
	using namespace Physics;

	namespace
	{
		constexpr auto TouchMargin{SoftStepSolver::SpeculativeMargin};

		/** @brief Beyond any scene, in metres. Finite: a box with an infinite side is refused by the octree. */
		constexpr auto EverywhereReach{1.0e12F};

		/** @brief Returns a box grown by the margin of the contacts. */
		[[nodiscard]]
		Space3D::AACuboid< float >
		grown (const Space3D::AACuboid< float > & box) noexcept
		{
			const Vector< 3, float > margin{TouchMargin, TouchMargin, TouchMargin};

			return {box.maximum() + margin, box.minimum() - margin};
		}

		/** @brief Returns whether two boxes meet. */
		[[nodiscard]]
		bool
		areMeeting (const Space3D::AACuboid< float > & first, const Space3D::AACuboid< float > & second) noexcept
		{
			return std::ranges::all_of(std::array{X, Y, Z}, [&first, &second] (auto axis) {
				return first.minimum(axis) <= second.maximum(axis) && second.minimum(axis) <= first.maximum(axis);
			});
		}
	}

	void
	LeftPlaces::add (Place place) noexcept
	{
		if ( m_places.size() >= MaxPlaces )
		{
			this->addEverywhere();

			return;
		}

		m_places.push_back(std::move(place));
	}

	void
	LeftPlaces::addEverywhere () noexcept
	{
		m_places.clear();
		m_places.push_back({.frame = {}, .bounds = Space3D::AACuboid< float >{EverywhereReach}, .mover = nullptr});
	}

	bool
	LeftPlaces::isAnyTouched (const CollisionModelInterface & model, const CartesianFrame< float > & frame, const Space3D::AACuboid< float > & bounds) const noexcept
	{
		return std::ranges::any_of(m_places, [&model, &frame, &bounds] (const Place & place) {
			return LeftPlaces::isTouched(place, model, frame, bounds);
		});
	}

	bool
	LeftPlaces::isTouched (const Place & place, const CollisionModelInterface & model, const CartesianFrame< float > & frame, const Space3D::AACuboid< float > & bounds) noexcept
	{
		const auto region = grown(bounds);

		if ( !areMeeting(place.bounds, region) )
		{
			return false;
		}

		const auto * shape = place.mover != nullptr ? place.mover->collisionModel() : nullptr;

		if ( shape == nullptr )
		{
			return true;
		}

		/* Another shape than the one it had there: only the box of that one is known. */
		if ( const auto box = shape->getAABB(place.frame); box.maximum() != place.bounds.maximum() || box.minimum() != place.bounds.minimum() )
		{
			return true;
		}

		Space3D::ContactManifold< float > contact;

		if ( shape->modelType() != CollisionModelType::TriangleMesh )
		{
			return NarrowPhase::generate(*shape, place.frame, model, frame, TouchMargin, contact);
		}

		auto isMet = false;

		const auto & mesh = static_cast< const TriangleMeshCollisionModel & >(*shape);

		mesh.forEachWorldTriangle(place.frame, region, [&] (const Space3D::Triangle< float > & triangle, const Vector< 3, float > & /*faceNormal*/, uint32_t /*triangleIndex*/, const TriangleSurroundingsInterface & /*surroundings*/) {
			isMet = isMet || NarrowPhase::generate(model, frame, triangle, TouchMargin, contact);
		});

		return isMet;
	}

	float
	LeftPlaces::motion (const Place & place, const CartesianFrame< float > & frame) noexcept
	{
		const auto & origin = place.frame.position();
		/* How far the farthest point of it is from what it turns about. */
		Vector< 3, float > reach;

		for ( const auto axis : std::array{X, Y, Z} )
		{
			reach[axis] = std::max(std::abs(place.bounds.maximum(axis) - origin[axis]), std::abs(place.bounds.minimum(axis) - origin[axis]));
		}

		const auto turned = (frame.upwardVector() - place.frame.upwardVector()).length() + (frame.backwardVector() - place.frame.backwardVector()).length();
		const auto resized = (frame.scalingFactor() - place.frame.scalingFactor()).length();

		return (frame.position() - origin).length() + ((turned + resized) * reach.length());
	}
}
