/*
 * src/Scenes/PhysicsJointSet.cpp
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

#include "PhysicsJointSet.hpp"

/* STL inclusions. */
#include <optional>
#include <ranges>
#include <string>
#include <utility>

/* Local inclusions. */
#include "Physics/Joint/Abstract.hpp"

namespace EmEn::Scenes
{
	const PhysicsJointSet::Held *
	PhysicsJointSet::find (const std::string & name) const noexcept
	{
		const auto * const held = std::ranges::find_if(m_list, [&name] (const Held & candidate) {
			return candidate.joint->name() == name;
		});

		return held != m_list.end() ? held : nullptr;
	}

	bool
	PhysicsJointSet::put (Held held) noexcept
	{
		auto * const former = std::ranges::find_if(m_list, [&held] (const Held & candidate) {
			return candidate.joint->name() == held.joint->name();
		});

		if ( former != m_list.end() )
		{
			*former = std::move(held);

			return true;
		}

		if ( m_list.full() )
		{
			return false;
		}

		m_list.push_back(std::move(held));

		return true;
	}

	std::optional< PhysicsJointSet::Held >
	PhysicsJointSet::take (const std::string & name) noexcept
	{
		auto * const taken = std::ranges::find_if(m_list, [&name] (const Held & candidate) {
			return candidate.joint->name() == name;
		});

		if ( taken == m_list.end() )
		{
			return std::nullopt;
		}

		std::optional< Held > held{std::move(*taken)};

		m_list.erase(taken);

		return held;
	}
}
