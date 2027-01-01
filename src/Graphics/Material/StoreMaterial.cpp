/*
 * src/Graphics/Material/StoreMaterial.cpp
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

#include "StoreMaterial.hpp"

/* STL inclusions. */
#include <algorithm>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions. */
#include "FastJSON.hpp"
#include "Materials.hpp"
#include "Resources/Container.hpp"
#include "Resources/ResourceTrait.hpp"
#include "LayeredResource.hpp"
#include "ShaderResource.hpp"
#include "StandardResource.hpp"

namespace EmEn::Graphics::Material
{
	namespace
	{
		template< typename material_t >
		[[nodiscard]]
		std::shared_ptr< Interface >
		fromContainer (Resources::AbstractServiceProvider & serviceProvider, const std::string & name) noexcept
		{
			auto * container = serviceProvider.container< material_t >();

			return container != nullptr ? container->getResource(name) : nullptr;
		}

		template< typename material_t >
		[[nodiscard]]
		bool
		isLoaded (Resources::AbstractServiceProvider & serviceProvider, const std::string & name) noexcept
		{
			const auto * container = serviceProvider.container< material_t >();

			return container != nullptr && container->isResourceLoaded(name);
		}
	}

	bool
	isStoreMaterial (std::string_view classId) noexcept
	{
		return std::ranges::any_of(Types, [classId] (std::string_view type) { return type == classId; });
	}

	std::shared_ptr< Interface >
	getStoreMaterial (Resources::AbstractServiceProvider & serviceProvider, std::string_view classId, const std::string & name) noexcept
	{
		if ( classId == StandardResource::ClassId )
		{
			return fromContainer< StandardResource >(serviceProvider, name);
		}

		if ( classId == ShaderResource::ClassId )
		{
			return fromContainer< ShaderResource >(serviceProvider, name);
		}

		if ( classId == LayeredResource::ClassId )
		{
			return fromContainer< LayeredResource >(serviceProvider, name);
		}

		return nullptr;
	}

	std::optional< std::string_view >
	storeMaterialClass (Resources::AbstractServiceProvider & serviceProvider, const std::string & name) noexcept
	{
		/* NOTE: The classes share ONE store of files (Resources::Manager), any of their containers answers for it. */
		const auto * container = serviceProvider.container< ShaderResource >();

		if ( container == nullptr )
		{
			return std::nullopt;
		}

		if ( const auto filepath = container->localFilepath(name); filepath.has_value() )
		{
			const auto root = Base::FastJSON::getRootFromFile(*filepath);

			if ( root.has_value() && root->isObject() && ( root->isMember(ShaderResource::JKSource) || root->isMember(ShaderResource::JKParent) ) )
			{
				return ShaderResource::ClassId;
			}

			if ( root.has_value() && root->isObject() && root->isMember(LayeredResource::JKLayers) )
			{
				return LayeredResource::ClassId;
			}

			return StandardResource::ClassId;
		}

		/* No file: a material made by the application is in the container of its class only. */
		if ( isLoaded< StandardResource >(serviceProvider, name) )
		{
			return StandardResource::ClassId;
		}

		if ( isLoaded< ShaderResource >(serviceProvider, name) )
		{
			return ShaderResource::ClassId;
		}

		if ( isLoaded< LayeredResource >(serviceProvider, name) )
		{
			return LayeredResource::ClassId;
		}

		/* An entry of the store which is not a file (direct data, a URL). */
		if ( container->isResourceExists(name) )
		{
			return StandardResource::ClassId;
		}

		return std::nullopt;
	}
}
