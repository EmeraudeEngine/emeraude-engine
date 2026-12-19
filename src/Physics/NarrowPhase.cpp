/*
 * src/Physics/NarrowPhase.cpp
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

#include "NarrowPhase.hpp"

/* STL inclusions. */
#include <algorithm>
#include <cstddef>
#include <cstdint>

/* Local inclusions. */
#include "BoxCollisionModel.hpp"
#include "CapsuleCollisionModel.hpp"
#include "CollisionModelInterface.hpp"
#include "Math/Space3D/AACuboid.hpp"
#include "Math/Space3D/Contacts/BoxBox.hpp"
#include "Math/Space3D/Contacts/BoxTriangle.hpp"
#include "Math/Space3D/Contacts/CapsuleBox.hpp"
#include "Math/Space3D/Contacts/CapsuleTriangle.hpp"
#include "Math/Space3D/Contacts/HalfSpace.hpp"
#include "Math/Space3D/Contacts/InternalEdge.hpp"
#include "Math/Space3D/Contacts/RoundShapes.hpp"
#include "Math/Space3D/Contacts/SphereBox.hpp"
#include "Math/Space3D/Contacts/SphereTriangle.hpp"
#include "Math/Space3D/OrientedBox.hpp"
#include "Math/Space3D/Sphere.hpp"
#include "SphereCollisionModel.hpp"
#include "TriangleSurroundingsInterface.hpp"

namespace EmEn::Physics
{
	using namespace Base::Math;
	using namespace Base::Math::Space3D;

	namespace
	{
		/** @brief A collision model as a base primitive in world space. */
		struct WorldShape final
		{
			enum class Kind : uint8_t
			{
				Sphere,
				Box,
				Capsule
			};

			Sphere< float > sphere;
			OrientedBox< float > box;
			Capsule< float > capsule;
			Kind kind{Kind::Sphere};
			/* False for a box not usable yet (a model whose geometry has not loaded: an empty local box). */
			bool valid{true};
		};

		/**
		 * @brief Builds the world primitive of a model, inflated by a margin.
		 */
		[[nodiscard]]
		WorldShape
		toWorldShape (const CollisionModelInterface & model, const CartesianFrame< float > & frame, float margin) noexcept
		{
			WorldShape shape;

			switch ( model.modelType() )
			{
				case CollisionModelType::Point :
					shape.kind = WorldShape::Kind::Sphere;
					shape.sphere = Sphere< float >{margin, frame.position()};
					break;

				case CollisionModelType::Sphere :
				{
					const auto sphere = static_cast< const SphereCollisionModel & >(model).toWorldSphere(frame);

					shape.kind = WorldShape::Kind::Sphere;
					shape.sphere = Sphere< float >{sphere.radius() + margin, sphere.position()};
				}
					break;

				case CollisionModelType::Box :
				{
					/* P3: the box turns with its entity (before 2026-10-02, the world envelope of its 8 corners). */
					const auto & boxModel = static_cast< const BoxCollisionModel & >(model);

					shape.kind = WorldShape::Kind::Box;

					if ( !boxModel.localBox().isValid() )
					{
						shape.valid = false;

						break;
					}

					const auto box = boxModel.toWorldBox(frame);
					const auto & half = box.halfExtents();

					shape.box = OrientedBox< float >{box.center(), box.axes(), Vector< 3, float >{half[X] + margin, half[Y] + margin, half[Z] + margin}};
					shape.valid = shape.box.isValid();
				}
					break;

				case CollisionModelType::Capsule :
				{
					const auto capsule = static_cast< const CapsuleCollisionModel & >(model).toWorldCapsule(frame);

					shape.kind = WorldShape::Kind::Capsule;
					shape.capsule = Capsule< float >{capsule.startPoint(), capsule.endPoint(), capsule.radius() + margin};
				}
					break;

				case CollisionModelType::TriangleMesh :
					/* Not ONE shape: its triangles are met one by one (generateMeshTriangle() and its siblings). */
					shape.valid = false;
					break;
			}

			return shape;
		}

		/** @brief Dispatches a pair of world shapes to the base contact generators. */
		[[nodiscard]]
		bool
		contactsOf (const WorldShape & shapeA, const WorldShape & shapeB, ContactManifold< float > & manifold) noexcept
		{
			using Kind = WorldShape::Kind;

			if ( !shapeA.valid || !shapeB.valid )
			{
				manifold.clear();

				return false;
			}

			switch ( shapeA.kind )
			{
				case Kind::Sphere :
					switch ( shapeB.kind )
					{
						case Kind::Sphere : return computeContactManifold(shapeA.sphere, shapeB.sphere, manifold);
						case Kind::Box : return computeContactManifold(shapeA.sphere, shapeB.box, manifold);
						case Kind::Capsule : return computeContactManifold(shapeA.sphere, shapeB.capsule, manifold);
					}
					break;

				case Kind::Box :
					switch ( shapeB.kind )
					{
						case Kind::Sphere : return computeContactManifold(shapeA.box, shapeB.sphere, manifold);
						case Kind::Box : return computeContactManifold(shapeA.box, shapeB.box, manifold);
						case Kind::Capsule : return computeContactManifold(shapeA.box, shapeB.capsule, manifold);
					}
					break;

				case Kind::Capsule :
					switch ( shapeB.kind )
					{
						case Kind::Sphere : return computeContactManifold(shapeA.capsule, shapeB.sphere, manifold);
						case Kind::Box : return computeContactManifold(shapeA.capsule, shapeB.box, manifold);
						case Kind::Capsule : return computeContactManifold(shapeA.capsule, shapeB.capsule, manifold);
					}
					break;
			}

			manifold.clear();

			return false;
		}

		/** @brief Dispatches a world shape and a triangle to the base contact generators. */
		[[nodiscard]]
		bool
		contactsOfTriangle (const WorldShape & shape, const Triangle< float > & triangle, ContactManifold< float > & manifold) noexcept
		{
			switch ( shape.kind )
			{
				case WorldShape::Kind::Sphere :
					return computeContactManifold(shape.sphere, triangle, manifold);

				case WorldShape::Kind::Box :
					return computeContactManifold(shape.box, triangle, manifold);

				case WorldShape::Kind::Capsule :
					return computeContactManifold(shape.capsule, triangle, manifold);
			}

			manifold.clear();

			return false;
		}

		/**
		 * @brief Ends the contact of a world shape with ONE triangle of a collision surface: its normal becomes the one
		 * the surface carries there, and the answer says whether the manifold is final now.
		 * @note A ROUND shape — a sphere, a capsule — touches a surface where its centre or its axis projects: what a
		 * triangle beside answers on its own edge is no second support, and a solver reads the body's spin there. Its
		 * contacts with one surface are judged TOGETHER by the filter (SurfaceContactFilter).
		 * @note A BOX's points are real supports, each one where the body is. The filter covers a triangle by its
		 * vertices and would drop the supports only one triangle reports (measured: collision-debug `BenchSlopeBox`, a
		 * box landing on four coplanar triangles lost two of them). Its manifold is judged with this triangle alone,
		 * and final; meetFaceAcrossInternalEdge() already gave it the face where the triangle's edge is internal.
		 * @param shape A reference to the world shape the manifold was generated with.
		 * @param triangle A reference to the world triangle.
		 * @param faceNormal A reference to its unit front normal.
		 * @param surroundings A reference to what surrounds that triangle.
		 * @param filter A reference to the filter of this body's contacts with the surface.
		 * @param key The value the filter gives back with this triangle's manifold.
		 * @param manifold A reference to the manifold, A (the shape) ↔ B (the triangle).
		 * @return bool True when `manifold` is final and to be taken now; false when the filter keeps it for its flush().
		 */
		[[nodiscard]]
		bool
		judgeOnSurface (const WorldShape & shape, const Triangle< float > & triangle, const Vector< 3, float > & faceNormal, const TriangleSurroundingsInterface & surroundings, SurfaceContactFilter & filter, uint64_t key, ContactManifold< float > & manifold) noexcept
		{
			switch ( shape.kind )
			{
				case WorldShape::Kind::Sphere :
				case WorldShape::Kind::Capsule :
					return filter.add(triangle, faceNormal, surroundings, manifold, key);

				case WorldShape::Kind::Box :
					return !manifold.empty();
			}

			return false;
		}

		/**
		 * @brief Gives a BOX's contact with ONE triangle of a collision surface the triangle's FACE when the triangle's
		 * edge there is internal (correctInternalEdgeNormal(): the surface is smooth across it): the contact is generated
		 * again along the face normal, on the side of the box's centre (computeContactManifoldAlongFace(): the box's
		 * bottom over the triangle, at its true depth). Nothing for another shape.
		 * @note Why again: the corrected contact only PROJECTS its depths on the new normal. A box's side face that met a
		 * triangle beside, turned upward, keeps about none of its depth, at a place off the box's bottom: merged with the
		 * other contacts of the surface (Base mergeSurfaceContacts()), it took the place of a corner the box rested on
		 * (collision-debug `BenchBoxEdge` came to rest tilted by 0.25°; owner, 2026-12-19: "Recalculer le long de la
		 * face").
		 * @note Called BEFORE the one-sided rule, which then judges the face contact: across an internal edge, the
		 * separating axis can lie along the surface, its normal leaning by a hair to either side (a box tilted by 0.1°);
		 * judged as it came, the one-sided rule dropped it, and a corner with it (collision-debug `BenchBoxFlat`,
		 * 2026-12-19). The box's side is its centre's, as the generator's face case decides it — never the sign of that
		 * hair, which the corrected normal carries.
		 * @param shape A reference to the world shape the manifold was generated with.
		 * @param triangle A reference to the world triangle.
		 * @param faceNormal A reference to its unit front normal.
		 * @param surroundings A reference to what surrounds that triangle.
		 * @param manifold A reference to the manifold, A (the shape) ↔ B (the triangle). Emptied when the box's facing
		 * side does not go through the triangle's plane over it.
		 */
		void
		meetFaceAcrossInternalEdge (const WorldShape & shape, const Triangle< float > & triangle, const Vector< 3, float > & faceNormal, const TriangleSurroundingsInterface & surroundings, ContactManifold< float > & manifold) noexcept
		{
			if ( shape.kind != WorldShape::Kind::Box || !correctInternalEdgeNormal(triangle, faceNormal, surroundings, EdgeContactTolerances, manifold) )
			{
				return;
			}

			static_cast< void >(computeContactManifoldAlongFace(shape.box, triangle, shape.box.center() - triangle.pointA(), manifold));
		}

		/** @brief The centre of a world shape. */
		[[nodiscard]]
		Vector< 3, float >
		centerOf (const WorldShape & shape) noexcept
		{
			switch ( shape.kind )
			{
				case WorldShape::Kind::Sphere :
					return shape.sphere.position();

				case WorldShape::Kind::Box :
					return shape.box.center();

				case WorldShape::Kind::Capsule :
					return (shape.capsule.startPoint() + shape.capsule.endPoint()) * 0.5F;
			}

			return {};
		}

		/**
		 * @brief Whether a point lies VERTICALLY over or under a triangle (its X/Z footprint, edges included, either
		 * winding): a height field gives every point of the plane to the triangle above or under it.
		 */
		[[nodiscard]]
		bool
		insideFootprint (const Vector< 3, float > & point, const Triangle< float > & triangle) noexcept
		{
			const auto side = [&point] (const Vector< 3, float > & from, const Vector< 3, float > & to) {
				return ((to[X] - from[X]) * (point[Z] - from[Z])) - ((to[Z] - from[Z]) * (point[X] - from[X]));
			};

			const auto sideAB = side(triangle.pointA(), triangle.pointB());
			const auto sideBC = side(triangle.pointB(), triangle.pointC());
			const auto sideCA = side(triangle.pointC(), triangle.pointA());

			return (sideAB >= 0.0F && sideBC >= 0.0F && sideCA >= 0.0F) || (sideAB <= 0.0F && sideBC <= 0.0F && sideCA <= 0.0F);
		}
	}

	bool
	NarrowPhase::generate (const CollisionModelInterface & modelA, const CartesianFrame< float > & frameA, const CollisionModelInterface & modelB, const CartesianFrame< float > & frameB, float margin, ContactManifold< float > & manifold) noexcept
	{
		return contactsOf(toWorldShape(modelA, frameA, margin), toWorldShape(modelB, frameB, 0.0F), manifold);
	}

	bool
	NarrowPhase::generate (const CollisionModelInterface & modelA, const CartesianFrame< float > & frameA, const Triangle< float > & triangle, float margin, ContactManifold< float > & manifold) noexcept
	{
		const auto shape = toWorldShape(modelA, frameA, margin);

		if ( !shape.valid )
		{
			manifold.clear();

			return false;
		}

		return contactsOfTriangle(shape, triangle, manifold);
	}

	bool
	NarrowPhase::heightOverGround (const CollisionModelInterface & modelA, const CartesianFrame< float > & frameA, const Triangle< float > & triangle, float & height, Vector< 3, float > & normal) noexcept
	{
		const auto shape = toWorldShape(modelA, frameA, 0.0F);

		if ( !shape.valid )
		{
			return false;
		}

		const auto centre = centerOf(shape);

		if ( !insideFootprint(centre, triangle) || !TriangleDetail::unitNormal(triangle, normal) || normal[Y] == 0.0F )
		{
			return false;
		}

		/* A height-field triangle faces +Y whatever its winding. */
		if ( normal[Y] < 0.0F )
		{
			normal = -normal;
		}

		/* The surface height under the centre, on the triangle's plane. */
		const auto & corner = triangle.pointA();
		const auto surface = corner[Y] - (((normal[X] * (centre[X] - corner[X])) + (normal[Z] * (centre[Z] - corner[Z]))) / normal[Y]);

		height = centre[Y] - surface;

		return true;
	}

	bool
	NarrowPhase::generateGround (const CollisionModelInterface & modelA, const CartesianFrame< float > & frameA, const Triangle< float > & triangle, const TriangleSurroundingsInterface & surroundings, float margin, SurfaceContactFilter & filter, uint64_t key, ContactManifold< float > & manifold) noexcept
	{
		manifold.clear();

		Vector< 3, float > upward;

		if ( !TriangleDetail::unitNormal(triangle, upward) )
		{
			return false;
		}

		/* A height-field triangle faces +Y whatever its winding. */
		if ( upward[Y] < 0.0F )
		{
			upward = -upward;
		}

		const auto shape = toWorldShape(modelA, frameA, margin);

		if ( !shape.valid || !contactsOfTriangle(shape, triangle, manifold) )
		{
			return false;
		}

		/* A box across an internal edge meets the face, before the one-sided rule judges it. */
		meetFaceAcrossInternalEdge(shape, triangle, upward, surroundings, manifold);

		/* One-sided: the ground may only push a body up (the normal A → B points down). */
		if ( manifold.empty() || Vector< 3, float >::dotProduct(manifold.normal(), upward) > 0.0F )
		{
			manifold.clear();

			return false;
		}

		/* A box's manifold is final. A round body's is final by a face; on an edge or a corner (the edge of the triangle
		 * AHEAD of a rolling ball) it waits in the filter for the body's other contacts with the ground. */
		return judgeOnSurface(shape, triangle, upward, surroundings, filter, key, manifold);
	}

	bool
	NarrowPhase::generateHalfSpace (const CollisionModelInterface & modelA, const CartesianFrame< float > & frameA, const Vector< 3, float > & normal, float offset, float margin, ContactManifold< float > & manifold) noexcept
	{
		manifold.clear();

		const auto shape = toWorldShape(modelA, frameA, margin);

		if ( !shape.valid )
		{
			return false;
		}

		switch ( shape.kind )
		{
			case WorldShape::Kind::Sphere :
				return computeHalfSpaceContactManifold(shape.sphere, normal, offset, manifold);

			case WorldShape::Kind::Box :
				return computeHalfSpaceContactManifold(shape.box, normal, offset, manifold);

			case WorldShape::Kind::Capsule :
				return computeHalfSpaceContactManifold(shape.capsule, normal, offset, manifold);
		}

		return false;
	}

	bool
	NarrowPhase::sweepHalfSpace (const CollisionModelInterface & modelA, const CartesianFrame< float > & frameA, const Vector< 3, float > & motion, const Vector< 3, float > & normal, float offset, float & fraction, Vector< 3, float > & point) noexcept
	{
		const auto shape = toWorldShape(modelA, frameA, 0.0F);

		if ( !shape.valid )
		{
			return false;
		}

		/* The shape's point nearest the solid (the support point along -normal). */
		Vector< 3, float > support;

		switch ( shape.kind )
		{
			case WorldShape::Kind::Sphere :
				support = shape.sphere.position() - (normal * shape.sphere.radius());
				break;

			case WorldShape::Kind::Box :
			{
				/* The first corner of the lowest projection: deterministic on a tie (a face parallel to the plane). */
				constexpr size_t CornerCount{8};

				support = shape.box.corner(0);
				float lowest = Vector< 3, float >::dotProduct(normal, support);

				for ( size_t index = 1; index < CornerCount; ++index )
				{
					const auto corner = shape.box.corner(index);

					if ( const auto projection = Vector< 3, float >::dotProduct(normal, corner); projection < lowest )
					{
						lowest = projection;
						support = corner;
					}
				}
			}
				break;

			case WorldShape::Kind::Capsule :
			{
				const Vector< 3, float > start = shape.capsule.startPoint();
				const Vector< 3, float > end = shape.capsule.endPoint();
				const auto & nearest = Vector< 3, float >::dotProduct(normal, end) < Vector< 3, float >::dotProduct(normal, start) ? end : start;

				support = nearest - (normal * shape.capsule.radius());
			}
				break;
		}

		const auto startDistance = Vector< 3, float >::dotProduct(normal, support) - offset;
		const auto approach = Vector< 3, float >::dotProduct(normal, motion);

		/* Already on or in the solid, leaving or sliding along it, or still short of it at the end of the motion. */
		if ( startDistance < 0.0F || !(approach < 0.0F) || startDistance + approach > 0.0F )
		{
			return false;
		}

		fraction = startDistance / -approach;
		point = support + (motion * fraction);

		return true;
	}

	namespace
	{
		/** @brief What a world shape sweeps: a sphere (a point's of radius 0), a capsule, or its BOX (P5, decision 14: exact,
		 * by GJK; the sphere then is the box's inscribed one, the size that decides whether the body is fast). */
		struct SweptCore final
		{
			Sphere< float > sphere;
			Capsule< float > capsule;
			OrientedBox< float > box;
			bool isCapsule{false};
			bool isBox{false};
			bool valid{false};
		};

		[[nodiscard]]
		SweptCore
		sweptCoreOf (const CollisionModelInterface & model, const CartesianFrame< float > & frame) noexcept
		{
			SweptCore core;
			const auto shape = toWorldShape(model, frame, 0.0F);

			if ( !shape.valid )
			{
				return core;
			}

			switch ( shape.kind )
			{
				case WorldShape::Kind::Sphere :
					core.sphere = shape.sphere;
					core.valid = true;
					break;

				case WorldShape::Kind::Box :
				{
					const auto & half = shape.box.halfExtents();

					core.sphere = Sphere< float >{std::min({half[X], half[Y], half[Z]}), shape.box.center()};
					core.box = shape.box;
					core.isBox = true;
					core.valid = true;
				}
					break;

				case WorldShape::Kind::Capsule :
					core.capsule = shape.capsule;
					core.isCapsule = true;
					core.valid = core.capsule.isValid();
					break;
			}

			return core;
		}

		/** @brief Sweeps a core against any base target (box, sphere, capsule, triangle). */
		template< typename target_t >
		[[nodiscard]]
		bool
		sweepCoreAgainst (const SweptCore & core, const Vector< 3, float > & motion, const target_t & target, CastHit< float > & hit) noexcept
		{
			if ( core.isCapsule )
			{
				return castCapsule(core.capsule, motion, target, hit);
			}

			/* A box sweeps its faces, edges and corners (before 2026-10-02: its inscribed sphere, which stopped later). */
			if ( core.isBox )
			{
				return castBox(core.box, motion, target, hit);
			}

			/* A point is swept as a ray (a sphere of radius 0 is not a valid sphere). */
			if ( !(core.sphere.radius() > 0.0F) )
			{
				return castRay(core.sphere.position(), motion, target, hit);
			}

			return castSphere(core.sphere, motion, target, hit);
		}
	}

	float
	NarrowPhase::coreRadius (const CollisionModelInterface & model, const CartesianFrame< float > & frame) noexcept
	{
		const auto core = sweptCoreOf(model, frame);

		if ( !core.valid )
		{
			return 0.0F;
		}

		return core.isCapsule ? core.capsule.radius() : core.sphere.radius();
	}

	std::optional< uint32_t >
	NarrowPhase::surfaceShapeFeature (const CollisionModelInterface & model, uint32_t featureId) noexcept
	{
		/* The generator each model meets a triangle with (toWorldShape(), contactsOfTriangle()). */
		switch ( model.modelType() )
		{
			case CollisionModelType::Point :
			case CollisionModelType::Sphere :
				return sphereTriangleShapeFeature(featureId);

			case CollisionModelType::Box :
				return boxTriangleShapeFeature(featureId);

			case CollisionModelType::Capsule :
				return capsuleTriangleShapeFeature(featureId);

			case CollisionModelType::TriangleMesh :
				return std::nullopt;
		}

		return std::nullopt;
	}

	std::optional< Capsule< float > >
	NarrowPhase::roundShape (const CollisionModelInterface & model, const CartesianFrame< float > & frame) noexcept
	{
		/* A box or a mesh is not round: nothing to build (a box-box pair is the common one). */
		switch ( model.modelType() )
		{
			case CollisionModelType::Point :
			case CollisionModelType::Sphere :
			case CollisionModelType::Capsule :
				break;

			case CollisionModelType::Box :
			case CollisionModelType::TriangleMesh :
				return std::nullopt;
		}

		/* The world shape of the contacts, without the speculative margin (the margin moves no core). */
		const auto shape = toWorldShape(model, frame, 0.0F);

		if ( !shape.valid )
		{
			return std::nullopt;
		}

		switch ( shape.kind )
		{
			case WorldShape::Kind::Sphere :
				/* A sphere, or a point model (a sphere of radius 0): a capsule of zero length at its centre. */
				return Capsule< float >{shape.sphere.position(), shape.sphere.position(), shape.sphere.radius()};

			case WorldShape::Kind::Capsule :
				return shape.capsule;

			case WorldShape::Kind::Box :
				break;
		}

		return std::nullopt;
	}

	bool
	NarrowPhase::sweepCore (const CollisionModelInterface & modelA, const CartesianFrame< float > & frameA, const Vector< 3, float > & motion, const CollisionModelInterface & modelB, const CartesianFrame< float > & frameB, CastHit< float > & hit) noexcept
	{
		const auto core = sweptCoreOf(modelA, frameA);
		const auto target = toWorldShape(modelB, frameB, 0.0F);

		if ( !core.valid || !target.valid )
		{
			return false;
		}

		switch ( target.kind )
		{
			case WorldShape::Kind::Sphere :
				/* A point obstacle (a zero-radius sphere) cannot stop anything. */
				return target.sphere.radius() > 0.0F && sweepCoreAgainst(core, motion, target.sphere, hit);

			case WorldShape::Kind::Box :
				return sweepCoreAgainst(core, motion, target.box, hit);

			case WorldShape::Kind::Capsule :
				return sweepCoreAgainst(core, motion, target.capsule, hit);
		}

		return false;
	}

	bool
	NarrowPhase::sweepCore (const CollisionModelInterface & modelA, const CartesianFrame< float > & frameA, const Vector< 3, float > & motion, const Triangle< float > & triangle, CastHit< float > & hit) noexcept
	{
		const auto core = sweptCoreOf(modelA, frameA);

		if ( !core.valid )
		{
			return false;
		}

		return sweepCoreAgainst(core, motion, triangle, hit);
	}

	bool
	NarrowPhase::sweepCapsule (const Capsule< float > & capsule, const Vector< 3, float > & motion, const CollisionModelInterface & model, const CartesianFrame< float > & frame, CastHit< float > & hit) noexcept
	{
		const auto target = toWorldShape(model, frame, 0.0F);

		if ( !capsule.isValid() || !target.valid )
		{
			return false;
		}

		switch ( target.kind )
		{
			case WorldShape::Kind::Sphere :
				return target.sphere.radius() > 0.0F && castCapsule(capsule, motion, target.sphere, hit);

			case WorldShape::Kind::Box :
				return castCapsule(capsule, motion, target.box, hit);

			case WorldShape::Kind::Capsule :
				return castCapsule(capsule, motion, target.capsule, hit);
		}

		return false;
	}

	bool
	NarrowPhase::sweepCapsule (const Capsule< float > & capsule, const Vector< 3, float > & motion, const Triangle< float > & triangle, CastHit< float > & hit) noexcept
	{
		if ( !capsule.isValid() )
		{
			return false;
		}

		return castCapsule(capsule, motion, triangle, hit);
	}

	bool
	NarrowPhase::capsuleContacts (const Capsule< float > & capsule, const CollisionModelInterface & model, const CartesianFrame< float > & frame, ContactManifold< float > & manifold) noexcept
	{
		manifold.clear();

		if ( !capsule.isValid() )
		{
			return false;
		}

		WorldShape shape;
		shape.kind = WorldShape::Kind::Capsule;
		shape.capsule = capsule;

		return contactsOf(shape, toWorldShape(model, frame, 0.0F), manifold);
	}

	bool
	NarrowPhase::capsuleGroundContacts (const Capsule< float > & capsule, const Triangle< float > & triangle, const TriangleSurroundingsInterface & surroundings, SurfaceContactFilter & filter, uint64_t key, ContactManifold< float > & manifold) noexcept
	{
		manifold.clear();

		Vector< 3, float > upward;

		if ( !capsule.isValid() || !TriangleDetail::unitNormal(triangle, upward) )
		{
			return false;
		}

		if ( upward[Y] < 0.0F )
		{
			upward = -upward;
		}

		WorldShape shape;
		shape.kind = WorldShape::Kind::Capsule;
		shape.capsule = capsule;

		if ( !contactsOfTriangle(shape, triangle, manifold) )
		{
			return false;
		}

		/* One-sided, as the ground contacts of the bodies. */
		if ( Vector< 3, float >::dotProduct(manifold.normal(), upward) > 0.0F )
		{
			manifold.clear();

			return false;
		}

		return filter.add(triangle, upward, surroundings, manifold, key);
	}

	bool
	NarrowPhase::acceptGroundHit (const Triangle< float > & triangle, const TriangleSurroundingsInterface & surroundings, CastHit< float > & hit) noexcept
	{
		/* The hit normal points from the triangle back to the caster. The ground is the top of a solid: met from under
		 * it, or edge-on, it stops nothing. */
		if ( hit.normal()[Y] <= 0.0F )
		{
			return false;
		}

		Vector< 3, float > upward;

		/* A triangle without a face has no normal to give: the hit stays as the cast found it. */
		if ( !TriangleDetail::unitNormal(triangle, upward) )
		{
			return true;
		}

		if ( upward[Y] < 0.0F )
		{
			upward = -upward;
		}

		auto normal = hit.normal();

		if ( correctInternalEdgeNormal(triangle, upward, surroundings, EdgeContactTolerances, hit.point(), normal) )
		{
			hit = CastHit< float >{hit.fraction(), hit.point(), normal, hit.startedInside()};
		}

		return true;
	}

	bool
	NarrowPhase::generateMeshTriangle (const CollisionModelInterface & model, const CartesianFrame< float > & frame, const Triangle< float > & worldTriangle, const Vector< 3, float > & faceNormal, const TriangleSurroundingsInterface & surroundings, bool twoSided, float margin, SurfaceContactFilter & filter, uint64_t key, ContactManifold< float > & manifold) noexcept
	{
		manifold.clear();

		const auto shape = toWorldShape(model, frame, margin);

		if ( !shape.valid || !contactsOfTriangle(shape, worldTriangle, manifold) )
		{
			return false;
		}

		/* A box across an internal edge meets the face, before the one-sided rule judges it. */
		meetFaceAcrossInternalEdge(shape, worldTriangle, faceNormal, surroundings, manifold);

		/* One-sided: the front face only pushes a body out of its front (the normal A → B points into the face). */
		if ( manifold.empty() || (!twoSided && Vector< 3, float >::dotProduct(manifold.normal(), faceNormal) > 0.0F) )
		{
			manifold.clear();

			return false;
		}

		return judgeOnSurface(shape, worldTriangle, faceNormal, surroundings, filter, key, manifold);
	}

	bool
	NarrowPhase::capsuleMeshTriangleContacts (const Capsule< float > & capsule, const Triangle< float > & worldTriangle, const Vector< 3, float > & faceNormal, const TriangleSurroundingsInterface & surroundings, bool twoSided, SurfaceContactFilter & filter, uint64_t key, ContactManifold< float > & manifold) noexcept
	{
		manifold.clear();

		if ( !capsule.isValid() )
		{
			return false;
		}

		WorldShape shape;
		shape.kind = WorldShape::Kind::Capsule;
		shape.capsule = capsule;

		if ( !contactsOfTriangle(shape, worldTriangle, manifold) )
		{
			return false;
		}

		if ( !twoSided && Vector< 3, float >::dotProduct(manifold.normal(), faceNormal) > 0.0F )
		{
			manifold.clear();

			return false;
		}

		return filter.add(worldTriangle, faceNormal, surroundings, manifold, key);
	}

	bool
	NarrowPhase::acceptMeshHit (const Triangle< float > & worldTriangle, const Vector< 3, float > & faceNormal, const TriangleSurroundingsInterface & surroundings, bool twoSided, CastHit< float > & hit) noexcept
	{
		/* The hit normal points from the triangle back to the caster: a front-face hit leans with the face normal. */
		if ( !twoSided && Vector< 3, float >::dotProduct(hit.normal(), faceNormal) <= 0.0F )
		{
			return false;
		}

		auto normal = hit.normal();

		if ( correctInternalEdgeNormal(worldTriangle, faceNormal, surroundings, EdgeContactTolerances, hit.point(), normal) )
		{
			hit = CastHit< float >{hit.fraction(), hit.point(), normal, hit.startedInside()};
		}

		return true;
	}
}
