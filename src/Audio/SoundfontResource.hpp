/*
 * src/Audio/SoundfontResource.hpp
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
#include <string>

/* Local inclusions for inheritances. */
#include "Resources/ResourceTrait.hpp"

/* Forward declaration for TinySoundFont. */
struct tsf;

/* Local inclusions for usages. */
#include "Hash/FNV1a.hpp"
#include "Resources/Types.hpp"

/* Forward declarations. */
namespace EmEn::Resources
{
	template< typename resource_t >
	class Container;
}

namespace EmEn::Audio
{
	/**
	 * @brief Resource class for SoundFont 2 (SF2) files.
	 * @extends EmEn::Resources::ResourceTrait The base resource class.
	 * @note SoundFont files contain instrument samples for high-quality MIDI rendering.
	 * When no SF2 file is loaded (neutral resource), MIDI rendering falls back to additive synthesis.
	 */
	class EMEN_API SoundfontResource final : public Resources::ResourceTrait
	{
		friend class Resources::Container< SoundfontResource >;

		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"SoundfontResource"};

			/** @brief Defines the resource dependency complexity. */
			static constexpr auto Complexity{Resources::DepComplexity::None};

			/**
			 * @brief Constructs a soundfont resource.
			 * @param serviceProvider A reference to the service provider.
			 * @param name The name of the resource [std::move].
			 * @param resourceFlags The resource flag bits. Default none. (Unused yet)
			 */
			SoundfontResource (Resources::AbstractServiceProvider & serviceProvider, const std::string & name, uint32_t resourceFlags = 0) noexcept
				: ResourceTrait{serviceProvider, name, resourceFlags}
			{

			}

			/**
			 * @brief Destructor. Releases the TinySoundFont handle.
			 */
			~SoundfontResource () override;

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			SoundfontResource (const SoundfontResource & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			SoundfontResource (SoundfontResource && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return SoundfontResource &
			 */
			SoundfontResource & operator= (const SoundfontResource & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return SoundfontResource &
			 */
			SoundfontResource & operator= (SoundfontResource && copy) noexcept = delete;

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

			/**
			 * @copydoc EmEn::Resources::ResourceTrait::memoryOccupied() const noexcept
			 * @note An estimate: TinySoundFont does not tell the size of the samples it holds.
			 */
			[[nodiscard]]
			size_t
			memoryOccupied () const noexcept override
			{
				return sizeof(*this) + m_sampleBytes;
			}

			/**
			 * @brief Returns the TinySoundFont handle for rendering.
			 * @return tsf* Pointer to TSF handle, or nullptr if no soundfont loaded.
			 * @note The handle is owned by this resource and must not be freed by the caller.
			 */
			[[nodiscard]]
			tsf *
			handle () const noexcept
			{
				return m_tsf;
			}

			/**
			 * @brief Checks if a valid soundfont is loaded.
			 * @return bool True if a soundfont is loaded and ready for use.
			 */
			[[nodiscard]]
			bool
			isValid () const noexcept
			{
				return m_tsf != nullptr;
			}

			/**
			 * @brief Returns the hash of the content of the file.
			 * @return uint64_t 0 when no soundfont is loaded.
			 */
			[[nodiscard]]
			uint64_t
			contentHash () const noexcept
			{
				return m_contentHash;
			}

			/**
			 * @brief Returns the number of presets in the soundfont.
			 * @return int Number of presets, or 0 if no soundfont loaded.
			 */
			[[nodiscard]]
			int presetCount () const noexcept;

			/**
			 * @brief Returns the name of a preset.
			 * @param presetIndex The index of the preset (0 to presetCount()-1).
			 * @return std::string The preset name, or empty string if invalid index.
			 */
			[[nodiscard]]
			std::string presetName (int presetIndex) const noexcept;

		private:

			/** @brief The store a JSON soundfont definition resolves its `file` in. */
			static constexpr auto SoundBanksStore{"data-stores/SoundBanks"};

			/**
			 * @brief Reads and parses a SF2 file into this resource.
			 * @param filepath The resolved file path.
			 * @return bool
			 */
			[[nodiscard]]
			bool readSoundfont (const std::filesystem::path & filepath) noexcept;

			/** @copydoc EmEn::Resources::ResourceTrait::onDependenciesLoaded() */
			[[nodiscard]]
			bool onDependenciesLoaded (const std::stop_token & stopToken) noexcept override;

			tsf * m_tsf{nullptr};
			uint64_t m_contentHash{0};
			size_t m_sampleBytes{0}; ///< The estimated size of the samples TinySoundFont holds.
	};
}

/* Expose the resource manager as a convenient type. */
namespace EmEn::Resources
{
	using Soundfonts = Container< Audio::SoundfontResource >;
}
