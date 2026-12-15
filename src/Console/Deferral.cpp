/*
 * src/Console/Deferral.cpp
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

#include "Deferral.hpp"

/* STL inclusions. */
#include <utility>

/* Local inclusions. */
#include "Console/CommandResult.hpp"

namespace EmEn::Console
{
	Deferral::Deferral (std::shared_ptr< DeferralState > state) noexcept
		: m_state{std::move(state)}
	{

	}

	Deferral
	Deferral::create (std::chrono::milliseconds wait, CommandResult fallback) noexcept
	{
		auto state = std::make_shared< DeferralState >();
		state->deadline = std::chrono::steady_clock::now() + wait;
		state->fallback.emplace(std::move(fallback));

		return Deferral{std::move(state)};
	}

	bool
	Deferral::complete (CommandResult result) noexcept
	{
		if ( m_state == nullptr || m_state->settled )
		{
			return false;
		}

		m_state->settled = true;

		if ( !m_state->listener )
		{
			/* NOTE: completed before its caller listened (an action that ended at once): kept for it. */
			m_state->completed.emplace(std::move(result));

			return false;
		}

		auto listener = std::move(m_state->listener);
		m_state->listener = nullptr;

		listener(std::move(result));

		return true;
	}

	bool
	Deferral::isPending () const noexcept
	{
		return m_state != nullptr && !m_state->settled;
	}
}
