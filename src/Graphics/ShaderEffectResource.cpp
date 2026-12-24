/*
 * src/Graphics/ShaderEffectResource.cpp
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

#include "ShaderEffectResource.hpp"

/* STL inclusions. */
#include <algorithm>
#include <cstddef>
#include <memory>
#include <optional>
#include <string>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "FastJSON.hpp"
#include "Graphics/ShaderParameter.hpp"
#include "Resources/Container.hpp"
#include "Saphir/ShaderSourceResource.hpp"
#include "Tracer.hpp"

namespace EmEn::Graphics
{
	using namespace Base;

	ShaderEffectResource::ShaderEffectResource (Resources::AbstractServiceProvider & serviceProvider, const std::string & name, uint32_t resourceFlags) noexcept
		: ResourceTrait{serviceProvider, name, resourceFlags}
	{

	}

	ShaderEffectResource::~ShaderEffectResource () = default;

	bool
	ShaderEffectResource::load () noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		return this->setLoadSuccess(true);
	}

	bool
	ShaderEffectResource::load (const Json::Value & data) noexcept
	{
		if ( !this->beginLoading() )
		{
			return false;
		}

		if ( !data.isObject() )
		{
			TraceError{ClassId} << "The shader effect '" << this->name() << "' is not a JSON object !";

			return this->setLoadSuccess(false);
		}

		const auto sourceName = FastJSON::getValue< std::string >(data, JKSource);

		if ( !sourceName.has_value() || sourceName->empty() )
		{
			TraceError{ClassId} << "The shader effect '" << this->name() << "' has no '" << JKSource << "', the name of its GLSL file !";

			return this->setLoadSuccess(false);
		}

		if ( !this->parseRequirements(data) || !this->parseParameters(data) )
		{
			return this->setLoadSuccess(false);
		}

		auto * sources = this->serviceProvider().container< Saphir::ShaderSourceResource >();

		/* NOTE: An unknown name would give the neutral source, without a word about this effect. */
		if ( sources == nullptr || !sources->isResourceExists(*sourceName) )
		{
			TraceError{ClassId} << "The shader effect '" << this->name() << "' asks for the shader source '" << *sourceName << "', which does not exist !";

			return this->setLoadSuccess(false);
		}

		m_source = sources->getResource(*sourceName);

		return this->setLoadSuccess(this->addDependency(m_source));
	}

	bool
	ShaderEffectResource::parseRequirements (const Json::Value & data) noexcept
	{
		if ( !data.isMember(JKRequires) )
		{
			return true;
		}

		const auto & list = data[JKRequires];

		if ( !list.isArray() )
		{
			TraceError{ClassId} << "The '" << JKRequires << "' of the shader effect '" << this->name() << "' is not an array !";

			return false;
		}

		return std::ranges::all_of(list, [this] (const Json::Value & node) {
			const auto requirement = FastJSON::asValue< std::string >(node);

			if ( requirement == RequireDepth )
			{
				m_requiresDepth = true;
			}
			else if ( requirement == RequireNormals )
			{
				m_requiresNormals = true;
			}
			else
			{
				TraceError{ClassId} << "The shader effect '" << this->name() << "' requires '" << requirement.value_or("?") << "': only '" << RequireDepth << "' and '" << RequireNormals << "' exist !";

				return false;
			}

			return true;
		});
	}

	bool
	ShaderEffectResource::parseParameters (const Json::Value & data) noexcept
	{
		if ( !data.isMember(JKParameters) )
		{
			return true;
		}

		const auto & list = data[JKParameters];

		if ( !list.isObject() || list.size() > ShaderParameterList::MaxParameters )
		{
			TraceError{ClassId} << "The '" << JKParameters << "' of the shader effect '" << this->name() << "' must be an object of at most " << ShaderParameterList::MaxParameters << " parameters !";

			return false;
		}

		/* NOTE: jsoncpp sorts the names: the same file always gives the same block. */
		return std::ranges::all_of(list.getMemberNames(), [this, &list] (const std::string & name) {
			const auto * refusal = m_parameters.add(name, list[name]);

			if ( refusal != nullptr )
			{
				TraceError{ClassId} << "The parameter '" << name << "' of the shader effect '" << this->name() << "' is refused: " << refusal << " !";
			}

			return refusal == nullptr;
		});
	}

	size_t
	ShaderEffectResource::memoryOccupied () const noexcept
	{
		return sizeof(*this) + m_parameters.memoryOccupied();
	}

	bool
	ShaderEffectResource::onDependenciesLoaded (const std::stop_token & /*stopToken*/) noexcept
	{
		return true;
	}

	std::shared_ptr< const ShaderEffectResource::Content >
	ShaderEffectResource::runningSource () const noexcept
	{
		const MutexLock lock{m_buildAccess};

		return m_runningSource;
	}

	std::shared_ptr< const ShaderEffectResource::Content >
	ShaderEffectResource::claimBuild () noexcept
	{
		const auto & source = m_source != nullptr ? m_source->source() : nullptr;
		auto content = source != nullptr ? source->content() : nullptr;

		if ( content == nullptr )
		{
			return nullptr;
		}

		const MutexLock lock{m_buildAccess};

		if ( m_building || content == m_runningSource || content == m_refusedSource )
		{
			return nullptr;
		}

		m_building = true;

		return content;
	}

	void
	ShaderEffectResource::finishBuild (const std::shared_ptr< const Content > & content, BuildResult result) noexcept
	{
		const MutexLock lock{m_buildAccess};

		m_building = false;

		switch ( result )
		{
			case BuildResult::Compiled :
				m_runningSource = content;
				m_refusedSource.reset();
				break;

			case BuildResult::Refused :
				m_refusedSource = content;
				break;

			case BuildResult::Abandoned :
				break;
		}
	}
}
