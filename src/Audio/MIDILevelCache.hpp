/*
 * src/Audio/MIDILevelCache.hpp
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
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>

/* Forward declarations. */
namespace EmEn::Base::WaveFactory
{
	struct ReadOptions;
}

namespace EmEn::Audio
{
	/** @brief What is known of a MIDI song before it is rendered. */
	struct MIDILevel final
	{
		/** @brief The length, what rings after the song included. */
		double seconds{0.0};
		/** @brief What brings the song to the level of the other musics. */
		float gain{1.0F};
	};

	/**
	 * @brief Keeps on disk the level and the length of the MIDI songs: finding them renders the whole song once
	 * (MIDIRenderer::estimate(), seconds for a heavy one).
	 * @note An entry is found by the CONTENT of the song and of its SoundFont, never by their names. The directory is
	 * emptied when the sound of the renderer changes (MIDIRenderer::SoundVersion).
	 * @note A missing, damaged or refused entry only costs the estimation. Without open(), or when it failed, every song
	 * is estimated.
	 * @note estimate() may be called by several threads at once, after open().
	 */
	class MIDILevelCache final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"MIDILevelCache"};

			/** @brief The directory, in the cache directory of the application. */
			static constexpr auto DirectoryName{"midi-levels"};

			/**
			 * @brief Opens the cache, and empties it when it was written for another sound.
			 * @param directory The directory, created when missing. It serves this cache only.
			 */
			void open (const std::filesystem::path & directory) noexcept;

			/**
			 * @brief Gives the level of a song: the one on disk, or else a new estimation, then kept.
			 * @param song The MIDI file.
			 * @param soundfontHash The hash of the content of the SoundFont that plays it, 0 for the generated instruments.
			 * @param options The options its rendering will have.
			 * @return std::optional< MIDILevel > Nothing when there is nothing to play, or when a stop was requested.
			 */
			[[nodiscard]]
			std::optional< MIDILevel > estimate (std::span< const std::byte > song, uint64_t soundfontHash, const Base::WaveFactory::ReadOptions & options) const noexcept;

		private:

			std::filesystem::path m_directory; /* Empty: nothing is kept. */
	};
}
