/*
 * src/Graphics/ShaderEffectParameter.cpp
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

#include "ShaderEffectParameter.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <optional>
#include <ranges>
#include <string_view>

namespace EmEn::Graphics
{
	namespace
	{
		/** @brief Every type, in the order of the enumeration. */
		constexpr std::array AllTypes{
			ShaderEffectParameterType::Float,
			ShaderEffectParameterType::Integer,
			ShaderEffectParameterType::Boolean,
			ShaderEffectParameterType::Vector2,
			ShaderEffectParameterType::Vector3,
			ShaderEffectParameterType::Vector4,
			ShaderEffectParameterType::Color
		};
	}

	bool
	ShaderEffectValue::isFinite () const noexcept
	{
		if ( m_type == ShaderEffectParameterType::Integer || m_type == ShaderEffectParameterType::Boolean )
		{
			return true;
		}

		return std::ranges::all_of(m_words, [] (uint32_t word) {
			return std::isfinite(std::bit_cast< float >(word));
		});
	}

	bool
	ShaderEffectValue::clamp (const std::optional< float > & minimum, const std::optional< float > & maximum) noexcept
	{
		if ( m_type == ShaderEffectParameterType::Boolean )
		{
			return false;
		}

		bool changed = false;

		for ( auto & word : m_words | std::views::take(wordCount(m_type)) )
		{
			/* NOTE: An integer is compared in double: a float does not hold every one of them. */
			const auto isInteger = m_type == ShaderEffectParameterType::Integer;
			const auto value = isInteger ? static_cast< double >(std::bit_cast< int32_t >(word)) : static_cast< double >(std::bit_cast< float >(word));
			auto limited = value;

			if ( minimum.has_value() )
			{
				limited = std::max(limited, static_cast< double >(*minimum));
			}

			if ( maximum.has_value() )
			{
				limited = std::min(limited, static_cast< double >(*maximum));
			}

			if ( limited < value || limited > value )
			{
				word = isInteger ? std::bit_cast< uint32_t >(static_cast< int32_t >(limited)) : std::bit_cast< uint32_t >(static_cast< float >(limited));
				changed = true;
			}
		}

		return changed;
	}

	const char *
	to_GLSLType (ShaderEffectParameterType type) noexcept
	{
		switch ( type )
		{
			case ShaderEffectParameterType::Float :
				return "float";

			case ShaderEffectParameterType::Integer :
				return "int";

			case ShaderEffectParameterType::Boolean :
				return "bool";

			case ShaderEffectParameterType::Vector2 :
				return "vec2";

			case ShaderEffectParameterType::Vector3 :
				return "vec3";

			case ShaderEffectParameterType::Vector4 :
			case ShaderEffectParameterType::Color :
				return "vec4";
		}

		return "float";
	}

	uint32_t
	wordCount (ShaderEffectParameterType type) noexcept
	{
		switch ( type )
		{
			case ShaderEffectParameterType::Float :
			case ShaderEffectParameterType::Integer :
			case ShaderEffectParameterType::Boolean :
				return 1;

			case ShaderEffectParameterType::Vector2 :
				return 2;

			case ShaderEffectParameterType::Vector3 :
				return 3;

			case ShaderEffectParameterType::Vector4 :
			case ShaderEffectParameterType::Color :
				return 4;
		}

		return 1;
	}

	const char *
	to_cstring (ShaderEffectParameterType type) noexcept
	{
		switch ( type )
		{
			case ShaderEffectParameterType::Float :
				return "Float";

			case ShaderEffectParameterType::Integer :
				return "Integer";

			case ShaderEffectParameterType::Boolean :
				return "Boolean";

			case ShaderEffectParameterType::Vector2 :
				return "Vector2";

			case ShaderEffectParameterType::Vector3 :
				return "Vector3";

			case ShaderEffectParameterType::Vector4 :
				return "Vector4";

			case ShaderEffectParameterType::Color :
				return "Color";
		}

		return "Float";
	}

	std::optional< ShaderEffectParameterType >
	to_ShaderEffectParameterType (std::string_view name) noexcept
	{
		for ( const auto type : AllTypes )
		{
			if ( name == to_cstring(type) )
			{
				return type;
			}
		}

		return std::nullopt;
	}
}
