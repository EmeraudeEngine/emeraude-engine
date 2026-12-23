/*
 * src/Saphir/ShaderSourceResource.hpp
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
#include <cstdint>
#include <memory>
#include <string>

/* Local inclusions for inheritances. */
#include "Resources/ResourceTrait.hpp"

/* Local inclusions for usages. */
#include "Hash/FNV1a.hpp"
#include "Resources/Types.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Resources
	{
		template< typename resource_t >
		class Container;
	}

	namespace Saphir
	{
		class ShaderSource;
	}
}

namespace EmEn::Saphir
{
	/**
	 * @brief A GLSL file of the `Shaders` data store, with what it includes.
	 *
	 * The resource is Loaded as soon as its file is one of the store, even when its text is refused (a missing include…): the
	 * source then has no content, and gets one when its author corrects the file (docs/saphir-v2-proposal.md § 6).
	 * A user treats a source without content as a failed shader.
	 *
	 * @extends EmEn::Resources::ResourceTrait The base resource class.
	 */
	class EMEN_API ShaderSourceResource final : public Resources::ResourceTrait
	{
		friend class Resources::Container< ShaderSourceResource >;

		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"ShaderSourceResource"};

			/** @brief Defines the resource dependency complexity. */
			static constexpr auto Complexity{Resources::DepComplexity::None};

			/**
			 * @brief Constructs a shader source resource.
			 * @param serviceProvider A reference to the service provider.
			 * @param name The name of the resource.
			 * @param resourceFlags The resource flag bits. Default none. (Unused yet)
			 */
			ShaderSourceResource (Resources::AbstractServiceProvider & serviceProvider, const std::string & name, uint32_t resourceFlags = 0) noexcept;

			/** @brief Destructor. */
			~ShaderSourceResource () override;

			/** @brief Copy constructor. */
			ShaderSourceResource (const ShaderSourceResource & copy) noexcept = delete;

			/** @brief Move constructor. */
			ShaderSourceResource (ShaderSourceResource && copy) noexcept = delete;

			/** @brief Copy assignment. @return ShaderSourceResource & */
			ShaderSourceResource & operator= (const ShaderSourceResource & copy) noexcept = delete;

			/** @brief Move assignment. @return ShaderSourceResource & */
			ShaderSourceResource & operator= (ShaderSourceResource && copy) noexcept = delete;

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

			/**
			 * @copydoc EmEn::Resources::ResourceTrait::load()
			 * @note The neutral resource has no source: a shader is written for a purpose, none fits all.
			 */
			bool load () noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::load(const std::filesystem::path &) */
			bool load (const std::filesystem::path & filepath) noexcept override;

			/**
			 * @copydoc EmEn::Resources::ResourceTrait::load(const Json::Value &)
			 * @note Always refused: a shader source is a file.
			 */
			bool load (const Json::Value & data) noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::memoryOccupied() const noexcept */
			[[nodiscard]]
			size_t memoryOccupied () const noexcept override;

			/**
			 * @brief Returns the source.
			 * @pre The resource is loaded.
			 * @return const std::shared_ptr< ShaderSource > & nullptr for the neutral resource.
			 */
			[[nodiscard]]
			const std::shared_ptr< ShaderSource > &
			source () const noexcept
			{
				return m_source;
			}

		private:

			/** @copydoc EmEn::Resources::ResourceTrait::onDependenciesLoaded() */
			[[nodiscard]]
			bool onDependenciesLoaded (const std::stop_token & stopToken) noexcept override;

			std::shared_ptr< ShaderSource > m_source;
	};
}

/* Expose the resource manager as a convenient type. */
namespace EmEn::Resources
{
	using ShaderSources = Container< Saphir::ShaderSourceResource >;
}
