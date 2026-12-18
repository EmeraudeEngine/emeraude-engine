/*
 * src/Physics/TriangleSurroundingsInterface.hpp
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

#pragma once

/* Project configuration. */
#include "emeraude_export.hpp"

/* STL inclusions. */
#include <cstdint>

/* Local inclusions for usages. */
#include "Math/Space3D/Contacts/InternalEdge.hpp"
#include "Math/Space3D/Contacts/InternalEdgeFilter.hpp"
#include "Math/Vector.hpp"

namespace EmEn::Physics
{
	/**
	 * @brief The cosine of the convex angle under which the edge two triangles share is FLAT, hence inactive: 5°
	 * (Jolt's default for its mesh shapes).
	 * @note One value for every collision surface: a triangle mesh stores the flags it gives when it is built, a ground
	 * grid computes them when asked (base InternalEdge::isSharedEdgeActive()).
	 */
	inline constexpr float ActiveEdgeCosine{0.99619470F};

	/**
	 * @brief How a contact with ONE triangle of a collision surface is judged (base Contacts/InternalEdge.hpp): a
	 * contact point within 1 mm of an edge or a corner lies on it, and its normal may lean by 1° (its sine) out of what
	 * the surface carries there.
	 * @note The distance covers the rounding of a point far from the origin (a float steps by 8 µm at 100 m) and the
	 * tolerance of an iterative cast. The angle covers the attitude noise of a body at rest on a surface and the bias
	 * of the box ↔ triangle axis choice; its price is a kick of at most v × sin(1°), on an ACTIVE edge only.
	 */
	inline constexpr Base::Math::Space3D::InternalEdge::Tolerances< float > EdgeContactTolerances{.featureDistance = 0.001F, .leaning = 0.01745241F};

	/**
	 * @brief Judges TOGETHER the contacts of one ROUND body — a sphere, a point, a capsule — with the triangles of one
	 * collision surface — a ground, a triangle mesh (base `InternalEdge::Filter`, Contacts/InternalEdgeFilter.hpp).
	 * @note A contact by a triangle's FACE is final at once and covers that triangle's three vertices. A contact on an
	 * edge or a corner gets the normal the surface carries there (EdgeContactTolerances), then waits: once every
	 * triangle was visited, it is dropped when everything it lies on is covered — the body already rests on the face
	 * beside, and a second contact placed on that face's edge would make a solver read the body's spin as an approach
	 * (a rolling ball was kicked at every triangle it crossed).
	 * @note One filter serves ONE (body, surface) pair at a time: NarrowPhase's manifold generators fill it triangle
	 * after triangle, its flush() ends the surface and empties it. The value kept with a manifold is the caller's own
	 * (the sub key that tells the triangles apart; 0 when the caller needs none).
	 * @warning Not for a box: the generators answer a box's manifold as final (its points are real supports, each one
	 * where the body is, and the covering by vertices would drop the ones only one triangle reports). A caller
	 * hands the filter to the generators whatever the shape; nothing of a box ever waits in it.
	 */
	using SurfaceContactFilter = Base::Math::Space3D::InternalEdge::Filter< float, uint64_t >;

	/**
	 * @brief What surrounds ONE triangle of a collision surface (a ground's, a triangle mesh's): the engine's form of
	 * the base `Space3D::TriangleSurroundings` contract, read to judge a contact normal on an edge or a corner of that
	 * triangle (NarrowPhase; base Contacts/InternalEdge.hpp).
	 * @note Everything is answered in the space of the triangle it comes with (world space). The edges are numbered by
	 * their start — 0 for A → B, 1 for B → C, 2 for C → A — and the corners 0 for A, 1 for B, 2 for C.
	 * @note An instance describes the triangle of ONE callback: it is valid during that call only.
	 */
	class EMEN_API TriangleSurroundingsInterface
	{
		public:

			/**
			 * @brief Destructs the surroundings.
			 */
			virtual ~TriangleSurroundingsInterface () = default;

			/**
			 * @brief Returns whether an edge of the triangle is ACTIVE: convex beyond ActiveEdgeCosine, a knife edge or a
			 * border of the surface. A flat or a concave edge is not: a contact on it takes the face normal.
			 * @pre edge < 3.
			 * @param edge The edge.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool isEdgeActive (uint32_t edge) const noexcept = 0;

			/**
			 * @brief Gives the far corner of the triangle that shares an edge of the triangle.
			 * @pre edge < 3.
			 * @param edge The edge.
			 * @param apex A reference to the corner written on success.
			 * @return bool False when no triangle shares the edge (a border of the surface).
			 */
			[[nodiscard]]
			virtual bool apexAcross (uint32_t edge, Base::Math::Vector< 3, float > & apex) const noexcept = 0;

			/**
			 * @brief Gives EVERY vertex an edge of the surface joins to a corner of the triangle (its two other corners
			 * included).
			 * @pre corner < 3.
			 * @param corner The corner.
			 * @param fan A reference to the vertices written (cleared first).
			 * @return bool False when they cannot all be given: a contact on that corner then takes the face normal.
			 */
			[[nodiscard]]
			virtual bool fanAround (uint32_t corner, Base::Math::Space3D::InternalEdge::Fan< float > & fan) const noexcept = 0;

		protected:

			/**
			 * @brief Constructs the surroundings.
			 */
			TriangleSurroundingsInterface () noexcept = default;

			TriangleSurroundingsInterface (const TriangleSurroundingsInterface & copy) noexcept = default;
			TriangleSurroundingsInterface (TriangleSurroundingsInterface && copy) noexcept = default;
			TriangleSurroundingsInterface & operator= (const TriangleSurroundingsInterface & copy) noexcept = default;
			TriangleSurroundingsInterface & operator= (TriangleSurroundingsInterface && copy) noexcept = default;
	};
}
