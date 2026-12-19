/*
 * src/Physics/NarrowPhase.hpp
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
#include <optional>

/* Local inclusions for usages. */
#include "Math/CartesianFrame.hpp"
#include "Math/Space3D/Capsule.hpp"
#include "Math/Space3D/Casts/ShapeCast.hpp"
#include "Math/Space3D/Contacts/ContactManifold.hpp"
#include "Math/Space3D/Triangle.hpp"
#include "Math/Vector.hpp"
#include "TriangleSurroundingsInterface.hpp"

namespace EmEn::Physics
{
	class CollisionModelInterface;

	/**
	 * @brief The narrow phase of the physics step (physics overhaul P2): a collision model in its world frame becomes a
	 * base primitive, and a pair of them a base contact manifold (`Base::Math::Space3D::computeContactManifold()`).
	 * @note The model mapping of P2: an AABB model becomes an AXIS-ALIGNED `OrientedBox` built from its world AABB (a
	 * rotated entity collides as its world envelope until P3's oriented boxes), a sphere a `Sphere`, a capsule a
	 * `Capsule`, a point a zero-radius sphere.
	 * @note SPECULATIVE MARGIN: shape A is inflated by `margin` (radius or half extents), so a pair within `margin` of
	 * touching still yields points; their depth then INCLUDES the margin — the separation is `margin − depth`.
	 * @note The manifold's normal points from A to B.
	 */
	class EMEN_API NarrowPhase final
	{
		public:

			/**
			 * @brief Generates the contacts of two collision models.
			 * @param modelA A reference to model A.
			 * @param frameA A reference to A's world frame.
			 * @param modelB A reference to model B.
			 * @param frameB A reference to B's world frame.
			 * @param margin The speculative margin added to A (m), >= 0.
			 * @param manifold A reference to the manifold written (cleared first).
			 * @return bool True when the inflated shapes overlap.
			 */
			[[nodiscard]]
			static bool generate (const CollisionModelInterface & modelA, const Base::Math::CartesianFrame< float > & frameA, const CollisionModelInterface & modelB, const Base::Math::CartesianFrame< float > & frameB, float margin, Base::Math::Space3D::ContactManifold< float > & manifold) noexcept;

			/**
			 * @brief Generates the contacts of a collision model (A) and a triangle (B), e.g. a ground triangle.
			 * @param modelA A reference to model A.
			 * @param frameA A reference to A's world frame.
			 * @param triangle A reference to the world triangle (two-sided).
			 * @param margin The speculative margin added to A (m), >= 0.
			 * @param manifold A reference to the manifold written (cleared first).
			 * @return bool True when the inflated shape overlaps the triangle.
			 */
			[[nodiscard]]
			static bool generate (const CollisionModelInterface & modelA, const Base::Math::CartesianFrame< float > & frameA, const Base::Math::Space3D::Triangle< float > & triangle, float margin, Base::Math::Space3D::ContactManifold< float > & manifold) noexcept;

			/**
			 * @brief Answers the height of A's centre over a ground triangle, when the centre lies VERTICALLY over or under it.
			 * @note What tells a body that crossed the ground within one step (a negative height on the triangle vertically
			 * under its centre): `Scene::resolveCollisions()` puts it back on the surface before its contacts.
			 * @param modelA A reference to model A.
			 * @param frameA A reference to A's world frame.
			 * @param triangle A reference to the world ground triangle.
			 * @param height A reference to the height written (negative = under the surface).
			 * @param normal A reference to the triangle's unit normal written (its up side, +Y).
			 * @return bool False when the centre is not over or under this triangle (or the triangle is vertical).
			 */
			[[nodiscard]]
			static bool heightOverGround (const CollisionModelInterface & modelA, const Base::Math::CartesianFrame< float > & frameA, const Base::Math::Space3D::Triangle< float > & triangle, float & height, Base::Math::Vector< 3, float > & normal) noexcept;

			/**
			 * @brief Generates the contacts of a collision model (A) and a GROUND triangle (B): one-sided.
			 * @note A height-field ground is the top of a solid, not a thin shell (owner, 2026-10-02): a manifold whose normal
			 * would push A DOWN is dropped (a body whose centre crossed a triangle got a normal pointing down and was pushed
			 * through). A body under the ground is put back on it by the scene before its contacts (heightOverGround()).
			 * @note A manifold whose normal is not the triangle's face normal — on an edge or a corner of the triangle —
			 * gets the normal the ground carries there: the face normal on a flat or a concave edge and out of the cone of
			 * the faces around a convex edge or a corner, its depths projected on it (base `correctInternalEdgeNormal()`,
			 * EdgeContactTolerances). A body that rolls or slides over the ground is not kicked by the edge of the
			 * triangle ahead of it.
			 * @note The contacts of ONE ROUND body (a sphere, a point, a capsule) with the ground are moreover judged
			 * TOGETHER (SurfaceContactFilter): a face contact is final at once; one on an edge or a corner waits in the
			 * filter, which drops it when the body already rests on the face beside — a second contact placed on that
			 * edge brakes a rolling ball (a solver reads its spin there). A BOX's manifold is always final at once: its
			 * points are real supports, which the filter would drop.
			 * @param modelA A reference to model A.
			 * @param frameA A reference to A's world frame.
			 * @param triangle A reference to the world ground triangle (its up side is the side of +Y).
			 * @param surroundings A reference to what surrounds that triangle (GroundTriangleVisitor::onTriangle()).
			 * @param margin The speculative margin added to A (m), >= 0.
			 * @param filter A reference to the filter of this body's contacts with the ground: once every triangle was
			 * visited, its flush() hands out the manifolds it kept.
			 * @param key The value the filter gives back with this triangle's manifold.
			 * @param manifold A reference to the manifold written (cleared first).
			 * @return bool True when `manifold` is final and to be taken NOW; false when the inflated shape does not touch
			 * the triangle, or when the filter keeps the manifold (of a round body) for its flush().
			 */
			[[nodiscard]]
			static bool generateGround (const CollisionModelInterface & modelA, const Base::Math::CartesianFrame< float > & frameA, const Base::Math::Space3D::Triangle< float > & triangle, const TriangleSurroundingsInterface & surroundings, float margin, SurfaceContactFilter & filter, uint64_t key, Base::Math::Space3D::ContactManifold< float > & manifold) noexcept;

			/**
			 * @brief Generates the contacts of a collision model (A) and a HALF-SPACE (B): a wall of the scene's world box.
			 * @note A half-space is a solid bounded by a plane, with no edge and no back side: a body whose centre crossed
			 * the plane is still pushed back to the free side (base `Contacts/HalfSpace.hpp`). A triangle mesh is not ONE
			 * shape and gets no contact (it moves only as a kinematic node).
			 * @param modelA A reference to model A.
			 * @param frameA A reference to A's world frame.
			 * @param normal A reference to the plane's unit normal, pointing out of the solid (into the free side).
			 * @param offset The plane's offset: dot(normal, p) for any point p of the plane.
			 * @param margin The speculative margin added to A (m), >= 0.
			 * @param manifold A reference to the manifold written (cleared first), normal from A to B (-normal).
			 * @return bool True when the inflated shape touches the half-space.
			 */
			[[nodiscard]]
			static bool generateHalfSpace (const CollisionModelInterface & modelA, const Base::Math::CartesianFrame< float > & frameA, const Base::Math::Vector< 3, float > & normal, float offset, float margin, Base::Math::Space3D::ContactManifold< float > & manifold) noexcept;

			/**
			 * @brief Sweeps A (translated) along a motion against a HALF-SPACE (a wall of the scene's world box): when its
			 * point nearest the solid — a sphere's, a box's corner, a capsule's end — reaches the plane.
			 * @note A shape that starts on or inside the solid is not met (the contacts and the safety net hold it).
			 * @param modelA A reference to the moving model.
			 * @param frameA A reference to A's world frame at the motion's start.
			 * @param motion A reference to the motion.
			 * @param normal A reference to the plane's unit normal, pointing out of the solid (into the free side).
			 * @param offset The plane's offset: dot(normal, p) for any point p of the plane.
			 * @param fraction A reference to the fraction of the motion at the contact, in [0, 1], written on a contact.
			 * @param point A reference to the contact point (on the plane), written on a contact.
			 * @return bool True on a contact before the end of the motion.
			 */
			[[nodiscard]]
			static bool sweepHalfSpace (const CollisionModelInterface & modelA, const Base::Math::CartesianFrame< float > & frameA, const Base::Math::Vector< 3, float > & motion, const Base::Math::Vector< 3, float > & normal, float offset, float & fraction, Base::Math::Vector< 3, float > & point) noexcept;

			/**
			 * @brief Returns the size that decides whether a body is FAST (continuous collision): a sphere's radius, a
			 * capsule's radius, a box's smallest half extent (its inscribed sphere, Bullet's "ccdSweptSphereRadius"), 0 for a
			 * point (a ray).
			 * @param model A reference to the collision model.
			 * @param frame A reference to its world frame.
			 * @return float 0 for an unusable shape too.
			 */
			[[nodiscard]]
			static float coreRadius (const CollisionModelInterface & model, const Base::Math::CartesianFrame< float > & frame) noexcept;

			/**
			 * @brief Returns a ROUND model in the world as a capsule — its core segment and its radius: a capsule as it
			 * is, a sphere as a capsule of zero length at its centre, a point model as one of zero length and radius.
			 * @note The contact solver follows a contact's separation through its sub-steps by the core point under the
			 * contact (`Capsule::closestPointOnAxis()`, `SoftStepSolver::Point::coreA`): a round surface stays at its
			 * radius from its core however the body turns — a ball's lowest point does not turn with the ball (owner,
			 * 2026-12-18). Not the swept core of the continuous collision (coreRadius(), sweepCore()): a box has none here.
			 * @param model A reference to the collision model.
			 * @param frame A reference to its world frame.
			 * @return std::optional< Base::Math::Space3D::Capsule< float > > Nothing for a box, a triangle mesh or an
			 * unusable shape.
			 */
			[[nodiscard]]
			static std::optional< Base::Math::Space3D::Capsule< float > > roundShape (const CollisionModelInterface & model, const Base::Math::CartesianFrame< float > & frame) noexcept;

			/**
			 * @brief Returns the feature of the BODY alone that the id of one of its contact points with a triangle names,
			 * if any — what the merge of its contacts with a surface keeps as one point whatever triangle reports it
			 * (`Base::Math::Space3D::mergeSurfaceContacts()`): a box's corner, a sphere's (or a point model's) one point;
			 * never for a capsule. The classifier of the generator the model meets a triangle with.
			 * @param model A reference to the body's collision model.
			 * @param featureId The id of a point of its manifold with a triangle (generateGround(), generateMeshTriangle()).
			 * @return std::optional< uint32_t > Nothing for a point the triangle made too, and for a triangle mesh.
			 */
			[[nodiscard]]
			static std::optional< uint32_t > surfaceShapeFeature (const CollisionModelInterface & model, uint32_t featureId) noexcept;

			/**
			 * @brief Sweeps A (translated) along a motion against a collision model B.
			 * @note A sphere, a capsule or a point sweeps itself; a BOX sweeps its faces, edges and corners (base
			 * `castBox()`, GJK — P5, decision 14; before 2026-10-02 its inscribed sphere, which stopped later).
			 * @param modelA A reference to the moving model.
			 * @param frameA A reference to A's world frame at the motion's start.
			 * @param motion A reference to the motion.
			 * @param modelB A reference to the obstacle.
			 * @param frameB A reference to B's world frame.
			 * @param hit A reference to the first contact, written on a contact.
			 * @return bool True on a contact before the end of the motion.
			 */
			[[nodiscard]]
			static bool sweepCore (const CollisionModelInterface & modelA, const Base::Math::CartesianFrame< float > & frameA, const Base::Math::Vector< 3, float > & motion, const CollisionModelInterface & modelB, const Base::Math::CartesianFrame< float > & frameB, Base::Math::Space3D::CastHit< float > & hit) noexcept;

			/**
			 * @brief Sweeps A (translated, a box by its own shape) along a motion against a triangle (a ground triangle).
			 * @param modelA A reference to the moving model.
			 * @param frameA A reference to A's world frame at the motion's start.
			 * @param motion A reference to the motion.
			 * @param triangle A reference to the world triangle.
			 * @param hit A reference to the first contact, written on a contact.
			 * @return bool True on a contact before the end of the motion.
			 */
			[[nodiscard]]
			static bool sweepCore (const CollisionModelInterface & modelA, const Base::Math::CartesianFrame< float > & frameA, const Base::Math::Vector< 3, float > & motion, const Base::Math::Space3D::Triangle< float > & triangle, Base::Math::Space3D::CastHit< float > & hit) noexcept;

			/**
			 * @brief Sweeps a world capsule (a kinematic character) along a motion against a collision model.
			 * @param capsule A reference to the world capsule at its start. @pre capsule.isValid().
			 * @param motion A reference to the motion.
			 * @param model A reference to the obstacle.
			 * @param frame A reference to the obstacle's world frame.
			 * @param hit A reference to the first contact, written on a contact.
			 * @return bool True on a contact before the end of the motion.
			 */
			[[nodiscard]]
			static bool sweepCapsule (const Base::Math::Space3D::Capsule< float > & capsule, const Base::Math::Vector< 3, float > & motion, const CollisionModelInterface & model, const Base::Math::CartesianFrame< float > & frame, Base::Math::Space3D::CastHit< float > & hit) noexcept;

			/**
			 * @brief Sweeps a world capsule along a motion against a triangle.
			 * @param capsule A reference to the world capsule at its start. @pre capsule.isValid().
			 * @param motion A reference to the motion.
			 * @param triangle A reference to the world triangle.
			 * @param hit A reference to the first contact, written on a contact.
			 * @return bool True on a contact before the end of the motion.
			 */
			[[nodiscard]]
			static bool sweepCapsule (const Base::Math::Space3D::Capsule< float > & capsule, const Base::Math::Vector< 3, float > & motion, const Base::Math::Space3D::Triangle< float > & triangle, Base::Math::Space3D::CastHit< float > & hit) noexcept;

			/**
			 * @brief Generates the contacts of a world capsule (A) and a collision model (B).
			 * @param capsule A reference to the world capsule.
			 * @param model A reference to model B.
			 * @param frame A reference to B's world frame.
			 * @param manifold A reference to the manifold written (cleared first), normal from A to B.
			 * @return bool True when they overlap.
			 */
			[[nodiscard]]
			static bool capsuleContacts (const Base::Math::Space3D::Capsule< float > & capsule, const CollisionModelInterface & model, const Base::Math::CartesianFrame< float > & frame, Base::Math::Space3D::ContactManifold< float > & manifold) noexcept;

			/**
			 * @brief Generates the contacts of a world capsule (A) and a ground triangle (B), one-sided as generateGround()
			 * and judged with the capsule's other ground contacts as there.
			 * @param capsule A reference to the world capsule.
			 * @param triangle A reference to the world ground triangle.
			 * @param surroundings A reference to what surrounds that triangle.
			 * @param filter A reference to the filter of this capsule's contacts with the ground (flush() after the visit).
			 * @param key The value the filter gives back with this triangle's manifold.
			 * @param manifold A reference to the manifold written (cleared first), normal from A to B.
			 * @return bool True when `manifold` is final and to be taken NOW; false when there is no contact that pushes the
			 * capsule up, or when the filter keeps the manifold for its flush().
			 */
			[[nodiscard]]
			static bool capsuleGroundContacts (const Base::Math::Space3D::Capsule< float > & capsule, const Base::Math::Space3D::Triangle< float > & triangle, const TriangleSurroundingsInterface & surroundings, SurfaceContactFilter & filter, uint64_t key, Base::Math::Space3D::ContactManifold< float > & manifold) noexcept;

			/**
			 * @brief Filters a sweep's hit on a GROUND triangle: one-sided (a triangle met from under it, or edge-on, stops
			 * nothing), its normal judged as generateGround() does (the face normal when the ground does not carry it).
			 * @param triangle A reference to the world ground triangle hit.
			 * @param surroundings A reference to what surrounds that triangle.
			 * @param hit A reference to the hit (its normal may be replaced).
			 * @return bool False when the hit does not hold the caster up (to ignore).
			 */
			[[nodiscard]]
			static bool acceptGroundHit (const Base::Math::Space3D::Triangle< float > & triangle, const TriangleSurroundingsInterface & surroundings, Base::Math::Space3D::CastHit< float > & hit) noexcept;

			/**
			 * @brief Generates the contacts of a body (A) and ONE world triangle of a triangle-mesh model (B), P5.
			 * @note One-sided unless two-sided (the front face only pushes a body out of its front). A contact on an edge
			 * or a corner gets the normal the mesh carries there — the face normal on an inactive (flat or concave) edge
			 * and out of the cone of the faces around an active edge or a corner (base `correctInternalEdgeNormal()`,
			 * EdgeContactTolerances): a body crossing two coplanar triangles does not bump on their shared edge, and a
			 * body resting on a real convex edge keeps the edge's own normal.
			 * @note As generateGround() does, the contacts of ONE ROUND body with ONE mesh are moreover judged TOGETHER
			 * (SurfaceContactFilter): a face contact is final at once, one on an edge or a corner waits in the filter,
			 * which drops it when the body already rests on the face beside and keeps a convex edge's contact once. A
			 * BOX's manifold is always final at once.
			 * @param model A reference to the body's collision model.
			 * @param frame A reference to the body's world frame.
			 * @param worldTriangle A reference to the world triangle (TriangleMeshCollisionModel::forEachWorldTriangle()).
			 * @param faceNormal Its unit world front normal.
			 * @param surroundings A reference to what surrounds that triangle, in world space.
			 * @param twoSided Whether its back face collides too.
			 * @param margin The speculative margin (m).
			 * @param filter A reference to the filter of this body's contacts with this mesh (flush() after the visit).
			 * @param key The value the filter gives back with this triangle's manifold.
			 * @param manifold A reference to the manifold written, normal from A to B.
			 * @return bool True when `manifold` is final and to be taken NOW; false when there is no contact, or when the
			 * filter keeps the manifold (of a round body) for its flush().
			 */
			[[nodiscard]]
			static bool generateMeshTriangle (const CollisionModelInterface & model, const Base::Math::CartesianFrame< float > & frame, const Base::Math::Space3D::Triangle< float > & worldTriangle, const Base::Math::Vector< 3, float > & faceNormal, const TriangleSurroundingsInterface & surroundings, bool twoSided, float margin, SurfaceContactFilter & filter, uint64_t key, Base::Math::Space3D::ContactManifold< float > & manifold) noexcept;

			/**
			 * @brief Generates the contacts of a world capsule (A) and one world triangle of a mesh (B), as
			 * generateMeshTriangle() (the character's depenetration).
			 * @param capsule A reference to the world capsule.
			 * @param worldTriangle A reference to the world triangle.
			 * @param faceNormal Its unit world front normal.
			 * @param surroundings A reference to what surrounds that triangle, in world space.
			 * @param twoSided Whether its back face collides too.
			 * @param filter A reference to the filter of this capsule's contacts with this mesh (flush() after the visit).
			 * @param key The value the filter gives back with this triangle's manifold.
			 * @param manifold A reference to the manifold written (cleared first), normal from A to B.
			 * @return bool True when `manifold` is final and to be taken NOW; false when there is no contact, or when the
			 * filter keeps the manifold for its flush().
			 */
			[[nodiscard]]
			static bool capsuleMeshTriangleContacts (const Base::Math::Space3D::Capsule< float > & capsule, const Base::Math::Space3D::Triangle< float > & worldTriangle, const Base::Math::Vector< 3, float > & faceNormal, const TriangleSurroundingsInterface & surroundings, bool twoSided, SurfaceContactFilter & filter, uint64_t key, Base::Math::Space3D::ContactManifold< float > & manifold) noexcept;

			/**
			 * @brief Filters a sweep's hit on a mesh triangle: one-sided unless two-sided, its normal judged as
			 * generateMeshTriangle() does (the face normal when the mesh does not carry it).
			 * @param worldTriangle A reference to the world triangle hit.
			 * @param faceNormal Its unit world front normal.
			 * @param surroundings A reference to what surrounds that triangle, in world space.
			 * @param twoSided Whether its back face collides too.
			 * @param hit A reference to the hit (its normal may be replaced).
			 * @return bool False when the hit is on the back of a one-sided triangle (to ignore).
			 */
			[[nodiscard]]
			static bool acceptMeshHit (const Base::Math::Space3D::Triangle< float > & worldTriangle, const Base::Math::Vector< 3, float > & faceNormal, const TriangleSurroundingsInterface & surroundings, bool twoSided, Base::Math::Space3D::CastHit< float > & hit) noexcept;
	};
}
