/*
 * src/Graphics/ShaderEffectResource.hpp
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
#include <memory>
#include <string>
#include <string_view>
#include <vector>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions for inheritances. */
#include "Resources/ResourceTrait.hpp"

/* Local inclusions for usages. */
#include "Hash/FNV1a.hpp"
#include "Mutex.hpp"
#include "Resources/Types.hpp"
#include "Saphir/ShaderSource.hpp"
#include "ShaderEffectParameter.hpp"
#include "ThreadSafety.hpp"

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
		class ShaderSourceResource;
	}
}

namespace EmEn::Graphics
{
	/**
	 * @brief An effect of the final image written in a GLSL file: the file, and the parameters it declares with their defaults.
	 *
	 * A JSON file of the `ShaderEffects` data store. Several ones may name the same GLSL file. Shared: a camera uses it through a
	 * ShaderEffect, which has its own values.
	 *
	 * @code{.json}
	 * { "Source": "Effects/Bitmap", "Requires": ["Depth"], "Parameters": { "Brightness": { "Type": "Float", "Value": 0.0, "Min": -1.0, "Max": 1.0 } } }
	 * @endcode
	 *
	 * @note The JSON file is read once. The GLSL file can be edited while the effect is drawn: the version in use stays until
	 * the new one is compiled (runningSource()).
	 * @extends EmEn::Resources::ResourceTrait The base resource class.
	 */
	class EMEN_API ShaderEffectResource final : public Resources::ResourceTrait
	{
		friend class Resources::Container< ShaderEffectResource >;

		using ResourceTrait::load;

		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"ShaderEffectResource"};

			/** @brief Defines the resource dependency complexity. */
			static constexpr auto Complexity{Resources::DepComplexity::One};

			/* JSON keys. */
			static constexpr auto JKSource{"Source"};
			static constexpr auto JKRequires{"Requires"};
			static constexpr auto JKParameters{"Parameters"};
			static constexpr auto JKType{"Type"};
			static constexpr auto JKValue{"Value"};
			static constexpr auto JKMin{"Min"};
			static constexpr auto JKMax{"Max"};

			/** @brief What an effect can ask for in "Requires". */
			static constexpr std::string_view RequireDepth{"Depth"};
			static constexpr std::string_view RequireNormals{"Normals"};

			/** @brief The most parameters one effect can declare. */
			static constexpr size_t MaxParameters{32};

			/** @brief The most 32-bit words the parameters can take: MaxParameters vectors of four. */
			static constexpr size_t MaxParameterWords{MaxParameters * ShaderEffectValue::MaxWords};

			/** @brief The most characters of a parameter's name. */
			static constexpr size_t MaxNameLength{48};

			using Content = Saphir::ShaderSource::Content;

			/**
			 * @brief Constructs a shader effect resource.
			 * @param serviceProvider A reference to the service provider.
			 * @param name The name of the resource.
			 * @param resourceFlags The resource flag bits. Default none. (Unused yet)
			 */
			ShaderEffectResource (Resources::AbstractServiceProvider & serviceProvider, const std::string & name, uint32_t resourceFlags = 0) noexcept;

			/** @brief Destructor. */
			~ShaderEffectResource () override;

			/** @brief Copy constructor. */
			ShaderEffectResource (const ShaderEffectResource & copy) noexcept = delete;

			/** @brief Move constructor. */
			ShaderEffectResource (ShaderEffectResource && copy) noexcept = delete;

			/** @brief Copy assignment. @return ShaderEffectResource & */
			ShaderEffectResource & operator= (const ShaderEffectResource & copy) noexcept = delete;

			/** @brief Move assignment. @return ShaderEffectResource & */
			ShaderEffectResource & operator= (ShaderEffectResource && copy) noexcept = delete;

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
			 * @note The neutral resource has no source: an effect that uses it draws nothing.
			 */
			bool load () noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::load(const Json::Value &) */
			bool load (const Json::Value & data) noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::memoryOccupied() const noexcept */
			[[nodiscard]]
			size_t memoryOccupied () const noexcept override;

			/**
			 * @brief Returns the parameters, in the order of the uniform block.
			 * @pre The resource is loaded: the list no longer changes.
			 * @return const std::vector< ShaderEffectParameter > &
			 */
			[[nodiscard]]
			const std::vector< ShaderEffectParameter > &
			parameters () const noexcept
			{
				return m_parameters;
			}

			/**
			 * @brief Returns the members of the uniform block, one GLSL line per parameter. Empty without a parameter.
			 * @pre The resource is loaded.
			 * @return const std::string &
			 */
			[[nodiscard]]
			const std::string &
			parametersGLSL () const noexcept
			{
				return m_parametersGLSL;
			}

			/**
			 * @brief Returns whether the effect reads the depth of the scene.
			 * @pre The resource is loaded.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			requiresDepth () const noexcept
			{
				return m_requiresDepth;
			}

			/**
			 * @brief Returns whether the effect reads the normals of the scene.
			 * @pre The resource is loaded.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			requiresNormals () const noexcept
			{
				return m_requiresNormals;
			}

			/**
			 * @brief Returns the last version of the source that compiled: the one to draw.
			 * @note Thread-safe.
			 * @return std::shared_ptr< const Content > nullptr as long as none did.
			 */
			[[nodiscard]]
			std::shared_ptr< const Content > runningSource () const noexcept;

			/**
			 * @brief Takes the version of the source to compile, if there is a new one.
			 * @note Thread-safe. One compilation at a time: finishBuild() must follow. A version refused once is not given again.
			 * @pre The resource is loaded.
			 * @return std::shared_ptr< const Content > nullptr when there is nothing to do.
			 */
			[[nodiscard]]
			std::shared_ptr< const Content > claimBuild () noexcept;

			/** @brief How a compilation ended. */
			enum class BuildResult : uint8_t
			{
				Compiled, ///< The version becomes the running one.
				Refused, ///< It does not compile: the running one stays.
				Abandoned ///< It was not tried: it will be given again.
			};

			/**
			 * @brief Ends the compilation claimBuild() started.
			 * @note Thread-safe.
			 * @param content The version it gave.
			 * @param result The outcome.
			 */
			void finishBuild (const std::shared_ptr< const Content > & content, BuildResult result) noexcept;

		private:

			/** @copydoc EmEn::Resources::ResourceTrait::onDependenciesLoaded() */
			[[nodiscard]]
			bool onDependenciesLoaded (const std::stop_token & stopToken) noexcept override;

			/**
			 * @brief Reads the "Requires" array.
			 * @param data The root of the file.
			 * @return bool
			 */
			[[nodiscard]]
			bool parseRequirements (const Json::Value & data) noexcept;

			/**
			 * @brief Reads the "Parameters" object, and places each one in the uniform block.
			 * @param data The root of the file.
			 * @return bool
			 */
			[[nodiscard]]
			bool parseParameters (const Json::Value & data) noexcept;

			/**
			 * @brief Reads one parameter.
			 * @param name Its name.
			 * @param node Its description.
			 * @param parameter The parameter to fill.
			 * @return bool
			 */
			[[nodiscard]]
			bool parseParameter (const std::string & name, const Json::Value & node, ShaderEffectParameter & parameter) const noexcept;

			std::shared_ptr< Saphir::ShaderSourceResource > m_source;
			std::vector< ShaderEffectParameter > m_parameters;
			std::string m_parametersGLSL;
			mutable Base::Mutex m_buildAccess;
			std::shared_ptr< const Content > m_runningSource EMEN_GUARDED_BY(m_buildAccess);
			std::shared_ptr< const Content > m_refusedSource EMEN_GUARDED_BY(m_buildAccess);
			bool m_building EMEN_GUARDED_BY(m_buildAccess){false};
			bool m_requiresDepth{false};
			bool m_requiresNormals{false};
	};
}

/* Expose the resource manager as a convenient type. */
namespace EmEn::Resources
{
	using ShaderEffects = Container< Graphics::ShaderEffectResource >;
}
