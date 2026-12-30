/*
 * src/Physics/Joint/Ball.hpp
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
#include <string>
#include <string_view>

/* Local inclusions for inheritances. */
#include "Abstract.hpp"

/* Local inclusions for usages. */
#include "Hash/FNV1a.hpp"
#include "Math/Joints/Ball.hpp"

namespace EmEn::Physics::Joint
{
	/**
	 * @brief A body held by a point of another one, about which it turns: a link of a chain, a trailer, a lamp on its hook, a shoulder.
	 * @note Unity: the Character Joint, without its two different swings. Unreal Engine 5: a Physics Constraint whose linear motions are locked.
	 */
	class EMEN_API Ball final : public Abstract
	{
		public:

			using Settings = Base::Math::Joints::BallSettings< float >;

			/** @brief Class identifier. */
			static constexpr auto ClassId{"BallJoint"};

			/**
			 * @brief Constructs the joint.
			 * @param name Its name, unique on its node.
			 * @param attachment Where it is on the body that owns it. Its axis is the one of the cone, and of the twist.
			 * @param settings What it lets the bodies do.
			 */
			explicit Ball (std::string name, const Attachment & attachment = {}, const Settings & settings = {}) noexcept;

			/**
			 * @brief Returns the unique identifier of this class.
			 * @return size_t
			 */
			[[nodiscard]]
			static
			size_t
			getClassUID () noexcept
			{
				return Base::Hash::FNV1a(ClassId);
			}

			/** @copydoc EmEn::Physics::Joint::Abstract::kind() const */
			[[nodiscard]]
			const char *
			kind () const noexcept override
			{
				return ClassId;
			}

			/** @copydoc EmEn::Physics::Joint::Abstract::classUID() const */
			[[nodiscard]]
			size_t
			classUID () const noexcept override
			{
				return getClassUID();
			}

			/**
			 * @brief Returns what the joint lets the bodies do.
			 * @return const Settings &
			 */
			[[nodiscard]]
			const Settings &
			settings () const noexcept
			{
				return m_settings;
			}

			/**
			 * @brief Changes what the joint lets the bodies do.
			 * @param settings The settings.
			 * @return bool False, with an error, when they mean nothing: nothing changes.
			 */
			bool setSettings (const Settings & settings) noexcept;

			/**
			 * @brief Returns how far the axis of the body leans from where it was when the joint was made, seen from the other body.
			 * @return float In radians, 0 to Pi.
			 */
			[[nodiscard]]
			float
			swing () const noexcept
			{
				return m_joint.swing();
			}

			/**
			 * @brief Returns the angle the body turned of about its own axis.
			 * @return float In radians.
			 */
			[[nodiscard]]
			float
			twist () const noexcept
			{
				return m_joint.twist();
			}

			/** @copydoc EmEn::Physics::Joint::Abstract::warmStart() const */
			void warmStart (Body & bodyA, Body & bodyB) const noexcept override;

			/** @copydoc EmEn::Physics::Joint::Abstract::solve() */
			void solve (Body & bodyA, Body & bodyB, const SubStep & subStep) noexcept override;

		private:

			/** @copydoc EmEn::Physics::Joint::Abstract::ownFault() const */
			[[nodiscard]]
			std::string_view ownFault () const noexcept override;

			/** @copydoc EmEn::Physics::Joint::Abstract::begin() */
			void begin (const Start & start) noexcept override;

			/** @copydoc EmEn::Physics::Joint::Abstract::load() const */
			[[nodiscard]]
			Base::Math::Joints::Load< float > load () const noexcept override;

			/** @copydoc EmEn::Physics::Joint::Abstract::describeOwn() const */
			void describeOwn (Json::Value & object) const noexcept override;

			Settings m_settings;
			Base::Math::Joints::Ball< float > m_joint;
	};
}
