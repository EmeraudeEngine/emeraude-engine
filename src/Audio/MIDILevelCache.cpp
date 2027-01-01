/*
 * src/Audio/MIDILevelCache.cpp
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

#include "MIDILevelCache.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <string>
#include <string_view>
#include <vector>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Hash/FNV1a.hpp"
#include "IO/CacheDirectory.hpp"
#include "IO/IO.hpp"
#include "Tracer.hpp"
#include "WaveFactory/MIDIRenderer.hpp"

namespace EmEn::Audio
{
	using namespace Base;

	namespace
	{
		/** @brief The layout of Entry. Raise it with any change of it, or of entryPath(). */
		constexpr uint32_t LayoutVersion{1};

		/** @brief What a file of the cache holds. The first three say which song it is for. */
		struct Entry final
		{
			uint64_t songHash{0};
			uint64_t songBytes{0};
			uint64_t soundfontHash{0};
			double seconds{0.0};
			float gain{1.0F};
			uint32_t unused{0};
		};

		using EntryBytes = std::array< std::byte, 40 >;

		static_assert(sizeof(Entry) == sizeof(EntryBytes), "A file of the cache must hold no padding.");

		/** @brief The longest song believed, in seconds: the renderer cuts at half an hour, what rings comes on top. */
		constexpr double LongestSong{3600.0};

		/** @brief Hashes a song, through a copy of it: at most a few hundred kilobytes. */
		[[nodiscard]]
		uint64_t
		hashOf (std::span< const std::byte > song) noexcept
		{
			std::string text(song.size(), '\0');

			std::ranges::transform(song, text.begin(), [] (std::byte byte) { return static_cast< char >(byte); });

			return Hash::FNV1a(text);
		}

		[[nodiscard]]
		std::filesystem::path
		entryPath (const std::filesystem::path & directory, const Entry & entry) noexcept
		{
			constexpr std::string_view Digits{"0123456789abcdef"};

			const auto key = entry.songHash ^ (entry.soundfontHash * 0x9E3779B97F4A7C15ULL);

			std::string filename;

			for ( uint32_t shift = 64; shift > 0; shift -= 4 )
			{
				filename += Digits[(key >> (shift - 4)) & 0xFU];
			}

			return directory / IO::u8path(filename + ".level");
		}

		/** @brief Reads the level of a song. @param wanted The song. */
		[[nodiscard]]
		std::optional< MIDILevel >
		readEntry (const std::filesystem::path & filepath, const Entry & wanted) noexcept
		{
			/* NOTE: The size first: a file of another size is no entry, and a missing one is the usual case, not an error. */
			if ( !IO::fileExists(filepath) || IO::filesize(filepath) != sizeof(EntryBytes) )
			{
				return std::nullopt;
			}

			std::vector< std::byte > content;

			if ( !IO::fileGetContents(filepath, content) || content.size() != sizeof(EntryBytes) )
			{
				return std::nullopt;
			}

			EntryBytes bytes{};
			std::ranges::copy(content, bytes.begin());

			const auto entry = std::bit_cast< Entry >(bytes);

			if ( entry.songHash != wanted.songHash || entry.songBytes != wanted.songBytes || entry.soundfontHash != wanted.soundfontHash )
			{
				return std::nullopt;
			}

			if ( !std::isfinite(entry.seconds) || entry.seconds < 0.0 || entry.seconds > LongestSong || !std::isfinite(entry.gain) || entry.gain <= 0.0F )
			{
				return std::nullopt;
			}

			return MIDILevel{.seconds = entry.seconds, .gain = entry.gain};
		}
	}

	void
	MIDILevelCache::open (const std::filesystem::path & directory) noexcept
	{
		m_directory.clear();

		const auto schema = "midi-levels layout " + std::to_string(LayoutVersion) + " sound " + std::to_string(WaveFactory::MIDIRenderer::SoundVersion);

		if ( IO::ensureCacheSchema(directory, schema) == IO::CacheSchemaStatus::Failed )
		{
			TraceWarning{ClassId} << "The directory '" << IO::toU8String(directory) << "' is not usable: the level of each MIDI song will be found again at every load.";

			return;
		}

		m_directory = directory;
	}

	std::optional< MIDILevel >
	MIDILevelCache::estimate (std::span< const std::byte > song, uint64_t soundfontHash, const WaveFactory::ReadOptions & options) const noexcept
	{
		Entry entry;
		std::filesystem::path filepath;

		if ( !m_directory.empty() )
		{
			entry.songHash = hashOf(song);
			entry.songBytes = song.size();
			entry.soundfontHash = soundfontHash;

			filepath = entryPath(m_directory, entry);

			if ( const auto level = readEntry(filepath, entry); level.has_value() )
			{
				return level;
			}
		}

		const auto estimation = WaveFactory::MIDIRenderer::estimate(song, options);

		if ( !estimation.has_value() )
		{
			return std::nullopt;
		}

		const MIDILevel level{.seconds = estimation->seconds, .gain = estimation->gain()};

		if ( !filepath.empty() )
		{
			entry.seconds = level.seconds;
			entry.gain = level.gain;

			if ( !IO::filePutContentsAside(filepath, std::bit_cast< EntryBytes >(entry)) )
			{
				TraceWarning{ClassId} << "Unable to keep the level of a MIDI song in '" << IO::toU8String(filepath) << "': it will be found again at the next load.";
			}
		}

		return level;
	}
}
