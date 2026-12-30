/*
 * src/Physics/Joint/Fixed.hpp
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
#include "Math/Joints/Fixed.hpp"

namespace EmEn::Physics::Joint
{
	/**
	 * @brief Two bodies that make one, until it breaks: a sign on its wall, a crate strapped to a truck.
	 * @note What never comes apart is better made of one body: it costs nothing and never gives.
	 * @note Unity: the Fixed Joint. Unreal Engine 5: a Physics Constraint whose six motions are locked.
	 */
	class EMEN_API Fixed final : public Abstract
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"FixedJoint"};

			/**
			 * @brief Constructs the joint.
			 * @param name Its name, unique on its node.
			 * @param attachment Where it is on the body that owns it: where its load is measured. Its axis is not read.
			 */
			explicit Fixed (std::string name, const Attachment & attachment = {}) noexcept;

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

			/** @copydoc EmEn::Physics::Joint::Abstract::warmStart() const */
			void warmStart (Body & bodyA, Body & bodyB) const noexcept override;

			/** @copydoc EmEn::Physics::Joint::Abstract::solve() */
			void solve (Body & bodyA, Body & bodyB, const SubStep & subStep) noexcept override;

		private:

			/** @copydoc EmEn::Physics::Joint::Abstract::ownFault() const */
			[[nodiscard]]
			std::string_view
			ownFault () const noexcept override
			{
				return {};
			}

			/** @copydoc EmEn::Physics::Joint::Abstract::begin() */
			void begin (const Start & start) noexcept override;

			/** @copydoc EmEn::Physics::Joint::Abstract::load() const */
			[[nodiscard]]
			Base::Math::Joints::Load< float > load () const noexcept override;

			/** @copydoc EmEn::Physics::Joint::Abstract::describeOwn() const */
			void
			describeOwn (Json::Value & /*object*/) const noexcept override
			{

			}

			Base::Math::Joints::Fixed< float > m_joint;
	};
}
