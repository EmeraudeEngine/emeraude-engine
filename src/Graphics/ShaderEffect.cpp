/*
 * src/Graphics/ShaderEffect.cpp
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

#include "ShaderEffect.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <string_view>
#include <utility>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/ShaderEffectParameter.hpp"
#include "ShaderEffectResource.hpp"
#include "Tracer.hpp"

namespace EmEn::Graphics
{
	using namespace Base;

	ShaderEffect::ShaderEffect (std::shared_ptr< ShaderEffectResource > resource) noexcept
		: m_resource{std::move(resource)}
	{

	}

	ShaderEffect::~ShaderEffect () = default;

	bool
	ShaderEffect::requiresDepth () const noexcept
	{
		return m_resource != nullptr && m_resource->isLoaded() && m_resource->requiresDepth();
	}

	bool
	ShaderEffect::requiresNormals () const noexcept
	{
		return m_resource != nullptr && m_resource->isLoaded() && m_resource->requiresNormals();
	}

	bool
	ShaderEffect::setParameter (std::string_view name, const ShaderEffectValue & value) noexcept
	{
		if ( m_resource == nullptr )
		{
			return false;
		}

		if ( !value.isFinite() )
		{
			TraceWarning{ClassId} << "The value of the parameter '" << name << "' is not finite: refused !";

			return false;
		}

		const MutexLock lock{m_valuesAccess};

		if ( m_resource->isLoaded() )
		{
			this->resolveValues();

			return this->assign(name, value);
		}

		if ( const auto pendingIt = std::ranges::find_if(m_pendingValues, [name] (const auto & pending) {return pending.first == name;}); pendingIt != m_pendingValues.end() )
		{
			pendingIt->second = value;

			return true;
		}

		/* NOTE: More names than a file can declare: some are wrong, and a file that failed would let them grow forever. */
		if ( m_pendingValues.size() >= ShaderEffectResource::MaxParameters )
		{
			return false;
		}

		m_pendingValues.emplace_back(name, value);

		return true;
	}

	std::optional< ShaderEffectValue >
	ShaderEffect::parameter (std::string_view name) const noexcept
	{
		if ( m_resource == nullptr || !m_resource->isLoaded() )
		{
			return std::nullopt;
		}

		const MutexLock lock{m_valuesAccess};

		this->resolveValues();

		const auto & parameters = m_resource->parameters();
		const auto parameterIt = std::ranges::find(parameters, name, &ShaderEffectParameter::name);

		if ( parameterIt == parameters.cend() )
		{
			return std::nullopt;
		}

		return *std::next(m_values.cbegin(), std::distance(parameters.cbegin(), parameterIt));
	}

	void
	ShaderEffect::captureValues (std::span< uint32_t > words) const noexcept
	{
		const MutexLock lock{m_valuesAccess};

		this->resolveValues();

		auto valueIt = m_values.cbegin();

		for ( const auto & parameter : m_resource->parameters() )
		{
			const auto count = size_t{wordCount(parameter.defaultValue.type())};

			if ( parameter.offset + count <= words.size() )
			{
				std::ranges::copy(valueIt->words() | std::views::take(count), words.subspan(parameter.offset, count).begin());
			}

			++valueIt;
		}
	}

	void
	ShaderEffect::resolveValues () const noexcept
	{
		if ( m_resolved )
		{
			return;
		}

		m_resolved = true;

		m_values.reserve(m_resource->parameters().size());

		for ( const auto & parameter : m_resource->parameters() )
		{
			m_values.emplace_back(parameter.defaultValue);
		}

		for ( const auto & [name, value] : std::exchange(m_pendingValues, {}) )
		{
			this->assign(name, value);
		}
	}

	bool
	ShaderEffect::assign (std::string_view name, ShaderEffectValue value) const noexcept
	{
		const auto & parameters = m_resource->parameters();
		const auto parameterIt = std::ranges::find(parameters, name, &ShaderEffectParameter::name);

		if ( parameterIt == parameters.cend() )
		{
			TraceWarning{ClassId} << "The shader effect '" << m_resource->name() << "' has no parameter '" << name << "' !";

			return false;
		}

		if ( const auto type = parameterIt->defaultValue.type(); value.type() != type )
		{
			TraceWarning{ClassId} << "The parameter '" << name << "' of the shader effect '" << m_resource->name() << "' is a " << to_cstring(type) << ", not a " << to_cstring(value.type()) << " !";

			return false;
		}

		value.clamp(parameterIt->minimum, parameterIt->maximum);

		*std::next(m_values.begin(), std::distance(parameters.cbegin(), parameterIt)) = value;

		return true;
	}
}
