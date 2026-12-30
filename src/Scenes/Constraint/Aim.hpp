/*
 * src/Scenes/Constraint/Aim.hpp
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
#include <cstdint>
#include <string>
#include <vector>

/* Local inclusions for inheritances. */
#include "Abstract.hpp"

/* Local inclusions for usages. */
#include "Animation/AimTurner.hpp"
#include "Hash/FNV1a.hpp"

/* Forward declarations. */
namespace EmEn::Scenes::Constraint
{
	class Target;
}

namespace EmEn::Scenes::Constraint
{
	/**
	 * @brief From what the angles of an aim are counted.
	 */
	enum class AimRest : uint8_t
	{
		/** @brief The orientation the node has without the constraint: a turret on a ship leans with it. */
		Own,
		/** @brief The same heading, upright in the world: a camera keeps the horizon level, whatever it hangs from. */
		Level
	};

	/**
	 * @brief Turns a node toward a target, as a turret does: about its top, then up and down. It never rolls.
	 *
	 * The ranges are counted from its rest. Out of reach it stops at the edge. A turret is two nodes: the mount turns (its lift at 0), the barrel
	 * under it goes up and down (its turn at 0).
	 *
	 * Several targets: the place between them, with their weights.
	 *
	 * @note Unity: the Aim and Look At Constraint, which have neither range nor speed. Unreal Engine 5: the Aim node of Control Rig, on bones.
	 * For the head of a character: Animations::SkeletalAnimator::lookAt().
	 */
	class EMEN_API Aim final : public Abstract
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"AimConstraint"};

			/**
			 * @brief Constructs the constraint.
			 * @param name Its name, unique on its node.
			 * @param targets What the node aims at.
			 * @param settings How it aims. By default its -Z, all round, at once.
			 * @param rest From what its angles are counted.
			 */
			Aim (std::string name, std::vector< Target > targets, const Base::Animation::AimSettings< float > & settings = {}, AimRest rest = AimRest::Own) noexcept;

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

			/** @copydoc EmEn::Scenes::Constraint::Abstract::kind() const */
			[[nodiscard]]
			const char *
			kind () const noexcept override
			{
				return ClassId;
			}

			/** @copydoc EmEn::Scenes::Constraint::Abstract::classUID() const */
			[[nodiscard]]
			size_t
			classUID () const noexcept override
			{
				return getClassUID();
			}

			/**
			 * @brief Returns where it aims: its angles, how far it is from its target, whether that one is out of reach.
			 * @return const Base::Animation::AimTurner< float > &
			 */
			[[nodiscard]]
			const Base::Animation::AimTurner< float > &
			turner () const noexcept
			{
				return m_turner;
			}

		private:

			/** @copydoc EmEn::Scenes::Constraint::Abstract::ownFault() const */
			[[nodiscard]]
			std::string ownFault () const noexcept override;

			/** @copydoc EmEn::Scenes::Constraint::Abstract::solve() */
			void solve (const Space & space, Place & place) noexcept override;

			/** @copydoc EmEn::Scenes::Constraint::Abstract::describeOwn() const */
			void describeOwn (Json::Value & object) const noexcept override;

			Base::Animation::AimTurner< float > m_turner;
			AimRest m_rest{AimRest::Own};
			bool m_isUsable{false};
	};
}
