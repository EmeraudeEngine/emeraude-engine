/*
 * src/Audio/MIDIStream.cpp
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

#include "MIDIStream.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <ranges>
#include <span>
#include <stop_token>
#include <utility>

/* Local inclusions. */
#include "SoundfontResource.hpp"
#include "Tracer.hpp"
#include "WaveFactory/MIDIRenderer.hpp"
#include "WaveFactory/Types.hpp"

namespace EmEn::Audio
{
	using namespace Base;

	namespace
	{
		/** @brief What the thread renders at once, in sample frames. */
		constexpr size_t BlockFrames{1024};

		/** @brief The same for a driven song: it takes the changes before each block. */
		constexpr size_t LiveBlockFrames{512};

		/** @brief How long the place of a block is remembered, in seconds: longer than what waits to be heard. */
		constexpr size_t MemorySeconds{4};
	}

	MIDIStream::MIDIStream (std::shared_ptr< const MIDISong > song, size_t startFrame, bool looping, const std::optional< WaveFactory::MIDILiveSettings > & live) noexcept
		: m_song{std::move(song)},
		m_live{live},
		m_startFrame{startFrame},
		m_blockFrames{live.has_value() ? LiveBlockFrames : BlockFrames},
		m_ring(std::max< size_t >(live.has_value() ? m_song->frequency.hz() / 20 : m_song->frequency.hz(), m_blockFrames * 2) * ChannelCount),
		m_frameCount{m_song->frameCount},
		m_blocks((MemorySeconds * m_song->frequency.hz() / m_blockFrames) + 1),
		m_looping{looping}
	{
		if ( !m_thread.start([this] (const std::stop_token & stopToken) { this->run(stopToken); }) )
		{
			Tracer::error(ClassId, "Unable to start the thread that renders the song !");

			this->finish();
		}
	}

	size_t
	MIDIStream::read (std::span< int16_t > output) noexcept
	{
		size_t count = 0;

		{
			const MutexLock lock{m_access};

			if ( m_ready < output.size() && !m_finished )
			{
				return 0;
			}

			count = std::min(m_ready, output.size()) / ChannelCount * ChannelCount;

			const auto beforeWrap = std::min(count, m_ring.size() - m_first);
			const std::span< const int16_t > ring{m_ring};

			std::ranges::copy(ring.subspan(m_first, beforeWrap), output.begin());
			std::ranges::copy(ring.first(count - beforeWrap), output.subspan(beforeWrap).begin());

			m_first = (m_first + count) % m_ring.size();
			m_ready -= count;
		}

		m_roomMade.notify_one();

		return count / ChannelCount;
	}

	bool
	MIDIStream::isFinished () const noexcept
	{
		const MutexLock lock{m_access};

		return m_finished && m_ready == 0;
	}

	size_t
	MIDIStream::frameCount () const noexcept
	{
		const MutexLock lock{m_access};

		return m_frameCount;
	}

	size_t
	MIDIStream::songPosition (size_t playedFrames) const noexcept
	{
		const MutexLock lock{m_access};

		if ( m_frameCount == 0 )
		{
			return 0;
		}

		if ( m_blockCount == 0 )
		{
			return std::min(m_startFrame, m_frameCount - 1);
		}

		const std::span< const Block > blocks{m_blocks};

		/* From the last block back to the one that holds the sample, or to the oldest one remembered. */
		auto number = m_blockCount - 1;

		while ( blocks[number % blocks.size()].firstFrame > playedFrames && number > 0 && m_blockCount - number < blocks.size() )
		{
			--number;
		}

		const auto & block = blocks[number % blocks.size()];
		const auto inside = std::min(playedFrames - std::min(playedFrames, block.firstFrame), block.frames);

		return std::min(block.songPosition + (block.frames > 0 ? inside * block.songFrames / block.frames : 0), m_frameCount - 1);
	}

	void
	MIDIStream::setLooping (bool state) noexcept
	{
		const MutexLock lock{m_access};

		m_looping = state;
	}

	bool
	MIDIStream::change (const WaveFactory::MIDIChange & change) noexcept
	{
		if ( !m_live.has_value() || !change.isValid() )
		{
			return false;
		}

		const MutexLock lock{m_access};

		auto * const same = std::ranges::find_if(m_changes, [&change] (const WaveFactory::MIDIChange & candidate) {
			return candidate.target == change.target && (candidate.target == WaveFactory::MIDIChange::Target::Speed || candidate.index == change.index);
		});

		/* NOTE: One place for each thing that can change: there is always room for a new one. */
		if ( same != m_changes.end() )
		{
			*same = change;
		}
		else if ( !m_changes.full() )
		{
			m_changes.push_back(change);
		}

		return true;
	}

	void
	MIDIStream::finish () noexcept
	{
		const MutexLock lock{m_access};

		m_finished = true;
	}

	void
	MIDIStream::run (const std::stop_token & stopToken) noexcept
	{
		WaveFactory::ReadOptions options;
		options.synthesisFrequency = m_song->frequency;
		options.soundfont = m_song->soundfont != nullptr ? m_song->soundfont->handle() : nullptr;
		options.stopToken = stopToken;

		WaveFactory::MIDIRenderer renderer{options};

		if ( m_live.has_value() )
		{
			renderer.setLive(*m_live);
		}

		const auto startFrame = static_cast< uint32_t >(std::min< size_t >(m_startFrame, std::numeric_limits< uint32_t >::max()));

		if ( !renderer.open(m_song->file) || (startFrame > 0 && !renderer.seek(startFrame)) )
		{
			this->finish();

			return;
		}

		std::array< int16_t, BlockFrames * ChannelCount > samples{};
		const auto block = std::span{samples}.first(m_blockFrames * ChannelCount);

		while ( !stopToken.stop_requested() )
		{
			{
				const MutexLock lock{m_access};

				for ( const auto & change : m_changes )
				{
					/* NOTE: Valid: change() refuses the others. */
					static_cast< void >(renderer.change(change));
				}

				m_changes.clear();
			}

			const size_t songPosition = renderer.position();
			const auto frames = renderer.render(block, m_song->gain);
			const size_t songEnd = renderer.position();
			bool startAgain = false;

			{
				MutexLock lock{m_access};

				/* NOTE: Returns false when the stop is requested (the predicate still false). */
				if ( !m_roomMade.wait(lock, stopToken, [this] () EMEN_REQUIRES(m_access) {
					return m_ring.size() - m_ready >= m_blockFrames * ChannelCount;
				}) )
				{
					return;
				}

				const auto rendered = std::span< const int16_t >{block}.first(frames * ChannelCount);
				const auto next = (m_first + m_ready) % m_ring.size();
				const auto beforeWrap = std::min(rendered.size(), m_ring.size() - next);
				const std::span< int16_t > ring{m_ring};

				std::ranges::copy(rendered.first(beforeWrap), ring.subspan(next).begin());
				std::ranges::copy(rendered.subspan(beforeWrap), ring.begin());

				m_ready += rendered.size();

				std::span{m_blocks}[m_blockCount % m_blocks.size()] = {.firstFrame = m_renderedFrames, .frames = frames, .songPosition = songPosition, .songFrames = songEnd - std::min(songEnd, songPosition)};
				++m_blockCount;
				m_renderedFrames += frames;

				if ( renderer.isFinished() )
				{
					/* NOTE: What rings after a driven song depends on its speed, at each round: its length stays the one of the
					 * song as it is written, and its position waits there. */
					if ( !m_live.has_value() )
					{
						m_frameCount = renderer.position();
					}

					startAgain = m_looping;
				}
			}

			if ( frames == m_blockFrames )
			{
				continue;
			}

			/* The end of the song, or a stop. */
			if ( !startAgain || !renderer.seek(0) )
			{
				this->finish();

				return;
			}
		}
	}
}
