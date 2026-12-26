/*
 * src/Scenes/BlastPresetResource.hpp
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
#include <string>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions for inheritances. */
#include "Resources/ResourceTrait.hpp"

/* Local inclusions for usages. */
#include "Component/BlastVolume.hpp"
#include "Graphics/BlastField.hpp"
#include "Hash/FNV1a.hpp"
#include "Resources/Types.hpp"

namespace EmEn::Resources
{
	template< typename resource_t >
	class Container;
}

namespace EmEn::Scenes
{
	/**
	 * @brief An explosion written in a file: a barrel, a grenade, a missile (owner decision, 2026-12-25; engine item
	 * fire-and-explosion-volumes).
	 * @extends EmEn::Resources::ResourceTrait The base resource class.
	 * @note The document (data store `BlastPresets`). Every key is optional, an absent one keeps the value of the default explosion,
	 * a petrol barrel; what each one means and its range: Component::BlastVolume::Look and Emission.
	 * @code{.json}
	 * {
	 *   "Radius": 4.0, "Violence": 1.0,
	 *   "JetCount": 1.0, "JetLength": 1.0,
	 *   "FireDuration": 1.0, "Flash": 45.0, "LuminousPower": 12000000.0, "Contrast": 1.0,
	 *   "ColdestTemperature": 800.0, "HottestTemperature": 2300.0, "Ramp": "name of an emission ramp, instead of the temperatures",
	 *   "SmokeAmount": 10.0, "SmokeDuration": 1.0, "SmokeColor": [0.2, 0.19, 0.2], "Mushroom": 1.0,
	 *   "Dust": 1.0, "DustColor": [0.6, 0.52, 0.42], "GroundContact": 1.0
	 * }
	 * @endcode
	 * A key of a wrong type, a value out of its range or an unknown key refuses the whole document (traced): a typing error is never
	 * a silent default.
	 * @note The light of the explosion is measured while the resource loads, on the loader's thread: an explosion built from a loaded
	 * preset costs nothing more.
	 * @note Immutable once loaded: read by any thread after the resource is loaded (its status publishes it).
	 */
	class EMEN_API BlastPresetResource final : public Resources::ResourceTrait
	{
		friend class Resources::Container< BlastPresetResource >;

		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"BlastPresetResource"};

			/** @brief Defines the resource dependency complexity. */
			static constexpr auto Complexity{Resources::DepComplexity::One};

			/**
			 * @brief Constructs a blast preset resource.
			 * @param serviceProvider A reference to the service provider.
			 * @param name The name of the resource [std::move].
			 * @param resourceFlags The resource flag bits. Default none. (Unused yet)
			 */
			BlastPresetResource (Resources::AbstractServiceProvider & serviceProvider, const std::string & name, uint32_t resourceFlags = 0) noexcept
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

			/** @copydoc EmEn::Resources::ResourceTrait::load()
			 * @note The neutral resource: a petrol barrel. */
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
				return sizeof(*this) + (2 * sizeof(Graphics::BlastField::LightCurve));
			}

			/**
			 * @brief Returns the preset.
			 * @return const Component::BlastVolume::Preset &
			 */
			[[nodiscard]]
			const Component::BlastVolume::Preset &
			preset () const noexcept
			{
				return m_preset;
			}

			/**
			 * @brief Returns the same explosion bursting in the air (Look::groundContact = 0), its light measured too.
			 * @return const Component::BlastVolume::Preset &
			 */
			[[nodiscard]]
			const Component::BlastVolume::Preset &
			airBurst () const noexcept
			{
				return m_airBurst;
			}

			/**
			 * @brief Writes a preset as the document of a file: what was tuned live is kept by saving this.
			 * @param preset A reference to the preset.
			 * @return Json::Value
			 */
			[[nodiscard]]
			static Json::Value toJson (const Component::BlastVolume::Preset & preset) noexcept;

		private:

			/** @copydoc EmEn::Resources::ResourceTrait::onDependenciesLoaded() */
			[[nodiscard]]
			bool onDependenciesLoaded (const std::stop_token & stopToken) noexcept override;

			/**
			 * @brief Parses a preset document.
			 * @param data A reference to the document's root.
			 * @return bool False (traced, with the key at fault) when the document describes no explosion.
			 */
			[[nodiscard]]
			bool parse (const Json::Value & data) noexcept;

			Component::BlastVolume::Preset m_preset;
			Component::BlastVolume::Preset m_airBurst;
	};
}

/* Expose the resource manager as a convenient type. */
namespace EmEn::Resources
{
	using BlastPresets = Container< Scenes::BlastPresetResource >;
}
