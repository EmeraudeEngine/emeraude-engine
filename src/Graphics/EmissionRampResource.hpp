/*
 * src/Graphics/EmissionRampResource.hpp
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
#include "Hash/FNV1a.hpp"
#include "PixelFactory/EmissionRamp.hpp"
#include "Resources/Types.hpp"

namespace EmEn::Resources
{
	template< typename resource_t >
	class Container;
}

namespace EmEn::Graphics
{
	/**
	 * @brief An artist's emission ramp: what a fire or a blast emits against its heat, written in a file and shared by every
	 * volume that names it (owner decision, 2026-12-25; engine item fire-and-explosion-volumes).
	 * @extends EmEn::Resources::ResourceTrait The base resource class.
	 * @note The document (data store `EmissionRamps`), its stops from the coldest to the hottest:
	 * @code{.json}
	 * { "Stops": [
	 *   { "Heat": 0.0, "Color": [0.4, 0.0, 0.0], "Luminance": 0.0 },
	 *   { "Heat": 1.0, "Color": [1.0, 0.8, 0.3], "Luminance": 20000.0 } ] }
	 * @endcode
	 * `Heat` is in [0, 1]; `Color` is the hue only, taken raw as every light's colour; `Luminance` is in cd/m² (nits). What the
	 * ramp does between two stops and what it refuses: Base::PixelFactory::EmissionRamp::fromStops().
	 * @note The default resource is the physical ramp, the black body: a volume which names nothing, or a file that is refused,
	 * burns like a real fire.
	 * @note Immutable once loaded: read by any thread after the resource is loaded (its status publishes it).
	 */
	class EMEN_API EmissionRampResource final : public Resources::ResourceTrait
	{
		friend class Resources::Container< EmissionRampResource >;

		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"EmissionRampResource"};

			/** @brief Defines the resource dependency complexity. */
			static constexpr auto Complexity{Resources::DepComplexity::None};

			/* JSON keys. */
			static constexpr auto JKStops{"Stops"};
			static constexpr auto JKHeat{"Heat"};
			static constexpr auto JKColor{"Color"};
			static constexpr auto JKLuminance{"Luminance"};

			/**
			 * @brief Constructs an emission ramp resource.
			 * @param serviceProvider A reference to the service provider.
			 * @param name The name of the resource [std::move].
			 * @param resourceFlags The resource flag bits. Default none. (Unused yet)
			 */
			EmissionRampResource (Resources::AbstractServiceProvider & serviceProvider, const std::string & name, uint32_t resourceFlags = 0) noexcept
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
			 * @note The neutral resource: the black body. */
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
				return sizeof(*this);
			}

			/**
			 * @brief Returns the ramp.
			 * @return const Base::PixelFactory::EmissionRamp &
			 */
			[[nodiscard]]
			const Base::PixelFactory::EmissionRamp &
			ramp () const noexcept
			{
				return m_ramp;
			}

		private:

			/**
			 * @brief Parses a ramp document.
			 * @param data A reference to the document's root.
			 * @return bool False (traced, with the stop at fault when one is) when the document describes no ramp.
			 */
			[[nodiscard]]
			bool parse (const Json::Value & data) noexcept;

			Base::PixelFactory::EmissionRamp m_ramp;
	};
}

/* Expose the resource manager as a convenient type. */
namespace EmEn::Resources
{
	using EmissionRamps = Container< Graphics::EmissionRampResource >;
}
