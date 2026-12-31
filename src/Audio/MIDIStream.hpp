/*
 * src/Audio/MIDIStream.hpp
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

/* STL inclusions. */
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <stop_token>
#include <vector>

/* Local inclusions for usages. */
#include "Mutex.hpp"
#include "StaticVector.hpp"
#include "Thread.hpp"
#include "ThreadSafety.hpp"
#include "WaveFactory/MIDILiveControls.hpp"
#include "WaveFactory/Types.hpp"

namespace EmEn::Audio
{
	class SoundfontResource;

	/** @brief A MIDI song ready to be rendered while it plays. Nothing in it changes once it is loaded. */
	struct MIDISong final
	{
		/** @brief The file, as it was read. */
		std::vector< std::byte > file;
		/** @brief The SoundFont that plays it; nullptr for the generated instruments. */
		std::shared_ptr< SoundfontResource > soundfont;
		/** @brief The sample rate of the playback. */
		Base::WaveFactory::Frequency frequency{Base::WaveFactory::Frequency::Invalid};
		/** @brief The length in sample frames, estimated: within half a second. */
		size_t frameCount{0};
		/** @brief What brings the song to the level of the other musics. */
		float gain{1.0F};
	};

	/**
	 * @brief Renders a MIDI song on its own thread, a second ahead of the playback; a song that is driven, a twentieth of a
	 * second ahead only: what is asked is heard soon (change()).
	 * @note The thread is the only one that touches the renderer. The others take what is ready: read() never waits for a
	 * rendering. The destructor stops the thread and waits for it, for the time of a stretch of 256 samples.
	 */
	class MIDIStream final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"MIDIStream"};

			/** @brief The channels of what is rendered. */
			static constexpr size_t ChannelCount{2};

			/**
			 * @brief Constructs a stream and starts to render.
			 * @param song The song, not null.
			 * @param startFrame The sample frame to start from.
			 * @param looping Whether the song starts again at its end.
			 * @param live How the song is driven at its start; nothing for a song played as it is written.
			 */
			MIDIStream (std::shared_ptr< const MIDISong > song, size_t startFrame, bool looping, const std::optional< Base::WaveFactory::MIDILiveSettings > & live) noexcept;

			/** @brief Takes the next samples, when they are ready.
			 * @param output Where, stereo interleaved.
			 * @return size_t The sample frames written: all of them, none when they are not ready yet, or what is left at the
			 * end of the song.
			 */
			[[nodiscard]]
			size_t read (std::span< int16_t > output) noexcept EMEN_EXCLUDES(m_access);

			/** @brief Returns whether the song is over and every sample of it was taken (or it could not be rendered). */
			[[nodiscard]]
			bool isFinished () const noexcept EMEN_EXCLUDES(m_access);

			/** @brief Returns the length of the song as it is written, in sample frames: exact once its end was rendered,
			 * estimated before. A driven song keeps the estimate, within half a second. */
			[[nodiscard]]
			size_t frameCount () const noexcept EMEN_EXCLUDES(m_access);

			/**
			 * @brief Returns where in the song a sample that was taken from the stream is.
			 * @note Two rounds of a loop do not always have the same length: after a seek, the reverb has another past and
			 * the tail dies earlier or later. And a driven song does not go at the pace of the playback. The place of each block
			 * in the song is kept, never derived.
			 * @param playedFrames The sample frames heard since the stream was opened.
			 * @return size_t The sample frame of the song, always under frameCount() (0 when that is 0).
			 */
			[[nodiscard]]
			size_t songPosition (size_t playedFrames) const noexcept EMEN_EXCLUDES(m_access);

			/**
			 * @brief Changes what happens at the end of the song.
			 * @note It is read when the end is RENDERED: a second at most before it is heard.
			 * @param state Whether the song starts again.
			 */
			void setLooping (bool state) noexcept EMEN_EXCLUDES(m_access);

			/**
			 * @brief Asks for a change of a driven song. It replaces the one not taken yet on the same thing.
			 * @param change The change.
			 * @return bool False when it is not valid, or when the song is not driven.
			 */
			[[nodiscard]]
			bool change (const Base::WaveFactory::MIDIChange & change) noexcept EMEN_EXCLUDES(m_access);

		private:

			/** @brief A block of samples and the part of the song it holds. */
			struct Block final
			{
				size_t firstFrame{0};	/* Counted from the opening of the stream. */
				size_t frames{0};
				size_t songPosition{0}; /* Of its first sample. */
				size_t songFrames{0};	/* The same as frames at the written speed. */
			};

			/** @brief The things a change may act on: the speed, each channel, each family. */
			static constexpr size_t ChangeCount{1 + Base::WaveFactory::MIDIChange::ChannelCount + Base::WaveFactory::InstrumentFamilyCount};

			/** @brief The body of the thread. */
			void run (const std::stop_token & stopToken) noexcept EMEN_EXCLUDES(m_access);

			/** @brief Says that nothing more will come. */
			void finish () noexcept EMEN_EXCLUDES(m_access);

			std::shared_ptr< const MIDISong > m_song;
			std::optional< Base::WaveFactory::MIDILiveSettings > m_live;
			size_t m_startFrame;
			size_t m_blockFrames; /* What the thread renders at once. */
			mutable Base::Mutex m_access;
			std::condition_variable_any m_roomMade;
			std::vector< int16_t > m_ring EMEN_GUARDED_BY(m_access); /* A second, stereo interleaved. */
			size_t m_first EMEN_GUARDED_BY(m_access){0}; /* The next sample to take. */
			size_t m_ready EMEN_GUARDED_BY(m_access){0}; /* The samples that wait. */
			size_t m_frameCount EMEN_GUARDED_BY(m_access);
			std::vector< Block > m_blocks EMEN_GUARDED_BY(m_access); /* The last ones rendered, a circle of fixed size. */
			size_t m_blockCount EMEN_GUARDED_BY(m_access){0}; /* Since the opening of the stream. */
			size_t m_renderedFrames EMEN_GUARDED_BY(m_access){0}; /* The same. */
			Base::StaticVector< Base::WaveFactory::MIDIChange, ChangeCount > m_changes EMEN_GUARDED_BY(m_access); /* To take. */
			bool m_looping EMEN_GUARDED_BY(m_access);
			bool m_finished EMEN_GUARDED_BY(m_access){false};
			/* NOTE: LAST on purpose: the thread uses every member above, it is stopped and joined first. */
			Base::Thread m_thread;
	};
}
