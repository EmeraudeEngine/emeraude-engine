/*
 * src/Physics/SoftStepSolver.hpp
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

/* STL inclusions. */
#include <array>
#include <compare>
#include <cstdint>
#include <limits>
#include <map>
#include <vector>

/* Project configuration. */
#include "emeraude_export.hpp"

/* Local inclusions for usages. */
#include "Math/Matrix.hpp"
#include "Math/PiecewiseLinear.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"
#include "StaticVector.hpp"

namespace EmEn::Physics
{
	class MovableTrait;

	namespace Joint
	{
		class Abstract;
	}

	/**
	 * @brief The contact solver of the physics step: Box2D v3's "soft step" in 3D (physics overhaul P2).
	 * @note Per step: the contacts are prepared once (anchors, masses, pre-solve normal speed, warm start from the
	 * persistent cache); then, for each sub-step: integrate the velocities (gravity), warm start, solve with the soft
	 * bias, integrate the positions, relax (solve without bias); after the sub-steps the restitution is applied once,
	 * from the pre-solve speed, and the accumulated impulses are stored back into the cache by feature id.
	 * The soft contact (a spring of contactHertz, damping ratio contactDampingRatio, pushout capped by
	 * maxPushoutVelocity) replaces the Baumgarte bias and the former position pass; a separated point within the
	 * speculative margin is solved too (its bias lets the bodies close the gap, never more).
	 * @note Determinism: the caller hands the bodies and the manifolds in a stable order (creation numbers); nothing in
	 * the solve depends on addresses or on unordered containers' iteration order.
	 * @note References: E. Catto, "Solver2D" (2024) and Box2D v3 `contact_solver.c`, `solver.c` (MIT) — the algorithm is
	 * followed, no code is copied; E. Catto, "Iterative Dynamics with Temporal Coherence" (GDC 2005) for warm starting.
	 */
	class EMEN_API SoftStepSolver final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"SoftStepSolver"};

			/** @brief The sub-steps per physics step (Box2D v3's default). */
			static constexpr uint32_t SubStepCount{4};

			/** @brief The soft contact's stiffness, capped to a quarter of the sub-step rate (Box2D v3: 30 Hz). */
			static constexpr float ContactHertz{30.0F};

			/** @brief The soft contact's damping ratio (Box2D v3: 10, heavily damped). */
			static constexpr float ContactDampingRatio{10.0F};

			/** @brief The stiffness of the joints, capped as the contacts' (Box2D v3: twice the contacts'). */
			static constexpr float JointHertz{60.0F};

			/** @brief The damping ratio of the joints (Box2D v3: 2). */
			static constexpr float JointDampingRatio{2.0F};

			/** @brief The fastest a penetration is pushed out (m/s). */
			static constexpr float MaxPushoutVelocity{3.0F};

			/** @brief The restitution passes: one sequential pass favours the first point of a manifold (a box dropped
			 * flat tipped 5°, measured 2026-10-01); a few passes converge on the simultaneous answer. */
			static constexpr uint32_t RestitutionIterations{4};

			/** @brief Under this approach speed (m/s) a contact does not bounce. */
			static constexpr float RestitutionThreshold{1.0F};

			/** @brief The speculative margin (m): a contact is created (and solved) up to this gap. */
			static constexpr float SpeculativeMargin{0.02F};

			/**
			 * @brief The cosine of the angle (5°) under which the manifolds of one body with one surface are ONE contact
			 * (Base mergeSurfaceContacts()), and under which a merged manifold finds its previous step's (owner,
			 * 2026-12-18: Jolt's and PhysX's value).
			 */
			static constexpr float GroupNormalCosine{0.9961947F};

			/**
			 * @brief A body as the solver sees it. Index 0 of the body list is the static world (ground, static entities).
			 */
			struct Body final
			{
				/** The trait to write back to; nullptr for the static world and the kinematic bodies. */
				MovableTrait * movable{nullptr};
				/** The world position of the CENTRE OF MASS (the point the body turns about). */
				Base::Math::Vector< 3, float > position;
				/** The world offset of the centre of mass from the node's origin (the solver ignores it; the scene's
				 * write-back moves the origin by deltaPosition + centerOffset − deltaRotation · centerOffset). */
				Base::Math::Vector< 3, float > centerOffset;
				Base::Math::Quaternion< float > orientation;
				Base::Math::Vector< 3, float > linearVelocity;
				Base::Math::Vector< 3, float > angularVelocity;
				/** The world inverse inertia (fixed over the step; zero when the rotation physics is off). */
				Base::Math::Matrix< 3, float > inverseInertia{std::array< float, 9 >{}};
				/** The accumulated translation of the step. */
				Base::Math::Vector< 3, float > deltaPosition;
				/** The accumulated rotation of the step (world, applied on the left). */
				Base::Math::Quaternion< float > deltaRotation;
				float inverseMass{0.0F};
				/** The radius a rolling resistance acts with: a sphere's or a capsule's (metres, world scale), 0 for a shape
				 * that does not roll (a box, a mesh, the static world). */
				float rollingRadius{0.0F};
				/** Whether gravity applies (a dynamic body with a mass, not in free fly). */
				bool gravity{false};
				/** Whether the solver moves it (a dynamic body); a kinematic body only carries a velocity. */
				bool dynamic{false};
			};

			/** @brief One contact point of a manifold. */
			struct Point final
			{
				/** The world contact point (halfway between the surfaces), as generated. */
				Base::Math::Vector< 3, float > position;
				/** The world point each side's separation is followed by through the sub-steps: a ROUND shape's core point
				 * under the contact (NarrowPhase::roundShape(): a sphere's centre, the closest point of a capsule's
				 * segment), the contact point itself for any other side. A round surface stays at its radius from its core
				 * however the body turns: a ball's lowest point does not turn with the ball (owner, 2026-12-18). */
				Base::Math::Vector< 3, float > coreA;
				Base::Math::Vector< 3, float > coreB;
				/** The anchors from each body's position (computed by prepare): the lever arms of the impulses. */
				Base::Math::Vector< 3, float > anchorA;
				Base::Math::Vector< 3, float > anchorB;
				/** The cores from each body's position (computed by prepare): what solveContacts() turns with each body to
				 * follow the separation. Equal to the anchors on a side that is not round. */
				Base::Math::Vector< 3, float > coreAnchorA;
				Base::Math::Vector< 3, float > coreAnchorB;
				/** The velocity of B relative to A at the point before the solve (prepare): the impact events measure the
				 * approach along the pair's RESULTANT impulse with it, not along one facet's normal. */
				Base::Math::Vector< 3, float > relativeVelocityVector;
				/** The separation at the step's start (negative = penetrating). */
				float separation{0.0F};
				float adjustedSeparation{0.0F};
				float normalMass{0.0F};
				float tangentMass1{0.0F};
				float tangentMass2{0.0F};
				float normalImpulse{0.0F};
				float tangentImpulse1{0.0F};
				float tangentImpulse2{0.0F};
				float maxNormalImpulse{0.0F};
				/** The normal relative speed before the solve (negative = approaching), for the restitution. */
				float relativeVelocity{0.0F};
				/** The features that made the point, what the warm start matches from one step to the next: a generator's
				 * id, or a merged manifold's (Base mergedFeatureId(): a feature of the body alone, or one with its
				 * triangle in the high word). */
				uint64_t featureId{0};
			};

			/** @brief A contact manifold between body A and body B (normal from A to B). */
			struct Manifold final
			{
				Base::Math::Vector< 3, float > normal;
				Base::Math::Vector< 3, float > tangent1;
				Base::Math::Vector< 3, float > tangent2;
				Base::StaticVector< Point, 4 > points;
				/** The persistent key: the creation numbers of A and B, and a sub key (a wall, a triangle + 1: the deepest
				 * member's for a merged manifold). */
				uint64_t keyA{0};
				uint64_t keyB{0};
				uint64_t keySub{0};
				uint32_t bodyA{0};
				uint32_t bodyB{0};
				float friction{0.0F};
				float restitution{0.0F};
				/** The rolling resistance coefficient (ContactProperties::combine()): the torque resisting a roll is at most
				 * rollingResistance × the larger rolling radius of the two bodies × the manifold's normal load. */
				float rollingResistance{0.0F};
				/* Solver state (prepare()): the rolling constraint, along the two tangents (a roll is an angular velocity in
				 * the tangent plane; a spin about the normal is not resisted). */
				float rollingLever{0.0F};
				float rollingMass1{0.0F};
				float rollingMass2{0.0F};
				float rollingImpulse1{0.0F};
				float rollingImpulse2{0.0F};
				/** The speed (m/s, >= 0) a body of infinite mass comes along the normal with and that this contact leaves out: a
				 * character's walk towards a body. Its controller already made the move and pushed the body, with a bounded
				 * force (CharacterController); counted here it would push again, without bound. The body's own motion
				 * towards the character is stopped as by any solid. */
				float ignoredApproach{0.0F};
				/** A manifold of a body with a surface merged along one direction (Base mergeSurfaceContacts()): its warm
				 * start is the previous step's merged manifold of the same pair whose normal is within GroupNormalCosine
				 * (the best aligned), whatever triangle names it; any other manifold finds its own key. */
				bool warmStartByNormal{false};
			};

			/**
			 * @brief A vehicle's wheel (decision 15): a soft suspension along the contact normal and a tyre's longitudinal
			 * and lateral friction, solved with the contacts every sub-step; its spin is a degree of freedom of its own
			 * (an inertia about its axle). A wheel off the ground only spins (its torques, its damping, its brake).
			 * @note The accumulated impulses are per SUB-STEP and re-applied at each one (the warm start), as the contacts'.
			 */
			struct Wheel final
			{
				/** Where it touches (world), the normal from the ground towards the chassis, the rolling and the side
				 * directions in the contact plane (unit). */
				Base::Math::Vector< 3, float > contactPoint;
				Base::Math::Vector< 3, float > normal{0.0F, 1.0F, 0.0F};
				Base::Math::Vector< 3, float > forward;
				Base::Math::Vector< 3, float > side;
				/** The anchors from the bodies' centres (prepare). */
				Base::Math::Vector< 3, float > anchorChassis;
				Base::Math::Vector< 3, float > anchorGround;
				/** The tyre's friction over the slip ratio and over the slip angle (degrees). */
				const Base::Math::PiecewiseLinear< float, 16 > * longitudinalFriction{nullptr};
				const Base::Math::PiecewiseLinear< float, 16 > * lateralFriction{nullptr};
				uint32_t chassis{0};
				uint32_t ground{0};
				/** The grip the surface under the wheel gives its tyre (ContactProperties::tyreGrip): the curves' values
				 * and peaks are scaled by it (1: the curves as they are). Finite, >= 0. */
				float surfaceGrip{1.0F};
				/** The suspension's length at the step's start and its maximum (its rest: the spring pushes towards it). */
				float suspensionLength{0.0F};
				/** The length as a function of the motion: length = adjusted + n · (moved chassis point − moved ground
				 * point), the anchors' own offset taken out (prepare), as a contact's adjusted separation. */
				float adjustedSuspensionLength{0.0F};
				float suspensionMaxLength{0.0F};
				float suspensionFrequency{1.5F};
				float suspensionDamping{0.5F};
				float radius{0.3F};
				float inertia{1.0F};
				float angularDamping{0.0F};
				/** In: the spin at the step's start; out: at its end (rad / s). */
				float angularVelocity{0.0F};
				float driveTorque{0.0F};
				float brakeTorque{0.0F};
				/** The solver's: effective masses, slips (degrees for the angle), friction coefficients, impulses. */
				float suspensionMass{0.0F};
				/** Along the rolling direction: with the wheel's spin (a turning wheel), and the bodies' alone (a wheel its
				 * brake holds still). */
				float longitudinalMass{0.0F};
				float rollingMass{0.0F};
				float lateralMass{0.0F};
				/** The ground speed at the contact along the wheel's forward, at the step's start (m/s). */
				float longitudinalSpeed{0.0F};
				float slipRatio{0.0F};
				float slipAngle{0.0F};
				float longitudinalCoefficient{0.0F};
				float lateralCoefficient{0.0F};
				/** The peaks of the friction curves: the friction ellipse's axes (what the tyre gives at most). */
				float longitudinalPeak{0.0F};
				float lateralPeak{0.0F};
				float suspensionImpulse{0.0F};
				float longitudinalImpulse{0.0F};
				float lateralImpulse{0.0F};
				/** The brake's accumulated ANGULAR impulse on the wheel's spin (N·m·s): a constraint driving the spin to 0,
				 * bounded by the brake torque × the sub-step, warm-started like the tyre's impulses. */
				float brakeImpulse{0.0F};
				bool contact{false};
			};

			/**
			 * @brief What a kinematic character pushes a body with: a motor that brings a point of the body to a speed along a direction,
			 * never past it, with a bounded force (the character's own mass is infinite: nothing pushes it back).
			 * @note Solved in every sub-step, before the contacts: a friction stronger than the force holds the body still, a weaker
			 * one takes nothing from the speed, a joint or a wall keeps the last word. An impulse given once per step did neither:
			 * a heavy crate crept, a light one lost its friction's share of the speed (2027-01-02).
			 */
			struct Drive final
			{
				/** The direction of the push (world, unit). */
				Base::Math::Vector< 3, float > direction;
				/** Where it is pushed, from its centre of mass (world). */
				Base::Math::Vector< 3, float > arm;
				/** The speed asked (m/s). */
				float speed{0.0F};
				/** The largest force (N), shared by the drives of one pusher. */
				float force{0.0F};
				/** The body, and who pushes it (any number of its own). */
				uint32_t body{0};
				uint32_t pusher{0};
				/** The solver's: the effective mass, the impulse of the sub-step (applied again at the next one: its warm start). */
				float mass{0.0F};
				float impulse{0.0F};
			};

			/**
			 * @brief A joint between two bodies, or between a body and what the solver does not move (Joint::Abstract).
			 */
			struct JointLink final
			{
				/** @brief The index of the side the solver does not move: `support` stands for it. */
				static constexpr uint32_t Support{std::numeric_limits< uint32_t >::max()};

				Joint::Abstract * joint{nullptr};
				/** @brief A dynamic body, or Support. At most one of the two is Support. */
				uint32_t bodyA{Support};
				/** @brief The body that owns the joint: a dynamic one, or Support. */
				uint32_t bodyB{Support};
				/** @brief The static world, a static entity, a platform: an infinite mass, at the point of the joint, with the
				 * velocity of that point. */
				Body support{};
			};

			/**
			 * @brief Constructs a solver with an empty contact cache.
			 */
			SoftStepSolver () noexcept = default;

			/**
			 * @brief Solves one physics step: integrates the dynamic bodies and resolves the contacts.
			 * @pre bodies[0] is the static world; every manifold's bodyA / bodyB indexes the list; the manifolds are sorted
			 * by key (deterministic order).
			 * @param bodies The bodies; the dynamic ones are integrated in place (velocities, position, orientation, deltas).
			 * @param manifolds The manifolds; their impulses are written back (for the caller's events and grounded state).
			 * @param wheels The vehicles' wheels.
			 * @param joints The joints, in a deterministic order. Their beginStep() was called.
			 * @param drives What the characters push, the drives of one pusher one after the other, in a deterministic order.
			 * @param gravity A reference to the gravity acceleration (m/s²).
			 * @param deltaTime The step (s), > 0.
			 */
			void step (std::vector< Body > & bodies, std::vector< Manifold > & manifolds, std::vector< Wheel > & wheels, std::vector< JointLink > & joints, std::vector< Drive > & drives, const Base::Math::Vector< 3, float > & gravity, float deltaTime) noexcept;

			/**
			 * @brief Forgets every cached impulse (a scene change).
			 */
			void
			clearCache () noexcept
			{
				m_cache.clear();
			}

		private:

			/** @brief The impulses of one point kept between steps. */
			struct CachedPoint final
			{
				uint64_t featureId{0};
				float normalImpulse{0.0F};
				float tangentImpulse1{0.0F};
				float tangentImpulse2{0.0F};
			};

			/** @brief The impulses of one manifold kept between steps. */
			struct CachedManifold final
			{
				Base::StaticVector< CachedPoint, 4 > points;
				/** The manifold's normal, for a merged manifold's lookup by normal. */
				Base::Math::Vector< 3, float > normal;
				uint64_t lastStep{0};
				float rollingImpulse1{0.0F};
				float rollingImpulse2{0.0F};
				/** Whether it was a merged manifold (Manifold::warmStartByNormal): only those answer a lookup by normal. */
				bool warmStartByNormal{false};
			};

			/** @brief The persistent key of a manifold: ordered by pair, so the manifolds of one pair are neighbours. */
			struct CacheKey final
			{
				uint64_t keyA{0};
				uint64_t keyB{0};
				uint64_t keySub{0};

				[[nodiscard]]
				auto operator<=> (const CacheKey & other) const noexcept = default;
			};

			/**
			 * @brief Finds the impulses a manifold starts from: the cached manifold of its own key, or for a merged
			 * manifold the previous step's merged manifold of the same pair whose normal is within GroupNormalCosine
			 * (the best aligned; of two as aligned, the lower sub key).
			 * @return const CachedManifold * nullptr when there is none.
			 */
			[[nodiscard]]
			const CachedManifold * findCached (const Manifold & manifold) const noexcept;

			/**
			 * @brief Computes the anchors, the effective masses and the pre-solve speed; warm-starts from the cache.
			 */
			void prepare (const std::vector< Body > & bodies, std::vector< Manifold > & manifolds) noexcept;

			/**
			 * @brief Applies the accumulated impulses of every point (the warm start of a sub-step).
			 */
			static void warmStart (std::vector< Body > & bodies, const std::vector< Manifold > & manifolds) noexcept;

			/** @brief What one pass over the contacts runs with. */
			struct ContactPass final
			{
				/** The soft contact's bias rate (1/s), mass scale and impulse scale. */
				float biasRate{0.0F};
				float massScale{1.0F};
				float impulseScale{0.0F};
				/** 1 / the sub-step (1/s). */
				float inverseSubStep{0.0F};
				/** What the kinematic bodies have already moved of the step (s). */
				float elapsed{0.0F};
				/** True for the soft solve, false for the relax pass (no bias, rigid). */
				bool useBias{false};
			};

			/**
			 * @brief One sequential pass over every contact point: the normal constraint, then the friction.
			 * @param bodies The bodies.
			 * @param manifolds The contacts.
			 * @param pass A reference to what the pass runs with.
			 */
			static void solveContacts (std::vector< Body > & bodies, std::vector< Manifold > & manifolds, const ContactPass & pass) noexcept;

			/**
			 * @brief The wheels' anchors, effective masses, slips and friction coefficients, from the step's start.
			 */
			static void prepareWheels (const std::vector< Body > & bodies, std::vector< Wheel > & wheels) noexcept;

			/**
			 * @brief Re-applies the wheels' accumulated impulses (a sub-step's warm start).
			 */
			static void warmStartWheels (std::vector< Body > & bodies, std::vector< Wheel > & wheels) noexcept;

			/**
			 * @brief One pass over the wheels: the suspension (soft, with its own frequency), then the tyre's friction.
			 * @param subStep The sub-step (s).
			 * @param integrateSpin True once per sub-step (the main pass): the wheels' torques, damping and brake.
			 */
			static void solveWheels (std::vector< Body > & bodies, std::vector< Wheel > & wheels, float subStep, bool integrateSpin) noexcept;

			/**
			 * @brief Computes what the drives need, and starts them from nothing.
			 * @param bodies The bodies.
			 * @param drives The drives.
			 */
			static void prepareDrives (const std::vector< Body > & bodies, std::vector< Drive > & drives) noexcept;

			/**
			 * @brief Applies again the impulses of the last sub-step (the warm start).
			 * @param bodies The bodies.
			 * @param drives The drives.
			 */
			static void warmStartDrives (std::vector< Body > & bodies, const std::vector< Drive > & drives) noexcept;

			/**
			 * @brief One pass over the drives.
			 * @param bodies The bodies.
			 * @param drives The drives.
			 * @param subStep The sub-step (s).
			 */
			static void solveDrives (std::vector< Body > & bodies, std::vector< Drive > & drives, float subStep) noexcept;

			/**
			 * @brief Calls a function with each joint and its two bodies.
			 * @param bodies The bodies.
			 * @param joints The joints.
			 * @param visitor The function: (Joint::Abstract &, Body & bodyA, Body & bodyB).
			 */
			template< typename visitor_t >
			static void forEachJoint (std::vector< Body > & bodies, std::vector< JointLink > & joints, const visitor_t & visitor) noexcept;

			/**
			 * @brief Moves what the joints hold on and the solver does not move, at its own velocity.
			 * @param joints The joints.
			 * @param subStep The sub-step (s).
			 */
			static void advanceSupports (std::vector< JointLink > & joints, float subStep) noexcept;

			/**
			 * @brief Applies the restitution once, from the pre-solve normal speed.
			 */
			static void applyRestitution (std::vector< Body > & bodies, std::vector< Manifold > & manifolds) noexcept;

			/**
			 * @brief Stores the accumulated impulses by feature id and forgets the manifolds absent from this step.
			 */
			void storeImpulses (const std::vector< Manifold > & manifolds) noexcept;

			/** The impulses of the last step's manifolds. Ordered (by pair, then sub key): a lookup by normal walks one
			 * pair's entries; nothing iterates it for a result otherwise (owner, 2026-12-18). */
			std::map< CacheKey, CachedManifold > m_cache;
			uint64_t m_stepCount{0};
	};
}
