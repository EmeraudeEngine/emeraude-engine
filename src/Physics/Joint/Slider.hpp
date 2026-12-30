/*
 * src/Physics/Joint/Slider.hpp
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

/* Local inclusions for inheritances. */
#include "OnAxis.hpp"

/* Local inclusions for usages. */
#include "Hash/FNV1a.hpp"
#include "Math/Joints/Slider.hpp"

/* Forward declarations. */
namespace EmEn::Physics::Joint
{
	struct Attachment;
}

namespace EmEn::Physics::Joint
{
	/**
	 * @brief A body that slides along an axis of another one without turning: a lift, a sliding door, a drawer.
	 * @note Unity: a Configurable Joint, five motions out of six locked. Unreal Engine 5: a Physics Constraint with one linear motion left free.
	 */
	class EMEN_API Slider final : public OnAxis
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"SliderJoint"};

			/**
			 * @brief Constructs the joint.
			 * @param name Its name, unique on its node.
			 * @param attachment Where it is on the body that owns it.
			 * @param settings What acts on its axis: metres, metres per second, newtons.
			 */
			explicit Slider (std::string name, const Attachment & attachment = {}, const Settings & settings = {}) noexcept;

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

			/** @copydoc EmEn::Physics::Joint::OnAxis::isTurning() const */
			[[nodiscard]]
			bool
			isTurning () const noexcept override
			{
				return false;
			}

			/** @copydoc EmEn::Physics::Joint::OnAxis::value() const */
			[[nodiscard]]
			float
			value () const noexcept override
			{
				return m_joint.value();
			}

			/** @copydoc EmEn::Physics::Joint::Abstract::warmStart() const */
			void warmStart (Body & bodyA, Body & bodyB) const noexcept override;

			/** @copydoc EmEn::Physics::Joint::Abstract::solve() */
			void solve (Body & bodyA, Body & bodyB, const SubStep & subStep) noexcept override;

		private:

			/** @copydoc EmEn::Physics::Joint::Abstract::begin() */
			void begin (const Start & start) noexcept override;

			/** @copydoc EmEn::Physics::Joint::Abstract::load() const */
			[[nodiscard]]
			Base::Math::Joints::Load< float > load () const noexcept override;

			/** @copydoc EmEn::Physics::Joint::Abstract::describeOwn() const */
			void describeOwn (Json::Value & object) const noexcept override;

			Base::Math::Joints::Slider< float > m_joint;
	};
}
