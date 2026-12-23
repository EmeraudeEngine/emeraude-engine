/*
 * src/Saphir/ShaderSourceResource.cpp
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

#include "ShaderSourceResource.hpp"

/* STL inclusions. */
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "FileSystem.hpp"
#include "Graphics/Renderer.hpp"
#include "IO/IO.hpp"
#include "PrimaryServices.hpp"
#include "Resources/ResourceTrait.hpp"
#include "ShaderManager.hpp"
#include "ShaderSource.hpp"
#include "ShaderSourceWatcher.hpp"
#include "Tracer.hpp"

namespace EmEn::Saphir
{
	using namespace Base;

	ShaderSourceResource::ShaderSourceResource (Resources::AbstractServiceProvider & serviceProvider, const std::string & name, uint32_t resourceFlags) noexcept
		: ResourceTrait{serviceProvider, name, resourceFlags}
	{

	}

	ShaderSourceResource::~ShaderSourceResource () = default;

	bool
	ShaderSourceResource::load () noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		return this->setLoadSuccess(true);
	}

	bool
	ShaderSourceResource::load (const std::filesystem::path & filepath) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		const auto & dataDirectories = this->serviceProvider().primaryServices().fileSystem().dataDirectories();

		/* NOTE: The includes are relative to the store, so the file must be in one: a downloaded shader is not accepted. */
		for ( const auto & directory : dataDirectories )
		{
			const auto relativePath = filepath.lexically_relative(directory / ShaderSource::StoreDirectory);

			if ( relativePath.empty() || !IO::confinedPath({}, relativePath) )
			{
				continue;
			}

			m_source = std::make_shared< ShaderSource >(IO::toGenericU8String(relativePath), dataDirectories);

			if ( m_source->read() == ShaderSource::ReadResult::Refused )
			{
				TraceError{ClassId} << "The shader source '" << m_source->path() << "' is refused: " << m_source->lastError() << " !";
			}

			this->serviceProvider().graphicsRenderer().shaderManager().sourceWatcher().add(m_source);

			return this->setLoadSuccess(true);
		}

		TraceError{ClassId} << "The shader source '" << IO::toU8String(filepath) << "' is not in the '" << ShaderSource::StoreDirectory << "' store of a data directory: refused !";

		return this->setLoadSuccess(false);
	}

	bool
	ShaderSourceResource::load (const Json::Value & /*data*/) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		TraceError{ClassId} << "The shader source '" << this->name() << "' must be a file of the '" << ShaderSource::StoreDirectory << "' store, not JSON data !";

		return this->setLoadSuccess(false);
	}

	size_t
	ShaderSourceResource::memoryOccupied () const noexcept
	{
		const auto content = m_source != nullptr ? m_source->content() : nullptr;

		return sizeof(*this) + (content != nullptr ? content->code.size() : 0);
	}

	bool
	ShaderSourceResource::onDependenciesLoaded (const std::stop_token & /*stopToken*/) noexcept
	{
		return true;
	}
}
