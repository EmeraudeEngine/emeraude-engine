/*
 * src/Physics/Joint/OnAxis.hpp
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
#include <optional>
#include <string>
#include <string_view>

/* Local inclusions for inheritances. */
#include "Abstract.hpp"

/* Local inclusions for usages. */
#include "Math/Joints/AxisSettings.hpp"

namespace EmEn::Physics::Joint
{
	/**
	 * @brief A joint that lets its bodies move one way only: they turn about its axis, or slide along it.
	 *
	 * Limits, a spring, friction and a motor act on it. All of them can change while it holds: the bodies wake up.
	 */
	class EMEN_API OnAxis : public Abstract
	{
		public:

			using Settings = Base::Math::Joints::AxisSettings< float >;
			using Limits = Base::Math::Joints::AxisLimits< float >;
			using Motor = Base::Math::Joints::AxisMotor< float >;
			using Spring = Base::Math::Joints::AxisSpring< float >;

			/** @copydoc EmEn::Physics::Joint::Abstract::onAxis() */
			[[nodiscard]]
			OnAxis *
			onAxis () noexcept final
			{
				return this;
			}

			/**
			 * @brief Returns whether the bodies turn about the axis: its values are radians and newton metres. They are metres and newtons otherwise.
			 * @return bool
			 */
			[[nodiscard]]
			virtual bool isTurning () const noexcept = 0;

			/**
			 * @brief Returns where the axis is, from where the joint was made: radians, whole turns counted, or metres.
			 * @return float
			 */
			[[nodiscard]]
			virtual float value () const noexcept = 0;

			/**
			 * @brief Returns what acts on the axis.
			 * @return const Settings &
			 */
			[[nodiscard]]
			const Settings &
			settings () const noexcept
			{
				return m_settings;
			}

			/**
			 * @brief Changes between which values the axis stays. Out of them, it is brought back at a bounded speed.
			 * @param limits The limits. Nothing: it goes as far as it wants.
			 * @return bool False, with an error, when they are not finite, or the wrong way round: nothing changes.
			 */
			bool setLimits (const std::optional< Limits > & limits) noexcept;

			/**
			 * @brief Changes the spring.
			 * @param spring The spring. A frequency of 0: none.
			 * @return bool False, with an error, when a number is not finite, or under 0: nothing changes.
			 */
			bool setSpring (const Spring & spring) noexcept;

			/**
			 * @brief Changes what it takes to move the axis.
			 * @param friction Newton metres, or newtons.
			 * @return bool False, with an error, when it is not finite, or under 0: nothing changes.
			 */
			bool setFriction (float friction) noexcept;

			/**
			 * @brief Changes the motor: a door that opens, a lift that goes to another floor.
			 * @param motor The motor. A force of 0: none.
			 * @return bool False, with an error, when a number is not finite, or the force under 0: nothing changes.
			 */
			bool setMotor (const Motor & motor) noexcept;

			/** @copydoc EmEn::Physics::Joint::Abstract::isDriving() const */
			[[nodiscard]]
			bool isDriving () const noexcept override;

		protected:

			/**
			 * @brief Constructs a joint.
			 * @param name Its name, unique on its node.
			 * @param attachment Where it is on the body that owns it.
			 * @param settings What acts on the axis.
			 */
			OnAxis (std::string name, const Attachment & attachment, const Settings & settings) noexcept;

		private:

			/** @copydoc EmEn::Physics::Joint::Abstract::ownFault() const */
			[[nodiscard]]
			std::string_view ownFault () const noexcept override;

			Settings m_settings;
	};
}
