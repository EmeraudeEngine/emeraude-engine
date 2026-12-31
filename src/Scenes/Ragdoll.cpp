/*
 * src/Scenes/Ragdoll.cpp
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

#include "Ragdoll.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "Animation/RagdollRig.hpp"
#include "Animations/RagdollResource.hpp"
#include "Animations/SkeletalAnimator.hpp"
#include "BlobTrait.hpp"
#include "Constants.hpp"
#include "Graphics/Renderable/Abstract.hpp"
#include "Graphics/Renderable/SkeletalDataTrait.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Joints/AxisSettings.hpp"
#include "Math/Matrix.hpp"
#include "Math/Quaternion.hpp"
#include "Math/RigidMotion.hpp"
#include "Math/Space3D/AACuboid.hpp"
#include "Math/Vector.hpp"
#include "Node.hpp"
#include "Physics/Blast.hpp"
#include "Physics/BodyPhysicalProperties.hpp"
#include "Physics/BoxCollisionModel.hpp"
#include "Physics/CapsuleCollisionModel.hpp"
#include "Physics/CollisionModelInterface.hpp"
#include "Physics/Joint/Abstract.hpp"
#include "Physics/Joint/Ball.hpp"
#include "Physics/Joint/Hinge.hpp"
#include "Physics/PhysicalMaterial.hpp"
#include "Scenes/AbstractEntity.hpp"
#include "Scenes/Component/Abstract.hpp"
#include "Scenes/Component/Visual.hpp"
#include "Scenes/Component/Weight.hpp"
#include "Scenes/Scene.hpp"
#include "StaticVector.hpp"
#include "Tracer.hpp"

namespace EmEn::Scenes
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Physics;

	/* NOTE: Not the whole of Animation: a joint of a skeleton is not one of the physics. */
	using Base::Animation::PartForm;
	using Base::Animation::PartPlace;
	using Base::Animation::PartShape;

	namespace
	{
		constexpr auto TracerTag{"Ragdoll"};

		/** @brief The name of the joint each body owns, to the one it hangs from. */
		constexpr auto JointName{"Body"};

		/** @brief The least half size of a body, in metres: a hand without fingers is no sheet of paper. */
		constexpr float LeastHalfSize{0.015F};

		/** @brief The fastest a clip throws a part, in metres and in radians per second: a clip that was cut moved it in no time. */
		constexpr float MostClipSpeed{12.0F};
		constexpr float MostClipTurn{20.0F};

		/** @brief What the air, the clothes and the flesh take from the rotation of a part at each cycle. */
		constexpr float AngularDrag{0.03F};

		/** @brief How hard a joint is to turn, as a share of what it takes to hold its part level. */
		constexpr float JointFriction{0.1F};

		/**
		 * @brief The least radius of gyration of a part, as a share of the one of the whole character: 12 centimetres for a man.
		 *
		 * A hand, a foot, a forearm about its own length turn under almost no effort: at the end of a chain of joints, under the weight of a heap, the solver never finds
		 * the one that holds them. Dead men on each other, at rest (2026-12-31): 35 degrees beyond the limits of their joints for four of them and 45 for seven without
		 * it, the four never asleep; with half of it, a sword 25 degrees beyond; with it, at most 3 from four to seven of them, all asleep.
		 * @note Unreal Engine 5 does the same (the inertia conditioning of Chaos), and so does Jolt (RagdollSettings::Stabilize(), after O. Strunk, "Stop my Constraints
		 * from Blowing Up!", GDC 2013).
		 */
		constexpr float LeastGyration{0.25F};

		/** @brief How much of what a blast gives to a part alone is left to it, as a share of the speed of the whole: it tumbles, it is not torn. */
		constexpr float MostTumble{0.25F};

		/** @brief Skin, cloth and leather on the ground: it slides a little, never rolls away, never bounces. */
		constexpr ContactProperties Surface{.friction = 0.6F, .restitution = 0.0F, .rollingResistance = 0.05F};

		/** @brief Returns a vector no longer than a length. */
		[[nodiscard]]
		Vector< 3, float >
		noLongerThan (const Vector< 3, float > & vector, float most) noexcept
		{
			const auto length = vector.length();

			return length > most ? vector * (most / length) : vector;
		}

		/** @brief Returns the frame of a body. */
		[[nodiscard]]
		CartesianFrame< float >
		frameOf (const PartPlace< float > & place) noexcept
		{
			return CartesianFrame< float >::fromQuaternion(place.position, place.rotation);
		}

		/**
		 * @brief Returns where a part is in the next cycle, if it goes on as it did since the last one.
		 * @param last Where it was.
		 * @param now Where it is.
		 * @param carried How far the character itself goes in a cycle.
		 * @return CartesianFrame< float >
		 */
		[[nodiscard]]
		CartesianFrame< float >
		frameToCome (const PartPlace< float > & last, const PartPlace< float > & now, const Vector< 3, float > & carried) noexcept
		{
			const auto turn = now.rotation * last.rotation.conjugated();

			return CartesianFrame< float >::fromQuaternion((now.position * 2.0F) - last.position + carried, (turn * now.rotation).normalized());
		}

		/** @brief Returns the shape of a part for the physics, in metres. */
		[[nodiscard]]
		std::unique_ptr< CollisionModelInterface >
		shapeOf (const PartShape< float > & shape, float metresPerUnit) noexcept
		{
			const PartShape< float > inMetres{
				.centre = shape.centre * metresPerUnit,
				.halfSizes = {
					std::max(shape.halfSizes[X] * metresPerUnit, LeastHalfSize),
					std::max(shape.halfSizes[Y] * metresPerUnit, LeastHalfSize),
					std::max(shape.halfSizes[Z] * metresPerUnit, LeastHalfSize)
				},
				.form = shape.form
			};
			const auto & centre = inMetres.centre;

			if ( inMetres.form == PartForm::Box )
			{
				return std::make_unique< BoxCollisionModel >(centre + inMetres.halfSizes, centre - inMetres.halfSizes, true);
			}

			return std::make_unique< CapsuleCollisionModel >(centre + inMetres.toEnd(), centre - inMetres.toEnd(), inMetres.radius(), true);
		}

		/**
		 * @brief Returns how hard a part is to turn.
		 * @param shape Its shape, whose axes are those of its body.
		 * @param mass Its weight, in kilograms.
		 * @param leastGyration The least radius of gyration it has about any axis, in metres.
		 * @return std::optional< Matrix< 3, float > >
		 */
		[[nodiscard]]
		std::optional< Matrix< 3, float > >
		inertiaOf (const CollisionModelInterface & shape, float mass, float leastGyration) noexcept
		{
			auto inertia = shape.solidInertia(mass, {1.0F, 1.0F, 1.0F});

			if ( inertia.has_value() )
			{
				const auto least = mass * leastGyration * leastGyration;

				(*inertia)[M3x3Col0Row0] = std::max((*inertia)[M3x3Col0Row0], least);
				(*inertia)[M3x3Col1Row1] = std::max((*inertia)[M3x3Col1Row1], least);
				(*inertia)[M3x3Col2Row2] = std::max((*inertia)[M3x3Col2Row2], least);
			}

			return inertia;
		}

		/** @brief Returns the bodies described for a mesh that moves. Null as long as it, or they, are loading. */
		[[nodiscard]]
		std::shared_ptr< const Ragdoll::Rig >
		rigOf (const Component::Visual & visual) noexcept
		{
			const auto * renderable = visual.skeletalAnimator() != nullptr ? visual.getRenderable() : nullptr;
			const auto * skeletalData = renderable != nullptr ? renderable->skeletalData() : nullptr;

			return skeletalData != nullptr && skeletalData->ragdoll() != nullptr ? skeletalData->ragdoll()->rig() : nullptr;
		}

		/**
		 * @brief Calls a function with each mesh of a character that has bodies, until it answers true.
		 * @param character Its node.
		 * @param isDone The function. It runs under the lock of the components: it only reads.
		 */
		void
		visitMeshes (Node & character, const std::function< bool (const Component::Visual &, const std::shared_ptr< const Ragdoll::Rig > &) > & isDone) noexcept
		{
			std::vector< Node * > pending{&character};
			auto isFound = false;

			while ( !pending.empty() && !isFound )
			{
				auto * node = pending.back();
				pending.pop_back();

				node->forEachComponent([&isDone, &isFound] (Component::Abstract & component) {
					const auto * visual = isFound ? nullptr : component.as< Component::Visual >();
					const auto rig = visual != nullptr ? rigOf(*visual) : nullptr;

					if ( rig != nullptr )
					{
						isFound = isDone(*visual, rig);
					}
				});

				for ( const auto & child : node->children() | std::views::values )
				{
					pending.push_back(child.get());
				}
			}
		}
	}

	Ragdoll::Ragdoll (std::shared_ptr< const Rig > rig, const RagdollFall & fall) noexcept
		: m_rig{std::move(rig)},
		m_fall{fall},
		m_state{fall.clipCycles > 0 && !fall.blast.has_value() ? State::Playing : State::Starting}
	{

	}

	Ragdoll::~Ragdoll ()
	{
		this->freeze();
	}

	std::shared_ptr< const Ragdoll::Rig >
	Ragdoll::findRig (Node & character) noexcept
	{
		std::shared_ptr< const Rig > rig;

		visitMeshes(character, [&rig] (const Component::Visual & /*visual*/, const std::shared_ptr< const Rig > & found) {
			rig = found;

			return true;
		});

		return rig;
	}

	std::shared_ptr< Node >
	Ragdoll::body (size_t part) const noexcept
	{
		return part < m_bodies.size() ? m_bodies[part].lock() : nullptr;
	}

	void
	Ragdoll::freeze () noexcept
	{
		for ( const auto & owned : m_bodies )
		{
			const auto body = owned.lock();

			if ( body == nullptr )
			{
				continue;
			}

			if ( const auto * shape = body->collisionModel(); shape != nullptr && !body->isRemovedFromScene() )
			{
				const auto bounds = shape->getAABB(body->getWorldCoordinates());

				if ( m_frozenBounds.has_value() )
				{
					m_frozenBounds->merge(bounds);
				}
				else
				{
					m_frozenBounds = bounds;
				}
			}

			/* The character is still seen there: a crate that sleeps on it must not fall through it. */
			body->setLeavingUnnoticed(true);
			body->discard();
		}

		m_bodies.clear();
		m_state = State::Frozen;
		m_hasMoved = false;
	}

	std::optional< float >
	Ragdoll::look (Node & character, Places & places) const noexcept
	{
		std::optional< float > metresPerUnit;

		places.clear();

		while ( places.size() < m_rig->parts().size() )
		{
			places.push_back({});
		}

		visitMeshes(character, [this, &places, &metresPerUnit] (const Component::Visual & visual, const std::shared_ptr< const Rig > & rig) {
			if ( rig == m_rig )
			{
				metresPerUnit = visual.skeletalAnimator()->partPlaces(*rig, visual.meshPlace(), std::span< Place >{places.data(), places.size()});
			}

			return metresPerUnit.has_value();
		});

		return metresPerUnit;
	}

	void
	Ragdoll::follow (Node & character) noexcept
	{
		m_hasMoved = false;

		if ( m_state == State::Frozen )
		{
			return;
		}

		if ( !this->isPosing() )
		{
			/* NOTE: From where the character is now: what the clips move is told apart from what moves the character. */
			static_cast< void >(this->look(character, m_places));

			return;
		}

		StaticVector< std::shared_ptr< Node >, Rig::MaxParts > bodies;
		auto isAwake = false;

		for ( const auto & owned : m_bodies )
		{
			auto body = owned.lock();

			if ( body == nullptr || body->isRemovedFromScene() )
			{
				/* Something took one of them out of the scene. */
				this->freeze();

				return;
			}

			isAwake = isAwake || !body->isSimulationPaused();
			bodies.push_back(std::move(body));
		}

		/* NOTE: The step that puts them to sleep may have moved them. */
		if ( !isAwake && m_state == State::Resting )
		{
			return;
		}

		m_state = isAwake ? State::Falling : State::Resting;
		m_hasMoved = true;

		auto lowest = std::numeric_limits< float >::max();

		for ( size_t part = 0; part < bodies.size(); ++part )
		{
			const auto frame = bodies[part]->getWorldCoordinates();

			m_places[part] = {.position = frame.position(), .rotation = frame.toQuaternion()};

			if ( const auto * model = bodies[part]->collisionModel(); model != nullptr )
			{
				lowest = std::min(lowest, model->getAABB(frame).minimum(Y));
			}
		}

		this->carry(character, lowest);
	}

	void
	Ragdoll::carry (Node & character, float lowest) const noexcept
	{
		const auto & pelvis = m_places.front().position;

		character.setPosition({pelvis[X], std::min(lowest, pelvis[Y]), pelvis[Z]}, TransformSpace::World);
	}

	void
	Ragdoll::interrupt (const Node & character, const Blast & blast) noexcept
	{
		const auto * shape = character.collisionModel();

		if ( m_state != State::Playing || shape == nullptr )
		{
			return;
		}

		if ( blast.impulseOn(*shape, character.getWorldCoordinates(), character.getWorldCenterOfMass()).lengthSquared() > 0.0F )
		{
			m_fall.blast = blast;
			m_state = State::Starting;
		}
	}

	bool
	Ragdoll::isClipOver (const Node & character, const Places & places, float metresPerUnit) noexcept
	{
		if ( m_fall.clipCycles == 0 )
		{
			return true;
		}

		--m_fall.clipCycles;

		return this->isEnteringWall(character, places, metresPerUnit);
	}

	bool
	Ragdoll::isEnteringWall (const Node & character, const Places & places, float metresPerUnit) noexcept
	{
		const auto isFirst = m_shapes.empty();
		const auto count = places.size();
		const auto carried = character.linearVelocity() * WorldPhysicsUpdateCycleDurationS< float >;

		if ( isFirst )
		{
			for ( const auto & part : m_rig->parts() )
			{
				m_shapes.push_back(shapeOf(part.shape, metresPerUnit));
			}
		}

		/* Where they are, then where they go. */
		StaticVector< Scene::PlacedShape, 2 * Rig::MaxParts > shapes;
		std::array< std::optional< float >, 2 * Rig::MaxParts > depths;

		for ( size_t part = 0; part < count; ++part )
		{
			shapes.push_back({.shape = m_shapes[part].get(), .frame = frameOf(places[part]), .from = m_places[part].position - carried});
		}

		for ( size_t part = 0; part < count; ++part )
		{
			shapes.push_back({.shape = m_shapes[part].get(), .frame = frameToCome(m_places[part], places[part], carried), .from = places[part].position});
		}

		character.parentScene().wallDepths({shapes.data(), shapes.size()}, depths);

		const auto now = std::span{depths}.first(count);
		const auto next = std::span{depths}.subspan(count, count);

		for ( size_t part = 0; part < count; ++part )
		{
			const auto middle = std::max(m_rig->parts()[part].shape.radius() * metresPerUnit, LeastHalfSize);
			const auto isIn = now[part].has_value() && (isFirst || m_inWall.test(part));

			m_inWall.set(part, isIn);
			m_throughWall.set(part, isIn && (isFirst ? now[part].value_or(0.0F) > middle : m_throughWall.test(part)));

			if ( m_throughWall.test(part) )
			{
				continue;
			}

			/* A part that was clear may not go in at all. */
			const auto isTooDeep = [isIn, middle] (const std::optional< float > & depth) {
				return depth.has_value() && (!isIn || *depth > middle);
			};

			if ( isTooDeep(now[part]) || isTooDeep(next[part]) )
			{
				return true;
			}
		}

		return false;
	}

	void
	Ragdoll::start (Node & character) noexcept
	{
		if ( m_state != State::Playing && m_state != State::Starting )
		{
			return;
		}

		Places places;
		const auto metresPerUnit = this->look(character, places);

		if ( !metresPerUnit.has_value() )
		{
			TraceError{TracerTag} << "The character '" << character.name() << "' has no mesh to fall with any more : it keeps its pose !";

			this->freeze();

			return;
		}

		if ( m_state == State::Playing && !this->isClipOver(character, places, *metresPerUnit) )
		{
			return;
		}

		for ( size_t part = 0; part < places.size(); ++part )
		{
			const auto body = this->makeBody(character, part, places[part], *metresPerUnit);

			if ( body == nullptr )
			{
				TraceError{TracerTag} << "The scene refuses a body to the character '" << character.name() << "' : it keeps its pose !";

				this->freeze();

				return;
			}

			m_bodies.push_back(body);
		}

		for ( size_t part = 1; part < m_bodies.size(); ++part )
		{
			if ( const auto body = this->body(part); body != nullptr )
			{
				this->joinToParent(*body, m_rig->parts()[part], *metresPerUnit);
			}
		}

		for ( const auto & [first, second] : m_rig->touching() )
		{
			if ( const auto body = this->body(first); body != nullptr )
			{
				static_cast< void >(body->setPassingThrough(this->body(second), true));
			}
		}

		if ( m_fall.blast.has_value() )
		{
			static_cast< void >(this->feelBlast(*m_fall.blast));
		}

		/* The bodies are the character now: what stood is no obstacle any more. */
		character.setCollidable(false);

		m_shapes.clear();
		m_places = places;
		m_state = State::Falling;
	}

	size_t
	Ragdoll::feelBlast (const Blast & blast) const noexcept
	{
		StaticVector< std::shared_ptr< Node >, Rig::MaxParts > bodies;
		StaticVector< Vector< 3, float >, Rig::MaxParts > impulses;
		Vector< 3, float > whole;
		auto weight = 0.0F;

		for ( const auto & owned : m_bodies )
		{
			auto body = owned.lock();

			if ( body == nullptr || body->isRemovedFromScene() || body->collisionModel() == nullptr )
			{
				/* Something took one of them out of the scene: follow() freezes the others. */
				return 0;
			}

			impulses.push_back(blast.impulseOn(*body->collisionModel(), body->getWorldCoordinates(), body->getWorldCenterOfMass()));
			whole += impulses.back();
			weight += body->getBodyPhysicalProperties().mass();
			bodies.push_back(std::move(body));
		}

		if ( bodies.empty() || !(whole.lengthSquared() > 0.0F) )
		{
			return 0;
		}

		/* NOTE: A paw shows ten times the surface of a back for its weight: thrown alone, it would leave ten times faster than what it hangs from. */
		const auto speed = blast.bounded(whole, weight) / weight;
		const auto mostTumble = MostTumble * speed.length();

		for ( size_t part = 0; part < bodies.size(); ++part )
		{
			const auto mass = bodies[part]->getBodyPhysicalProperties().mass();
			const auto alone = noLongerThan((impulses[part] / mass) - speed, mostTumble);

			bodies[part]->applyLinearImpulse((speed + alone) * mass);
		}

		return bodies.size();
	}

	std::shared_ptr< Node >
	Ragdoll::makeBody (Node & character, size_t part, const Place & place, float metresPerUnit) const noexcept
	{
		const auto & described = m_rig->parts()[part];
		const auto root = character.getRoot();
		const auto frame = frameOf(place);
		auto body = root != nullptr ? root->createChild("Ragdoll-" + std::to_string(character.creationNumber()) + '-' + std::to_string(part), frame) : nullptr;

		if ( body == nullptr )
		{
			return nullptr;
		}

		const auto weight = m_fall.mass > 0.0F ? m_fall.mass : character.getBodyPhysicalProperties().mass();

		const auto mass = described.mass * weight;
		auto shape = shapeOf(described.shape, metresPerUnit);
		const auto inertia = inertiaOf(*shape, mass, LeastGyration * m_rig->gyration() * metresPerUnit);

		static_cast< void >(body->componentBuilder< Component::Weight >("Weight").build(BodyPhysicalProperties{mass, 0.0F, 0.0F, AngularDrag, inertia}));

		body->setCollisionModel(std::move(shape));
		static_cast< void >(body->setContactProperties(Surface));
		body->setPassedByCharacters(true);
		body->setCollidable(true);

		/* It goes on as its clips moved it, and as the character went. */
		const auto centre = described.shape.centre * metresPerUnit;
		const auto motion = motionBetween(RigidTravel< float >{.from = frameOf(m_places[part]), .to = frame}, centre, WorldPhysicsUpdateCycleDurationS< float >);

		body->setLinearVelocity(noLongerThan(motion.linear, MostClipSpeed) + character.linearVelocity());
		body->setAngularVelocity(noLongerThan(motion.angular, MostClipTurn));

		return body;
	}

	void
	Ragdoll::joinToParent (Node & body, const Rig::Part & described, float metresPerUnit) const noexcept
	{
		const auto parent = this->body(described.parent);

		if ( parent == nullptr )
		{
			return;
		}

		constexpr auto Gravity{9.81F};
		const auto & range = described.range;
		const auto friction = JointFriction * body.getBodyPhysicalProperties().mass() * Gravity * described.shape.centre.length() * metresPerUnit;

		const Joint::Attachment attachment{.anchor = {0.0F, 0.0F, 0.0F}, .axis = range.axis, .rest = range.rest};
		std::unique_ptr< Joint::Abstract > joint;

		if ( range.isHinge )
		{
			joint = std::make_unique< Joint::Hinge >(JointName, attachment, Joint::Hinge::Settings{.limits = Joints::AxisLimits< float >{.least = range.leastFold, .most = range.mostFold}, .friction = friction});
		}
		else
		{
			joint = std::make_unique< Joint::Ball >(JointName, attachment, Joint::Ball::Settings{.cone = range.swing, .twist = Joints::AxisLimits< float >{.least = -range.twist, .most = range.twist}, .friction = friction});
		}

		static_cast< void >(body.join(std::move(joint), parent));
	}
}
