/*
 * src/Scenes/Scene.physics.cpp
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

#include "Scene.hpp"

/* Project configuration. */
#include "emeraude_config.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <numeric>
#include <optional>
#include <ranges>
#include <span>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "Algorithms/KeyOrder.hpp"
#include "Animation/GroundPoint.hpp"
#include "BlobTrait.hpp"
#include "Component/CharacterController.hpp"
#include "Component/Vehicle.hpp"
#include "Constants.hpp"
#include "Graphics/Renderable/Abstract.hpp"
#include "Math/Base.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Matrix.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Space3D/AACuboid.hpp"
#include "Math/Space3D/Capsule.hpp"
#include "Math/Space3D/Casts/ShapeCast.hpp"
#include "Math/Space3D/Contacts/ContactManifold.hpp"
#include "Math/Space3D/Contacts/ManifoldMerge.hpp"
#include "Math/Space3D/Intersections/SegmentTriangle.hpp"
#include "Math/Space3D/Segment.hpp"
#include "Math/Space3D/Sphere.hpp"
#include "Math/Space3D/Triangle.hpp"
#include "Math/Vector.hpp"
#include "Mutex.hpp"
#include "Physics/Blast.hpp"
#include "Physics/BodyInertia.hpp"
#include "Physics/BodyPhysicalProperties.hpp"
#include "Physics/BoxColumns.hpp"
#include "Physics/CapsuleCollisionModel.hpp"
#include "Physics/CharacterController.hpp"
#include "Physics/CollisionModelInterface.hpp"
#include "Physics/EnvironmentPhysicalProperties.hpp"
#include "Physics/MovableTrait.hpp"
#include "Physics/NarrowPhase.hpp"
#include "Physics/PhysicalMaterial.hpp"
#include "Physics/PointCollisionModel.hpp"
#include "Physics/SoftStepSolver.hpp"
#include "Physics/TriangleMeshCollisionModel.hpp"
#include "Physics/TriangleSurroundingsInterface.hpp"
#include "Physics/Vehicle.hpp"
#include "Scenes/AbstractEntity.hpp"
#include "Scenes/GroundLevelInterface.hpp"
#include "Scenes/LeftPlaces.hpp"
#include "Scenes/OctreeSector.hpp"
#include "Scenes/PhysicsJointStep.hpp"
#include "Scenes/RagdollKeeper.hpp"
#include "StaticVector.hpp"
#include "Tracer.hpp"

namespace EmEn::Scenes
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Physics;

	namespace
	{
		/**
		 * @brief Marks the calling thread as the one running the physics step, for as long as it lives (RAII): the content
		 * notifications it raises are deferred (Scene::onEntityContentModified()), the physics octree lock is held.
		 */
		class PhysicsStepMark final
		{
			public:

				/**
				 * @brief Marks the calling thread.
				 * @param stepThread A reference to the scene's stepping-thread slot.
				 */
				explicit
				PhysicsStepMark (std::atomic< std::thread::id > & stepThread) noexcept
					: m_stepThread{stepThread}
				{
					m_stepThread.store(std::this_thread::get_id(), std::memory_order_relaxed);
				}

				PhysicsStepMark (const PhysicsStepMark & copy) noexcept = delete;
				PhysicsStepMark (PhysicsStepMark && copy) noexcept = delete;
				PhysicsStepMark & operator= (const PhysicsStepMark & copy) noexcept = delete;
				PhysicsStepMark & operator= (PhysicsStepMark && copy) noexcept = delete;

				/**
				 * @brief Clears the mark.
				 */
				~PhysicsStepMark ()
				{
					m_stepThread.store(std::thread::id{}, std::memory_order_relaxed);
				}

			private:

				std::atomic< std::thread::id > & m_stepThread;
		};

		/** @brief Below this speed (m/s) a body counts as slow for its island's sleep (P5, decision 13). */
		constexpr float SleepLinearSpeed{0.05F};

		/** @brief Below this angular speed (rad/s) a body counts as slow. */
		constexpr float SleepAngularSpeed{0.05F};

		/** @brief How many consecutive slow steps every body of an island needs before it sleeps (0.5 s at 60 Hz). */
		constexpr uint16_t SleepSteps{30};

		/** @brief A body which is in no sector of the octree: it is entirely outside the world box. */
		constexpr uint32_t OutsideTheOctree{std::numeric_limits< uint32_t >::max()};

		/** @brief Above this speed (m/s) a kinematic body (a platform, a character) wakes a sleeping one it touches. */
		constexpr float KinematicWakeSpeed{1.0e-3F};

		/**
		 * @brief Whether an entity is a body the solver moves: movable, not a kinematic character, not a triangle mesh (a
		 * mesh is never solved as a body — on a movable entity it is kinematic, P5).
		 */
		[[nodiscard]]
		bool
		isSolvedBody (const AbstractEntity & entity, const MovableTrait * movable) noexcept
		{
			if ( movable == nullptr || !movable->isMovable() || entity.characterController() != nullptr )
			{
				return false;
			}

			const auto * model = entity.collisionModel();

			return model == nullptr || model->modelType() != CollisionModelType::TriangleMesh;
		}

		/** @brief Returns whether an entity is a body the solver moves, that sleeps. */
		[[nodiscard]]
		bool
		isSleepingBody (const AbstractEntity & entity) noexcept
		{
			return entity.isSimulationPaused() && isSolvedBody(entity, entity.getMovableTrait());
		}

		/** @brief Returns whether an entity is part of the static world: nothing moves it but a hand, or an animation. */
		[[nodiscard]]
		bool
		isStatic (const AbstractEntity & entity) noexcept
		{
			return !entity.hasMovableAbility() || entity.getMovableTrait() == nullptr;
		}
	}

	namespace
	{
		/** @brief The persistent key B of a ground manifold (no entity has this creation number). */
		constexpr uint64_t GroundKey{std::numeric_limits< uint64_t >::max()};

		/** @brief The persistent key B of a world-box wall manifold (its sub key is the wall: 1 to 6); no entity has this
		 * creation number either. */
		constexpr uint64_t BoundaryKey{std::numeric_limits< uint64_t >::max() - 1};

		/** @brief The free side of each wall of the world box (its normal, out of the solid); every wall's offset is
		 * -boundary (the wall at +B along +X has the normal -X: dot(-X, p) = -B on it). The order is the walls' sub key - 1. */
		constexpr std::array< std::array< float, 3 >, 6 > WorldBoxWallNormals{{
			{-1.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F},
			{0.0F, -1.0F, 0.0F}, {0.0F, 1.0F, 0.0F},
			{0.0F, 0.0F, -1.0F}, {0.0F, 0.0F, 1.0F}
		}};

		/**
		 * @brief Returns the normal of a wall of the world box.
		 * @pre wall < WorldBoxWallNormals.size().
		 * @param wall The wall's index.
		 * @return Vector< 3, float >
		 */
		[[nodiscard]]
		Vector< 3, float >
		worldBoxWallNormal (size_t wall) noexcept
		{
			const auto & normal = WorldBoxWallNormals[wall];

			return {normal[X], normal[Y], normal[Z]};
		}

		/** @brief A support is a contact whose normal is within ~45° of the gravity direction. */
		constexpr float SupportCosine{0.7F};

		/** @brief Under this approach speed (m/s) a contact is no impact: a body RESTING on another approaches at ~1e-6
		 * m/s, and notifying NodeCollision for it fired once per cycle per resting body (1001 per cycle in
		 * balls-of-steel, 2026-10-01) — the former pipeline fired nothing at rest. */
		constexpr float ImpactSpeedThreshold{0.05F};

		/**
		 * @brief Who a contact is between, as the solver sees it: the bodies, the warm start's keys of the pair, and each
		 * side's round shape (NarrowPhase::roundShape(): nothing for a box, a mesh, the ground or a wall).
		 */
		struct ContactSides final
		{
			std::optional< Space3D::Capsule< float > > roundA;
			std::optional< Space3D::Capsule< float > > roundB;
			uint64_t keyA{0};
			uint64_t keyB{0};
			uint32_t bodyA{0};
			uint32_t bodyB{0};
		};

		/**
		 * @brief Converts a base contact manifold into a solver manifold (the margin is removed from the depth).
		 * @param contact A reference to the base manifold, from A to B.
		 * @param sides A reference to who the contact is between.
		 * @param keySub The sub key that tells apart the manifolds of one pair (a ground or mesh triangle, a wall), 0 for
		 * a pair of shapes.
		 * @param surface A reference to the pair's combined contact.
		 * @param manifolds A reference to the solver manifolds the new one is appended to.
		 */
		void
		appendManifold (const Space3D::ContactManifold< float > & contact, const ContactSides & sides, uint64_t keySub, const ContactProperties & surface, std::vector< SoftStepSolver::Manifold > & manifolds) noexcept
		{
			if ( contact.empty() )
			{
				return;
			}

			SoftStepSolver::Manifold manifold;
			manifold.normal = contact.normal();
			manifold.keyA = sides.keyA;
			manifold.keyB = sides.keyB;
			manifold.keySub = keySub;
			manifold.bodyA = sides.bodyA;
			manifold.bodyB = sides.bodyB;
			manifold.friction = surface.friction;
			manifold.restitution = surface.restitution;
			manifold.rollingResistance = surface.rollingResistance;

			for ( const auto & point : contact.points() )
			{
				SoftStepSolver::Point solverPoint;
				solverPoint.position = point.position();
				/* The separation is followed by each side's core: a round shape's core point under the contact. */
				solverPoint.coreA = sides.roundA.has_value() ? sides.roundA->closestPointOnAxis(point.position()) : point.position();
				solverPoint.coreB = sides.roundB.has_value() ? sides.roundB->closestPointOnAxis(point.position()) : point.position();
				/* Shape A was inflated by the speculative margin: the true separation is margin − depth. */
				solverPoint.separation = SoftStepSolver::SpeculativeMargin - point.depth();
				solverPoint.featureId = static_cast< uint64_t >(point.featureId());

				manifold.points.push_back(solverPoint);
			}

			manifolds.push_back(manifold);
		}

		/**
		 * @brief Converts the manifold of a body with a surface merged along one direction into a solver manifold.
		 * @note Its sub key is its deepest member's triangle + 1, what the plain path gives that triangle; a merged
		 * manifold (grouped()) finds its previous step's by its normal (SoftStepSolver::Manifold::warmStartByNormal), a
		 * manifold that passed alone by its key.
		 * @param merged A reference to the merged manifold, from the body to the surface.
		 * @param sides A reference to who the contact is between.
		 * @param flipped Whether the surface is A (a mesh entity created first): the normal is reversed.
		 * @param surface A reference to the pair's combined contact.
		 * @param manifolds A reference to the solver manifolds the new one is appended to.
		 */
		void
		appendMergedManifold (const Space3D::MergedManifold< float > & merged, const ContactSides & sides, bool flipped, const ContactProperties & surface, std::vector< SoftStepSolver::Manifold > & manifolds) noexcept
		{
			if ( merged.points().empty() )
			{
				return;
			}

			SoftStepSolver::Manifold manifold;
			manifold.normal = flipped ? -merged.normal() : merged.normal();
			manifold.keyA = sides.keyA;
			manifold.keyB = sides.keyB;
			manifold.keySub = static_cast< uint64_t >(merged.triangle()) + 1;
			manifold.bodyA = sides.bodyA;
			manifold.bodyB = sides.bodyB;
			manifold.friction = surface.friction;
			manifold.restitution = surface.restitution;
			manifold.rollingResistance = surface.rollingResistance;
			manifold.warmStartByNormal = merged.grouped();

			for ( const auto & point : merged.points() )
			{
				SoftStepSolver::Point solverPoint;
				solverPoint.position = point.position();
				solverPoint.coreA = sides.roundA.has_value() ? sides.roundA->closestPointOnAxis(point.position()) : point.position();
				solverPoint.coreB = sides.roundB.has_value() ? sides.roundB->closestPointOnAxis(point.position()) : point.position();
				solverPoint.separation = SoftStepSolver::SpeculativeMargin - point.depth();
				solverPoint.featureId = point.featureId();

				manifold.points.push_back(solverPoint);
			}

			manifolds.push_back(manifold);
		}

		/**
		 * @brief Merges one body's contacts with one surface per direction and appends them to the solver's manifolds.
		 * @note The contacts within SoftStepSolver::GroupNormalCosine (5°) of one another are ONE contact of up to four
		 * points, those the body itself owns (a box's corner, a sphere's point) once (owner, 2026-12-18: Jolt's
		 * manifold reduction, Chaos's triangle collector, PhysX's patches). Their order makes nothing: the merge sorts
		 * them.
		 * @param model A reference to the body's collision model (what its points' ids name).
		 * @param contacts A reference to the body's contacts with the surface, one per triangle, from the body to the
		 * surface. Reordered.
		 * @param sides A reference to who the contact is between.
		 * @param flipped Whether the surface is A.
		 * @param surface A reference to the pair's combined contact.
		 * @param manifolds A reference to the solver manifolds.
		 * @return size_t The number of manifolds appended.
		 */
		size_t
		appendSurfaceContacts (const CollisionModelInterface & model, std::vector< Space3D::SurfaceContact< float > > & contacts, const ContactSides & sides, bool flipped, const ContactProperties & surface, std::vector< SoftStepSolver::Manifold > & manifolds) noexcept
		{
			const auto before = manifolds.size();

			Space3D::mergeSurfaceContacts(std::span{contacts}, SoftStepSolver::GroupNormalCosine, [&model] (uint32_t featureId) noexcept {
				return NarrowPhase::surfaceShapeFeature(model, featureId);
			}, [&] (const Space3D::MergedManifold< float > & merged) noexcept {
				appendMergedManifold(merged, sides, flipped, surface, manifolds);
			});

			return manifolds.size() - before;
		}

		/**
		 * @brief The triangle of a surface sub key (triangle + 1).
		 * @pre key is in [1, 2^32].
		 */
		[[nodiscard]]
		uint32_t
		triangleOfKey (uint64_t key) noexcept
		{
			return static_cast< uint32_t >(key - 1);
		}

		/**
		 * @brief Finds the height of a body's centre over the ground triangle vertically over or under it.
		 */
		class GroundHeightProbe final : public GroundTriangleVisitor
		{
			public:

				GroundHeightProbe (const CollisionModelInterface & model, const CartesianFrame< float > & frame) noexcept
					: m_model{model},
					m_frame{frame}
				{

				}

				void
				onTriangle (const Space3D::Triangle< float > & triangle, uint32_t /*featureId*/, const TriangleSurroundingsInterface & /*surroundings*/) noexcept override
				{
					/* The first triangle in the grid order: deterministic for a centre on a shared edge. */
					if ( !m_found && NarrowPhase::heightOverGround(m_model, m_frame, triangle, m_height, m_normal) )
					{
						m_found = true;
					}
				}

				/**
				 * @brief Returns whether the centre is under the ground.
				 * @return bool
				 */
				[[nodiscard]]
				bool
				isUnderground () const noexcept
				{
					return m_found && m_height < 0.0F;
				}

				/**
				 * @brief Returns the centre's height over the surface under it (negative = under).
				 * @return float
				 */
				[[nodiscard]]
				float
				height () const noexcept
				{
					return m_height;
				}

				/**
				 * @brief Returns the normal of the triangle under the centre (up side).
				 * @return const Vector< 3, float > &
				 */
				[[nodiscard]]
				const Vector< 3, float > &
				normal () const noexcept
				{
					return m_normal;
				}

			private:

				const CollisionModelInterface & m_model;
				const CartesianFrame< float > & m_frame;
				Vector< 3, float > m_normal;
				float m_height{0.0F};
				bool m_found{false};
		};

		/**
		 * @brief Collects the ground triangles under a body into solver manifolds.
		 */
		class GroundContactCollector final : public GroundTriangleVisitor
		{
			public:

				GroundContactCollector (const CollisionModelInterface & model, const CartesianFrame< float > & frame, uint32_t bodyIndex, uint64_t creationNumber, const ContactProperties & surface, std::vector< Space3D::SurfaceContact< float > > & contacts, std::vector< SoftStepSolver::Manifold > & manifolds) noexcept
					: m_model{model},
					m_frame{frame},
					m_contacts{contacts},
					m_manifolds{manifolds},
					m_sides{.roundA = NarrowPhase::roundShape(model, frame), .roundB = std::nullopt, .keyA = creationNumber, .keyB = GroundKey, .bodyA = bodyIndex, .bodyB = 0},
					m_surface{surface}
				{
					m_contacts.clear();
				}

				void
				onTriangle (const Space3D::Triangle< float > & triangle, uint32_t featureId, const TriangleSurroundingsInterface & surroundings) noexcept override
				{
					/* The sub key tells the triangles apart. */
					const auto key = static_cast< uint64_t >(featureId) + 1;

					/* One-sided; a face contact is final, any other waits in the filter (NarrowPhase::generateGround()). */
					if ( NarrowPhase::generateGround(m_model, m_frame, triangle, surroundings, SoftStepSolver::SpeculativeMargin, m_filter, key, m_contact) )
					{
						m_contacts.emplace_back(m_contact, featureId);
					}
				}

				/**
				 * @brief Ends the visit: the contacts the filter kept — on an edge or a corner that no face contact of
				 * this body covers — join the face contacts, then they become manifolds merged per direction
				 * (appendSurfaceContacts()).
				 * @warning To call once the ground's triangles were visited: until then those contacts are not in.
				 */
				void
				finish () noexcept
				{
					m_filter.flush([this] (const Space3D::ContactManifold< float > & kept, const uint64_t & key) {
						m_contacts.emplace_back(kept, triangleOfKey(key));
					});

					static_cast< void >(appendSurfaceContacts(m_model, m_contacts, m_sides, false, m_surface, m_manifolds));
				}

			private:

				const CollisionModelInterface & m_model;
				const CartesianFrame< float > & m_frame;
				/* The body's contacts with the ground, one per triangle, until they are merged. */
				std::vector< Space3D::SurfaceContact< float > > & m_contacts;
				std::vector< SoftStepSolver::Manifold > & m_manifolds;
				/* The body's contacts with the ground, judged together. */
				SurfaceContactFilter m_filter{EdgeContactTolerances};
				Space3D::ContactManifold< float > m_contact;
				/* The body (A) and the static world (B): their keys, the body's round shape. */
				ContactSides m_sides;
				ContactProperties m_surface;
		};

		/**
		 * @brief Hands the triangles of one visit of the ground to the recovery of a body, then to its contacts.
		 */
		class GroundVisitorPair final : public GroundTriangleVisitor
		{
			public:

				GroundVisitorPair (GroundHeightProbe & probe, GroundContactCollector & collector) noexcept
					: m_probe{probe},
					m_collector{collector}
				{

				}

				void
				onTriangle (const Space3D::Triangle< float > & triangle, uint32_t featureId, const TriangleSurroundingsInterface & surroundings) noexcept override
				{
					m_probe.get().onTriangle(triangle, featureId, surroundings);
					m_collector.get().onTriangle(triangle, featureId, surroundings);
				}

			private:

				std::reference_wrapper< GroundHeightProbe > m_probe;
				std::reference_wrapper< GroundContactCollector > m_collector;
		};

		/**
		 * @brief A wheel's sphere cast against the ground's triangles (one-sided: a triangle met from under it does not
		 * hold a wheel); keeps the earliest hit.
		 */
		class WheelGroundCast final : public GroundTriangleVisitor
		{
			public:

				WheelGroundCast (const Space3D::Sphere< float > & sphere, const Vector< 3, float > & motion, const Vector< 3, float > & wheelUp, float minimumCosine) noexcept
					: m_sphere{sphere},
					m_motion{motion},
					m_wheelUp{wheelUp},
					m_minimumCosine{minimumCosine}
				{

				}

				void
				onTriangle (const Space3D::Triangle< float > & triangle, uint32_t /*featureId*/, const TriangleSurroundingsInterface & surroundings) noexcept override
				{
					Space3D::CastHit< float > hit;

					/* The ground is solid below (its normal up) and answers with the normal it carries at the contact
					 * (NarrowPhase::acceptGroundHit()); of that normal, the wheel only takes a contact its suspension faces
					 * (VehicleSettings::maxSlopeAngle). */
					if ( !Space3D::castSphere(m_sphere, m_motion, triangle, hit) || (m_found && hit.fraction() >= m_hit.fraction()) ||
						!NarrowPhase::acceptGroundHit(triangle, surroundings, hit) || Vector< 3, float >::dotProduct(hit.normal(), m_wheelUp) < m_minimumCosine )
					{
						return;
					}

					m_hit = hit;
					m_found = true;
				}

				[[nodiscard]]
				bool
				found () const noexcept
				{
					return m_found;
				}

				[[nodiscard]]
				const Space3D::CastHit< float > &
				hit () const noexcept
				{
					return m_hit;
				}

			private:

				Space3D::Sphere< float > m_sphere;
				Vector< 3, float > m_motion;
				Vector< 3, float > m_wheelUp;
				Space3D::CastHit< float > m_hit;
				float m_minimumCosine;
				bool m_found{false};
		};

		/** @brief A vector turned about a unit axis (Rodrigues). */
		[[nodiscard]]
		Vector< 3, float >
		rotatedAbout (const Vector< 3, float > & vector, const Vector< 3, float > & axis, float angle) noexcept
		{
			const auto cosAngle = cosine(angle);
			const auto sinAngle = sine(angle);

			return (vector * cosAngle) + (Vector< 3, float >::crossProduct(axis, vector) * sinAngle) + (axis * (Vector< 3, float >::dotProduct(axis, vector) * (1.0F - cosAngle)));
		}

		/** @brief A fast body sweeps when it moved more than this fraction of its round core in one step. */
		constexpr float ContinuousCoreFraction{0.5F};

		/** @brief A body the continuous pass meets as no dynamic obstacle. */
		constexpr uint32_t NoObstacle{std::numeric_limits< uint32_t >::max()};

		/** @brief The distance a swept body stops short of its first contact (m). */
		constexpr float ContinuousSlop{0.005F};

		/**
		 * @brief Sweeps a body's round core against the ground triangles of a region; keeps the earliest contact.
		 */
		class ContinuousGroundSweep final : public GroundTriangleVisitor
		{
			public:

				ContinuousGroundSweep (const CollisionModelInterface & model, const CartesianFrame< float > & frame, const Vector< 3, float > & motion) noexcept
					: m_model{model},
					m_frame{frame},
					m_motion{motion}
				{

				}

				void
				onTriangle (const Space3D::Triangle< float > & triangle, uint32_t /*featureId*/, const TriangleSurroundingsInterface & surroundings) noexcept override
				{
					Space3D::CastHit< float > hit;

					/* Touching at the start is the contacts' business, not a crossing; and the ground is one-sided: a triangle
					 * met from UNDER it stops nothing (the recovery, step 1b, lifts a body under the ground). Without the
					 * second rule a ball stopped every step by a triangle the contacts ignored stayed frozen while gravity
					 * kept adding to its velocity — 110 m/s after 25 s. The hit then takes the normal the ground carries
					 * there (NarrowPhase::acceptGroundHit(), as the contacts do). */
					if ( !NarrowPhase::sweepCore(m_model, m_frame, m_motion, triangle, hit) || hit.startedInside() || !(hit.fraction() < m_earliest) || !NarrowPhase::acceptGroundHit(triangle, surroundings, hit) )
					{
						return;
					}

					m_earliest = hit.fraction();
					m_normal = hit.normal();
					m_point = hit.point();
				}

				/**
				 * @brief Returns the contact point of the earliest contact.
				 * @return const Vector< 3, float > &
				 */
				[[nodiscard]]
				const Vector< 3, float > &
				point () const noexcept
				{
					return m_point;
				}

				/**
				 * @brief Returns the surface normal at the earliest contact (towards the body).
				 * @return const Vector< 3, float > &
				 */
				[[nodiscard]]
				const Vector< 3, float > &
				normal () const noexcept
				{
					return m_normal;
				}

				/**
				 * @brief Returns the earliest contact fraction (1 = none).
				 * @return float
				 */
				[[nodiscard]]
				float
				earliest () const noexcept
				{
					return m_earliest;
				}

			private:

				const CollisionModelInterface & m_model;
				const CartesianFrame< float > & m_frame;
				const Vector< 3, float > & m_motion;
				Vector< 3, float > m_normal;
				Vector< 3, float > m_point;
				float m_earliest{1.0F};
		};

		/** @brief Whether two world AABBs overlap, the first inflated by a margin. */
		[[nodiscard]]
		bool boxesOverlap (const Space3D::AACuboid< float > & boxA, const Space3D::AACuboid< float > & boxB, float margin) noexcept;

		/** @brief The world box of a capsule, stretched along a motion. */
		[[nodiscard]]
		Space3D::AACuboid< float >
		sweptCapsuleBounds (const Space3D::Capsule< float > & capsule, const Vector< 3, float > & motion) noexcept
		{
			const auto radius = capsule.radius();
			const Vector< 3, float > reach{radius, radius, radius};
			const auto & start = capsule.startPoint();
			const auto & end = capsule.endPoint();

			Space3D::AACuboid< float > bounds{start + reach, start - reach};
			bounds.merge(Space3D::AACuboid< float >{end + reach, end - reach});
			bounds.merge(Space3D::AACuboid< float >{bounds.maximum() + motion, bounds.minimum() + motion});

			return bounds;
		}

		/**
		 * @brief The world as a kinematic character sees it during the physics step (P4): the ground's triangles and the
		 * physics entities, the character itself excluded.
		 */
		class SceneCharacterWorld final : public CharacterWorldInterface
		{
			public:

				/** @brief A body the character pushes during its step. */
				struct Pushed final
				{
					/** What the solver pushes it with: its body is the index of a Hit here. */
					SoftStepSolver::Drive drive;
					/** The force of the hit (N), 0 when the character only leans on it. */
					float impactForce{0.0F};
				};

				SceneCharacterWorld (std::span< const std::shared_ptr< AbstractEntity > > entities, size_t self, const GroundLevelInterface * ground, const std::unordered_map< uint64_t, Vector< 3, float > > & lastKinematicPositions, float stepSeconds) noexcept
					: m_entities{entities},
					m_ground{ground},
					m_lastKinematicPositions{lastKinematicPositions},
					m_self{self},
					m_stepSeconds{stepSeconds}
				{

				}

				[[nodiscard]]
				bool
				sweep (const Space3D::Capsule< float > & capsule, const Vector< 3, float > & motion, Hit & hit) const noexcept override
				{
					const auto region = sweptCapsuleBounds(capsule, motion);
					bool found = false;

					/* The ground, one-sided: a triangle met from under it stops nothing. */
					if ( m_ground != nullptr )
					{
						class Sweep final : public GroundTriangleVisitor
						{
							public:

								Sweep (const Space3D::Capsule< float > & caster, const Vector< 3, float > & move, Hit & result, bool & foundAny) noexcept
									: m_caster{caster}, m_move{move}, m_result{result}, m_found{foundAny}
								{

								}

								void
								onTriangle (const Space3D::Triangle< float > & triangle, uint32_t /*featureId*/, const TriangleSurroundingsInterface & surroundings) noexcept override
								{
									Space3D::CastHit< float > cast;

									if ( !NarrowPhase::sweepCapsule(m_caster, m_move, triangle, cast) || cast.startedInside() || cast.fraction() >= m_result.fraction || !NarrowPhase::acceptGroundHit(triangle, surroundings, cast) )
									{
										return;
									}

									m_result = Hit{.point = cast.point(), .normal = cast.normal(), .velocity = {}, .key = GroundKey, .fraction = cast.fraction(), .bodyIndex = 0, .dynamic = false};
									m_found = true;
								}

							private:

								const Space3D::Capsule< float > & m_caster;
								const Vector< 3, float > & m_move;
								Hit & m_result;
								bool & m_found;
						};

						hit.fraction = 1.0F;

						Sweep visitor{capsule, motion, hit, found};
						static_cast< void >(m_ground->visitTriangles(region, visitor));
					}
					else
					{
						hit.fraction = 1.0F;
					}

					/* The entities. */
					for ( size_t index = 0; index < m_entities.size(); ++index )
					{
						const auto & entity = m_entities[index];

						if ( index == m_self || !entity->hasCollisionModel() || !entity->isCollidable() || entity->isPassedByCharacters() )
						{
							continue;
						}

						const auto frame = entity->getWorldCoordinates();

						if ( !boxesOverlap(region, entity->collisionModel()->getAABB(frame), 0.0F) )
						{
							continue;
						}

						Space3D::CastHit< float > cast;

						if ( entity->collisionModel()->modelType() == CollisionModelType::TriangleMesh )
						{
							/* A mesh: its earliest front-face hit (P5). */
							const auto & mesh = static_cast< const TriangleMeshCollisionModel & >(*entity->collisionModel());
							bool met = false;

							mesh.forEachWorldTriangle(frame, region, [&] (const Space3D::Triangle< float > & triangle, const Vector< 3, float > & faceNormal, uint32_t /*triangleIndex*/, const TriangleSurroundingsInterface & surroundings) {
								Space3D::CastHit< float > candidate;

								if ( !NarrowPhase::sweepCapsule(capsule, motion, triangle, candidate) || candidate.startedInside() || candidate.fraction() >= hit.fraction || (met && candidate.fraction() >= cast.fraction()) )
								{
									return;
								}

								if ( NarrowPhase::acceptMeshHit(triangle, faceNormal, surroundings, mesh.isTwoSided(), candidate) )
								{
									cast = candidate;
									met = true;
								}
							});

							if ( !met )
							{
								continue;
							}
						}
						else if ( !NarrowPhase::sweepCapsule(capsule, motion, *entity->collisionModel(), frame, cast) || cast.startedInside() || cast.fraction() >= hit.fraction )
						{
							continue;
						}

						const auto * movable = entity->getMovableTrait();
						const bool dynamic = isSolvedBody(*entity, movable);

						hit = Hit{.point = cast.point(), .normal = cast.normal(), .velocity = this->velocityOf(entity, movable, dynamic), .key = entity->creationNumber(), .fraction = cast.fraction(), .bodyIndex = static_cast< uint32_t >(index), .dynamic = dynamic};
						found = true;
					}

					return found;
				}

				[[nodiscard]]
				Vector< 3, float >
				penetrationCorrection (const Space3D::Capsule< float > & capsule) const noexcept override
				{
					Vector< 3, float > correction;
					Space3D::ContactManifold< float > contact;

					/* Out along each contact by its deepest depth, never twice along the same direction (two coplanar
					 * triangles under the capsule both report it). */
					const auto apply = [&correction] (const Space3D::ContactManifold< float > & manifold) {
						const auto out = -manifold.normal();
						const auto depth = manifold.maximumDepth();
						const auto along = Vector< 3, float >::dotProduct(correction, out);

						if ( depth > along )
						{
							correction += out * (depth - along);
						}
					};

					const auto region = sweptCapsuleBounds(capsule, Vector< 3, float >{});

					if ( m_ground != nullptr )
					{
						class Overlap final : public GroundTriangleVisitor
						{
							public:

								Overlap (const Space3D::Capsule< float > & caster, const decltype(apply) & onContact) noexcept
									: m_caster{caster}, m_onContact{onContact}
								{

								}

								void
								onTriangle (const Space3D::Triangle< float > & triangle, uint32_t /*featureId*/, const TriangleSurroundingsInterface & surroundings) noexcept override
								{
									Space3D::ContactManifold< float > manifold;

									if ( NarrowPhase::capsuleGroundContacts(m_caster, triangle, surroundings, m_filter, 0, manifold) )
									{
										m_onContact(manifold);
									}
								}

								/**
								 * @brief Ends the visit: the contacts the filter kept are applied, after the face contacts.
								 */
								void
								finish () noexcept
								{
									m_filter.flush([this] (const Space3D::ContactManifold< float > & kept, const uint64_t & /*key*/) {
										m_onContact(kept);
									});
								}

							private:

								const Space3D::Capsule< float > & m_caster;
								const decltype(apply) & m_onContact;
								/* The capsule's contacts with the ground, judged together. */
								SurfaceContactFilter m_filter{EdgeContactTolerances};
						};

						Overlap visitor{capsule, apply};
						static_cast< void >(m_ground->visitTriangles(region, visitor));

						visitor.finish();
					}

					for ( size_t index = 0; index < m_entities.size(); ++index )
					{
						const auto & entity = m_entities[index];

						if ( index == m_self || !entity->hasCollisionModel() || !entity->isCollidable() || entity->isPassedByCharacters() )
						{
							continue;
						}

						/* A dynamic body never pushes a character (decision 9.4). */
						const auto * movable = entity->getMovableTrait();

						if ( isSolvedBody(*entity, movable) )
						{
							continue;
						}

						const auto frame = entity->getWorldCoordinates();

						if ( !boxesOverlap(region, entity->collisionModel()->getAABB(frame), 0.0F) )
						{
							continue;
						}

						if ( entity->collisionModel()->modelType() == CollisionModelType::TriangleMesh )
						{
							const auto & mesh = static_cast< const TriangleMeshCollisionModel & >(*entity->collisionModel());
							/* The capsule's contacts with THIS mesh, judged together. */
							SurfaceContactFilter filter{EdgeContactTolerances};

							mesh.forEachWorldTriangle(frame, region, [&] (const Space3D::Triangle< float > & triangle, const Vector< 3, float > & faceNormal, uint32_t /*triangleIndex*/, const TriangleSurroundingsInterface & surroundings) {
								if ( NarrowPhase::capsuleMeshTriangleContacts(capsule, triangle, faceNormal, surroundings, mesh.isTwoSided(), filter, 0, contact) )
								{
									apply(contact);
								}
							});

							filter.flush([&apply] (const Space3D::ContactManifold< float > & kept, const uint64_t & /*key*/) {
								apply(kept);
							});
						}
						else if ( NarrowPhase::capsuleContacts(capsule, *entity->collisionModel(), frame, contact) )
						{
							apply(contact);
						}
					}

					return correction;
				}

				[[nodiscard]]
				float
				push (uint32_t bodyIndex, const Push & request) noexcept override
				{
					if ( bodyIndex >= m_entities.size() || m_pushed.full() )
					{
						return 0.0F;
					}

					const auto & entity = m_entities[bodyIndex];
					const auto * movable = entity->getMovableTrait();

					if ( movable == nullptr || !movable->isMovable() || !entity->hasCollisionModel() )
					{
						return 0.0F;
					}

					const auto & properties = entity->bodyPhysicalProperties();

					if ( properties.isMassNull() )
					{
						return 0.0F;
					}

					const auto * model = entity->collisionModel();
					const auto frame = entity->getWorldCoordinates();
					const auto centre = frame.position() + (frame.getRotationMatrix3() * localCenterOfMass(properties, model, frame.scalingFactor()));
					const auto toContact = request.point - centre;
					/* Aside of the centre as the contact is (the body turns), at the height of the push. */
					const auto lift = heightAboveCentre(model->getAABB(frame), centre, request) - Vector< 3, float >::dotProduct(toContact, request.upward);
					const auto arm = toContact + (request.upward * lift);
					/* The motion of the point pushed is the body's, turning included. */
					auto presentSpeed = Vector< 3, float >::dotProduct(movable->linearVelocity(), request.direction);

					if ( movable->isRotationPhysicsEnabled() )
					{
						presentSpeed += Vector< 3, float >::dotProduct(Vector< 3, float >::crossProduct(movable->angularVelocity(), arm), request.direction);
					}

					/* A hit is the character's own motion, not the one it wants: leaning on what it cannot move, it strikes nothing. What
					 * comes at it strikes through their contact, which reports it. */
					const bool isStriking = request.isArriving && presentSpeed > -ImpactSpeedThreshold;
					const auto approach = isStriking ? this->speedAlong(request.direction) - presentSpeed : 0.0F;

					m_pushed.push_back({
						.drive = {.direction = request.direction, .arm = arm, .speed = request.speed, .force = request.force, .body = bodyIndex},
						/* The contact sees nothing of this hit (SoftStepSolver::Manifold::ignoredApproach): the body learns it from here. */
						.impactForce = approach > ImpactSpeedThreshold ? std::min(properties.mass() * approach / m_stepSeconds, request.force) : 0.0F
					});

					/* It takes part in this very step. */
					entity->wakeBody();

					return presentSpeed;
				}

				/** @brief Returns the bodies the character pushes, in the order it met them. */
				[[nodiscard]]
				std::span< const Pushed >
				pushedBodies () const noexcept
				{
					return m_pushed;
				}

			private:

				/**
				 * @brief Returns how far above a body's centre of mass a push applies, from its height in [-1, 1].
				 * @param bounds A reference to the world box of the body.
				 * @param centre A reference to its world centre of mass.
				 * @param request A reference to the push.
				 * @return float In metres, negative under the centre.
				 */
				[[nodiscard]]
				static
				float
				heightAboveCentre (const Space3D::AACuboid< float > & bounds, const Vector< 3, float > & centre, const Push & request) noexcept
				{
					const auto halfSize = (bounds.maximum() - bounds.minimum()) * 0.5F;
					const auto middle = Vector< 3, float >::dotProduct(bounds.minimum() + halfSize - centre, request.upward);
					const auto reach = (halfSize[X] * std::abs(request.upward[X])) + (halfSize[Y] * std::abs(request.upward[Y])) + (halfSize[Z] * std::abs(request.upward[Z]));

					return request.height >= 0.0F ? request.height * std::max(0.0F, reach + middle) : request.height * std::max(0.0F, reach - middle);
				}

				/** @brief The speed the character reached along a direction at its last step (m/s). */
				[[nodiscard]]
				float
				speedAlong (const Vector< 3, float > & direction) const noexcept
				{
					const auto * movable = m_entities[m_self]->getMovableTrait();

					return movable != nullptr ? Vector< 3, float >::dotProduct(movable->linearVelocity(), direction) : 0.0F;
				}

				/** @brief The velocity of an obstacle (a dynamic body's, or a kinematic body's motion since the last step). */
				[[nodiscard]]
				Vector< 3, float >
				velocityOf (const std::shared_ptr< AbstractEntity > & entity, const MovableTrait * movable, bool dynamic) const noexcept
				{
					if ( dynamic )
					{
						return movable->linearVelocity();
					}

					const auto previous = m_lastKinematicPositions.find(entity->creationNumber());

					if ( previous == m_lastKinematicPositions.end() )
					{
						return {};
					}

					return (entity->getWorldCoordinates().position() - previous->second) * (1.0F / m_stepSeconds);
				}

				std::span< const std::shared_ptr< AbstractEntity > > m_entities;
				const GroundLevelInterface * m_ground;
				const std::unordered_map< uint64_t, Vector< 3, float > > & m_lastKinematicPositions;
				/** One push per iteration of its slide at most. */
				StaticVector< Pushed, CharacterController::MaxSlideIterations > m_pushed;
				size_t m_self;
				float m_stepSeconds;
		};

		/** @brief Whether two world AABBs overlap, the first inflated by a margin. */
		[[nodiscard]]
		bool
		boxesOverlap (const Space3D::AACuboid< float > & boxA, const Space3D::AACuboid< float > & boxB, float margin) noexcept
		{
			for ( size_t axis = 0; axis < 3; ++axis )
			{
				if ( boxA.minimum(axis) - margin > boxB.maximum(axis) || boxB.minimum(axis) > boxA.maximum(axis) + margin )
				{
					return false;
				}
			}

			return true;
		}

		/**
		 * @brief Returns whether a wheel of a vehicle, somewhere along its suspension, touches a place a solid left.
		 * @param settings The wheels.
		 * @param chassis The world frame of the chassis.
		 * @param places The places.
		 * @return bool
		 */
		[[nodiscard]]
		bool
		areWheelsTouching (const VehicleSettings & settings, const CartesianFrame< float > & chassis, const LeftPlaces & places) noexcept
		{
			if ( places.empty() )
			{
				return false;
			}

			const auto rotation = chassis.getRotationMatrix3();

			return std::ranges::any_of(settings.wheels, [&chassis, &places, &rotation] (const WheelSettings & wheel) {
				const auto top = chassis.position() + (rotation * wheel.attachment);
				const auto travel = rotation * wheel.suspensionDirection * wheel.suspensionMaxLength;

				return places.isAnyTouched(CapsuleCollisionModel{Space3D::Capsule< float >{top, top + travel, wheel.radius}, true}, {}, sweptCapsuleBounds(Space3D::Capsule< float >{top, top, wheel.radius}, travel));
			});
		}

		/** @brief How long a stretch of a ray is, metres (Scene::castRay()): the ground's and a mesh's triangles are
		 * visited in a stretch's own box, never in the whole ray's (a diagonal ray of 200 m spans a box of 2 hectares). */
		constexpr float RayStretchLength{32.0F};

		/** @brief A stretch's box is this much wider than its segment, metres: an axis-aligned ray has a box without
		 * thickness. */
		constexpr float RayBoxMargin{0.01F};

		/** @brief The box of a segment, RayBoxMargin wider on every side. */
		[[nodiscard]]
		Space3D::AACuboid< float >
		rayBox (const Vector< 3, float > & from, const Vector< 3, float > & to) noexcept
		{
			return Space3D::AACuboid< float >{
				{std::max(from[X], to[X]) + RayBoxMargin, std::max(from[Y], to[Y]) + RayBoxMargin, std::max(from[Z], to[Z]) + RayBoxMargin},
				{std::min(from[X], to[X]) - RayBoxMargin, std::min(from[Y], to[Y]) - RayBoxMargin, std::min(from[Z], to[Z]) - RayBoxMargin}
			};
		}

		/** @brief An entity a ray may meet: its frame and its box do not change while the physics octree's lock is held. */
		struct RayCandidate final
		{
			std::shared_ptr< AbstractEntity > entity;
			CartesianFrame< float > frame;
			Space3D::AACuboid< float > bounds;
		};

		/**
		 * @brief Gathers the entities a ray may meet: every collidable entity of the physics octree with a collision
		 * model whose box overlaps the ray's, the one that casts it left out.
		 * @pre The physics octree's lock is held.
		 * @param octree A reference to the physics octree.
		 * @param rayBounds A reference to the box of the whole ray.
		 * @param ignored The entity the ray passes through, or null.
		 * @return std::vector< RayCandidate >
		 */
		[[nodiscard]]
		std::vector< RayCandidate >
		rayCandidates (const OctreeSector< AbstractEntity, true > & octree, const Space3D::AACuboid< float > & rayBounds, const AbstractEntity * ignored) noexcept
		{
			std::vector< RayCandidate > candidates;

			octree.forEachSector([&candidates, &rayBounds, ignored] (const OctreeSector< AbstractEntity, true > & /*sector*/, const std::vector< const std::shared_ptr< AbstractEntity > * > & elements, size_t ownedOffset) {
				for ( size_t index = ownedOffset; index < elements.size(); ++index )
				{
					const auto & entity = *elements[index];

					if ( entity.get() == ignored || !entity->hasCollisionModel() || !entity->isCollidable() )
					{
						continue;
					}

					const auto frame = entity->getWorldCoordinates();
					const auto bounds = entity->collisionModel()->getAABB(frame);

					if ( boxesOverlap(rayBounds, bounds, 0.0F) )
					{
						candidates.push_back({.entity = entity, .frame = frame, .bounds = bounds});
					}
				}
			});

			return candidates;
		}

		/**
		 * @brief One stretch of a ray and the earliest thing it met so far.
		 * @note A TRIANGLE (the ground's, a mesh's) is met by the exact meeting of a segment and a triangle (the base's
		 * isIntersecting(): T. Möller, B. Trumbore, "Fast, Minimum Storage Ray-Triangle Intersection", Journal of
		 * Graphics Tools 2(1), 1997). The bodies' swept point went through a shallow one until 2026-12-26 (measured
		 * 2026-11-22: a ray of 32 m at 18° over 2 m quads went through the road and was only "met" by the back of the
		 * plinth's base): the base now solves a point against a triangle or a box directly. A convex shape (a capsule, a
		 * box, a sphere) is met by that swept point.
		 */
		class RayStretch final
		{
			public:

				/**
				 * @brief Constructs a stretch.
				 * @param start A reference to where the stretch starts, in world space.
				 * @param unit A reference to the ray's unit direction.
				 * @param length The stretch's length, in metres (> 0).
				 */
				RayStretch (const Vector< 3, float > & start, const Vector< 3, float > & unit, float length) noexcept
					: m_segment{start, start + (unit * length)},
					m_region{rayBox(start, start + (unit * length))},
					m_unit{unit},
					m_length{length}
				{

				}

				/** @brief Returns the stretch's box: what may be met lies in it. */
				[[nodiscard]]
				const Space3D::AACuboid< float > &
				region () const noexcept
				{
					return m_region;
				}

				/**
				 * @brief Meets a triangle by its face: kept when it is nearer than what was met so far.
				 * @param triangle A reference to the world triangle.
				 * @param faceNormal A reference to its normal (any length).
				 * @param twoSided Whether it is met from its back as well.
				 * @param entity The entity it belongs to; null for the ground.
				 */
				void
				meetTriangle (const Space3D::Triangle< float > & triangle, const Vector< 3, float > & faceNormal, bool twoSided, const std::shared_ptr< AbstractEntity > & entity) noexcept
				{
					const auto facing = Vector< 3, float >::dotProduct(m_unit, faceNormal);

					if ( !twoSided && !(facing < 0.0F) )
					{
						return;
					}

					Vector< 3, float > where;

					if ( !Space3D::isIntersecting(m_segment, triangle, where) )
					{
						return;
					}

					if ( const auto fraction = (where - m_segment.startPoint()).length() / m_length; fraction < m_earliest )
					{
						const auto normal = faceNormal.normalized();

						m_earliest = fraction;
						m_met = {.entity = entity, .point = where, .normal = facing < 0.0F ? normal : -normal, .distance = fraction * m_length};
					}
				}

				/**
				 * @brief Meets an entity's collision model: a mesh by its triangles, a convex shape by a swept point.
				 * @param candidate A reference to the entity.
				 */
				void
				meet (const RayCandidate & candidate) noexcept
				{
					const auto * model = candidate.entity->collisionModel();

					if ( model == nullptr || !boxesOverlap(m_region, candidate.bounds, 0.0F) )
					{
						return;
					}

					if ( const auto * mesh = model->asTriangleMesh(); mesh != nullptr )
					{
						/* Its front faces only, as for a body — unless the mesh is two-sided. */
						mesh->forEachWorldTriangle(candidate.frame, m_region, [this, mesh, &candidate] (const Space3D::Triangle< float > & triangle, const Vector< 3, float > & faceNormal, uint32_t /*triangleIndex*/, const TriangleSurroundingsInterface & /*surroundings*/) {
							this->meetTriangle(triangle, faceNormal, mesh->isTwoSided(), candidate.entity);
						});

						return;
					}

					const PointCollisionModel point;
					const CartesianFrame< float > frame{m_segment.startPoint()};
					Space3D::CastHit< float > hit;

					if ( NarrowPhase::sweepCore(point, frame, m_segment.endPoint() - m_segment.startPoint(), *model, candidate.frame, hit) && !hit.startedInside() && hit.fraction() < m_earliest )
					{
						m_earliest = hit.fraction();
						m_met = {.entity = candidate.entity, .point = hit.point(), .normal = hit.normal(), .distance = hit.fraction() * m_length};
					}
				}

				/** @brief Returns whether the stretch met something. */
				[[nodiscard]]
				bool
				hasMet () const noexcept
				{
					return m_earliest < 1.0F;
				}

				/** @brief Returns what the stretch met first; its distance is from the STRETCH's start. */
				[[nodiscard]]
				const Scene::RayHit &
				met () const noexcept
				{
					return m_met;
				}

			private:

				Space3D::Segment< float > m_segment;
				Space3D::AACuboid< float > m_region;
				Vector< 3, float > m_unit;
				Scene::RayHit m_met;
				float m_length;
				float m_earliest{1.0F};
		};

		/**
		 * @brief Hands the ground's triangles to a stretch of a ray (Scene::castRay()): met from ABOVE only, the bodies'
		 * rule.
		 */
		class RayGroundVisitor final : public GroundTriangleVisitor
		{
			public:

				/**
				 * @brief Constructs the visitor.
				 * @param stretch A reference to the stretch; it outlives the visit.
				 */
				explicit
				RayGroundVisitor (RayStretch & stretch) noexcept
					: m_stretch{&stretch}
				{

				}

				void
				onTriangle (const Space3D::Triangle< float > & triangle, uint32_t /*featureId*/, const TriangleSurroundingsInterface & /*surroundings*/) noexcept override
				{
					const auto faceNormal = Vector< 3, float >::crossProduct(triangle.pointB() - triangle.pointA(), triangle.pointC() - triangle.pointA());

					if ( faceNormal[Y] > 0.0F )
					{
						m_stretch->meetTriangle(triangle, faceNormal, false, nullptr);
					}
				}

			private:

				/* NOTE: Non-owning: the stretch of the cast that runs the visit. */
				RayStretch * m_stretch;
		};

		/**
		 * @brief Returns what a ray meets first (Scene::castRay()).
		 * @note Stretch by stretch — a whole number of them, each from its own start (nothing is accumulated): the first one that meets
		 * something ends the ray.
		 * @param groundLevel The ground of the scene, or null.
		 * @param candidates The entities the whole ray may meet.
		 * @param origin A reference to where the ray starts, in world space.
		 * @param unit A reference to its unit direction.
		 * @param reach How far it is followed, in metres (> 0).
		 * @return std::optional< Scene::RayHit >
		 */
		[[nodiscard]]
		std::optional< Scene::RayHit >
		firstMet (const GroundLevelInterface * groundLevel, const std::vector< RayCandidate > & candidates, const Vector< 3, float > & origin, const Vector< 3, float > & unit, float reach) noexcept
		{
			const auto stretches = static_cast< uint32_t >(std::ceil(reach / RayStretchLength));

			for ( uint32_t index = 0; index < stretches; ++index )
			{
				const auto done = static_cast< float >(index) * RayStretchLength;

				RayStretch stretch{origin + (unit * done), unit, std::min(RayStretchLength, reach - done)};

				if ( groundLevel != nullptr )
				{
					RayGroundVisitor visitor{stretch};
					static_cast< void >(groundLevel->visitTriangles(stretch.region(), visitor));
				}

				for ( const auto & candidate : candidates )
				{
					stretch.meet(candidate);
				}

				if ( stretch.hasMet() )
				{
					auto met = stretch.met();
					met.distance += done;

					return met;
				}
			}

			return std::nullopt;
		}

		/**
		 * @brief Gathers what may be met in a box: the collidable entities with a collision model, visiting the sectors of the box alone.
		 * @tparam filter_t The type of the filter. bool (const AbstractEntity &) noexcept.
		 * @pre The physics octree's lock is held.
		 * @param octree A reference to the physics octree.
		 * @param region A reference to the box.
		 * @param isWanted Whether an entity counts.
		 * @return std::vector< RayCandidate >
		 */
		template< typename filter_t >
		[[nodiscard]]
		std::vector< RayCandidate >
		candidatesWithin (const OctreeSector< AbstractEntity, true > & octree, const Space3D::AACuboid< float > & region, const filter_t & isWanted) noexcept
		{
			std::vector< RayCandidate > candidates;

			octree.forTouchedSector(region, [&candidates, &region, &isWanted] (const OctreeSector< AbstractEntity, true > & sector) {
				for ( const auto & entity : sector.elements() )
				{
					if ( !isWanted(*entity) || !entity->hasCollisionModel() || !entity->isCollidable() )
					{
						continue;
					}

					const auto frame = entity->getWorldCoordinates();
					const auto bounds = entity->collisionModel()->getAABB(frame);

					if ( boxesOverlap(region, bounds, 0.0F) )
					{
						candidates.push_back({.entity = entity, .frame = frame, .bounds = bounds});
					}
				}
			});

			return candidates;
		}

		/**
		 * @brief Gathers what does not move and may be met in a box.
		 * @pre The physics octree's lock is held.
		 * @param octree A reference to the physics octree.
		 * @param region A reference to the box.
		 * @return std::vector< RayCandidate >
		 */
		[[nodiscard]]
		std::vector< RayCandidate >
		restingCandidates (const OctreeSector< AbstractEntity, true > & octree, const Space3D::AACuboid< float > & region) noexcept
		{
			return candidatesWithin(octree, region, [] (const AbstractEntity & entity) noexcept { return !entity.hasMovableAbility(); });
		}

		/** @brief The least a surface looks up to be stood on, as the cosine of 45 degrees (CharacterController::DefaultMaxSlopeDegrees): under it, it is a wall. */
		constexpr float FloorCosine{0.7071F};

		/** @brief A solid of Scene::wallDepths(), and the deepest it is in a wall. */
		class WallProbe final : private GroundTriangleVisitor
		{
			public:

				/**
				 * @brief Constructs a probe.
				 * @param placed The solid. Its shape outlives the probe.
				 */
				explicit
				WallProbe (const Scene::PlacedShape & placed) noexcept
					: m_shape{placed.shape},
					m_frame{placed.frame}
				{
					if ( m_shape == nullptr || m_shape->asTriangleMesh() != nullptr )
					{
						return;
					}

					const Vector< 3, float > margin{SoftStepSolver::SpeculativeMargin, SoftStepSolver::SpeculativeMargin, SoftStepSolver::SpeculativeMargin};
					const auto bounds = m_shape->getAABB(m_frame);

					m_halfSizes = (bounds.maximum() - bounds.minimum()) * 0.5F;
					m_region = {bounds.maximum() + margin, bounds.minimum() - margin};

					if ( placed.from.has_value() )
					{
						const auto way = m_frame.position() - *placed.from;

						if ( const auto length = way.length(); length > 0.0F )
						{
							m_region.merge(m_way.emplace(*placed.from, way / length, length).region());
						}
					}

					m_isUsable = std::ranges::all_of(std::array{X, Y, Z}, [this] (auto axis) { return std::isfinite(m_region.maximum(axis)) && std::isfinite(m_region.minimum(axis)); });
				}

				/** @brief Returns whether it is a solid somewhere. */
				[[nodiscard]]
				bool
				isUsable () const noexcept
				{
					return m_isUsable;
				}

				/** @brief Returns the box where a wall may touch it. */
				[[nodiscard]]
				const Space3D::AACuboid< float > &
				region () const noexcept
				{
					return m_region;
				}

				/** @brief Returns the deepest it is in what it met, and in what its middle went through. */
				[[nodiscard]]
				std::optional< float >
				depth () const noexcept
				{
					if ( !m_way.has_value() || !m_way->hasMet() || m_way->met().normal[Y] >= FloorCosine )
					{
						return m_depth;
					}

					const auto & face = m_way->met();
					const auto middle = Vector< 3, float >::dotProduct(face.point - m_frame.position(), face.normal);
					const auto front = (std::abs(face.normal[X]) * m_halfSizes[X]) + (std::abs(face.normal[Y]) * m_halfSizes[Y]) + (std::abs(face.normal[Z]) * m_halfSizes[Z]);

					return std::max(m_depth.value_or(0.0F), middle + front);
				}

				/**
				 * @brief Meets the ground.
				 * @param ground The ground.
				 */
				void
				meetGround (const GroundLevelInterface & ground) noexcept
				{
					SurfaceContactFilter filter{EdgeContactTolerances};

					m_filter = &filter;
					static_cast< void >(ground.visitTriangles(m_region, *this));
					m_filter = nullptr;

					this->accountKept(filter);

					if ( m_way.has_value() )
					{
						RayGroundVisitor visitor{*m_way};
						static_cast< void >(ground.visitTriangles(m_way->region(), visitor));
					}
				}

				/**
				 * @brief Meets an entity.
				 * @param candidate The entity.
				 */
				void
				meet (const RayCandidate & candidate) noexcept
				{
					if ( !boxesOverlap(m_region, candidate.bounds, 0.0F) )
					{
						return;
					}

					if ( m_way.has_value() )
					{
						m_way->meet(candidate);
					}

					const auto & model = *candidate.entity->collisionModel();
					const auto * mesh = model.asTriangleMesh();

					if ( mesh == nullptr )
					{
						if ( NarrowPhase::generate(*m_shape, m_frame, model, candidate.frame, SoftStepSolver::SpeculativeMargin, m_contact) )
						{
							this->account(m_contact);
						}

						return;
					}

					SurfaceContactFilter filter{EdgeContactTolerances};

					mesh->forEachWorldTriangle(candidate.frame, m_region, [&] (const Space3D::Triangle< float > & triangle, const Vector< 3, float > & faceNormal, uint32_t triangleIndex, const TriangleSurroundingsInterface & surroundings) {
						if ( NarrowPhase::generateMeshTriangle(*m_shape, m_frame, triangle, faceNormal, surroundings, mesh->isTwoSided(), SoftStepSolver::SpeculativeMargin, filter, static_cast< uint64_t >(triangleIndex) + 1, m_contact) )
						{
							this->account(m_contact);
						}
					});

					this->accountKept(filter);
				}

			private:

				void
				onTriangle (const Space3D::Triangle< float > & triangle, uint32_t featureId, const TriangleSurroundingsInterface & surroundings) noexcept override
				{
					if ( NarrowPhase::generateGround(*m_shape, m_frame, triangle, surroundings, SoftStepSolver::SpeculativeMargin, *m_filter, static_cast< uint64_t >(featureId) + 1, m_contact) )
					{
						this->account(m_contact);
					}
				}

				/** @brief Counts a contact, unless it is with a floor. */
				void
				account (const Space3D::ContactManifold< float > & contact) noexcept
				{
					/* NOTE: The normal goes from the solid to what it meets. */
					if ( -contact.normal()[Y] >= FloorCosine )
					{
						return;
					}

					for ( const auto & point : contact.points() )
					{
						/* NOTE: The narrow phase counts the margin in. */
						const auto depth = point.depth() - SoftStepSolver::SpeculativeMargin;

						m_depth = std::max(m_depth.value_or(depth), depth);
					}
				}

				/** @brief Counts the contacts on an edge or a corner that no face of the same surface covers. */
				void
				accountKept (SurfaceContactFilter & filter) noexcept
				{
					filter.flush([this] (const Space3D::ContactManifold< float > & kept, const uint64_t & /*key*/) {
						this->account(kept);
					});
				}

				/* NOTE: Non-owning: the solid of the caller. */
				const CollisionModelInterface * m_shape;
				CartesianFrame< float > m_frame;
				Vector< 3, float > m_halfSizes;
				Space3D::AACuboid< float > m_region;
				/* The way of its middle. */
				std::optional< RayStretch > m_way;
				Space3D::ContactManifold< float > m_contact;
				std::optional< float > m_depth;
				/* NOTE: Non-owning: the filter of the visit of the ground in progress, null outside. */
				SurfaceContactFilter * m_filter{nullptr};
				bool m_isUsable{false};
		};

		/** @brief The search of Scene::surfaceNear(). */
		class SurfaceSearch final
		{
			public:

				/**
				 * @brief Constructs a search.
				 * @param groundLevel The ground of the scene, or null.
				 * @param candidates A reference to what may carry the surface; it outlives the search.
				 * @param reach How far the surface may be, in metres.
				 * @param point A reference to the point.
				 * @param width How far from its nearest point it must still be there, in metres.
				 */
				SurfaceSearch (const GroundLevelInterface * groundLevel, const std::vector< RayCandidate > & candidates, float reach, const Vector< 3, float > & point, float width) noexcept
					: m_groundLevel{groundLevel},
					m_candidates{&candidates},
					m_point{point},
					m_reach{reach},
					m_width{width}
				{

				}

				/** @brief Returns the nearest surface wide enough, if any. */
				[[nodiscard]]
				std::optional< Scene::Surface >
				nearest () const noexcept
				{
					auto faces = this->facesAround();

					std::ranges::sort(faces, {}, &Face::distance);

					const Face * refused = nullptr;

					for ( const auto & face : faces )
					{
						/* The next ray on the face just refused. */
						if ( refused != nullptr && Vector< 3, float >::dotProduct(refused->normal, face.normal) > 0.999F && face.distance - refused->distance < 0.01F * m_width )
						{
							continue;
						}

						if ( auto surface = this->widened(face); surface.has_value() )
						{
							return surface;
						}

						refused = &face;
					}

					return std::nullopt;
				}

			private:

				/** @brief A face met by one of the rays, as a plane. */
				struct Face
				{
					std::shared_ptr< AbstractEntity > entity;
					Vector< 3, float > normal;
					/** @brief How far the point stands from the plane. */
					float distance{0.0F};
				};

				/** @brief How far behind the point a ray starts, over the reach: the point may lie on the very surface it met. */
				static constexpr float Margin{0.06F};

				/** @brief Casts the rays around the point: the sides, the edges and the corners of a cube. */
				[[nodiscard]]
				std::vector< Face >
				facesAround () const noexcept
				{
					constexpr std::array< float, 3 > Steps{-1.0F, 0.0F, 1.0F};

					const auto margin = m_reach * Margin;

					std::vector< Face > faces;
					faces.reserve(26);

					for ( const auto x : Steps )
					{
						for ( const auto y : Steps )
						{
							for ( const auto z : Steps )
							{
								const Vector< 3, float > direction{x, y, z};
								const auto length = direction.length();

								/* The middle of the cube. */
								if ( length < 0.5F )
								{
									continue;
								}

								const auto unit = direction / length;
								const auto met = firstMet(m_groundLevel, *m_candidates, m_point - (unit * margin), unit, (m_reach * length) + margin);

								if ( !met.has_value() )
								{
									continue;
								}

								const auto distance = Vector< 3, float >::dotProduct(m_point - met->point, met->normal);

								if ( distance >= -margin && distance <= m_reach )
								{
									faces.push_back({.entity = met->entity, .normal = met->normal, .distance = distance});
								}
							}
						}
					}

					return faces;
				}

				/** @brief Returns the surface a face belongs to, its normal averaged, when it is wide enough. */
				[[nodiscard]]
				std::optional< Scene::Surface >
				widened (const Face & face) const noexcept
				{
					/* Among eight points around. */
					constexpr uint32_t LeastPoints{3};
					constexpr auto Diagonal{0.70710678F};
					constexpr std::array< std::array< float, 2 >, 8 > Around{{
						{1.0F, 0.0F}, {Diagonal, Diagonal}, {0.0F, 1.0F}, {-Diagonal, Diagonal}, {-1.0F, 0.0F}, {-Diagonal, -Diagonal}, {0.0F, -1.0F}, {Diagonal, -Diagonal}
					}};
					/* How far from the plane a point of the same surface may lie, over the width, and how far it may turn. */
					constexpr auto Relief{0.4F};
					constexpr auto LeastFacing{0.8F};

					const auto & normal = face.normal;
					const auto foot = m_point - (normal * face.distance);
					const auto tangent = Vector< 3, float >::crossProduct(normal, std::abs(normal[Y]) < 0.9F ? Vector< 3, float >{0.0F, 1.0F, 0.0F} : Vector< 3, float >{1.0F, 0.0F, 0.0F}).normalized();
					const auto other = Vector< 3, float >::crossProduct(normal, tangent);
					const auto relief = m_width * Relief;

					auto sum = normal;
					uint32_t points = 0;

					for ( const auto & [first, second] : Around )
					{
						const auto start = foot + (((tangent * first) + (other * second)) * m_width) + (normal * relief);

						if ( const auto met = firstMet(m_groundLevel, *m_candidates, start, -normal, 2.0F * relief); met.has_value() && Vector< 3, float >::dotProduct(met->normal, normal) > LeastFacing )
						{
							sum += met->normal;
							++points;
						}
					}

					if ( points < LeastPoints )
					{
						return std::nullopt;
					}

					return Scene::Surface{.entity = face.entity, .point = foot, .normal = sum.normalized()};
				}

				/* NOTE: Non-owning: the scene of the search, and its caller's list. */
				const GroundLevelInterface * m_groundLevel;
				const std::vector< RayCandidate > * m_candidates;
				Vector< 3, float > m_point;
				float m_reach;
				float m_width;
		};
	}

	void
	Scene::resolveCollisions (std::vector< std::shared_ptr< AbstractEntity > > & movedEntities, std::vector< PhysicsImpact > & impacts) const noexcept
	{
		movedEntities.clear();
		impacts.clear();

		/* Lock the physics octree for the duration of the simulation to prevent
		 * concurrent modifications from other threads (e.g., checkEntityLocationInPhysicsOctree). */
		const Base::MutexLock lock{m_physicsOctreeAccess};

		if ( m_physicsOctree == nullptr )
		{
			return;
		}

		/* The ground's surface, once for the step. */
		const auto groundSurface = this->groundContactProperties();

		/* Declared after the lock, so released before it: what the step notifies waits for processLogics(). */
		const PhysicsStepMark stepMark{m_physicsStepThread};

		constexpr float PhysicsStepSeconds = WorldPhysicsUpdateCycleDurationS< float >;
		constexpr float SpeculativeContactMargin = SoftStepSolver::SpeculativeMargin;

		auto & bodies = m_physicsBodies;
		auto & bodyEntities = m_physicsBodyEntities;
		auto & manifolds = m_physicsManifolds;
		auto & surfaceContacts = m_physicsSurfaceContacts;
		auto & rows = m_physicsBodyRows;

		bodies.clear();
		manifolds.clear();

		/* ============================================================
		 * 1. THE BODIES, in creation order (index 0 = the static world).
		 * ============================================================ */
		auto & sectors = m_physicsSectors;
		auto & elementRows = m_physicsElementRows;
		auto & candidates = m_physicsBodyCandidates;
		auto & bodyOrder = m_physicsBodyOrder;
		auto & characterRows = m_physicsCharacterRows;

		sectors.clear();
		candidates.clear();
		bodyOrder.clear();
		characterRows.clear();
		m_physicsDrives.clear();

		const auto addCandidate = [&candidates, &bodyOrder] (const std::shared_ptr< AbstractEntity > & entity, uint32_t element) {
			candidates.push_back({.entity = &entity, .element = element, .isCharacter = entity->hasCharacterController()});
			bodyOrder.add(entity->creationNumber());
		};

		/* The octree is walked ONCE: the pairs (2) read what is kept here, the sectors and the row of each element. Nothing
		 * is filed nor taken out before the end of the step (its lock is held), so the pointers hold until there. */
		uint32_t elementCount = 0;

		m_physicsOctree->forEachSector([&sectors, &elementCount, &addCandidate] (const OctreeSector< AbstractEntity, true > & /*sector*/, const std::vector< const std::shared_ptr< AbstractEntity > * > & elements, size_t ownedOffset) {
			sectors.push_back({.inheritedCount = static_cast< uint32_t >(ownedOffset), .ownedCount = static_cast< uint32_t >(elements.size() - ownedOffset)});

			for ( size_t index = ownedOffset; index < elements.size(); ++index )
			{
				/* No shape, no body: a model withdrawn while it was filed (setCollisionModel(nullptr), a corpse) leaves the
				 * octree on its notification, deferred to after the step when the step itself raised it. */
				if ( (*elements[index])->hasCollisionModel() )
				{
					addCandidate(*elements[index], elementCount);
				}

				++elementCount;
			}
		});

		/* An element without a body keeps the row 0, which has no shape. */
		elementRows.assign(elementCount, 0);

		/* The entities entirely outside the boundary (checkEntityLocationInPhysicsOctree()): bodies too, so the boundary
		 * walls bring a moving one back inside. They meet no other body (the broad phase walks the octree). */
		for ( const auto & entity : m_physicsOctreeOverflow | std::views::values )
		{
			if ( entity->hasCollisionModel() )
			{
				addCandidate(entity, OutsideTheOctree);
			}
		}

		/* The list of the previous step is corrected, not rebuilt: it is the same one but for the bodies which came or left, and
		 * each copy of a shared pointer writes the count of its entity. */
		bodyEntities.resize(candidates.size() + 1);
		bodyEntities.front() = nullptr;

		{
			uint32_t row = 0;

			for ( const auto & entry : bodyOrder.sort() )
			{
				const auto & candidate = candidates[entry.index];

				++row;

				/* NOTE: Compared by address: written only when it is another entity. */
				if ( auto & entity = bodyEntities[row]; entity.get() != candidate.entity->get() )
				{
					entity = *candidate.entity;
				}

				if ( candidate.element != OutsideTheOctree )
				{
					elementRows[candidate.element] = row;
				}

				if ( candidate.isCharacter )
				{
					characterRows.push_back(row);
				}
			}
		}

		/* The octree files each entity in ONE sector, so each is met once (a duplicate made a character collide with
		 * itself and sink under the ground, 2026-10-02). Debug only: a per-cycle walk. */
		if constexpr ( IsDebug )
		{
			if ( const auto duplicate = std::ranges::adjacent_find(bodyEntities); duplicate != bodyEntities.end() )
			{
				TraceError{ClassId} << "The physics octree holds '" << (*duplicate)->name() << "' twice !";
			}
		}

		/* ============================================================
		 * 0. THE KINEMATIC CHARACTERS (P4): moved by their controller before anything is solved — collide and slide,
		 * steps, slopes, the support's velocity, the ground probe. They are kinematic bodies below (their velocity is
		 * their motion), so the dynamic bodies meet them where they now are.
		 * ============================================================ */
		m_physicsCharacters.clear();

		const auto & gravity = m_environmentPhysicalProperties.surfaceGravity();
		const auto gravityLength = gravity.length();
		const auto upward = gravityLength > 0.0F ? gravity * (-1.0F / gravityLength) : Vector< 3, float >::positiveY();

		for ( const auto characterRow : characterRows )
		{
			const auto & entity = bodyEntities[characterRow];
			auto character = entity->characterController();

			if ( character == nullptr )
			{
				continue;
			}

			auto & controller = character->controller();

			/* The entity's free fly mode makes its character fly (no gravity, the wanted velocity in 3D). */
			{
				const auto * movable = entity->getMovableTrait();

				controller.setFlying(movable != nullptr && movable->isFreeFlyModeEnabled());
			}

			/* The capsule follows the controller's size (set after linking, or changed during the game) — never from
			 * nothing: an entity without a model is no body (above). The rebuild notifies, deferred past the lock. */
			{
				const auto wanted = controller.localCapsule();
				const auto * model = entity->collisionModel();
				constexpr float SizeTolerance{1.0e-6F};
				bool current = model != nullptr && model->modelType() == CollisionModelType::Capsule;

				if ( current )
				{
					const auto & present = static_cast< const CapsuleCollisionModel * >(model)->localCapsule();

					current = std::abs(present.radius() - wanted.radius()) <= SizeTolerance &&
						(present.startPoint() - wanted.startPoint()).length() <= SizeTolerance &&
						(present.endPoint() - wanted.endPoint()).length() <= SizeTolerance;
				}

				if ( !current )
				{
					entity->setCollisionModel(std::make_unique< CapsuleCollisionModel >(wanted, true));
				}
			}

			SceneCharacterWorld world{std::span{bodyEntities}.subspan(1), characterRow - 1, m_groundLevel.get(), m_kinematicLastPositions, PhysicsStepSeconds};
			const auto feet = entity->getWorldCoordinates().position();
			const auto reached = this->insideBoundaries(*entity, controller.step(world, feet, upward, gravityLength, PhysicsStepSeconds));

			for ( const auto & pushed : world.pushedBodies() )
			{
				auto & drive = m_physicsDrives.emplace_back(pushed.drive);

				/* The row 0 is the static world, which the character's world does not hold. */
				++drive.body;
				drive.pusher = characterRow;

				if ( pushed.impactForce > 0.0F )
				{
					impacts.push_back({bodyEntities[drive.body], pushed.impactForce});
				}
			}

			/* The motion the character ACHIEVED in this step, per second: zero against a wall whatever it wanted, the
			 * platform's motion on a platform. Measured from where the step started INSIDE the world box: the way back of a
			 * character put outside it (a teleport) is a correction, not a motion. */
			const auto achievedVelocity = (reached - this->insideBoundaries(*entity, feet)) * (1.0F / PhysicsStepSeconds);

			if ( (reached - feet).lengthSquared() > 0.0F )
			{
				entity->setPosition(reached, TransformSpace::World);
				movedEntities.push_back(entity);
			}

			/* What leaned against it, or lay on it, where the last step saw it. */
			this->changeShape(*entity);
			this->changePlace(entity);

			/* The velocity and the grounded state the game already reads (MovableTrait). */
			if ( auto * movable = entity->getMovableTrait(); movable != nullptr )
			{
				/* The node's velocity MIRRORS that motion (2026-12-18): it read 0 while the character walked, so the
				 * Doppler of its microphone and of its sound emitters, its camera's motion and the game saw a still node.
				 * Never integrated: a character is a kinematic body (isSolvedBody()), moved by its controller only. */
				movable->setKinematicLinearVelocity(achievedVelocity);

				if ( controller.isGrounded() )
				{
					movable->setGrounded(controller.supportKey() == GroundKey ? GroundedSource::Ground : GroundedSource::Entity);
				}
				else
				{
					movable->clearGrounded();
				}
			}

			m_physicsCharacters.push_back(std::move(character));
		}

		/* 0b. What slept against a solid that left its place since the last step: it takes part in this one. */
		this->wakeAroundLeftPlaces();

		/* The ROWS: what the stages below read of an entity (its frame, its shape, its world box, its surface), read once. Each of
		 * them asked the entity again until 2026-12-27: about ten reads of the frame per body and per step, 68 % of the logic
		 * thread with 10 000 balls, and what they touched evicted the caches the render thread shares. */
		const auto readRow = [] (const AbstractEntity & entity, PhysicsBodyRow & row) {
			row.frame = entity.getWorldCoordinates();
			row.model = entity.collisionModel();
			row.bounds = row.model != nullptr ? row.model->getAABB(row.frame) : Space3D::AACuboid< float >{};
		};

		/* The static world first. */
		bodies.emplace_back();
		rows.resize(bodyEntities.size());
		rows.front() = PhysicsBodyRow{};

		auto & vehicleRows = m_physicsVehicleRows;

		vehicleRows.clear();

		for ( size_t entityIndex = 1; entityIndex < bodyEntities.size(); ++entityIndex )
		{
			const auto & entity = bodyEntities[entityIndex];
			auto & row = rows[entityIndex];

			readRow(*entity, row);
			row.creationNumber = entity->creationNumber();
			row.contact = entity->contactProperties();
			row.isCollidable = entity->isCollidable();
			row.isCharacter = entity->hasCharacterController();
			row.isPassedByCharacters = entity->isPassedByCharacters();
			row.hasGroundContacts = false;

			if ( !entity->hasMovableAbility() || entity->getMovableTrait() == nullptr )
			{
				/* A static entity: part of the static world (it never moves). */
				row.body = 0;
				bodies.emplace_back();

				continue;
			}

			const auto & frame = row.frame;
			const auto * model = row.model;
			auto * movable = entity->getMovableTrait();
			const auto rotation = frame.getRotationMatrix3();
			SoftStepSolver::Body body;
			/* P3: the body turns about its centre of mass: the explicit one, else the centroid of its shape (decision 8b). */
			body.centerOffset = rotation * localCenterOfMass(movable->getBodyPhysicalProperties(), model, frame.scalingFactor());
			body.position = frame.position() + body.centerOffset;
			body.orientation = frame.toQuaternion();

			/* The rolling shapes (owner decision 2026-12-17): a sphere, a capsule. */
			if ( model != nullptr && (model->modelType() == CollisionModelType::Sphere || model->modelType() == CollisionModelType::Capsule) )
			{
				body.rollingRadius = NarrowPhase::coreRadius(*model, frame);
			}

			if ( isSolvedBody(*entity, movable) )
			{
				const auto & properties = movable->getBodyPhysicalProperties();

				body.movable = movable;
				body.linearVelocity = movable->linearVelocity();
				body.angularVelocity = movable->isRotationPhysicsEnabled() ? movable->angularVelocity() : Vector< 3, float >{};
				body.inverseMass = properties.inverseMass();
				/* P3: the explicit tensor, else the shape's as a uniform solid (decision 8c); zero = no rotation. */
				body.inverseInertia = movable->isRotationPhysicsEnabled() ? worldInverseInertia(localInverseInertia(properties, model, frame.scalingFactor()), rotation) : Matrix< 3, float >{std::array< float, 9 >{}};
				body.gravity = !movable->isFreeFlyModeEnabled() && !properties.isMassNull();
				/* A sleeping body is solid but still; contact with an awake one wakes it (below). */
				body.dynamic = !entity->isSimulationPaused();
			}
			else
			{
				/* KINEMATIC (an animated, non-movable node, or a character): infinite mass, the velocity of its own motion. */
				const auto creation = row.creationNumber;

				if ( const auto previous = m_kinematicLastPositions.find(creation); previous != m_kinematicLastPositions.end() )
				{
					body.linearVelocity = (body.position - previous->second) * (1.0F / PhysicsStepSeconds);
				}

				m_kinematicLastPositions[creation] = body.position;
			}

			if ( entity->hasVehicle() )
			{
				vehicleRows.push_back(static_cast< uint32_t >(entityIndex));
			}

			row.body = static_cast< uint32_t >(entityIndex);
			bodies.push_back(body);
		}

		/* The joints: what lost one of its two sides falls, what a motor or a platform is about to move wakes up, with its island. */
		m_physicsJoints.begin(bodies, bodyEntities);

		/* ============================================================
		 * 1c. A SLEEPING ISLAND WAKES AS A WHOLE (P5, decision 13): one of its bodies woken since the last step — a
		 * contact, a push, a force, a move — wakes the others, which fell asleep with the same island key.
		 * ============================================================ */
		{
			auto & waking = m_physicsWakingIslands;

			waking.clear();

			for ( size_t index = 1; index < bodies.size(); ++index )
			{
				const auto & body = bodies[index];

				if ( body.movable != nullptr && body.dynamic && body.movable->sleepIsland() != 0 )
				{
					waking.push_back(body.movable->sleepIsland());
				}
			}

			if ( !waking.empty() )
			{
				std::ranges::sort(waking);

				const auto duplicates = std::ranges::unique(waking);

				waking.erase(duplicates.begin(), duplicates.end());

				for ( size_t index = 1; index < bodies.size(); ++index )
				{
					auto & body = bodies[index];

					if ( body.movable == nullptr || body.movable->sleepIsland() == 0 || !std::ranges::binary_search(waking, body.movable->sleepIsland()) )
					{
						continue;
					}

					body.movable->setSleepIsland(0);

					if ( !body.dynamic )
					{
						body.dynamic = true;
						bodyEntities[index]->pauseSimulation(false);
					}
				}
			}
		}

		/* ============================================================
		 * 1d. VEHICLES (decisions 15): each vehicle's inputs (Vehicle::stepInputs()), its drive train, then each wheel's
		 * SPHERE CAST along its suspension (the ground, the statics — meshes included — and the other bodies, never its
		 * chassis); the wheels join the solver. A driver at the controls (a throttle, a steering not reached yet) wakes
		 * the chassis.
		 * ============================================================ */
		auto & wheels = m_physicsWheels;
		auto & wheelOwners = m_physicsWheelOwners;

		wheels.clear();
		wheelOwners.clear();

		for ( const auto index : vehicleRows )
		{
			const auto & entity = bodyEntities[index];
			auto vehicle = entity->vehicle();

			if ( vehicle == nullptr || !vehicle->controller().isReady() || bodies[index].movable == nullptr )
			{
				continue;
			}

			/* This cycle's inputs: the vehicle's script (the authority while one is set), then its input recording. Before
			 * the wake-up test: a scripted start wakes the chassis as a driver's does. */
			vehicle->stepInputs(m_cycle);

			auto & controller = vehicle->controller();
			auto & body = bodies[index];

			/* A parked one touches its road by its wheels alone. */
			if ( !body.dynamic && areWheelsTouching(controller.settings(), rows[index].frame, m_leftPlaces) )
			{
				body.dynamic = true;
				entity->wakeBody();
			}

			if ( !body.dynamic && controller.wantsToMove() )
			{
				body.dynamic = true;
				body.movable->setSleepIsland(0);
				entity->pauseSimulation(false);
			}

			if ( !body.dynamic )
			{
				continue;
			}

			const auto & frame = rows[index].frame;
			const auto rotation = frame.getRotationMatrix3();

			controller.prepareStep(Vector< 3, float >::dotProduct(body.linearVelocity, frame.forwardVector()), PhysicsStepSeconds);

			const auto & settings = controller.settings();

			for ( uint32_t wheelIndex = 0; wheelIndex < settings.wheels.size(); ++wheelIndex )
			{
				const auto & wheelSettings = settings.wheels[wheelIndex];
				auto & state = controller.wheels()[wheelIndex];
				const auto attachment = frame.position() + (rotation * wheelSettings.attachment);
				const auto down = rotation * wheelSettings.suspensionDirection;
				const auto up = -down;
				const auto steered = rotatedAbout(rotation * wheelSettings.forward, up, state.steerAngle);
				const Space3D::Sphere< float > sphere{wheelSettings.radius, attachment};
				const auto motion = down * wheelSettings.suspensionMaxLength;
				const auto swept = sweptCapsuleBounds(Space3D::Capsule< float >{attachment, attachment, wheelSettings.radius}, motion);
				/* A contact whose normal deviates more than the slope limit from the suspension's up is not the road. */
				const auto minimumCosine = cosine(settings.maxSlopeAngle);

				/* The earliest hit: the ground's triangles, then every other solid; and the grip its surface gives the tyre
				 * (ContactProperties::tyreGrip). */
				bool found = false;
				uint32_t groundIndex = 0;
				float surfaceGrip = 1.0F;
				Space3D::CastHit< float > hit;

				if ( m_groundLevel != nullptr )
				{
					WheelGroundCast cast{sphere, motion, up, minimumCosine};

					static_cast< void >(m_groundLevel->visitTriangles(swept, cast));

					if ( cast.found() )
					{
						hit = cast.hit();
						found = true;
						surfaceGrip = groundSurface.tyreGrip;
					}
				}

				const Space3D::Capsule< float > caster{attachment, attachment, wheelSettings.radius};

				for ( uint32_t other = 1; other < rows.size(); ++other )
				{
					const auto & obstacle = rows[other];

					if ( other == index || obstacle.model == nullptr || !obstacle.isCollidable || !boxesOverlap(swept, obstacle.bounds, 0.0F) || m_physicsJoints.keepsApart(rows[index].creationNumber, obstacle.creationNumber) )
					{
						continue;
					}

					const auto & obstacleFrame = obstacle.frame;
					const auto * model = obstacle.model;

					Space3D::CastHit< float > candidate;
					bool met = false;

					if ( model->modelType() == CollisionModelType::TriangleMesh )
					{
						const auto & mesh = static_cast< const TriangleMeshCollisionModel & >(*model);

						mesh.forEachWorldTriangle(obstacleFrame, swept, [&] (const Space3D::Triangle< float > & triangle, const Vector< 3, float > & faceNormal, uint32_t /*triangleIndex*/, const TriangleSurroundingsInterface & surroundings) {
							Space3D::CastHit< float > triangleHit;

							/* The slope limit judges the normal the mesh carries at the contact (acceptMeshHit() may replace
							 * the cast's own by the face normal), as on the ground. */
							if ( NarrowPhase::sweepCapsule(caster, motion, triangle, triangleHit) && (!met || triangleHit.fraction() < candidate.fraction()) && NarrowPhase::acceptMeshHit(triangle, faceNormal, surroundings, mesh.isTwoSided(), triangleHit) && Vector< 3, float >::dotProduct(triangleHit.normal(), up) >= minimumCosine )
							{
								candidate = triangleHit;
								met = true;
							}
						});
					}
					else
					{
						met = NarrowPhase::sweepCapsule(caster, motion, *model, obstacleFrame, candidate);
					}

					if ( met && Vector< 3, float >::dotProduct(candidate.normal(), up) >= minimumCosine && (!found || candidate.fraction() < hit.fraction()) )
					{
						hit = candidate;
						found = true;
						groundIndex = obstacle.body;
						surfaceGrip = obstacle.contact.tyreGrip;
					}
				}

				SoftStepSolver::Wheel wheel;

				wheel.chassis = index;
				wheel.ground = groundIndex;
				wheel.surfaceGrip = surfaceGrip;
				wheel.longitudinalFriction = &wheelSettings.longitudinalFriction;
				wheel.lateralFriction = &wheelSettings.lateralFriction;
				wheel.suspensionMaxLength = wheelSettings.suspensionMaxLength;
				wheel.suspensionFrequency = wheelSettings.suspensionFrequency;
				wheel.suspensionDamping = wheelSettings.suspensionDamping;
				wheel.radius = wheelSettings.radius;
				wheel.inertia = wheelSettings.inertia;
				wheel.angularDamping = wheelSettings.angularDamping;
				wheel.angularVelocity = state.angularVelocity;
				wheel.driveTorque = state.driveTorque;
				wheel.brakeTorque = state.brakeTorque;
				wheel.contact = found;

				if ( found )
				{
					/* Already in the ground at the attachment: fully compressed, pushed straight up. */
					const auto normal = hit.startedInside() ? up : hit.normal();
					const auto rolling = steered - (normal * Vector< 3, float >::dotProduct(normal, steered));

					wheel.suspensionLength = hit.startedInside() ? 0.0F : wheelSettings.suspensionMaxLength * hit.fraction();
					wheel.contactPoint = hit.startedInside() ? attachment + (down * wheelSettings.radius) : hit.point();
					wheel.normal = normal;
					/* NOTE: rolling projects the UNIT steered direction on the ground plane: when the two are nearly parallel
					 * to the normal its remainder is rounding noise, and steered stays the forward. A threshold relative to a
					 * unit vector (Vector::normalized() refused every vector under ~3.5e-4 until 2026-10-09, which hid this). */
					wheel.forward = rolling.lengthSquared() > 1e-6F ? rolling.normalized() : steered;
					wheel.side = Vector< 3, float >::crossProduct(normal, wheel.forward);
				}
				else
				{
					wheel.suspensionLength = wheelSettings.suspensionMaxLength;
				}

				wheels.push_back(wheel);
				wheelOwners.emplace_back(vehicle, wheelIndex);
			}
		}

		/* Everything the places wake up is awake: the bodies (0b), the vehicles just above. */
		m_leftPlaces.clear();

		/* ============================================================
		 * 1b. GROUND RECOVERY: a dynamic body whose centre crossed the ground within one step (a ball at 43 m/s moves
		 * 0.72 m per step, more than its radius) is put back ON it, before any contact is built. The ground is the top
		 * of a solid (owner, 2026-10-02): the bottom of the body's world box goes onto the surface vertically under its
		 * centre, and its velocity bounces off that surface as a contact would. Before, such a body got a contact normal
		 * pointing DOWN and went through (balls-of-steel: 82 of 400 balls under the terrain); recovering it with the
		 * solver's 3 m/s pushout let a ball entering a hillside at 26 m/s sink deeper faster than it came back up.
		 * ============================================================ */
		auto & liftedRows = m_physicsLiftedRows;

		liftedRows.clear();

		/* The contacts (3) of a body come from the triangles its recovery reads: one visit answers both. */
		const auto groundRegion = [] (const PhysicsBodyRow & row) {
			const Vector< 3, float > margin{SpeculativeContactMargin, SpeculativeContactMargin, SpeculativeContactMargin};

			return Space3D::AACuboid< float >{row.bounds.maximum() + margin, row.bounds.minimum() - margin};
		};

		if ( m_groundLevel != nullptr )
		{
			for ( uint32_t index = 1; index < bodies.size(); ++index )
			{
				auto & body = bodies[index];
				auto & row = rows[index];

				if ( body.movable == nullptr || !body.dynamic || row.model == nullptr )
				{
					continue;
				}

				GroundHeightProbe probe{*row.model, row.frame};
				GroundContactCollector collector{*row.model, row.frame, index, row.creationNumber, ContactProperties::combine(row.contact, groundSurface), surfaceContacts, manifolds};
				GroundVisitorPair visitor{probe, collector};

				static_cast< void >(m_groundLevel->visitTriangles(groundRegion(row), visitor));

				/* The surface under the centre (body.position IS the shape's centroid, P3), the box bottom onto it. */
				const auto lift = probe.isUnderground() ? (body.position[Y] - probe.height()) - row.bounds.minimum(Y) : 0.0F;

				if ( !(lift > 0.0F) || !std::isfinite(lift) )
				{
					/* It stays there: these are its contacts for the step. */
					collector.finish();
					row.hasGroundContacts = true;

					continue;
				}

				body.position += Vector< 3, float >{0.0F, lift, 0.0F};
				liftedRows.emplace_back(index, lift);

				/* The bounce a contact would have given: v' = v − (1 + e) (v · n) n, approaching only. */
				const auto & normal = probe.normal();
				const auto approach = Vector< 3, float >::dotProduct(body.linearVelocity, normal);

				if ( approach < 0.0F )
				{
					const auto restitution = ContactProperties::combine(row.contact, groundSurface).restitution;

					body.linearVelocity -= normal * ((1.0F + restitution) * approach);
				}
			}
		}

		/* The lifts, once every body was judged: a node that moves calls its components (Component::Abstract::move()), code the step
		 * does not own, which could give an entity another collision model. The rows name the models of after that. */
		if ( !liftedRows.empty() )
		{
			for ( const auto & [index, lift] : liftedRows )
			{
				bodies[index].movable->moveFromPhysics({0.0F, lift, 0.0F});
				movedEntities.push_back(bodyEntities[index]);
				readRow(*bodyEntities[index], rows[index]);
			}

			for ( size_t index = 1; index < rows.size(); ++index )
			{
				if ( rows[index].model != bodyEntities[index]->collisionModel() )
				{
					readRow(*bodyEntities[index], rows[index]);
				}
			}
		}

		/* ============================================================
		 * 2. THE PAIRS (the octree's pairing contract: owned × owned, owned × inherited, each pair once).
		 * ============================================================ */
		const auto isActive = [&bodies] (uint32_t index) {
			return index != 0 && bodies[index].movable != nullptr && bodies[index].dynamic;
		};

		const auto isAsleep = [&bodies] (uint32_t index) {
			return index != 0 && bodies[index].movable != nullptr && !bodies[index].dynamic;
		};

		/* A kinematic body in motion (a platform, a character) wakes a sleeping body it touches (Box2D v3 does the same):
		 * a box asleep on a stopped platform would otherwise be crossed when the platform leaves. */
		const auto isMovingKinematic = [&bodies] (uint32_t index) {
			return index != 0 && bodies[index].movable == nullptr && bodies[index].linearVelocity.lengthSquared() > KinematicWakeSpeed * KinematicWakeSpeed;
		};

		/* At least one active body; two sleeping ones (or a sleeping one and the static world) need no test; a sleeping one
		 * and a moving kinematic one do (it wakes). */
		const auto canMeet = [&isActive, &isAsleep, &isMovingKinematic] (uint32_t indexA, uint32_t indexB) {
			return isActive(indexA) || isActive(indexB) || (isMovingKinematic(indexA) && isAsleep(indexB)) || (isMovingKinematic(indexB) && isAsleep(indexA));
		};

		/* Wakes a sleeping body touched by an active (or moving kinematic) one: it takes part in this step, the rest of its
		 * island next step (1c). */
		const auto wake = [&bodies, &isAsleep] (uint32_t index, AbstractEntity & entity) {
			if ( isAsleep(index) )
			{
				bodies[index].dynamic = true;
				entity.wakeBody();
			}
		};

		Space3D::ContactManifold< float > contact;

		/* Two entities whose boxes meet, A the one created first. */
		const auto testPair = [&] (uint32_t rowA, uint32_t rowB) {
			const auto & first = rows[rowA];
			const auto & second = rows[rowB];
			const auto indexA = first.body;
			const auto indexB = second.body;

			if ( !canMeet(indexA, indexB) || first.model == nullptr || second.model == nullptr || first.isPassedWith(second) || m_physicsJoints.keepsApart(first.creationNumber, second.creationNumber) )
			{
				return;
			}

			const auto & frameA = first.frame;
			const auto & frameB = second.frame;
			const auto * modelA = first.model;
			const auto * modelB = second.model;

			/* Each side's surface, combined (ContactProperties::combine(): Box2D's mixing, owner P2 and 2026-12-17). */
			const auto surface = ContactProperties::combine(first.contact, second.contact);
			/* The pair's own manifolds start here. */
			const auto manifoldCount = manifolds.size();

			/* A TRIANGLE MESH (P5): one contact per triangle met, merged per direction (appendSurfaceContacts()). Two
			 * meshes never meet. */
			const bool meshA = modelA->modelType() == CollisionModelType::TriangleMesh;
			const bool meshB = modelB->modelType() == CollisionModelType::TriangleMesh;

			if ( meshA != meshB )
			{
				const auto & mesh = static_cast< const TriangleMeshCollisionModel & >(meshA ? *modelA : *modelB);
				const auto & meshFrame = meshA ? frameA : frameB;
				const auto * bodyModel = meshA ? modelB : modelA;
				const auto & bodyFrame = meshA ? frameB : frameA;
				const auto bounds = bodyModel->getAABB(bodyFrame);
				const Vector< 3, float > margin{SpeculativeContactMargin, SpeculativeContactMargin, SpeculativeContactMargin};
				/* The body's contacts with THIS mesh, judged together, then merged. */
				SurfaceContactFilter filter{EdgeContactTolerances};

				surfaceContacts.clear();

				/* Who the contacts are between: the body's round shape on its side, a mesh is never round. */
				const auto bodyRound = NarrowPhase::roundShape(*bodyModel, bodyFrame);
				const ContactSides sides{.roundA = meshA ? std::nullopt : bodyRound, .roundB = meshA ? bodyRound : std::nullopt, .keyA = first.creationNumber, .keyB = second.creationNumber, .bodyA = indexA, .bodyB = indexB};

				mesh.forEachWorldTriangle(meshFrame, Space3D::AACuboid< float >{bounds.maximum() + margin, bounds.minimum() - margin}, [&] (const Space3D::Triangle< float > & triangle, const Vector< 3, float > & faceNormal, uint32_t triangleIndex, const TriangleSurroundingsInterface & surroundings) {
					/* The filter's key tells the triangles apart. */
					const auto key = static_cast< uint64_t >(triangleIndex) + 1;

					/* A face contact is final; any other waits in the filter (NarrowPhase::generateMeshTriangle()). */
					if ( NarrowPhase::generateMeshTriangle(*bodyModel, bodyFrame, triangle, faceNormal, surroundings, mesh.isTwoSided(), SpeculativeContactMargin, filter, key, contact) )
					{
						surfaceContacts.emplace_back(contact, triangleIndex);
					}
				});

				/* The contacts on an edge or a corner that no face contact of this body covers. */
				filter.flush([&surfaceContacts] (const Space3D::ContactManifold< float > & kept, const uint64_t & key) {
					surfaceContacts.emplace_back(kept, triangleOfKey(key));
				});

				/* The generators answer from the body to the mesh: the manifold goes from A to B, flipped when the mesh is A. */
				if ( appendSurfaceContacts(*bodyModel, surfaceContacts, sides, meshA, surface, manifolds) == 0 )
				{
					return;
				}
			}
			else if ( meshA || !NarrowPhase::generate(*modelA, frameA, *modelB, frameB, SpeculativeContactMargin, contact) )
			{
				return;
			}

			wake(indexA, *bodyEntities[rowA]);
			wake(indexB, *bodyEntities[rowB]);

			if ( meshA == meshB )
			{
				appendManifold(contact, {.roundA = NarrowPhase::roundShape(*modelA, frameA), .roundB = NarrowPhase::roundShape(*modelB, frameB), .keyA = first.creationNumber, .keyB = second.creationNumber, .bodyA = indexA, .bodyB = indexB}, 0, surface, manifolds);
			}

			/* A character's own walk does not push through the contact: its controller did, with a bounded force (0). Its fall
			 * is left in: what it lands on is struck. */
			if ( first.isCharacter || second.isCharacter )
			{
				const auto & velocity = bodies[first.isCharacter ? indexA : indexB].linearVelocity;
				const auto walk = velocity - (upward * Vector< 3, float >::dotProduct(velocity, upward));

				for ( auto & manifold : std::span{manifolds}.subspan(manifoldCount) )
				{
					const auto towardsB = Vector< 3, float >::dotProduct(walk, manifold.normal);

					manifold.ignoredApproach = std::max(0.0F, first.isCharacter ? towardsB : -towardsB);
				}
			}
		};

		/* What the pairs of a sector compare, side by side: read from the rows. Until 2026-12-26 each pair looked both bodies up in a
		 * hash map and computed their world frame and their box again: 60 to 258 ms per step with 10 000 moving balls, whose
		 * boxes were each computed hundreds of times. Nothing moves during this step (2). */
		auto & pairSides = m_physicsPairSides;
		auto & pairBoxes = m_physicsPairBoxes;
		/* The sides before this one have their box. */
		size_t boxedSides = 0;

		pairSides.clear();
		pairBoxes.resize(0);

		/* Without an active body nor a moving kinematic one, testPair() would return at its first test for every pair. */
		bool anyMotion = false;

		for ( uint32_t index = 1; index < bodies.size() && !anyMotion; ++index )
		{
			anyMotion = isActive(index) || isMovingKinematic(index);
		}

		if ( anyMotion )
		{
			/* The elements in the order of the walk (1): the row of the next one. */
			size_t element = 0;

			for ( const auto & sector : sectors )
			{
				const size_t ownedOffset = sector.inheritedCount;

				/* The inherited ones are those of the ancestors, already described when these were visited. */
				assert(pairSides.size() >= ownedOffset);

				pairSides.resize(ownedOffset);
				boxedSides = std::min(boxedSides, ownedOffset);

				for ( uint32_t owned = 0; owned < sector.ownedCount; ++owned, ++element )
				{
					const auto rowIndex = elementRows[element];
					const auto & row = rows[rowIndex];

					pairSides.push_back({.bounds = row.bounds, .creationNumber = row.creationNumber, .row = rowIndex, .isSolved = bodies[row.body].movable != nullptr});
				}

				/* A pair needs a body the solver moves, awake or asleep. A city holds thousands of static meshes and most of its
				 * sectors nothing else (owner, 2026-10-28). */
				if ( std::ranges::none_of(pairSides, &PhysicsPairSide::isSolved) )
				{
					continue;
				}

				pairBoxes.resize(pairSides.size());

				/* Without a shape (the row 0, or a model withdrawn during the step), the box is the empty one: it meets nothing. */
				for ( ; boxedSides < pairSides.size(); ++boxedSides )
				{
					pairBoxes.set(boxedSides, pairSides[boxedSides].bounds);
				}

				const auto meet = [&testPair, &pairSides] (size_t indexA, size_t indexB) {
					if ( !pairSides[indexA].isSolved && !pairSides[indexB].isSolved )
					{
						return;
					}

					/* Canonical order: the first has the lower creation number, whatever the octree's order. */
					const bool isOrdered = pairSides[indexA].creationNumber < pairSides[indexB].creationNumber;
					const auto first = isOrdered ? indexA : indexB;
					const auto second = isOrdered ? indexB : indexA;

					if ( boxesOverlap(pairSides[first].bounds, pairSides[second].bounds, SpeculativeContactMargin) )
					{
						testPair(pairSides[first].row, pairSides[second].row);
					}
				};

				/* Nearly every pair is rejected: eight boxes at a time (Physics::BoxColumns), 18.8 -> 2.1 ms for 6.5 million pairs
				 * (2026-12-27). ⚠️ The filter compares with twice the margin and meet() keeps the exact test: which of the two
				 * boxes carries the margin changes the last bit, and the step must meet the same pairs in the same order. */
				constexpr auto FilterMargin = 2.0F * SpeculativeContactMargin;

				for ( size_t indexA = ownedOffset; indexA < pairSides.size(); ++indexA )
				{
					const auto meetA = [&meet, indexA] (size_t indexB) {
						meet(indexA, indexB);
					};

					pairBoxes.forEachNear(pairSides[indexA].bounds, FilterMargin, indexA + 1, pairSides.size(), meetA);
					pairBoxes.forEachNear(pairSides[indexA].bounds, FilterMargin, 0, ownedOffset, meetA);
				}
			}
		}

		/* What a pair, or a driver, just woke pulls on what is joined to it. */
		m_physicsJoints.spreadWaking(bodies, bodyEntities);

		/* ============================================================
		 * 3. THE GROUND: its rendered triangles under every active body. The recovery (1b) read them for nearly all of them:
		 * what is left are the bodies it lifted, and those a pair just woke.
		 * ============================================================ */
		if ( m_groundLevel != nullptr )
		{
			for ( uint32_t index = 1; index < bodies.size(); ++index )
			{
				const auto & row = rows[index];

				if ( row.hasGroundContacts || !isActive(index) || row.model == nullptr )
				{
					continue;
				}

				GroundContactCollector collector{*row.model, row.frame, index, row.creationNumber, ContactProperties::combine(row.contact, groundSurface), surfaceContacts, manifolds};

				static_cast< void >(m_groundLevel->visitTriangles(groundRegion(row), collector));

				collector.finish();
			}
		}

		/* ============================================================
		 * 3b. THE WORLD BOX: its six walls are half-spaces of the static world, met by the solver like the ground
		 * (friction, stacking, sleep). Until 2026-12-16 they were only a clip after the solver, which bounced a body with
		 * its own restitution and no friction at every step: a pile pushed against a wall by the solver gained energy
		 * there each step and never slept (544 balls of 1000 awake after 90 s, every one within 3 m of a wall). Step 7
		 * stays as the safety net. The walls give the scene's boundary contact (setBoundaryContactProperties()).
		 * ============================================================ */
		{
			const float reach = m_boundary - SpeculativeContactMargin;
			Space3D::ContactManifold< float > wallContact;

			for ( uint32_t index = 1; index < bodies.size(); ++index )
			{
				const auto & row = rows[index];

				if ( !isActive(index) || row.model == nullptr )
				{
					continue;
				}

				const auto & frame = row.frame;
				const auto * model = row.model;
				const auto & bounds = row.bounds;

				/* Most bodies are far from every wall: their box decides before any contact is generated. */
				if ( bounds.maximum(X) < reach && bounds.minimum(X) > -reach && bounds.maximum(Y) < reach && bounds.minimum(Y) > -reach && bounds.maximum(Z) < reach && bounds.minimum(Z) > -reach )
				{
					continue;
				}

				const auto surface = ContactProperties::combine(row.contact, m_boundaryContact);
				/* The body (A) and the static world (B): a wall is never round. */
				const ContactSides sides{.roundA = NarrowPhase::roundShape(*model, frame), .roundB = std::nullopt, .keyA = row.creationNumber, .keyB = BoundaryKey, .bodyA = index, .bodyB = 0};

				for ( size_t wall = 0; wall < WorldBoxWallNormals.size(); ++wall )
				{
					if ( NarrowPhase::generateHalfSpace(*model, frame, worldBoxWallNormal(wall), -m_boundary, SoftStepSolver::SpeculativeMargin, wallContact) )
					{
						appendManifold(wallContact, sides, wall + 1, surface, manifolds);
					}
				}
			}
		}

		/* ============================================================
		 * 4. SOLVE, in a deterministic order.
		 * ============================================================ */
		std::ranges::sort(manifolds, [] (const auto & lhs, const auto & rhs) {
			if ( lhs.keyA != rhs.keyA )
			{
				return lhs.keyA < rhs.keyA;
			}

			if ( lhs.keyB != rhs.keyB )
			{
				return lhs.keyB < rhs.keyB;
			}

			return lhs.keySub < rhs.keySub;
		});

		m_softStepSolver.step(bodies, manifolds, wheels, m_physicsJoints.prepare(bodies), m_physicsDrives, m_environmentPhysicalProperties.surfaceGravity(), PhysicsStepSeconds);
		m_physicsJoints.findBroken();

		/* The wheels back to their vehicles, then each vehicle's end of step (its wheels follow each other). */
		for ( size_t slot = 0; slot < wheels.size(); ++slot )
		{
			const auto & wheel = wheels[slot];
			const auto & [vehicle, wheelIndex] = wheelOwners[slot];
			auto & state = vehicle->controller().wheels()[wheelIndex];

			state.angularVelocity = wheel.angularVelocity;
			state.contact = wheel.contact;
			state.contactPoint = wheel.contactPoint;
			state.contactNormal = wheel.normal;
			state.surfaceGrip = wheel.contact ? wheel.surfaceGrip : 1.0F;
			state.suspensionLength = wheel.suspensionLength;
			state.longitudinalSpeed = wheel.contact ? wheel.longitudinalSpeed : 0.0F;
			/* The load: the suspension's impulse is its last sub-step's. */
			state.load = wheel.contact ? wheel.suspensionImpulse * (static_cast< float >(SoftStepSolver::SubStepCount) / PhysicsStepSeconds) : 0.0F;
			state.slipRatio = wheel.slipRatio;
			state.slipAngle = wheel.slipAngle;
			state.suspensionImpulse = wheel.suspensionImpulse;
			state.longitudinalImpulse = wheel.longitudinalImpulse;
			state.lateralImpulse = wheel.lateralImpulse;

			if ( slot + 1 == wheels.size() || wheelOwners[slot + 1].first != vehicle )
			{
				vehicle->controller().finishStep(PhysicsStepSeconds);
			}
		}

		/* ============================================================
		 * 4b. CONTINUOUS COLLISION of the fast bodies (P5, the owner's idea: the segment from the old to the new
		 * position): a dynamic body that moved more than half its round core in this step sweeps that core along its
		 * motion against the static world (the ground's triangles, the static solids, the kinematic bodies) AND the
		 * other dynamic bodies at their end-of-step pose (decision 14, Box2D v3's "bullet" method, for every fast body),
		 * and is put back just before the first contact; the next step's contact then stops or bounces it. Without it a
		 * body moving more than its size per step went through a wall (and the ground, before step 1b).
		 * ============================================================ */
		auto & fastRows = m_continuousFastRows;
		auto & obstacles = m_continuousObstacles;
		auto & obstacleSlots = m_continuousObstacleSlots;
		auto & dynamicOrder = m_continuousDynamicOrder;
		auto & dynamicBoxes = m_continuousDynamicBoxes;
		auto & fixedRows = m_continuousFixedRows;
		auto & fixedBoxes = m_continuousFixedBoxes;

		fastRows.clear();

		for ( uint32_t index = 1; index < bodies.size(); ++index )
		{
			const auto & row = rows[index];

			if ( isActive(index) && row.model != nullptr && bodies[index].deltaPosition.length() > std::max(NarrowPhase::coreRadius(*row.model, row.frame) * ContinuousCoreFraction, SpeculativeContactMargin) )
			{
				fastRows.push_back(index);
			}
		}

		/* The obstacles, only when a body is fast enough to need them. */
		std::span< const Algorithms::KeyOrder::Entry > dynamicsByX;
		float widestDynamic = 0.0F;

		if ( !fastRows.empty() )
		{
			obstacles.clear();
			obstacleSlots.assign(bodies.size(), NoObstacle);
			dynamicOrder.clear();
			fixedRows.clear();

			for ( uint32_t index = 1; index < bodies.size(); ++index )
			{
				const auto & row = rows[index];

				if ( row.model == nullptr || !row.isCollidable )
				{
					continue;
				}

				/* The others (static, kinematic, asleep) in a list of their own. */
				if ( !isActive(index) )
				{
					fixedRows.push_back(index);

					continue;
				}

				/* A dynamic body where the solver left it (translated; its rotation over one step is neglected). */
				auto & obstacle = obstacles.emplace_back(ContinuousObstacle{.frame = row.frame, .bounds = {}, .row = index});
				obstacle.frame.setPosition(row.frame.position() + bodies[index].deltaPosition);
				obstacle.bounds = row.model->getAABB(obstacle.frame);

				dynamicOrder.add(Algorithms::KeyOrder::keyOf(obstacle.bounds.minimum(X)));
				widestDynamic = std::max(widestDynamic, obstacle.bounds.maximum(X) - obstacle.bounds.minimum(X));
			}

			/* The dynamic obstacles sorted along X (a one-axis sweep and prune): a fast body meets only those whose X range may
			 * overlap its swept box, not all of them (balls-of-steel: +5 % of the logic thread with the plain loop). The order is
			 * TOTAL (the X, then the body): the same on every standard library. A body put back afterwards keeps its place; the
			 * window is widened by the largest put-back so it is never missed. Their boxes are laid out in that order, to be
			 * compared eight at a time (Physics::BoxColumns). */
			dynamicsByX = dynamicOrder.sort();
			dynamicBoxes.resize(dynamicsByX.size());

			uint32_t rank = 0;

			for ( const auto & entry : dynamicsByX )
			{
				const auto & obstacle = obstacles[entry.index];

				dynamicBoxes.set(rank, obstacle.bounds);
				obstacleSlots[obstacle.row] = rank;

				++rank;
			}

			fixedBoxes.resize(fixedRows.size());

			for ( size_t slot = 0; slot < fixedRows.size(); ++slot )
			{
				fixedBoxes.set(slot, rows[fixedRows[slot]].bounds);
			}
		}

		float largestPutBack = 0.0F;

		for ( const auto index : fastRows )
		{
			auto & body = bodies[index];
			const auto & row = rows[index];
			const auto & entity = bodyEntities[index];
			const auto * model = row.model;
			const auto & frame = row.frame;
			const auto motion = body.deltaPosition;
			const auto distance = motion.length();

			/* The swept region: the body's box at the start, stretched along the motion. */
			const auto & startBounds = row.bounds;
			auto sweptBounds = startBounds;
			sweptBounds.merge(Space3D::AACuboid< float >{startBounds.maximum() + motion, startBounds.minimum() + motion});

			float earliest = 1.0F;
			Vector< 3, float > normal;
			Vector< 3, float > point;
			float restitution = 0.0F;
			/* The dynamic body met first, if it is one (its velocity takes its share of the impact). */
			uint32_t dynamicTarget = 0;
			/* The body the earliest hit belongs to (0: a mesh's triangle, the ground): a kinematic character is told (below). */
			uint32_t metBody = 0;
			Space3D::CastHit< float > hit;
			const auto & bodySurface = row.contact;

			/* The ground's triangles. */
			if ( m_groundLevel != nullptr )
			{
				ContinuousGroundSweep sweep{*model, frame, motion};
				static_cast< void >(m_groundLevel->visitTriangles(sweptBounds, sweep));

				if ( sweep.earliest() < earliest )
				{
					earliest = sweep.earliest();
					normal = sweep.normal();
					point = sweep.point();
					restitution = ContactProperties::combine(bodySurface, groundSurface).restitution;
				}
			}

			/* The world box's walls (2026-12-16): the solver meets them as contacts (step 3b), a fast body is met here like
			 * on the ground. Without it, the safety net of step 7 put a fast body back on the wall with its velocity, and
			 * the solver took the whole impact on a box's four corners at once: a box striking a wall face-on at 40 m/s
			 * left it spinning at 10 rad/s (collision-debug BenchBulletBox). */
			for ( size_t wall = 0; wall < WorldBoxWallNormals.size(); ++wall )
			{
				const auto wallNormal = worldBoxWallNormal(wall);
				float wallFraction = 1.0F;
				Vector< 3, float > wallPoint;

				if ( NarrowPhase::sweepHalfSpace(*model, frame, motion, wallNormal, -m_boundary, wallFraction, wallPoint) && wallFraction < earliest )
				{
					earliest = wallFraction;
					normal = wallNormal;
					point = wallPoint;
					restitution = ContactProperties::combine(bodySurface, m_boundaryContact).restitution;
				}
			}

			/* The static solids, the kinematic and the sleeping bodies, and the other dynamic bodies at their end pose. */
			const auto meet = [&] (uint32_t obstacleIndex, const CartesianFrame< float > & obstacleFrame, bool isDynamic) {
				if ( obstacleIndex == index || row.isPassedWith(rows[obstacleIndex]) || m_physicsJoints.keepsApart(row.creationNumber, rows[obstacleIndex].creationNumber) )
				{
					return;
				}

				const auto & obstacle = rows[obstacleIndex];

				if ( obstacle.model->modelType() == CollisionModelType::TriangleMesh )
				{
					/* A mesh: its earliest front-face hit (P5). */
					const auto & mesh = static_cast< const TriangleMeshCollisionModel & >(*obstacle.model);

					mesh.forEachWorldTriangle(obstacleFrame, sweptBounds, [&] (const Space3D::Triangle< float > & triangle, const Vector< 3, float > & faceNormal, uint32_t /*triangleIndex*/, const TriangleSurroundingsInterface & surroundings) {
						Space3D::CastHit< float > candidate;

						if ( NarrowPhase::sweepCore(*model, frame, motion, triangle, candidate) && !candidate.startedInside() && candidate.fraction() < earliest && NarrowPhase::acceptMeshHit(triangle, faceNormal, surroundings, mesh.isTwoSided(), candidate) )
						{
							earliest = candidate.fraction();
							normal = candidate.normal();
							point = candidate.point();
							restitution = ContactProperties::combine(bodySurface, obstacle.contact).restitution;
							metBody = 0;
						}
					});

					return;
				}

				if ( NarrowPhase::sweepCore(*model, frame, motion, *obstacle.model, obstacleFrame, hit) && !hit.startedInside() && hit.fraction() < earliest )
				{
					earliest = hit.fraction();
					normal = hit.normal();
					point = hit.point();
					restitution = ContactProperties::combine(bodySurface, obstacle.contact).restitution;
					dynamicTarget = isDynamic ? obstacleIndex : 0;
					metBody = obstacleIndex;
				}
			};

			/* NOTE: Without a margin nothing is rounded: the boxes kept are exactly those which overlap (boxesOverlap()). */
			fixedBoxes.forEachNear(sweptBounds, 0.0F, 0, fixedRows.size(), [&meet, &rows, &fixedRows] (size_t slot) {
				meet(fixedRows[slot], rows[fixedRows[slot]].frame, false);
			});

			{
				const auto low = sweptBounds.minimum(X) - widestDynamic - largestPutBack;
				const auto high = sweptBounds.maximum(X) + largestPutBack;
				const auto first = std::ranges::lower_bound(dynamicsByX, Algorithms::KeyOrder::keyOf(low), {}, &Algorithms::KeyOrder::Entry::key);
				const auto last = std::ranges::upper_bound(first, dynamicsByX.end(), Algorithms::KeyOrder::keyOf(high), {}, &Algorithms::KeyOrder::Entry::key);

				dynamicBoxes.forEachNear(sweptBounds, 0.0F, static_cast< size_t >(std::distance(dynamicsByX.begin(), first)), static_cast< size_t >(std::distance(dynamicsByX.begin(), last)), [&meet, &obstacles, dynamicsByX] (size_t rank) {
					const auto & obstacle = obstacles[dynamicsByX[rank].index];

					meet(obstacle.row, obstacle.frame, true);
				});
			}

			if ( earliest >= 1.0F )
			{
				continue;
			}

			/* A sweep only prevents a CROSSING: if the body's centre ends this step on the near side of the surface it
			 * met, the contacts handle it. Without this rule a walker sliding along a wall a few millimetres off was
			 * stopped every step by a tangential hit that bounced nothing, while its own controller kept accelerating
			 * it — frozen at 369 m/s. */
			if ( Vector< 3, float >::dotProduct(body.position - point, normal) >= 0.0F )
			{
				continue;
			}

			/* Back to just before the contact (a slop short of it, never behind the start). */
			const auto allowed = std::max(0.0F, (earliest * distance) - ContinuousSlop) / distance;
			const auto kept = motion * allowed;

			body.position += kept - motion;
			body.deltaPosition = kept;
			largestPutBack = std::max(largestPutBack, (motion - kept).length());

			/* Its end pose as a target for the bodies swept after it. */
			if ( const auto rank = obstacleSlots[index]; rank != NoObstacle )
			{
				auto & self = obstacles[dynamicsByX[rank].index];

				self.frame.setPosition(frame.position() + kept);
				self.bounds = model->getAABB(self.frame);
				dynamicBoxes.set(rank, self.bounds);
			}

			/* The impact, as a contact would give it: the approaching velocity bounces off the surface with the pair's
			 * restitution (the maximum, as the solver combines it). The next step's contact then sees a body leaving and
			 * adds nothing; a body the sweep stopped can no longer keep a velocity into the obstacle. Against a dynamic
			 * body the RELATIVE velocity bounces, an impulse shared by their masses (momentum kept).
			 * ⚠️ The impact is REPORTED here too (NodeCollision, the contacts' formula and threshold, step 6): the next
			 * step's contact sees a body leaving and reports nothing, so a fast body — a projectile — met its first
			 * obstacles silently and only "hit" once slow enough for a plain contact (canon shells exploded at the end of
			 * their bounces, 2026-10-07). */
			if ( dynamicTarget != 0 )
			{
				auto & target = bodies[dynamicTarget];
				const auto approach = Vector< 3, float >::dotProduct(body.linearVelocity - target.linearVelocity, normal);
				const auto inverseMasses = body.inverseMass + target.inverseMass;

				if ( approach < 0.0F && inverseMasses > 0.0F )
				{
					const auto impulse = -(1.0F + restitution) * approach / inverseMasses;

					body.linearVelocity += normal * (impulse * body.inverseMass);
					target.linearVelocity -= normal * (impulse * target.inverseMass);

					if ( -approach > ImpactSpeedThreshold )
					{
						impacts.push_back({entity, -approach * body.movable->getBodyPhysicalProperties().mass() / PhysicsStepSeconds});

						if ( target.movable != nullptr && target.dynamic )
						{
							impacts.push_back({bodyEntities[dynamicTarget], -approach * target.movable->getBodyPhysicalProperties().mass() / PhysicsStepSeconds});
						}
					}
				}
			}
			else
			{
				const auto approach = Vector< 3, float >::dotProduct(body.linearVelocity, normal);

				if ( approach < 0.0F )
				{
					body.linearVelocity -= normal * ((1.0F + restitution) * approach);

					if ( -approach > ImpactSpeedThreshold )
					{
						impacts.push_back({entity, -approach * body.movable->getBodyPhysicalProperties().mass() / PhysicsStepSeconds});

						/* A kinematic CHARACTER the sweep stopped this body on is struck (step 6 tells it for a plain
						 * contact): the approach here is the body's own speed toward it. */
						if ( metBody != 0 && bodyEntities[metBody] != nullptr )
						{
							if ( const auto character = bodyEntities[metBody]->characterController(); character != nullptr )
							{
								static_cast< void >(character->controller().reportStrike(-approach, body.movable->getBodyPhysicalProperties().mass()));
							}
						}
					}
				}
			}
		}

		/* ============================================================
		 * 5. WRITE BACK the dynamic bodies.
		 * ============================================================ */
		for ( size_t index = 1; index < bodies.size(); ++index )
		{
			auto & body = bodies[index];

			if ( body.movable == nullptr || !body.dynamic )
			{
				continue;
			}

			body.movable->setLinearVelocity(body.linearVelocity);

			if ( body.movable->isRotationPhysicsEnabled() )
			{
				body.movable->setAngularVelocity(body.angularVelocity);
			}

			bool moved = false;

			/* The solver moved the centre of mass; the node turns about its origin (rotateFromPhysics() below), so
			 * the origin also takes the swing of the offset: Δorigin = Δcom + c − ΔR · c. */
			const auto originDelta = body.deltaPosition + body.centerOffset - (body.deltaRotation * body.centerOffset);

			if ( originDelta.lengthSquared() > 0.0F )
			{
				body.movable->moveFromPhysics(originDelta);
				moved = true;
			}

			float angle = 0.0F;
			Vector< 3, float > axis;

			body.deltaRotation.toAngleAxis(angle, axis);

			if ( std::abs(angle) > std::numeric_limits< float >::epsilon() )
			{
				body.movable->rotateFromPhysics(angle, axis);
				moved = true;
			}

			if ( moved )
			{
				movedEntities.push_back(bodyEntities[index]);
			}
		}

		/* ============================================================
		 * 6. EVENTS and GROUNDED STATE, from the manifolds.
		 * ============================================================ */
		const auto down = m_environmentPhysicalProperties.surfaceGravity().normalized();

		/* The IMPACTS, per pair of ENTITIES (the bodies and their keys: the static world is one body for the ground and
		 * every static entity): the manifolds of one pair (a body against the triangles of a mesh, appended one after
		 * the other) together. Their approach is measured along the pair's RESULTANT impulse — each manifold's
		 * normal weighted by its points' impulses — not along one manifold's normal: a box meeting a thin faceted shape
		 * (an octagonal lamp post) gets FACET normals at its convex edges (the internal-edge correction), oblique to the
		 * impact, and read 2.9 m/s out of a 7.5 m/s dead stop (projet-alpha item car-crash-sound-silent-dead-stop,
		 * 2026-10-28). The lateral parts cancel in the resultant. One impact per pair and body. */
		for ( size_t first = 0; first < manifolds.size(); )
		{
			const auto & head = manifolds[first];
			const auto bodyIndexA = head.bodyA;
			const auto bodyIndexB = head.bodyB;
			const auto samePair = [&head] (const SoftStepSolver::Manifold & manifold) {
				return manifold.bodyA == head.bodyA && manifold.bodyB == head.bodyB && manifold.keyA == head.keyA && manifold.keyB == head.keyB;
			};
			auto end = first + 1;

			while ( end < manifolds.size() && samePair(manifolds[end]) )
			{
				++end;
			}

			const auto pair = std::span{manifolds}.subspan(first, end - first);
			first = end;

			Vector< 3, float > resultant;
			float alongNormals = 0.0F;
			bool pushing = false;

			for ( const auto & manifold : pair )
			{
				for ( const auto & point : manifold.points )
				{
					const auto impulse = std::max(point.maxNormalImpulse, point.normalImpulse);

					pushing = pushing || impulse > 0.0F;
					resultant += manifold.normal * impulse;
					alongNormals = std::max(alongNormals, -point.relativeVelocity);
				}
			}

			if ( !pushing )
			{
				continue;
			}

			/* Along the resultant when it has a direction, else (impulses cancelling out) along each normal as before. */
			auto approach = alongNormals;
			/* From A to B: the resultant's direction, else the pair's first normal. */
			auto along = pair.front().normal;

			if ( const auto magnitude = resultant.length(); magnitude > std::numeric_limits< float >::epsilon() )
			{
				const auto direction = resultant / magnitude;
				along = direction;
				approach = 0.0F;

				for ( const auto & manifold : pair )
				{
					for ( const auto & point : manifold.points )
					{
						approach = std::max(approach, -Vector< 3, float >::dotProduct(direction, point.relativeVelocityVector));
					}
				}
			}

			if ( !(approach > ImpactSpeedThreshold) )
			{
				continue;
			}

			auto & bodyA = bodies[bodyIndexA];
			auto & bodyB = bodies[bodyIndexB];

			/* The impact as the former pipeline reported it: mass × approach speed / step (NodeCollision). COLLECTED,
			 * not emitted: this step holds the physics octree lock and a handler may create or remove entities. */
			if ( bodyA.movable != nullptr && bodyA.dynamic )
			{
				impacts.push_back({bodyEntities[bodyIndexA], approach * bodyA.movable->getBodyPhysicalProperties().mass() / PhysicsStepSeconds});
			}

			if ( bodyB.movable != nullptr && bodyB.dynamic )
			{
				impacts.push_back({bodyEntities[bodyIndexB], approach * bodyB.movable->getBodyPhysicalProperties().mass() / PhysicsStepSeconds});
			}

			/* A dynamic body running into a kinematic CHARACTER strikes it (2026-11-21). The solver stops the body on the
			 * character — a character is never pushed — and nothing told the character: a game could not hurt what a car
			 * runs into. It learns the BODY's own speed toward it: the approach less the character's own motion toward
			 * the body, so a character running into a parked body is not struck, and one fleeing a car is struck at the
			 * car's speed. Recorded on its controller (the hardest of the step), emitted with its events after the step. */
			const auto strike = [&bodies, &bodyEntities, approach] (size_t characterIndex, size_t strikerIndex, const Vector< 3, float > & towardStriker) {
				const auto & striker = bodies[strikerIndex];

				if ( striker.movable == nullptr || !striker.dynamic || bodyEntities[characterIndex] == nullptr )
				{
					return;
				}

				const auto character = bodyEntities[characterIndex]->characterController();

				if ( character == nullptr )
				{
					return;
				}

				const auto speed = approach - Vector< 3, float >::dotProduct(bodies[characterIndex].linearVelocity, towardStriker);

				if ( speed > ImpactSpeedThreshold )
				{
					static_cast< void >(character->controller().reportStrike(speed, striker.movable->getBodyPhysicalProperties().mass()));
				}
			};

			strike(bodyIndexA, bodyIndexB, along);
			strike(bodyIndexB, bodyIndexA, -along);
		}

		/* The GROUNDED state, per manifold. */
		for ( const auto & manifold : manifolds )
		{
			const auto pushing = std::ranges::any_of(manifold.points, [] (const auto & point) {
				return point.maxNormalImpulse > 0.0F || point.normalImpulse > 0.0F;
			});

			if ( !pushing )
			{
				continue;
			}

			const float alignment = Vector< 3, float >::dotProduct(manifold.normal, down);
			auto & bodyA = bodies[manifold.bodyA];
			auto & bodyB = bodies[manifold.bodyB];

			/* A stands on B when the normal (A → B) points down; B on A when it points up. */
			if ( bodyA.movable != nullptr && bodyA.dynamic && alignment > SupportCosine )
			{
				if ( manifold.keyB == GroundKey )
				{
					bodyA.movable->setGrounded(GroundedSource::Ground);
				}
				else if ( manifold.keyB == BoundaryKey )
				{
					/* Only the world box's floor can be under a body (its normal is the only one along gravity). */
					bodyA.movable->setGrounded(GroundedSource::Boundary);
				}
				else
				{
					bodyA.movable->setGrounded(GroundedSource::Entity, bodyB.movable);
				}
			}

			if ( bodyB.movable != nullptr && bodyB.dynamic && alignment < -SupportCosine )
			{
				bodyB.movable->setGrounded(GroundedSource::Entity, bodyA.movable);
			}
		}

		/* ============================================================
		 * 7. THE WORLD BOUNDARIES' SAFETY NET: a body neither the contacts (step 3b) nor the continuous collision (step
		 * 4b) held inside the world box — one that started the step past a wall, a body moved there by other means — is
		 * put back on the wall. Its position only: its velocity into the wall is met by that wall's contact at the next
		 * step. Within the speculative margin, the contact is the solver's own.
		 * ============================================================ */
		for ( size_t index = 1; index < bodies.size(); ++index )
		{
			auto & body = bodies[index];

			if ( body.movable == nullptr || !body.dynamic )
			{
				continue;
			}

			/* Nearly every body is far from the walls: no point of a solid is farther from its centre of mass after the step than
			 * before it, so a cube around that centre says it without asking the entity its new box. */
			{
				const auto & bounds = rows[index].bounds;
				const auto startCenter = body.position - body.deltaPosition;
				const auto reach = (bounds.centroid() - startCenter).length() + ((bounds.maximum() - bounds.minimum()).length() * 0.5F);

				if ( std::abs(body.position[X]) + reach < m_boundary && std::abs(body.position[Y]) + reach < m_boundary && std::abs(body.position[Z]) + reach < m_boundary )
				{
					continue;
				}
			}

			const auto & entity = bodyEntities[index];
			Vector< 3, float > positionCorrection{0.0F, 0.0F, 0.0F};
			Vector< 3, float > deepestNormal{0.0F, 0.0F, 0.0F};
			float maxPenetration = 0.0F;

			this->accumulateBoundaryCorrection(entity, positionCorrection, deepestNormal, maxPenetration);

			if ( maxPenetration <= SoftStepSolver::SpeculativeMargin )
			{
				continue;
			}

			body.movable->moveFromPhysics(positionCorrection);

			if ( std::ranges::find(movedEntities, entity) == movedEntities.end() )
			{
				movedEntities.push_back(entity);
			}
		}

		/* ============================================================
		 * 8. ISLANDS AND SLEEP (P5, decision 13): the awake dynamic bodies linked by this step's contacts, a union-find
		 * rebuilt every step (Jolt's IslandBuilder, Bullet's btSimulationIslandManager — no code taken). An island whose
		 * bodies have ALL been slow for SleepSteps sleeps as a whole, on any support, keyed by its lowest creation number
		 * (deterministic). The static world and the kinematic bodies do not link islands.
		 * ============================================================ */
		{
			const auto isAwakeDynamic = [&bodies] (uint32_t index) {
				return index != 0 && bodies[index].movable != nullptr && bodies[index].dynamic;
			};

			auto & parents = m_physicsIslandParents;

			parents.resize(bodies.size());
			std::iota(parents.begin(), parents.end(), 0U);

			const auto findRoot = [&parents] (uint32_t index) {
				while ( parents[index] != index )
				{
					parents[index] = parents[parents[index]];
					index = parents[index];
				}

				return index;
			};

			const auto unite = [&parents, &findRoot, &isAwakeDynamic] (uint32_t bodyA, uint32_t bodyB) {
				if ( !isAwakeDynamic(bodyA) || !isAwakeDynamic(bodyB) )
				{
					return;
				}

				const auto rootA = findRoot(bodyA);
				const auto rootB = findRoot(bodyB);

				if ( rootA != rootB )
				{
					parents[std::max(rootA, rootB)] = std::min(rootA, rootB);
				}
			};

			for ( const auto & manifold : manifolds )
			{
				unite(manifold.bodyA, manifold.bodyB);
			}

			for ( const auto & link : m_physicsJoints.links() )
			{
				if ( link.bodyA != SoftStepSolver::JointLink::Support && link.bodyB != SoftStepSolver::JointLink::Support )
				{
					unite(link.bodyA, link.bodyB);
				}
			}

			auto & islandSlow = m_physicsIslandSlow;
			auto & islandKeys = m_physicsIslandKeys;

			islandSlow.assign(bodies.size(), 1);
			islandKeys.assign(bodies.size(), std::numeric_limits< uint64_t >::max());

			/* A joint whose motor runs, or which hangs from something that moves, keeps its island awake. */
			for ( const auto & link : m_physicsJoints.links() )
			{
				if ( PhysicsJointStep::keepsAwake(link) )
				{
					islandSlow[findRoot(link.bodyB != SoftStepSolver::JointLink::Support ? link.bodyB : link.bodyA)] = 0;
				}
			}

			for ( uint32_t index = 1; index < bodies.size(); ++index )
			{
				if ( !isAwakeDynamic(index) )
				{
					continue;
				}

				auto * movable = bodies[index].movable;
				const auto root = findRoot(index);

				movable->accountSlowness(movable->linearVelocity().lengthSquared() < SleepLinearSpeed * SleepLinearSpeed && movable->angularVelocity().lengthSquared() < SleepAngularSpeed * SleepAngularSpeed);

				if ( movable->slowSteps() < SleepSteps )
				{
					islandSlow[root] = 0;
				}

				islandKeys[root] = std::min(islandKeys[root], rows[index].creationNumber);
			}

			for ( uint32_t index = 1; index < bodies.size(); ++index )
			{
				if ( !isAwakeDynamic(index) )
				{
					continue;
				}

				const auto root = findRoot(index);

				if ( islandSlow[root] == 0 )
				{
					continue;
				}

				bodies[index].movable->stopMovement();
				bodies[index].movable->setSleepIsland(islandKeys[root]);
				bodyEntities[index]->pauseSimulation(true);
			}
		}

		m_physicsJoints.finish();
	}

	const Scene::PhysicsBodyRow *
	Scene::lastRowOf (uint64_t creationNumber) const noexcept
	{
		/* NOTE: The first row is the static world, the others follow the creation order. */
		if ( m_physicsBodyRows.size() < 2 )
		{
			return nullptr;
		}

		const auto rows = std::span{m_physicsBodyRows}.subspan(1);
		const auto row = std::ranges::lower_bound(rows, creationNumber, {}, &PhysicsBodyRow::creationNumber);

		return row != rows.end() && row->creationNumber == creationNumber && row->model != nullptr ? &*row : nullptr;
	}

	void
	Scene::leavePlace (const AbstractEntity & entity) const noexcept
	{
		if ( entity.isLeavingUnnoticed() )
		{
			return;
		}

		if ( const auto * row = this->lastRowOf(entity.creationNumber()); row != nullptr )
		{
			m_leftPlaces.add(row->place());
		}
	}

	void
	Scene::changePlace (const std::shared_ptr< const AbstractEntity > & entity) const noexcept
	{
		const auto * model = entity->collisionModel();

		if ( model == nullptr || entity->isLeavingUnnoticed() || isSolvedBody(*entity, entity->getMovableTrait()) )
		{
			return;
		}

		const auto * row = this->lastRowOf(entity->creationNumber());

		if ( row == nullptr )
		{
			return;
		}

		const auto frame = entity->getWorldCoordinates();
		auto place = row->place();

		if ( isStatic(*entity) )
		{
			if ( !(LeftPlaces::motion(place, frame) > 0.0F) )
			{
				return;
			}

			/* It has no speed the step could read: what sleeps where it comes is told too. */
			auto taken = place;

			taken.frame = frame;
			taken.bounds = model->getAABB(frame);
			taken.mover = entity;

			m_leftPlaces.add(std::move(taken));
		}
		/* A character stands upright, turning moves nothing of it. Slower than the margin of the contacts in a step, it is still in touch at the next one, where the
		 * pairs wake what it touches. */
		else if ( entity->hasCharacterController() ? (frame.position() - place.frame.position()).length() <= SoftStepSolver::SpeculativeMargin : LeftPlaces::motion(place, frame) <= KinematicWakeSpeed * WorldPhysicsUpdateCycleDurationS< float > )
		{
			return;
		}

		place.mover = entity;

		m_leftPlaces.add(std::move(place));
	}

	void
	Scene::changeShape (const AbstractEntity & entity) const noexcept
	{
		const auto * model = entity.collisionModel();

		if ( model == nullptr || entity.isLeavingUnnoticed() )
		{
			return;
		}

		const auto * row = this->lastRowOf(entity.creationNumber());

		if ( row == nullptr )
		{
			return;
		}

		if ( const auto bounds = model->getAABB(row->frame); bounds.maximum() != row->bounds.maximum() || bounds.minimum() != row->bounds.minimum() )
		{
			m_leftPlaces.add(row->place());
		}
	}

	void
	Scene::leaveGround () const noexcept
	{
		const Base::MutexLock lock{m_physicsOctreeAccess};

		m_leftPlaces.addEverywhere();
	}

	void
	Scene::wakeAroundLeftPlaces () const noexcept
	{
		for ( const auto & place : m_leftPlaces.places() )
		{
			const Vector< 3, float > margin{SoftStepSolver::SpeculativeMargin, SoftStepSolver::SpeculativeMargin, SoftStepSolver::SpeculativeMargin};

			const auto sleepers = candidatesWithin(*m_physicsOctree, {place.bounds.maximum() + margin, place.bounds.minimum() - margin}, [this, &place] (const AbstractEntity & entity) noexcept {
				/* What never touched it is not concerned: the characters and the dead, two bodies that are joined. */
				return isSleepingBody(entity) &&
					!(place.isCharacter && entity.isPassedByCharacters()) &&
					!(place.isPassedByCharacters && entity.hasCharacterController()) &&
					!m_physicsJoints.keepsApart(place.creationNumber, entity.creationNumber());
			});

			for ( const auto & sleeper : sleepers )
			{
				if ( LeftPlaces::isTouched(place, *sleeper.entity->collisionModel(), sleeper.frame, sleeper.bounds) )
				{
					sleeper.entity->wakeBody();
				}
			}
		}
	}

	bool
	Scene::setBoundaryContactProperties (const ContactProperties & contact) noexcept
	{
		if ( !contact.isValid() )
		{
			TraceWarning{ClassId} << "The boundary contact needs a finite friction >= 0, a restitution in [0, 1] and a finite rolling resistance >= 0 (refused) !";

			return false;
		}

		m_boundaryContact = contact;

		return true;
	}

	ContactProperties
	Scene::groundContactProperties () const noexcept
	{
		/* NOTE: Nothing of a renderable is read before its publication: a pool worker may still be building the ground. */
		if ( m_groundLevelRenderable == nullptr || !m_groundLevelRenderable->isReadyForInstantiation() || m_groundLevelRenderable->layerCount() == 0 )
		{
			return DefaultStaticWorldContact;
		}

		const auto * material = m_groundLevelRenderable->material(0);

		/* A material still loading is written by its loader: read only once it is loaded. */
		if ( material == nullptr || !material->isLoaded() )
		{
			return DefaultStaticWorldContact;
		}

		return material->physicalMaterial().contactOr(DefaultStaticWorldContact);
	}

	void
	Scene::accumulateBoundaryCorrection (const std::shared_ptr< AbstractEntity > & entity, Vector< 3, float > & positionCorrection, Vector< 3, float > & dominantNormal, float & maxPenetration) const noexcept
	{
		/* No collision model means no boundary correction. */
		if ( !entity->hasCollisionModel() )
		{
			return;
		}

		const auto * model = entity->collisionModel();
		const auto worldCoords = entity->getWorldCoordinates();
		const auto position = worldCoords.position();

		/* Helper lambda to accumulate a single boundary collision. */
		auto accumulateCollision = [&positionCorrection, &dominantNormal, &maxPenetration] (const Vector< 3, float > & normal, float penetration) {
			/* Accumulate position correction (move opposite to normal). */
			positionCorrection -= normal * penetration;

			/* Track dominant collision for velocity bounce. */
			if ( penetration > maxPenetration )
			{
				maxPenetration = penetration;
				dominantNormal = normal;
			}
		};

		switch ( model->modelType() )
		{
			case CollisionModelType::Point :
			{
				if ( position[X] > m_boundary )
				{
					accumulateCollision({1.0F, 0.0F, 0.0F}, position[X] - m_boundary);
				}
				else if ( position[X] < -m_boundary )
				{
					accumulateCollision({-1.0F, 0.0F, 0.0F}, -m_boundary - position[X]);
				}

				if ( position[Y] > m_boundary )
				{
					accumulateCollision({0.0F, 1.0F, 0.0F}, position[Y] - m_boundary);
				}
				else if ( position[Y] < -m_boundary )
				{
					accumulateCollision({0.0F, -1.0F, 0.0F}, -m_boundary - position[Y]);
				}

				if ( position[Z] > m_boundary )
				{
					accumulateCollision({0.0F, 0.0F, 1.0F}, position[Z] - m_boundary);
				}
				else if ( position[Z] < -m_boundary )
				{
					accumulateCollision({0.0F, 0.0F, -1.0F}, -m_boundary - position[Z]);
				}
			}
				break;

			case CollisionModelType::Sphere :
			{
				const auto aabb = model->getAABB(worldCoords);
				const auto radius = aabb.width() * 0.5F;

				if ( position[X] + radius > m_boundary )
				{
					accumulateCollision({1.0F, 0.0F, 0.0F}, (position[X] + radius) - m_boundary);
				}
				else if ( position[X] - radius < -m_boundary )
				{
					accumulateCollision({-1.0F, 0.0F, 0.0F}, -m_boundary - (position[X] - radius));
				}

				if ( position[Y] + radius > m_boundary )
				{
					accumulateCollision({0.0F, 1.0F, 0.0F}, (position[Y] + radius) - m_boundary);
				}
				else if ( position[Y] - radius < -m_boundary )
				{
					accumulateCollision({0.0F, -1.0F, 0.0F}, -m_boundary - (position[Y] - radius));
				}

				if ( position[Z] + radius > m_boundary )
				{
					accumulateCollision({0.0F, 0.0F, 1.0F}, (position[Z] + radius) - m_boundary);
				}
				else if ( position[Z] - radius < -m_boundary )
				{
					accumulateCollision({0.0F, 0.0F, -1.0F}, -m_boundary - (position[Z] - radius));
				}
			}
				break;

			/* A mesh is clamped by its world box, as a box (it moves only as a kinematic node). A capsule too: against an
			 * axis-aligned plane its world box touches exactly where the capsule does. */
			case CollisionModelType::TriangleMesh :
			case CollisionModelType::Box :
			case CollisionModelType::Capsule :
			{
				const auto aabb = model->getAABB(worldCoords);

				if ( aabb.maximum(X) > m_boundary )
				{
					accumulateCollision({1.0F, 0.0F, 0.0F}, aabb.maximum(X) - m_boundary);
				}
				else if ( aabb.minimum(X) < -m_boundary )
				{
					accumulateCollision({-1.0F, 0.0F, 0.0F}, -m_boundary - aabb.minimum(X));
				}

				if ( aabb.maximum(Y) > m_boundary )
				{
					accumulateCollision({0.0F, 1.0F, 0.0F}, aabb.maximum(Y) - m_boundary);
				}
				else if ( aabb.minimum(Y) < -m_boundary )
				{
					accumulateCollision({0.0F, -1.0F, 0.0F}, -m_boundary - aabb.minimum(Y));
				}

				if ( aabb.maximum(Z) > m_boundary )
				{
					accumulateCollision({0.0F, 0.0F, 1.0F}, aabb.maximum(Z) - m_boundary);
				}
				else if ( aabb.minimum(Z) < -m_boundary )
				{
					accumulateCollision({0.0F, 0.0F, -1.0F}, -m_boundary - aabb.minimum(Z));
				}
			}
				break;
		}
	}

	Vector< 3, float >
	Scene::insideBoundaries (const AbstractEntity & entity, const Vector< 3, float > & position) const noexcept
	{
		/* The box the entity would occupy at that position: its model's world box, moved by the step's displacement. */
		const auto current = entity.getWorldCoordinates().position();
		const auto * model = entity.collisionModel();
		Vector< 3, float > minimum = position;
		Vector< 3, float > maximum = position;

		if ( model != nullptr )
		{
			const auto aabb = model->getAABB(entity.getWorldCoordinates());
			const auto displacement = position - current;

			minimum = aabb.minimum() + displacement;
			maximum = aabb.maximum() + displacement;
		}

		auto corrected = position;

		for ( const auto axis : std::array{X, Y, Z} )
		{
			if ( maximum[axis] > m_boundary )
			{
				corrected[axis] -= maximum[axis] - m_boundary;
			}
			else if ( minimum[axis] < -m_boundary )
			{
				corrected[axis] += -m_boundary - minimum[axis];
			}
		}

		return corrected;
	}

	std::optional< Scene::RayHit >
	Scene::castRay (const Vector< 3, float > & origin, const Vector< 3, float > & direction, float maxDistance, const AbstractEntity * ignored) const noexcept
	{
		/* A trust boundary (a game's weapon, a console command): refused, never undefined. */
		const auto isFinite = [] (const Vector< 3, float > & vector) noexcept {
			return std::isfinite(vector[X]) && std::isfinite(vector[Y]) && std::isfinite(vector[Z]);
		};

		if ( !isFinite(origin) || !isFinite(direction) || !std::isfinite(maxDistance) || !(maxDistance > 0.0F) )
		{
			return std::nullopt;
		}

		const auto length = direction.length();

		if ( !(length > 0.0F) || !std::isfinite(length) )
		{
			return std::nullopt;
		}

		/* The step holds the octree's lock on this very thread: waiting for it here would never end. */
		if ( m_physicsStepThread.load(std::memory_order_relaxed) == std::this_thread::get_id() )
		{
			TraceError{ClassId} << "castRay() called from inside the physics step: refused (cast it from the step's events, emitted after it) !";

			return std::nullopt;
		}

		const Base::MutexLock lock{m_physicsOctreeAccess};

		const auto unit = direction / length;
		const auto reach = std::min(maxDistance, MaxRayDistance);

		/* The entities the WHOLE ray may meet, gathered once. */
		const auto candidates = m_physicsOctree != nullptr ? rayCandidates(*m_physicsOctree, rayBox(origin, origin + (unit * reach)), ignored) : std::vector< RayCandidate >{};

		return firstMet(m_groundLevel.get(), candidates, origin, unit, reach);
	}

	void
	Scene::groundUnder (std::span< const Vector< 3, float > > places, float reach, const AbstractEntity * ignored, std::span< std::optional< Base::Animation::GroundPoint< float > > > grounds) const noexcept
	{
		std::ranges::fill(grounds, std::nullopt);

		/* A trust boundary, as castRay(). */
		if ( !(reach > 0.0F) || !std::isfinite(reach) )
		{
			return;
		}

		const auto isFinite = [] (const Vector< 3, float > & place) noexcept {
			return std::isfinite(place[X]) && std::isfinite(place[Y]) && std::isfinite(place[Z]);
		};

		const auto cutReach = std::min(reach, MaxRayDistance * 0.5F);
		const Vector< 3, float > above{0.0F, cutReach, 0.0F};
		const auto count = std::min(places.size(), grounds.size());

		/* The box of every ray. */
		std::optional< Space3D::AACuboid< float > > region;

		for ( const auto & place : places.first(count) )
		{
			if ( !isFinite(place) )
			{
				continue;
			}

			const auto box = rayBox(place + above, place - above);

			if ( region.has_value() )
			{
				region->merge(box);
			}
			else
			{
				region = box;
			}
		}

		if ( !region.has_value() )
		{
			return;
		}

		if ( m_physicsStepThread.load(std::memory_order_relaxed) == std::this_thread::get_id() )
		{
			TraceError{ClassId} << "groundUnder() called from inside the physics step: refused (call it from the step's events, emitted after it) !";

			return;
		}

		const Base::MutexLock lock{m_physicsOctreeAccess};

		const auto isGround = [ignored] (const AbstractEntity & entity) noexcept {
			return &entity != ignored && !entity.hasCharacterController() && !entity.isPassedByCharacters();
		};

		const auto candidates = m_physicsOctree != nullptr ? candidatesWithin(*m_physicsOctree, *region, isGround) : std::vector< RayCandidate >{};

		for ( size_t index = 0; index < count; ++index )
		{
			if ( !isFinite(places[index]) )
			{
				continue;
			}

			if ( const auto hit = firstMet(m_groundLevel.get(), candidates, places[index] + above, {0.0F, -1.0F, 0.0F}, 2.0F * cutReach); hit.has_value() )
			{
				grounds[index] = Base::Animation::GroundPoint< float >{.position = hit->point, .normal = hit->normal};
			}
		}
	}

	void
	Scene::wallDepths (std::span< const PlacedShape > shapes, std::span< std::optional< float > > depths) const noexcept
	{
		std::ranges::fill(depths, std::nullopt);

		if ( m_physicsStepThread.load(std::memory_order_relaxed) == std::this_thread::get_id() )
		{
			TraceError{ClassId} << "wallDepths() called from inside the physics step: refused (call it from the step's events, emitted after it) !";

			return;
		}

		std::vector< WallProbe > probes;
		std::optional< Space3D::AACuboid< float > > region;

		const auto count = std::min(shapes.size(), depths.size());

		probes.reserve(count);

		for ( const auto & placed : shapes.first(count) )
		{
			const auto & probe = probes.emplace_back(placed);

			if ( !probe.isUsable() )
			{
				continue;
			}

			if ( region.has_value() )
			{
				region->merge(probe.region());
			}
			else
			{
				region = probe.region();
			}
		}

		if ( !region.has_value() )
		{
			return;
		}

		const Base::MutexLock lock{m_physicsOctreeAccess};

		const auto candidates = m_physicsOctree != nullptr ? restingCandidates(*m_physicsOctree, *region) : std::vector< RayCandidate >{};

		for ( size_t index = 0; index < probes.size(); ++index )
		{
			auto & probe = probes[index];

			if ( !probe.isUsable() )
			{
				continue;
			}

			if ( m_groundLevel != nullptr )
			{
				probe.meetGround(*m_groundLevel);
			}

			for ( const auto & candidate : candidates )
			{
				probe.meet(candidate);
			}

			depths[index] = probe.depth();
		}
	}

	size_t
	Scene::applyBlast (const Blast & blast) const noexcept
	{
		/* A trust boundary, as castRay(). */
		if ( const auto fault = blast.fault(); !fault.empty() )
		{
			TraceError{ClassId} << "A blast is refused : " << fault << " !";

			return 0;
		}

		if ( m_physicsStepThread.load(std::memory_order_relaxed) == std::this_thread::get_id() )
		{
			TraceError{ClassId} << "applyBlast() called from inside the physics step: refused (call it from the step's events, emitted after it) !";

			return 0;
		}

		std::vector< RayCandidate > candidates;

		{
			const Base::MutexLock lock{m_physicsOctreeAccess};

			if ( m_physicsOctree != nullptr )
			{
				const Vector< 3, float > reach{blast.radius, blast.radius, blast.radius};

				candidates = candidatesWithin(*m_physicsOctree, {blast.position + reach, blast.position - reach}, [] (const AbstractEntity & entity) noexcept {
					return entity.hasMovableAbility();
				});
			}
		}

		/* NOTE: Outside the lock: a body that wakes up tells it. */
		std::vector< const AbstractEntity * > fallen;
		auto count = m_ragdolls.feelBlast(blast, fallen);

		for ( const auto & candidate : candidates )
		{
			if ( std::ranges::binary_search(fallen, candidate.entity.get()) )
			{
				continue;
			}

			auto * movable = candidate.entity->getMovableTrait();

			if ( !isSolvedBody(*candidate.entity, movable) )
			{
				continue;
			}

			const auto impulse = blast.bounded(blast.impulseOn(*candidate.entity->collisionModel(), candidate.frame, movable->getWorldCenterOfMass()), movable->getBodyPhysicalProperties().mass());

			if ( impulse.lengthSquared() > 0.0F )
			{
				movable->accountSlowness(false);
				movable->applyLinearImpulse(impulse);

				++count;
			}
		}

		return count;
	}

	std::optional< Scene::Surface >
	Scene::surfaceNear (const Vector< 3, float > & point, float reach, float width) const noexcept
	{
		/* A trust boundary, as castRay(). */
		if ( !std::isfinite(point[X]) || !std::isfinite(point[Y]) || !std::isfinite(point[Z]) || !(reach > 0.0F) || !std::isfinite(reach) || !(width > 0.0F) || !std::isfinite(width) )
		{
			return std::nullopt;
		}

		if ( m_physicsStepThread.load(std::memory_order_relaxed) == std::this_thread::get_id() )
		{
			TraceError{ClassId} << "surfaceNear() called from inside the physics step: refused (call it from the step's events, emitted after it) !";

			return std::nullopt;
		}

		const Base::MutexLock lock{m_physicsOctreeAccess};

		const auto cutReach = std::min(reach, MaxRayDistance);
		/* The rays of the corners go the farthest, and the points around the foot stand one width away from it. */
		const auto half = (cutReach * 1.1F) + (2.0F * width);
		const Vector< 3, float > reachOfBox{half, half, half};
		const auto candidates = m_physicsOctree != nullptr ? restingCandidates(*m_physicsOctree, Space3D::AACuboid< float >{point + reachOfBox, point - reachOfBox}) : std::vector< RayCandidate >{};

		return SurfaceSearch{m_groundLevel.get(), candidates, cutReach, point, width}.nearest();
	}
}
