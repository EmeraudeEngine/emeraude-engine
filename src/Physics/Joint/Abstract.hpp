/*
 * src/Physics/Joint/Abstract.hpp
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
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

/* Local inclusions for usages. */
#include "Math/Joints/Load.hpp"
#include "Math/Joints/Placement.hpp"
#include "Math/Joints/Softness.hpp"
#include "Math/Quaternion.hpp"
#include "Math/Vector.hpp"
#include "Physics/SoftStepSolver.hpp"

/* Forward declarations. */
namespace Json
{
	class Value;
}

namespace EmEn::Physics::Joint
{
	class OnAxis;

	/**
	 * @brief The load a joint gives way under. 0: it never does.
	 */
	struct EMEN_API Breaking final
	{
		/** @brief In newtons. */
		float force{0.0F};
		/** @brief In newton metres. */
		float torque{0.0F};
	};

	/**
	 * @brief Where a joint is on the body that owns it, and what every joint has.
	 */
	struct EMEN_API Attachment final
	{
		/** @brief The point of the joint: from the origin of the node, along its axes, in metres. The scale of the node is not read. */
		Base::Math::Vector< 3, float > anchor{0.0F, 0.0F, 0.0F};
		/** @brief The axis of the joint, along the axes of the node: what a hinge turns about, a slider slides along, a ball joint leans from. */
		Base::Math::Vector< 3, float > axis{0.0F, 1.0F, 0.0F};
		Breaking breaking{};
		/** @brief The orientation of the node seen from what it is joined to, where the angles of the joint are 0: the limits are counted from there. Of unit length.
		 * Nothing: the one it has when it is joined. The node is not turned: a shoulder may be joined with the arm raised. */
		std::optional< Base::Math::Quaternion< float > > rest{std::nullopt};
		/** @brief Whether the two bodies collide with each other. */
		bool isColliding{false};
	};

	/**
	 * @brief What holds two bodies of the physics together, or a body and the world: Scenes::Node::join().
	 *
	 * It is made where the bodies are: there its angles, or its length, are 0. The solver settles it with the contacts, at every sub-step.
	 *
	 * @note It knows neither the node nor the scene. LOGIC thread, or the thread that builds the scene.
	 * @note Unreal Engine 5: the Physics Constraint. Unity: the Joint components.
	 */
	class EMEN_API Abstract
	{
		public:

			using Body = SoftStepSolver::Body;
			using Start = Base::Math::Joints::Start< float >;
			using SubStep = Base::Math::Joints::SubStep< float >;

			Abstract (const Abstract &) = delete;
			Abstract (Abstract &&) = delete;
			Abstract & operator= (const Abstract &) = delete;
			Abstract & operator= (Abstract &&) = delete;

			/**
			 * @brief Destructs the joint.
			 */
			virtual ~Abstract () = default;

			/**
			 * @brief Returns the kind of the joint.
			 * @return const char *
			 */
			[[nodiscard]]
			virtual const char * kind () const noexcept = 0;

			/**
			 * @brief Returns the unique identifier of the class of the joint.
			 * @return size_t
			 */
			[[nodiscard]]
			virtual size_t classUID () const noexcept = 0;

			/**
			 * @brief Returns this joint as its exact type.
			 * @tparam joint_t A final joint class.
			 * @return joint_t * Null when it is another one.
			 */
			template< typename joint_t >
			[[nodiscard]]
			joint_t *
			as () noexcept requires (std::is_final_v< joint_t > && std::is_base_of_v< Abstract, joint_t >)
			{
				return this->classUID() == joint_t::getClassUID() ? static_cast< joint_t * >(this) : nullptr;
			}

			/**
			 * @brief Returns this joint as one that moves along, or about, one axis: what has limits, a spring, a motor.
			 * @return OnAxis * Null when it is another one.
			 */
			[[nodiscard]]
			virtual
			OnAxis *
			onAxis () noexcept
			{
				return nullptr;
			}

			/**
			 * @brief Returns what is wrong with the joint, whatever it holds.
			 * @return std::string Empty when nothing is.
			 */
			[[nodiscard]]
			std::string fault () const noexcept;

			/**
			 * @brief Returns its name, unique on its node.
			 * @return const std::string &
			 */
			[[nodiscard]]
			const std::string &
			name () const noexcept
			{
				return m_name;
			}

			/**
			 * @brief Returns where it is on the body that owns it.
			 * @return const Attachment &
			 */
			[[nodiscard]]
			const Attachment &
			attachment () const noexcept
			{
				return m_attachment;
			}

			/**
			 * @brief Changes the load the joint gives way under.
			 * @param breaking The load.
			 * @return bool False, with an error, when it is not finite, or under 0: nothing changes.
			 */
			bool setBreaking (const Breaking & breaking) noexcept;

			/**
			 * @brief Returns the largest force the joint gave in the last step, in newtons, to hold the bodies together. Springs, motor and friction are left out.
			 * @return float
			 */
			[[nodiscard]]
			float
			force () const noexcept
			{
				return m_force;
			}

			/**
			 * @brief Returns the largest torque the joint gave in the last step, in newton metres, its limits included.
			 * @return float
			 */
			[[nodiscard]]
			float
			torque () const noexcept
			{
				return m_torque;
			}

			/**
			 * @brief Returns whether the last step was more than the joint can bear.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isOverloaded () const noexcept
			{
				return (m_attachment.breaking.force > 0.0F && m_force > m_attachment.breaking.force) || (m_attachment.breaking.torque > 0.0F && m_torque > m_attachment.breaking.torque);
			}

			/**
			 * @brief Returns whether something in the joint is still moving the bodies: they do not fall asleep meanwhile.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			isDriving () const noexcept
			{
				return false;
			}

			/**
			 * @brief Returns whether a setting changed since the last time this was asked: the bodies wake up.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			takeChange () noexcept
			{
				return std::exchange(m_isChanged, false);
			}

			/**
			 * @brief Begins a step of the solver.
			 * @param start Where the joint is. The body B is the one that owns it.
			 */
			void beginStep (const Start & start) noexcept;

			/**
			 * @brief Applies again the impulses of the last sub-step.
			 * @param bodyA The body A.
			 * @param bodyB The body B.
			 */
			virtual void warmStart (Body & bodyA, Body & bodyB) const noexcept = 0;

			/**
			 * @brief Holds the bodies.
			 * @param bodyA The body A.
			 * @param bodyB The body B.
			 * @param subStep The time it is solved over.
			 */
			virtual void solve (Body & bodyA, Body & bodyB, const SubStep & subStep) noexcept = 0;

			/**
			 * @brief Ends a sub-step of the solver: what the joint gave is recorded.
			 * @param seconds The duration of the sub-step. Above 0.
			 */
			void endSubStep (float seconds) noexcept;

			/**
			 * @brief Writes the state of the joint: its name, its kind, its load, and what is its own.
			 * @param object The JSON object to fill.
			 */
			void describe (Json::Value & object) const noexcept;

		protected:

			/**
			 * @brief Constructs a joint.
			 * @param name Its name, unique on its node.
			 * @param attachment Where it is on the body that owns it.
			 */
			Abstract (std::string name, const Attachment & attachment) noexcept;

			/**
			 * @brief Accepts a setting that has no fault, or tells why it is refused.
			 * @param fault What is wrong with it. Empty: nothing.
			 * @return bool
			 */
			bool accept (std::string_view fault) noexcept;

		private:

			/**
			 * @brief Returns what is wrong with what the joint has of its own.
			 * @return std::string_view Empty when nothing is.
			 */
			[[nodiscard]]
			virtual std::string_view ownFault () const noexcept = 0;

			/**
			 * @brief Begins a step of the solver, for what the joint has of its own.
			 * @param start Where the joint is.
			 */
			virtual void begin (const Start & start) noexcept = 0;

			/**
			 * @brief Returns what the joint gave in the last sub-step.
			 * @return Base::Math::Joints::Load< float >
			 */
			[[nodiscard]]
			virtual Base::Math::Joints::Load< float > load () const noexcept = 0;

			/**
			 * @brief Writes the state that the joint has of its own.
			 * @param object The JSON object to fill.
			 */
			virtual void describeOwn (Json::Value & object) const noexcept = 0;

			std::string m_name;
			Attachment m_attachment;
			float m_force{0.0F};
			float m_torque{0.0F};
			bool m_isChanged{false};
	};
}
