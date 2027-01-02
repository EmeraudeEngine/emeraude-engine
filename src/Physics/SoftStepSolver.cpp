/*
 * src/Physics/SoftStepSolver.cpp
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

#include "SoftStepSolver.hpp"

/* STL inclusions. */
#include <algorithm>
#include <cmath>
#include <numbers>
#include <span>
#include <utility>

/* Local inclusions. */
#include "Joint/Abstract.hpp"
#include "Math/Base.hpp"
#include "Math/Joints/Softness.hpp"
#include "Math/RigidBody.hpp"

namespace EmEn::Physics
{
	using namespace Base::Math;

	namespace
	{
		/* Under this rolling speed (m/s) the slip ratio is measured against it (a wheel spinning at a standstill). Jolt's
		 * 1 mm/s: a 0.5 m/s floor made a few mm/s of creep a tiny slip, hence a tiny grip — a braked car crept down a
		 * 6° slope at 0.24 m/s. */
		constexpr float WheelSlipSpeedFloor{1.0e-3F};

		using Vec3 = Vector< 3, float >;

		/** @brief The effective mass along a direction at a point: 1 / (mA + mB + (rA × d)·IA(rA × d) + (rB × d)·IB(rB × d)). */
		[[nodiscard]]
		float
		effectiveMass (const SoftStepSolver::Body & bodyA, const SoftStepSolver::Body & bodyB, const Vec3 & anchorA, const Vec3 & anchorB, const Vec3 & direction) noexcept
		{
			const Vec3 crossA = Vec3::crossProduct(anchorA, direction);
			const Vec3 crossB = Vec3::crossProduct(anchorB, direction);
			const float inverse = bodyA.inverseMass + bodyB.inverseMass + Vec3::dotProduct(crossA, bodyA.inverseInertia * crossA) + Vec3::dotProduct(crossB, bodyB.inverseInertia * crossB);

			return inverse > 0.0F ? 1.0F / inverse : 0.0F;
		}

		/** @brief The effective mass of a rotation about an axis: 1 / (a·IA a + a·IB a). */
		[[nodiscard]]
		float
		angularEffectiveMass (const SoftStepSolver::Body & bodyA, const SoftStepSolver::Body & bodyB, const Vec3 & axis) noexcept
		{
			const float inverse = Vec3::dotProduct(axis, bodyA.inverseInertia * axis) + Vec3::dotProduct(axis, bodyB.inverseInertia * axis);

			return inverse > 0.0F ? 1.0F / inverse : 0.0F;
		}

		/** @brief Applies an angular impulse L: −L to A, +L to B (only a dynamic body changes). */
		void
		applyAngularImpulse (SoftStepSolver::Body & bodyA, SoftStepSolver::Body & bodyB, const Vec3 & impulse) noexcept
		{
			if ( bodyA.dynamic )
			{
				bodyA.angularVelocity -= bodyA.inverseInertia * impulse;
			}

			if ( bodyB.dynamic )
			{
				bodyB.angularVelocity += bodyB.inverseInertia * impulse;
			}
		}

		/** @brief The velocity of B relative to A at the anchors. */
		[[nodiscard]]
		Vec3
		relativeVelocityAt (const SoftStepSolver::Body & bodyA, const SoftStepSolver::Body & bodyB, const Vec3 & anchorA, const Vec3 & anchorB) noexcept
		{
			const Vec3 velocityA = bodyA.linearVelocity + Vec3::crossProduct(bodyA.angularVelocity, anchorA);
			const Vec3 velocityB = bodyB.linearVelocity + Vec3::crossProduct(bodyB.angularVelocity, anchorB);

			return velocityB - velocityA;
		}

		/** @brief Applies an impulse P at the anchors: −P to A, +P to B (only a dynamic body changes). */
		void
		applyImpulse (SoftStepSolver::Body & bodyA, SoftStepSolver::Body & bodyB, const Vec3 & anchorA, const Vec3 & anchorB, const Vec3 & impulse) noexcept
		{
			if ( bodyA.dynamic )
			{
				bodyA.linearVelocity -= impulse * bodyA.inverseMass;
				bodyA.angularVelocity -= bodyA.inverseInertia * Vec3::crossProduct(anchorA, impulse);
			}

			if ( bodyB.dynamic )
			{
				bodyB.linearVelocity += impulse * bodyB.inverseMass;
				bodyB.angularVelocity += bodyB.inverseInertia * Vec3::crossProduct(anchorB, impulse);
			}
		}

		/** @brief Applies an impulse to one body, at an anchor (only a dynamic body changes). */
		void
		pushBody (SoftStepSolver::Body & body, const Vec3 & anchor, const Vec3 & impulse) noexcept
		{
			if ( body.dynamic )
			{
				body.linearVelocity += impulse * body.inverseMass;
				body.angularVelocity += body.inverseInertia * Vec3::crossProduct(anchor, impulse);
			}
		}

		/** @brief Two unit tangents completing a unit normal (a stable, deterministic basis). */
		void
		tangentBasis (const Vec3 & normal, Vec3 & tangent1, Vec3 & tangent2) noexcept
		{
			/* A world axis little aligned with the normal seeds the basis (one component is always under 1/√3). */
			Vec3 seed{0.0F, 0.0F, 1.0F};

			if ( std::abs(normal[X]) < std::numbers::inv_sqrt3_v< float > )
			{
				seed = Vec3{1.0F, 0.0F, 0.0F};
			}
			else if ( std::abs(normal[Y]) < std::numbers::inv_sqrt3_v< float > )
			{
				seed = Vec3{0.0F, 1.0F, 0.0F};
			}

			tangent1 = Vec3::crossProduct(normal, seed).normalized();
			tangent2 = Vec3::crossProduct(normal, tangent1);
		}
	}

	const SoftStepSolver::CachedManifold *
	SoftStepSolver::findCached (const Manifold & manifold) const noexcept
	{
		if ( !manifold.warmStartByNormal )
		{
			const auto found = m_cache.find({manifold.keyA, manifold.keyB, manifold.keySub});

			return found != m_cache.end() ? &found->second : nullptr;
		}

		/* The pair's entries are neighbours in the ordered cache. */
		const CachedManifold * best = nullptr;
		float bestCosine = GroupNormalCosine;

		for ( auto entry = m_cache.lower_bound({manifold.keyA, manifold.keyB, 0}); entry != m_cache.end() && entry->first.keyA == manifold.keyA && entry->first.keyB == manifold.keyB; ++entry )
		{
			if ( !entry->second.warmStartByNormal )
			{
				continue;
			}

			const float cosine = Vec3::dotProduct(entry->second.normal, manifold.normal);

			if ( cosine >= GroupNormalCosine && (best == nullptr || cosine > bestCosine) )
			{
				best = &entry->second;
				bestCosine = cosine;
			}
		}

		return best;
	}

	void
	SoftStepSolver::prepare (const std::vector< Body > & bodies, std::vector< Manifold > & manifolds) noexcept
	{
		for ( auto & manifold : manifolds )
		{
			const auto & bodyA = bodies[manifold.bodyA];
			const auto & bodyB = bodies[manifold.bodyB];

			tangentBasis(manifold.normal, manifold.tangent1, manifold.tangent2);

			const CachedManifold * cached = this->findCached(manifold);

			/* The rolling resistance (Box2D v3's, in 3D): only when a rolling shape takes part. */
			manifold.rollingLever = manifold.rollingResistance * std::max(bodyA.rollingRadius, bodyB.rollingRadius);
			manifold.rollingMass1 = 0.0F;
			manifold.rollingMass2 = 0.0F;
			manifold.rollingImpulse1 = 0.0F;
			manifold.rollingImpulse2 = 0.0F;

			if ( manifold.rollingLever > 0.0F )
			{
				manifold.rollingMass1 = angularEffectiveMass(bodyA, bodyB, manifold.tangent1);
				manifold.rollingMass2 = angularEffectiveMass(bodyA, bodyB, manifold.tangent2);

				if ( cached != nullptr )
				{
					manifold.rollingImpulse1 = cached->rollingImpulse1;
					manifold.rollingImpulse2 = cached->rollingImpulse2;
				}
			}

			for ( auto & point : manifold.points )
			{
				point.anchorA = point.position - bodyA.position;
				point.anchorB = point.position - bodyB.position;
				point.coreAnchorA = point.coreA - bodyA.position;
				point.coreAnchorB = point.coreB - bodyB.position;
				/* The separation as a function of the motion, followed by the cores: s = adjusted + n · ((cB + dB) − (cA + dA)). */
				point.adjustedSeparation = point.separation - Vec3::dotProduct(manifold.normal, point.coreAnchorB - point.coreAnchorA);
				point.normalMass = effectiveMass(bodyA, bodyB, point.anchorA, point.anchorB, manifold.normal);
				point.tangentMass1 = effectiveMass(bodyA, bodyB, point.anchorA, point.anchorB, manifold.tangent1);
				point.tangentMass2 = effectiveMass(bodyA, bodyB, point.anchorA, point.anchorB, manifold.tangent2);
				point.relativeVelocityVector = relativeVelocityAt(bodyA, bodyB, point.anchorA, point.anchorB);
				point.relativeVelocity = Vec3::dotProduct(manifold.normal, point.relativeVelocityVector) + manifold.ignoredApproach;
				point.normalImpulse = 0.0F;
				point.tangentImpulse1 = 0.0F;
				point.tangentImpulse2 = 0.0F;
				point.maxNormalImpulse = 0.0F;

				/* Warm start: the impulses this feature carried at the last step. */
				if ( cached != nullptr )
				{
					for ( const auto & previous : cached->points )
					{
						if ( previous.featureId == point.featureId )
						{
							point.normalImpulse = previous.normalImpulse;
							point.tangentImpulse1 = previous.tangentImpulse1;
							point.tangentImpulse2 = previous.tangentImpulse2;

							break;
						}
					}
				}
			}
		}
	}

	void
	SoftStepSolver::warmStart (std::vector< Body > & bodies, const std::vector< Manifold > & manifolds) noexcept
	{
		for ( const auto & manifold : manifolds )
		{
			auto & bodyA = bodies[manifold.bodyA];
			auto & bodyB = bodies[manifold.bodyB];

			for ( const auto & point : manifold.points )
			{
				const Vec3 impulse = (manifold.normal * point.normalImpulse) + (manifold.tangent1 * point.tangentImpulse1) + (manifold.tangent2 * point.tangentImpulse2);

				applyImpulse(bodyA, bodyB, point.anchorA, point.anchorB, impulse);
			}

			if ( manifold.rollingLever > 0.0F )
			{
				applyAngularImpulse(bodyA, bodyB, (manifold.tangent1 * manifold.rollingImpulse1) + (manifold.tangent2 * manifold.rollingImpulse2));
			}
		}
	}

	void
	SoftStepSolver::solveContacts (std::vector< Body > & bodies, std::vector< Manifold > & manifolds, const ContactPass & pass) noexcept
	{
		/* ⚠️ Both passes walk FORWARD. A symmetric sweep (the relax pass backward) was measured on 2026-10-01: it broke
		 * the coherence of the soft solve and the relax — the bench's stack toppled again (its top box at 17°), a box
		 * dropped flat tipped 10.5° instead of 5°. The 5° left is P2's axis-aligned envelope: nothing turns a tilted body
		 * back while its collision shape does not turn with it (P3). */
		const auto solvePoint = [&bodies, &pass] (Manifold & manifold, Point & point) {
			auto & bodyA = bodies[manifold.bodyA];
			auto & bodyB = bodies[manifold.bodyB];

			{
				/* The current separation from the step's motion so far, followed by each side's core (Point::coreA): a
				 * box's corner turns with the box, a ball's lowest point does not turn with the ball. */
				const Vec3 movedA = bodyA.deltaPosition + bodyA.deltaRotation.rotatedVector(point.coreAnchorA);
				const Vec3 movedB = bodyB.deltaPosition + bodyB.deltaRotation.rotatedVector(point.coreAnchorB);
				const float separation = point.adjustedSeparation + Vec3::dotProduct(manifold.normal, movedB - movedA) + (manifold.ignoredApproach * pass.elapsed);

				float bias = 0.0F;
				float pointMassScale = 1.0F;
				float pointImpulseScale = 0.0F;

				if ( separation > 0.0F )
				{
					/* Speculative: allow the gap to close within this sub-step, never more. */
					bias = separation * pass.inverseSubStep;
				}
				else if ( pass.useBias )
				{
					bias = std::max(pass.biasRate * separation, -MaxPushoutVelocity);
					pointMassScale = pass.massScale;
					pointImpulseScale = pass.impulseScale;
				}

				/* The normal constraint. */
				const float normalSpeed = Vec3::dotProduct(manifold.normal, relativeVelocityAt(bodyA, bodyB, point.anchorA, point.anchorB)) + manifold.ignoredApproach;
				const float normalDelta = (-point.normalMass * pointMassScale * (normalSpeed + bias)) - (pointImpulseScale * point.normalImpulse);
				const float normalImpulse = std::max(point.normalImpulse + normalDelta, 0.0F);
				const float appliedNormal = normalImpulse - point.normalImpulse;

				point.normalImpulse = normalImpulse;
				point.maxNormalImpulse = std::max(point.maxNormalImpulse, appliedNormal);

				applyImpulse(bodyA, bodyB, point.anchorA, point.anchorB, manifold.normal * appliedNormal);

				/* The friction: both tangents together, clamped to the Coulomb disc of radius μ · normal impulse. */
				const Vec3 slip = relativeVelocityAt(bodyA, bodyB, point.anchorA, point.anchorB);
				float tangent1 = point.tangentImpulse1 - (point.tangentMass1 * Vec3::dotProduct(manifold.tangent1, slip));
				float tangent2 = point.tangentImpulse2 - (point.tangentMass2 * Vec3::dotProduct(manifold.tangent2, slip));
				const float maxFriction = manifold.friction * point.normalImpulse;
				const float lengthSquared = (tangent1 * tangent1) + (tangent2 * tangent2);

				if ( lengthSquared > maxFriction * maxFriction )
				{
					const float scale = lengthSquared > 0.0F ? maxFriction / std::sqrt(lengthSquared) : 0.0F;

					tangent1 *= scale;
					tangent2 *= scale;
				}

				const Vec3 frictionImpulse = (manifold.tangent1 * (tangent1 - point.tangentImpulse1)) + (manifold.tangent2 * (tangent2 - point.tangentImpulse2));

				point.tangentImpulse1 = tangent1;
				point.tangentImpulse2 = tangent2;

				applyImpulse(bodyA, bodyB, point.anchorA, point.anchorB, frictionImpulse);
			}
		};

		/* The rolling resistance, once the manifold's points are solved (Box2D v3's b2SolveContact order): the relative
		 * angular velocity in the tangent plane driven to 0, the angular impulse bounded by a disc of radius
		 * rollingResistance × rolling radius × the normal load (a torque μr · r · N over the sub-step). */
		const auto solveRolling = [&bodies] (Manifold & manifold) {
			auto & bodyA = bodies[manifold.bodyA];
			auto & bodyB = bodies[manifold.bodyB];
			float normalLoad = 0.0F;

			for ( const auto & point : manifold.points )
			{
				normalLoad += point.normalImpulse;
			}

			const Vec3 spin = bodyB.angularVelocity - bodyA.angularVelocity;
			float rolling1 = manifold.rollingImpulse1 - (manifold.rollingMass1 * Vec3::dotProduct(manifold.tangent1, spin));
			float rolling2 = manifold.rollingImpulse2 - (manifold.rollingMass2 * Vec3::dotProduct(manifold.tangent2, spin));
			const float maxRolling = manifold.rollingLever * normalLoad;
			const float lengthSquared = (rolling1 * rolling1) + (rolling2 * rolling2);

			if ( lengthSquared > maxRolling * maxRolling )
			{
				const float scale = lengthSquared > 0.0F ? maxRolling / std::sqrt(lengthSquared) : 0.0F;

				rolling1 *= scale;
				rolling2 *= scale;
			}

			applyAngularImpulse(bodyA, bodyB, (manifold.tangent1 * (rolling1 - manifold.rollingImpulse1)) + (manifold.tangent2 * (rolling2 - manifold.rollingImpulse2)));

			manifold.rollingImpulse1 = rolling1;
			manifold.rollingImpulse2 = rolling2;
		};

		for ( auto & manifold : manifolds )
		{
			for ( auto & point : manifold.points )
			{
				solvePoint(manifold, point);
			}

			if ( manifold.rollingLever > 0.0F )
			{
				solveRolling(manifold);
			}
		}
	}

	void
	SoftStepSolver::prepareWheels (const std::vector< Body > & bodies, std::vector< Wheel > & wheels) noexcept
	{
		for ( auto & wheel : wheels )
		{
			wheel.suspensionImpulse = 0.0F;
			wheel.longitudinalImpulse = 0.0F;
			wheel.lateralImpulse = 0.0F;
			wheel.brakeImpulse = 0.0F;

			if ( !wheel.contact )
			{
				continue;
			}

			const auto & ground = bodies[wheel.ground];
			const auto & chassis = bodies[wheel.chassis];

			wheel.anchorGround = wheel.contactPoint - ground.position;
			wheel.anchorChassis = wheel.contactPoint - chassis.position;
			wheel.adjustedSuspensionLength = wheel.suspensionLength - Vec3::dotProduct(wheel.normal, wheel.anchorChassis - wheel.anchorGround);
			wheel.suspensionMass = effectiveMass(ground, chassis, wheel.anchorGround, wheel.anchorChassis, wheel.normal);
			wheel.lateralMass = effectiveMass(ground, chassis, wheel.anchorGround, wheel.anchorChassis, wheel.side);

			/* The rolling direction couples the bodies and the wheel's spin: 1 / (1 / m + r² / I). */
			const auto rolling = effectiveMass(ground, chassis, wheel.anchorGround, wheel.anchorChassis, wheel.forward);
			const auto inverse = (rolling > 0.0F ? 1.0F / rolling : 0.0F) + (wheel.radius * wheel.radius / wheel.inertia);

			wheel.longitudinalMass = inverse > 0.0F ? 1.0F / inverse : 0.0F;
			wheel.rollingMass = rolling;

			/* The slips, from the step's start (the chassis' point relative to the ground's). */
			const Vec3 velocity = relativeVelocityAt(ground, chassis, wheel.anchorGround, wheel.anchorChassis);
			const auto longitudinal = Vec3::dotProduct(velocity, wheel.forward);
			const auto lateral = Vec3::dotProduct(velocity, wheel.side);

			wheel.longitudinalSpeed = longitudinal;
			wheel.slipRatio = ((wheel.angularVelocity * wheel.radius) - longitudinal) / std::max(std::abs(longitudinal), WheelSlipSpeedFloor);
			wheel.slipAngle = std::abs(longitudinal) > 0.0F || std::abs(lateral) > 0.0F ? arcTangent2(std::abs(lateral), std::abs(longitudinal)) * (180.0F / std::numbers::pi_v< float >) : 0.0F;
			/* The tyre's curves scaled by the surface's grip (ContactProperties::tyreGrip; × 1 is exact: a surface that
			 * declares none changes nothing). */
			wheel.longitudinalCoefficient = wheel.longitudinalFriction != nullptr ? std::max(0.0F, wheel.longitudinalFriction->value(std::abs(wheel.slipRatio))) * wheel.surfaceGrip : 0.0F;
			wheel.lateralCoefficient = wheel.lateralFriction != nullptr ? std::max(0.0F, wheel.lateralFriction->value(wheel.slipAngle)) * wheel.surfaceGrip : 0.0F;
			wheel.longitudinalPeak = 0.0F;
			wheel.lateralPeak = 0.0F;

			if ( wheel.longitudinalFriction != nullptr )
			{
				for ( const auto & [slip, friction] : wheel.longitudinalFriction->points() )
				{
					wheel.longitudinalPeak = std::max(wheel.longitudinalPeak, friction);
				}
			}

			if ( wheel.lateralFriction != nullptr )
			{
				for ( const auto & [slip, friction] : wheel.lateralFriction->points() )
				{
					wheel.lateralPeak = std::max(wheel.lateralPeak, friction);
				}
			}

			wheel.longitudinalPeak *= wheel.surfaceGrip;
			wheel.lateralPeak *= wheel.surfaceGrip;
		}
	}

	void
	SoftStepSolver::warmStartWheels (std::vector< Body > & bodies, std::vector< Wheel > & wheels) noexcept
	{
		for ( auto & wheel : wheels )
		{
			/* The brake's accumulated impulse on the spin, in the air too. */
			wheel.angularVelocity += wheel.brakeImpulse / wheel.inertia;

			if ( !wheel.contact )
			{
				continue;
			}

			auto & ground = bodies[wheel.ground];
			auto & chassis = bodies[wheel.chassis];
			const Vec3 impulse = (wheel.normal * wheel.suspensionImpulse) + (wheel.forward * wheel.longitudinalImpulse) + (wheel.side * wheel.lateralImpulse);

			applyImpulse(ground, chassis, wheel.anchorGround, wheel.anchorChassis, impulse);

			wheel.angularVelocity -= wheel.longitudinalImpulse * wheel.radius / wheel.inertia;
		}
	}

	void
	SoftStepSolver::solveWheels (std::vector< Body > & bodies, std::vector< Wheel > & wheels, float subStep, bool integrateSpin) noexcept
	{
		/* The brake: a constraint driving the wheel's spin to 0, its accumulated angular impulse bounded by the brake
		 * torque × the sub-step (Box2D's wheel joint motor at speed 0, its maximum torque the brake), warm-started.
		 * A wheel on the ground is first solved HELD still by its brake (the bodies alone along the rolling direction —
		 * a light wheel solved against a heavy chassis by sequential impulses let a parked car creep): kept only when
		 * the brake can give the angular impulse that holds it, the road's included (β' = β − I·ω + Δλ·r, |β'| ≤ T·h).
		 * Otherwise the wheel turns: the tyre with its spin taking part, then this constraint — a brake weaker than the
		 * road's torque lets it roll, so a skidding wheel rolls again once the brake drops under the tyre's sliding torque.
		 * ⚠️ Until 2026-10-31 the lock test was the wheel's own spin alone (T > |ω| · I / h): once stopped (ω = 0, that
		 * threshold 0), any brake locked it again every sub-step, and a wheel never rolled again while the pedal was
		 * pressed (no anti-lock brakes possible). */
		const auto solveBrake = [subStep] (Wheel & wheel) {
			if ( !(wheel.brakeTorque > 0.0F) )
			{
				return;
			}

			const auto maximum = wheel.brakeTorque * subStep;
			const auto previous = wheel.brakeImpulse;

			wheel.brakeImpulse = std::clamp(previous - (wheel.inertia * wheel.angularVelocity), -maximum, maximum);
			wheel.angularVelocity += (wheel.brakeImpulse - previous) / wheel.inertia;
		};

		for ( auto & wheel : wheels )
		{
			/* The spin: its drive torque and its damping (the brake is a constraint, below). */
			if ( integrateSpin )
			{
				wheel.angularVelocity += wheel.driveTorque / wheel.inertia * subStep;
				wheel.angularVelocity /= 1.0F + (wheel.angularDamping * subStep);
			}

			if ( !wheel.contact )
			{
				solveBrake(wheel);

				continue;
			}

			auto & ground = bodies[wheel.ground];
			auto & chassis = bodies[wheel.chassis];

			/* The suspension: a soft spring towards its rest (its maximum length), pushing only (Box2D's soft step with
			 * the wheel's own frequency and damping ratio — both passes, as Box2D's wheel joint spring). */
			{
				const Vec3 movedGround = ground.deltaPosition + ground.deltaRotation.rotatedVector(wheel.anchorGround);
				const Vec3 movedChassis = chassis.deltaPosition + chassis.deltaRotation.rotatedVector(wheel.anchorChassis);
				const auto length = wheel.adjustedSuspensionLength + Vec3::dotProduct(wheel.normal, movedChassis - movedGround);
				const auto compression = length - wheel.suspensionMaxLength;
				const auto omega = 2.0F * std::numbers::pi_v< float > * wheel.suspensionFrequency;
				const auto a1 = (2.0F * wheel.suspensionDamping) + (subStep * omega);
				const auto a2 = subStep * omega * a1;
				const auto a3 = 1.0F / (1.0F + a2);
				const auto biasRate = a1 > 0.0F ? omega / a1 : 0.0F;
				const auto speed = Vec3::dotProduct(wheel.normal, relativeVelocityAt(ground, chassis, wheel.anchorGround, wheel.anchorChassis));
				const auto delta = (-wheel.suspensionMass * a2 * a3 * (speed + (biasRate * compression))) - (a3 * wheel.suspensionImpulse);
				const auto impulse = std::max(wheel.suspensionImpulse + delta, 0.0F);

				applyImpulse(ground, chassis, wheel.anchorGround, wheel.anchorChassis, wheel.normal * (impulse - wheel.suspensionImpulse));
				wheel.suspensionImpulse = impulse;
			}

			/* The tyre: the contact point's rolling speed to the wheel's surface speed (the impulse spins the wheel), the
			 * side speed to 0; each bounded by its coefficient × the load, both by the friction ellipse. The slips and
			 * the coefficients are taken HERE, every sub-step, for the wheel's surface speed in the case solved: a light
			 * wheel changes its slip far within a step (taken once at the step's start, a braked wheel met a low
			 * coefficient, the brake crushed it to a stop inside the step and it stayed held). */
			const Vec3 velocity = relativeVelocityAt(ground, chassis, wheel.anchorGround, wheel.anchorChassis);
			const auto contactSpeed = Vec3::dotProduct(velocity, wheel.forward);
			const auto sideSlip = Vec3::dotProduct(velocity, wheel.side);

			/* The accumulated impulses for a surface speed through a mass: its slips and coefficients, each bounded by
			 * its coefficient × the load, then the friction ellipse on the curves' PEAKS (what the tyre gives at most).
			 * ⚠️ The ellipse was on the slip-dependent bounds until 2026-10-31: at a small slip angle the lateral bound is
			 * tiny (μ 0.33 at 0.7° on Jolt's curve), the lateral impulse saturated it, and the ellipse cut the rolling
			 * friction to ~0.7 of its bound — a spinning tyre transmitted 0.82 × its load instead of 1.17, and a braked
			 * wheel was held by a brake weaker than the road. */
			const auto tyreImpulses = [&wheel, contactSpeed, sideSlip] (float mass, float surfaceSpeed) {
				wheel.slipRatio = (surfaceSpeed - contactSpeed) / std::max(std::abs(contactSpeed), WheelSlipSpeedFloor);
				wheel.slipAngle = std::abs(contactSpeed) > 0.0F || std::abs(sideSlip) > 0.0F ? arcTangent2(std::abs(sideSlip), std::abs(contactSpeed)) * (180.0F / std::numbers::pi_v< float >) : 0.0F;
				wheel.longitudinalCoefficient = wheel.longitudinalFriction != nullptr ? std::max(0.0F, wheel.longitudinalFriction->value(std::abs(wheel.slipRatio))) * wheel.surfaceGrip : 0.0F;
				wheel.lateralCoefficient = wheel.lateralFriction != nullptr ? std::max(0.0F, wheel.lateralFriction->value(wheel.slipAngle)) * wheel.surfaceGrip : 0.0F;

				const auto maxLongitudinal = wheel.longitudinalCoefficient * wheel.suspensionImpulse;
				const auto maxLateral = wheel.lateralCoefficient * wheel.suspensionImpulse;
				auto longitudinal = std::clamp(wheel.longitudinalImpulse - (mass * (contactSpeed - surfaceSpeed)), -maxLongitudinal, maxLongitudinal);
				auto lateral = std::clamp(wheel.lateralImpulse - (wheel.lateralMass * sideSlip), -maxLateral, maxLateral);
				const auto peakLongitudinal = wheel.longitudinalPeak * wheel.suspensionImpulse;
				const auto peakLateral = wheel.lateralPeak * wheel.suspensionImpulse;

				if ( peakLongitudinal > 0.0F && peakLateral > 0.0F )
				{
					const auto ellipse = ((longitudinal / peakLongitudinal) * (longitudinal / peakLongitudinal)) + ((lateral / peakLateral) * (lateral / peakLateral));

					if ( ellipse > 1.0F )
					{
						const auto scale = 1.0F / std::sqrt(ellipse);

						longitudinal *= scale;
						lateral *= scale;
					}
				}

				return std::pair{longitudinal, lateral};
			};

			/* Held still by its brake: the slip of the contact against a wheel that does not turn. */
			if ( wheel.brakeTorque > 0.0F )
			{
				const auto [longitudinal, lateral] = tyreImpulses(wheel.rollingMass, 0.0F);
				const auto appliedLongitudinal = longitudinal - wheel.longitudinalImpulse;
				const auto holding = wheel.brakeImpulse - (wheel.inertia * wheel.angularVelocity) + (appliedLongitudinal * wheel.radius);

				if ( std::abs(holding) <= wheel.brakeTorque * subStep )
				{
					applyImpulse(ground, chassis, wheel.anchorGround, wheel.anchorChassis, (wheel.forward * appliedLongitudinal) + (wheel.side * (lateral - wheel.lateralImpulse)));

					wheel.angularVelocity = 0.0F;
					wheel.brakeImpulse = holding;
					wheel.longitudinalImpulse = longitudinal;
					wheel.lateralImpulse = lateral;

					continue;
				}
			}

			/* Turning: its spin takes part, then the brake. */
			{
				const auto [longitudinal, lateral] = tyreImpulses(wheel.longitudinalMass, wheel.angularVelocity * wheel.radius);
				const auto appliedLongitudinal = longitudinal - wheel.longitudinalImpulse;

				applyImpulse(ground, chassis, wheel.anchorGround, wheel.anchorChassis, (wheel.forward * appliedLongitudinal) + (wheel.side * (lateral - wheel.lateralImpulse)));

				wheel.angularVelocity -= appliedLongitudinal * wheel.radius / wheel.inertia;
				wheel.longitudinalImpulse = longitudinal;
				wheel.lateralImpulse = lateral;
			}

			solveBrake(wheel);
		}
	}

	void
	SoftStepSolver::prepareDrives (const std::vector< Body > & bodies, std::vector< Drive > & drives) noexcept
	{
		for ( auto & drive : drives )
		{
			const auto & body = bodies[drive.body];
			const Vec3 moment = Vec3::crossProduct(drive.arm, drive.direction);
			const float inverse = body.dynamic ? body.inverseMass + Vec3::dotProduct(moment, body.inverseInertia * moment) : 0.0F;

			drive.mass = inverse > 0.0F ? 1.0F / inverse : 0.0F;
			drive.impulse = 0.0F;
		}
	}

	void
	SoftStepSolver::warmStartDrives (std::vector< Body > & bodies, const std::vector< Drive > & drives) noexcept
	{
		for ( const auto & drive : drives )
		{
			pushBody(bodies[drive.body], drive.arm, drive.direction * drive.impulse);
		}
	}

	void
	SoftStepSolver::solveDrives (std::vector< Body > & bodies, std::vector< Drive > & drives, float subStep) noexcept
	{
		for ( auto group = drives.begin(); group != drives.end(); )
		{
			const auto groupEnd = std::find_if(group, drives.end(), [pusher = group->pusher] (const Drive & drive) {
				return drive.pusher != pusher;
			});
			/* What the pusher spends of its force over the sub-step, all its bodies together. */
			auto spent = 0.0F;

			for ( const auto & drive : std::span{group, groupEnd} )
			{
				spent += drive.impulse;
			}

			for ( auto & drive : std::span{group, groupEnd} )
			{
				auto & body = bodies[drive.body];
				const auto speed = Vec3::dotProduct(drive.direction, body.linearVelocity + Vec3::crossProduct(body.angularVelocity, drive.arm));
				const auto others = spent - drive.impulse;
				const auto impulse = std::clamp(drive.impulse + (drive.mass * (drive.speed - speed)), 0.0F, std::max(0.0F, (drive.force * subStep) - others));

				pushBody(body, drive.arm, drive.direction * (impulse - drive.impulse));
				drive.impulse = impulse;
				spent = others + impulse;
			}

			group = groupEnd;
		}
	}

	template< typename visitor_t >
	void
	SoftStepSolver::forEachJoint (std::vector< Body > & bodies, std::vector< JointLink > & joints, const visitor_t & visitor) noexcept
	{
		for ( auto & link : joints )
		{
			auto & bodyA = link.bodyA == JointLink::Support ? link.support : bodies[link.bodyA];
			auto & bodyB = link.bodyB == JointLink::Support ? link.support : bodies[link.bodyB];

			visitor(*link.joint, bodyA, bodyB);
		}
	}

	void
	SoftStepSolver::applyRestitution (std::vector< Body > & bodies, std::vector< Manifold > & manifolds) noexcept
	{
		for ( auto & manifold : manifolds )
		{
			if ( manifold.restitution <= 0.0F )
			{
				continue;
			}

			auto & bodyA = bodies[manifold.bodyA];
			auto & bodyB = bodies[manifold.bodyB];

			for ( auto & point : manifold.points )
			{
				/* Only a contact that was approaching fast enough, and that the solve actually pushed, bounces. */
				if ( point.relativeVelocity > -RestitutionThreshold || point.maxNormalImpulse <= 0.0F )
				{
					continue;
				}

				const float normalSpeed = Vec3::dotProduct(manifold.normal, relativeVelocityAt(bodyA, bodyB, point.anchorA, point.anchorB)) + manifold.ignoredApproach;
				const float delta = -point.normalMass * (normalSpeed + (manifold.restitution * point.relativeVelocity));
				const float normalImpulse = std::max(point.normalImpulse + delta, 0.0F);
				const float applied = normalImpulse - point.normalImpulse;

				point.normalImpulse = normalImpulse;
				point.maxNormalImpulse = std::max(point.maxNormalImpulse, applied);

				applyImpulse(bodyA, bodyB, point.anchorA, point.anchorB, manifold.normal * applied);
			}
		}
	}

	void
	SoftStepSolver::storeImpulses (const std::vector< Manifold > & manifolds) noexcept
	{
		for ( const auto & manifold : manifolds )
		{
			auto & cached = m_cache[{manifold.keyA, manifold.keyB, manifold.keySub}];

			cached.points.clear();
			cached.normal = manifold.normal;
			cached.lastStep = m_stepCount;
			cached.rollingImpulse1 = manifold.rollingImpulse1;
			cached.rollingImpulse2 = manifold.rollingImpulse2;
			cached.warmStartByNormal = manifold.warmStartByNormal;

			for ( const auto & point : manifold.points )
			{
				cached.points.push_back({.featureId = point.featureId, .normalImpulse = point.normalImpulse, .tangentImpulse1 = point.tangentImpulse1, .tangentImpulse2 = point.tangentImpulse2});
			}
		}

		/* Forget the pairs that did not touch at this step (erasing never changes a result: only lookups are used). */
		std::erase_if(m_cache, [this] (const auto & entry) {
			return entry.second.lastStep != m_stepCount;
		});
	}

	void
	SoftStepSolver::advanceSupports (std::vector< JointLink > & joints, float subStep) noexcept
	{
		for ( auto & link : joints )
		{
			auto & support = link.support;

			support.deltaPosition += support.linearVelocity * subStep;

			if ( support.angularVelocity.lengthSquared() > 0.0F )
			{
				support.deltaRotation = RigidBody::integrateOrientation(support.deltaRotation, support.angularVelocity, subStep);
			}
		}
	}

	void
	SoftStepSolver::step (std::vector< Body > & bodies, std::vector< Manifold > & manifolds, std::vector< Wheel > & wheels, std::vector< JointLink > & joints, std::vector< Drive > & drives, const Vec3 & gravity, float deltaTime) noexcept
	{
		if ( bodies.empty() || !(deltaTime > 0.0F) )
		{
			return;
		}

		++m_stepCount;

		const float subStep = deltaTime / static_cast< float >(SubStepCount);
		const float inverseSubStep = 1.0F / subStep;

		/* The soft contact (Box2D's b2MakeSoft): a spring of ContactHertz, capped to a quarter of the sub-step rate. */
		const float hertz = std::min(ContactHertz, 0.25F * inverseSubStep);
		const float omega = 2.0F * std::numbers::pi_v< float > * hertz;
		const float a1 = (2.0F * ContactDampingRatio) + (subStep * omega);
		const float a2 = subStep * omega * a1;
		const float a3 = 1.0F / (1.0F + a2);
		ContactPass contactPass{.biasRate = omega / a1, .massScale = a2 * a3, .impulseScale = a3, .inverseSubStep = inverseSubStep};

		/* The joints: twice as stiff as the contacts, under the same cap. */
		Joints::SubStep< float > jointStep{
			.seconds = subStep,
			.held = Joints::softnessOf(Joints::Spring< float >{.frequency = std::min(JointHertz, 0.25F * inverseSubStep), .damping = JointDampingRatio}, subStep)
		};
		const auto solveJoints = [&bodies, &joints, &jointStep] (bool isCorrecting) {
			jointStep.isCorrecting = isCorrecting;

			forEachJoint(bodies, joints, [&jointStep] (Joint::Abstract & joint, Body & bodyA, Body & bodyB) {
				joint.solve(bodyA, bodyB, jointStep);
			});
		};

		for ( auto & body : bodies )
		{
			body.deltaPosition = Vec3{};
			body.deltaRotation = Quaternion< float >{};
		}

		this->prepare(bodies, manifolds);
		prepareWheels(bodies, wheels);
		prepareDrives(bodies, drives);

		for ( uint32_t subStepIndex = 0; subStepIndex < SubStepCount; ++subStepIndex )
		{
			/* 1. The velocities: gravity on the dynamic bodies. */
			for ( auto & body : bodies )
			{
				if ( body.dynamic && body.gravity )
				{
					body.linearVelocity += gravity * subStep;
				}
			}

			/* 2. Warm start, 3. the soft solve. The joints go first: what cannot be satisfied with the contacts opens a joint, it never
			 * pushes a body through a wall (Box2D v3's order). */
			forEachJoint(bodies, joints, [] (const Joint::Abstract & joint, Body & bodyA, Body & bodyB) {
				joint.warmStart(bodyA, bodyB);
			});
			warmStart(bodies, manifolds);
			warmStartWheels(bodies, wheels);
			warmStartDrives(bodies, drives);
			solveJoints(true);
			solveDrives(bodies, drives, subStep);
			contactPass.elapsed = static_cast< float >(subStepIndex) * subStep;
			contactPass.useBias = true;
			solveContacts(bodies, manifolds, contactPass);
			solveWheels(bodies, wheels, subStep, true);

			/* 4. The positions: the dynamic bodies move, the kinematic ones carry their velocity. */
			for ( auto & body : bodies )
			{
				if ( !body.dynamic && body.movable == nullptr && body.linearVelocity.lengthSquared() <= 0.0F )
				{
					continue;
				}

				const Vec3 translation = body.linearVelocity * subStep;

				body.position += translation;
				body.deltaPosition += translation;

				if ( body.dynamic && body.angularVelocity.lengthSquared() > 0.0F )
				{
					body.orientation = RigidBody::integrateOrientation(body.orientation, body.angularVelocity, subStep);
					body.deltaRotation = RigidBody::integrateOrientation(body.deltaRotation, body.angularVelocity, subStep);
				}
			}

			advanceSupports(joints, subStep);

			/* 5. Relax: the rigid pass, no bias, removes the soft solve's velocity overshoot. */
			solveJoints(false);
			solveDrives(bodies, drives, subStep);
			contactPass.elapsed = static_cast< float >(subStepIndex + 1) * subStep;
			contactPass.useBias = false;
			solveContacts(bodies, manifolds, contactPass);
			solveWheels(bodies, wheels, subStep, false);

			forEachJoint(bodies, joints, [subStep] (Joint::Abstract & joint, const Body & /*bodyA*/, const Body & /*bodyB*/) {
				joint.endSubStep(subStep);
			});
		}

		for ( uint32_t iteration = 0; iteration < RestitutionIterations; ++iteration )
		{
			applyRestitution(bodies, manifolds);
		}

		this->storeImpulses(manifolds);
	}
}
