/*
 * src/Audio/MusicResource.hpp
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
#include <filesystem>
#include <memory>
#include <stop_token>
#include <string>

/* Local inclusions for inheritances. */
#include "Resources/ResourceTrait.hpp"

/* Local inclusions for usages. */
#include "Hash/FNV1a.hpp"
#include "Resources/Types.hpp"
#include "WaveFactory/Types.hpp"
#include "WaveFactory/Wave.hpp"

/* Forward declarations. */

namespace EmEn::Resources
{
	template< typename resource_t >
	class Container;
}

namespace EmEn::Audio
{
	class SoundfontResource;
	struct MIDISong;
}

namespace EmEn::Audio
{
	/**
	 * @brief The music resource class: the decoded samples of a track and its metadata.
	 * @note A MIDI song holds no sample: it is rendered while it plays (midiSong(), MIDIStream).
	 * @note It holds no OpenAL buffer and no source plays it: the track mixer streams its samples (localData())
	 * through a ring of buffers of its own.
	 * @extends EmEn::Resources::ResourceTrait This is a loadable resource.
	 */
	class EMEN_API MusicResource final : public Resources::ResourceTrait
	{
		friend class Resources::Container< MusicResource >;

		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"MusicResource"};

			/** @brief Defines the resource dependency complexity. */
			static constexpr auto Complexity{Resources::DepComplexity::One};

			/**
			 * @brief Constructs a music resource.
			 * @param serviceProvider A reference to the service provider.
			 * @param name The name of the resource [std::move].
			 * @param resourceFlags The resource flag bits. Default none. (Unused yet)
			 */
			MusicResource (Resources::AbstractServiceProvider & serviceProvider, const std::string & name, uint32_t resourceFlags = 0) noexcept
				: ResourceTrait{serviceProvider, name, resourceFlags}
			{

			}

			/**
			 * @brief Returns the unique identifier for this class [Thread-safe].
			 * @return size_t
			 */
			static
			size_t
			getClassUID () noexcept
			{
				return Base::Hash::FNV1a(ClassId);
			}

			/** @copydoc EmEn::Base::ObservableTrait::classUID() const */
			[[nodiscard]]
			size_t
			classUID () const noexcept override
			{
				return getClassUID();
			}

			/** @copydoc EmEn::Base::ObservableTrait::is() const */
			[[nodiscard]]
			bool
			is (size_t classUID) const noexcept override
			{
				return classUID == getClassUID();
			}

			/** @copydoc EmEn::Resources::ResourceTrait::classLabel() const */
			[[nodiscard]]
			const char *
			classLabel () const noexcept override
			{
				return ClassId;
			}

			/** @copydoc EmEn::Resources::ResourceTrait::load() */
			bool load () noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::load(const std::filesystem::path &) */
			bool load (const std::filesystem::path & filepath) noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::load(const Json::Value &) */
			bool load (const Json::Value & data) noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::memoryOccupied() const noexcept */
			[[nodiscard]]
			size_t
			memoryOccupied () const noexcept override
			{
				return sizeof(*this) + m_localData.bytes< size_t >() + this->midiBytes();
			}

			/**
			 * @brief Returns the MIDI song to render while it plays (MIDIStream).
			 * @note [Thread-safe] Nothing until the resource is loaded.
			 * @return std::shared_ptr< const MIDISong > nullptr for a music that holds its samples (localData()).
			 */
			[[nodiscard]]
			std::shared_ptr< const MIDISong >
			midiSong () const noexcept
			{
				return this->isLoaded() ? m_midiSong : nullptr;
			}

			/**
			 * @brief Returns the sample rate of the music.
			 * @return Base::WaveFactory::Frequency
			 */
			[[nodiscard]]
			Base::WaveFactory::Frequency
			frequency () const noexcept
			{
				return m_frequency;
			}

			/**
			 * @brief Returns the local data. Empty for a MIDI song (midiSong()).
			 * @return const Libraries::WaveFactory::Wave< int16_t > &
			 */
			[[nodiscard]]
			const Base::WaveFactory::Wave< int16_t > &
			localData () const noexcept
			{
				return m_localData;
			}

			/**
			 * @brief Returns the local data.
			 * @return Libraries::WaveFactory::Wave< int16_t > &
			 */
			Base::WaveFactory::Wave< int16_t > &
			localData () noexcept
			{
				return m_localData;
			}

			/**
			 * @brief Returns the title of the music.
			 * @note Falls back to the resource name (filename-derived) when no ID3/metadata title is available.
			 *	   Useful for formats without tag support (e.g. MIDI) where m_title remains at its default.
			 * @note [Thread-safe] The resource name until the resource is loaded: the loading thread writes the metadata,
			 * isLoaded() publishes it (any thread may ask: the track mixer, the console).
			 * @return const std::string &
			 */
			[[nodiscard]]
			const std::string &
			title () const noexcept
			{
				if ( !this->isLoaded() || m_title.empty() || m_title == DefaultInfo )
				{
					return this->name();
				}

				return m_title;
			}

			/**
			 * @brief Returns the artist of the music.
			 * @note [Thread-safe] "Unknown" until the resource is loaded (see title()).
			 * @return const std::string &
			 */
			[[nodiscard]]
			const std::string &
			artist () const noexcept
			{
				static const std::string Unknown{DefaultInfo};

				return this->isLoaded() ? m_artist : Unknown;
			}

			/**
			 * @brief Returns the duration of the music in seconds.
			 * @note [Thread-safe] Zero until the resource is loaded: the loading thread fills the samples, isLoaded()
			 * publishes them (a read during a MIDI rendering raced, found by the TrackMixer TSan stress, 2026-10-12). Within
			 * half a second for a MIDI song.
			 * @return float
			 */
			[[nodiscard]]
			float duration () const noexcept;

		private:

			/** @copydoc EmEn::Resources::ResourceTrait::onDependenciesLoaded() */
			[[nodiscard]]
			bool onDependenciesLoaded (const std::stop_token & stopToken) noexcept override;

			/**
			 * @brief Reads the music file metadata.
			 * @param filepath A reference to a filesystem path.
			 */
			void readMetaData (const std::filesystem::path & filepath) noexcept;

			/**
			 * @brief Reads a MIDI file and finds its level and its length: it is rendered later, while it plays.
			 * @param filepath The file.
			 * @param soundfont The loaded SoundFont that plays it, or nullptr for the generated instruments.
			 * @param stopToken The stop token of the load task: given up once a stop is requested, without an error line.
			 * @return bool
			 */
			[[nodiscard]]
			bool prepareMidi (const std::filesystem::path & filepath, const std::shared_ptr< SoundfontResource > & soundfont, const std::stop_token & stopToken) noexcept;

			/** @brief Returns the memory of the MIDI song. */
			[[nodiscard]]
			size_t midiBytes () const noexcept;

			static constexpr auto DefaultInfo{"Unknown"};

			Base::WaveFactory::Wave< int16_t > m_localData;
			std::shared_ptr< const MIDISong > m_midiSong;
			std::string m_title{DefaultInfo};
			std::string m_artist{DefaultInfo};
			Base::WaveFactory::Frequency m_frequency{Base::WaveFactory::Frequency::Invalid};
			std::filesystem::path m_pendingMidiPath; ///< Path to MIDI file awaiting soundfont dependency.
			std::shared_ptr< SoundfontResource > m_soundfontDependency; ///< Reference to the soundfont dependency.
	};
}

/* Expose the resource manager as a convenient type. */
namespace EmEn::Resources
{
	using Musics = Container< Audio::MusicResource >;
}
