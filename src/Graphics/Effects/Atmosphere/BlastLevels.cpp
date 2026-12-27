/*
 * src/Graphics/Effects/Atmosphere/BlastLevels.cpp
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

#include "BlastLevels.hpp"

/* STL inclusions. */
#include <algorithm>
#include <functional>
#include <numeric>
#include <ranges>

namespace EmEn::Graphics::Effects::Atmosphere
{
	float
	BlastLevels::Entry::size () const noexcept
	{
		return candidate.radius * (candidate.isInView ? 1.0F : OutOfViewShare);
	}

	void
	BlastLevels::Entry::fade (float step) noexcept
	{
		const auto wanted = !isVolume && candidate.film.has_value() ? 1.0F : 0.0F;

		if ( isNew || !candidate.film.has_value() )
		{
			share = wanted;
		}
		else
		{
			share = wanted > share ? std::min(share + step, wanted) : std::max(share - step, wanted);
		}

		isNew = false;
	}

	void
	BlastLevels::track (std::span< const Candidate > candidates) noexcept
	{
		for ( auto & entry : m_entries )
		{
			entry.isSeen = false;
		}

		for ( const auto & candidate : candidates )
		{
			const auto known = std::ranges::find_if(m_entries, [&candidate] (const Entry & entry) {
				return entry.candidate.blast == candidate.blast && entry.candidate.start == candidate.start && entry.candidate.seed == candidate.seed;
			});

			if ( known == m_entries.end() )
			{
				m_entries.push_back(Entry{.candidate = candidate});
			}
			else
			{
				known->candidate = candidate;
				known->isSeen = true;
			}
		}

		std::erase_if(m_entries, [] (const Entry & entry) { return !entry.isSeen; });
	}

	void
	BlastLevels::update (std::span< const Candidate > candidates, uint32_t volumeCount, std::chrono::steady_clock::time_point now) noexcept
	{
		this->track(candidates);

		/* ---- The largest ones first. One which is marched already keeps its place against one of the same size, and what is out of view counts
		 * for less. ---- */
		const auto rankOf = [this] (uint32_t index) {
			const auto & entry = m_entries[index];

			return entry.size() * (entry.isVolume && !entry.isNew ? Margin : 1.0F);
		};

		m_order.resize(m_entries.size());
		std::iota(m_order.begin(), m_order.end(), 0U);
		std::ranges::stable_sort(m_order, std::ranges::greater{}, rankOf);

		const auto step = std::clamp(std::chrono::duration< float >(now - m_lastUpdate) / FadeDuration, 0.0F, 1.0F);

		m_lastUpdate = now;

		uint32_t marched = 0;

		for ( const auto index : m_order )
		{
			auto & entry = m_entries[index];
			const auto radius = entry.candidate.radius;
			/* A new one takes the place its size gives it, one which is marched holds on to it, one which was given to its film must have
			 * come nearer, or come back into view: what counts is the size it had for the choice, not that on screen. */
			const auto isLarge = radius > (entry.isVolume && !entry.isNew ? LeastRadius / Margin : LeastRadius);
			const auto mayBeMarched = isLarge && (entry.isVolume || entry.size() >= entry.filmedSize * Margin);
			const auto isVolume = mayBeMarched && marched < volumeCount;

			if ( isVolume )
			{
				++marched;
			}
			else if ( entry.isVolume )
			{
				entry.filmedSize = entry.size();
			}

			entry.isVolume = isVolume;
			entry.fade(step);
		}
	}

	BlastLevels::Choice
	BlastLevels::choiceOf (const Scenes::Component::BlastVolume * blast) const noexcept
	{
		const auto entry = std::ranges::find_if(m_entries, [blast] (const Entry & candidate) { return candidate.candidate.blast == blast; });

		if ( entry == m_entries.end() )
		{
			return {};
		}

		/* NOTE: Without a film the share is 0 (Entry::fade()): the place is not read. */
		return {.film = entry->candidate.film.value_or(0U), .share = entry->share};
	}
}
