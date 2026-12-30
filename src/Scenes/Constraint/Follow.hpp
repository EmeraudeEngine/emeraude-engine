/*
 * src/Scenes/Constraint/Follow.hpp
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
#include <vector>

/* Local inclusions for inheritances. */
#include "Abstract.hpp"

/* Local inclusions for usages. */
#include "Animation/LevelHeading.hpp"
#include "Animation/PlaceFollower.hpp"
#include "FollowScale.hpp"
#include "Hash/FNV1a.hpp"

/* Forward declarations. */
namespace EmEn::Scenes::Constraint
{
	class Space;
	class Target;
}

namespace EmEn::Scenes::Constraint
{
	/**
	 * @brief How a node follows its targets. By default its position and its orientation, exactly.
	 */
	struct FollowSettings final
	{
		/** @brief How fast it goes to its place: by default at once. In metres and in radians, in the world. */
		Base::Animation::PlaceFollower< float >::Paces paces{.position = {.lag = 0.0F, .fastest = 0.0F}, .rotation = {.lag = 0.0F, .fastest = 0.0F}};
		/** @brief The size it takes. FollowScale::Target: the first target that counts gives it. */
		FollowScale scaling{FollowScale::Own};
		/** @brief Whether it follows the position along each axis of the WORLD: a camera over a map leaves the height out. */
		bool alongX{true};
		bool alongY{true};
		bool alongZ{true};
		/** @brief Whether it takes the orientation. */
		bool turning{true};
		/** @brief Whether only the heading of the target counts, its pitch and its roll left out: a camera behind a car stays level. The offset turns
		 * with the heading. The target faces along its -Z. */
		bool levelled{false};
	};

	/**
	 * @brief Makes a node follow one or several targets, whatever they hang from: a weapon in a hand, then in the other one, a camera behind a car.
	 *
	 * Between several targets it is where their weights put it, the offset of each one counted.
	 *
	 * @note Unity: the Parent, Position and Rotation Constraint, which have neither lag nor speed. Unreal Engine 5: an attachment to a socket, one
	 * target; the Spring Arm for the lag.
	 */
	class EMEN_API Follow final : public Abstract
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"FollowConstraint"};

			/**
			 * @brief Constructs the constraint.
			 * @param name Its name, unique on its node.
			 * @param targets What the node follows. The first one alone at first, unless their weights are set.
			 * @param settings How it follows them.
			 */
			Follow (std::string name, std::vector< Target > targets, const FollowSettings & settings = {}) noexcept;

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

			/** @copydoc EmEn::Scenes::Constraint::Abstract::isCarrying() const */
			[[nodiscard]]
			bool
			isCarrying () const noexcept override
			{
				return m_settings.alongX || m_settings.alongY || m_settings.alongZ;
			}

			/**
			 * @brief Returns how the node follows.
			 * @return const FollowSettings &
			 */
			[[nodiscard]]
			const FollowSettings &
			settings () const noexcept
			{
				return m_settings;
			}

			/**
			 * @brief Takes the next place at once, however slowly it goes: the target jumped somewhere else.
			 */
			void
			cut () noexcept
			{
				m_follower.forget();
				m_heading.reset();
			}

		private:

			/** @copydoc EmEn::Scenes::Constraint::Abstract::ownFault() const */
			[[nodiscard]]
			std::string ownFault () const noexcept override;

			/** @copydoc EmEn::Scenes::Constraint::Abstract::solve() */
			void solve (const Space & space, Place & place) noexcept override;

			/** @copydoc EmEn::Scenes::Constraint::Abstract::describeOwn() const */
			void describeOwn (Json::Value & object) const noexcept override;

			/**
			 * @brief Returns the place the targets give, whatever the pace and the axes.
			 * @param space The space of the parent of the node.
			 * @return std::optional< Place > Nothing while no target is known.
			 */
			[[nodiscard]]
			std::optional< Place > goalIn (const Space & space) noexcept;

			/**
			 * @brief Returns the place of the node on its target, when it takes its scale.
			 * @param space The space of its parent.
			 * @return std::optional< Place > Nothing while the target is not known.
			 */
			[[nodiscard]]
			std::optional< Place > placeAtScale (const Space & space) noexcept;

			/**
			 * @brief Returns the place of the node behind its first target, seen level.
			 * @param space The space of its parent.
			 * @return std::optional< Place > Nothing while the target is not known.
			 */
			[[nodiscard]]
			std::optional< Place > placeLevel (const Space & space) noexcept;

			/**
			 * @brief Returns whether the place is taken as it is, in the space of the parent: no pace, no axis left out.
			 * @return bool
			 */
			[[nodiscard]]
			bool isExact () const noexcept;

			FollowSettings m_settings;
			/** @brief Where it is in the world, when it goes at a pace. */
			Base::Animation::PlaceFollower< float > m_follower;
			Base::Animation::LevelHeading< float > m_heading;
			/** @brief The last place given, in the space of the parent: it stays there while its target is not known any more. */
			std::optional< Place > m_solved;
	};
}
