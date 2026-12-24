/*
 * src/Graphics/ShaderParameter.cpp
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

#include "ShaderParameter.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <utility>

/* Local inclusions. */
#include "FastJSON.hpp"
#include "Math/Vector.hpp"
#include "PixelFactory/Color.hpp"

namespace EmEn::Graphics
{
	using namespace Base;

	namespace
	{
		/** @brief Every type, in the order of the enumeration. */
		constexpr std::array AllTypes{
			ShaderParameterType::Float,
			ShaderParameterType::Integer,
			ShaderParameterType::Boolean,
			ShaderParameterType::Vector2,
			ShaderParameterType::Vector3,
			ShaderParameterType::Vector4,
			ShaderParameterType::Color
		};

		/** @brief Reads an array of exactly count_v finite floats. */
		template< size_t count_v >
		[[nodiscard]]
		std::optional< std::array< float, count_v > >
		readFloats (const Json::Value & node) noexcept
		{
			if ( !node.isArray() || node.size() != count_v )
			{
				return std::nullopt;
			}

			std::array< float, count_v > values{};
			Json::ArrayIndex index = 0;

			for ( auto & value : values )
			{
				const auto read = FastJSON::asValue< float >(node[index++]);

				if ( !read.has_value() )
				{
					return std::nullopt;
				}

				value = *read;
			}

			return values;
		}

		/** @brief Returns the std140 alignment of a type, in 32-bit words. */
		[[nodiscard]]
		uint32_t
		wordAlignment (ShaderParameterType type) noexcept
		{
			const auto count = wordCount(type);

			return count == 3 ? 4 : count;
		}
	}

	bool
	ShaderValue::isFinite () const noexcept
	{
		if ( m_type == ShaderParameterType::Integer || m_type == ShaderParameterType::Boolean )
		{
			return true;
		}

		return std::ranges::all_of(m_words, [] (uint32_t word) {
			return std::isfinite(std::bit_cast< float >(word));
		});
	}

	bool
	ShaderValue::clamp (const std::optional< float > & minimum, const std::optional< float > & maximum) noexcept
	{
		if ( m_type == ShaderParameterType::Boolean )
		{
			return false;
		}

		bool changed = false;

		for ( auto & word : m_words | std::views::take(wordCount(m_type)) )
		{
			/* NOTE: An integer is compared in double: a float does not hold every one of them. */
			const auto isInteger = m_type == ShaderParameterType::Integer;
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
	to_GLSLType (ShaderParameterType type) noexcept
	{
		switch ( type )
		{
			case ShaderParameterType::Float :
				return "float";

			case ShaderParameterType::Integer :
				return "int";

			case ShaderParameterType::Boolean :
				return "bool";

			case ShaderParameterType::Vector2 :
				return "vec2";

			case ShaderParameterType::Vector3 :
				return "vec3";

			case ShaderParameterType::Vector4 :
			case ShaderParameterType::Color :
				return "vec4";
		}

		return "float";
	}

	uint32_t
	wordCount (ShaderParameterType type) noexcept
	{
		switch ( type )
		{
			case ShaderParameterType::Float :
			case ShaderParameterType::Integer :
			case ShaderParameterType::Boolean :
				return 1;

			case ShaderParameterType::Vector2 :
				return 2;

			case ShaderParameterType::Vector3 :
				return 3;

			case ShaderParameterType::Vector4 :
			case ShaderParameterType::Color :
				return 4;
		}

		return 1;
	}

	const char *
	to_cstring (ShaderParameterType type) noexcept
	{
		switch ( type )
		{
			case ShaderParameterType::Float :
				return "Float";

			case ShaderParameterType::Integer :
				return "Integer";

			case ShaderParameterType::Boolean :
				return "Boolean";

			case ShaderParameterType::Vector2 :
				return "Vector2";

			case ShaderParameterType::Vector3 :
				return "Vector3";

			case ShaderParameterType::Vector4 :
				return "Vector4";

			case ShaderParameterType::Color :
				return "Color";
		}

		return "Float";
	}

	std::optional< ShaderParameterType >
	to_ShaderParameterType (std::string_view name) noexcept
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

	bool
	ShaderParameterList::isValidName (std::string_view name) noexcept
	{
		const auto isUpper = [] (char character) {
			return character >= 'A' && character <= 'Z';
		};

		return !name.empty() && name.size() <= MaxNameLength && isUpper(name.front()) && std::ranges::all_of(name, [isUpper] (char character) {
			return isUpper(character) || ( character >= 'a' && character <= 'z' ) || ( character >= '0' && character <= '9' );
		});
	}

	std::optional< ShaderValue >
	ShaderParameterList::readValue (const Json::Value & node, ShaderParameterType type) noexcept
	{
		switch ( type )
		{
			case ShaderParameterType::Float :
				if ( const auto value = FastJSON::asValue< float >(node) )
				{
					return ShaderValue{*value};
				}

				break;

			case ShaderParameterType::Integer :
				/* NOTE: A fractional number is refused, asValue() would truncate it. */
				if ( const auto value = FastJSON::asValue< int32_t >(node); value.has_value() && node.isIntegral() )
				{
					return ShaderValue{*value};
				}

				break;

			case ShaderParameterType::Boolean :
				if ( const auto value = FastJSON::asValue< bool >(node) )
				{
					return ShaderValue{*value};
				}

				break;

			case ShaderParameterType::Vector2 :
				if ( const auto values = readFloats< 2 >(node) )
				{
					return ShaderValue{Math::Vector< 2, float >{std::get< 0 >(*values), std::get< 1 >(*values)}};
				}

				break;

			case ShaderParameterType::Vector3 :
				if ( const auto values = readFloats< 3 >(node) )
				{
					return ShaderValue{Math::Vector< 3, float >{std::get< 0 >(*values), std::get< 1 >(*values), std::get< 2 >(*values)}};
				}

				break;

			case ShaderParameterType::Vector4 :
				if ( const auto values = readFloats< 4 >(node) )
				{
					return ShaderValue{Math::Vector< 4, float >{std::get< 0 >(*values), std::get< 1 >(*values), std::get< 2 >(*values), std::get< 3 >(*values)}};
				}

				break;

			case ShaderParameterType::Color :
				if ( const auto values = readFloats< 4 >(node) )
				{
					return ShaderValue{PixelFactory::Color< float >{std::get< 0 >(*values), std::get< 1 >(*values), std::get< 2 >(*values), std::get< 3 >(*values)}};
				}

				break;
		}

		return std::nullopt;
	}

	const char *
	ShaderParameterList::add (const std::string & name, const Json::Value & node) noexcept
	{
		if ( m_items.size() >= MaxParameters )
		{
			return "there are too many parameters";
		}

		if ( !isValidName(name) )
		{
			return "a name begins with an upper case letter, followed by letters and digits";
		}

		if ( this->find(name) != nullptr )
		{
			return "the name is already taken";
		}

		if ( !node.isObject() )
		{
			return "it is not an object";
		}

		const auto typeName = FastJSON::getValue< std::string >(node, JKType);
		const auto type = typeName.has_value() ? to_ShaderParameterType(*typeName) : std::nullopt;

		if ( !type.has_value() )
		{
			return "its type is unknown";
		}

		const auto value = node.isMember(JKValue) ? readValue(node[JKValue], *type) : std::nullopt;

		if ( !value.has_value() )
		{
			return "its default value is missing or is not of its type";
		}

		ShaderParameter parameter;
		parameter.name = name;
		parameter.defaultValue = *value;

		for ( const auto & [key, limit] : {std::pair{JKMin, &parameter.minimum}, std::pair{JKMax, &parameter.maximum}} )
		{
			if ( !node.isMember(key) )
			{
				continue;
			}

			*limit = FastJSON::asValue< float >(node[key]);

			if ( !limit->has_value() || *type == ShaderParameterType::Boolean )
			{
				return "a limit is a number, and a boolean has none";
			}

			/* NOTE: A float holds these two exactly; 2^31 is the first one out. */
			constexpr auto IntegerLimit{-static_cast< float >(std::numeric_limits< int32_t >::min())};

			if ( *type == ShaderParameterType::Integer && ( std::trunc(**limit) != **limit || **limit < -IntegerLimit || **limit >= IntegerLimit ) )
			{
				return "the limit of an integer is an integer";
			}
		}

		if ( parameter.minimum.has_value() && parameter.maximum.has_value() && *parameter.minimum > *parameter.maximum )
		{
			return "its minimum is above its maximum";
		}

		auto limited = parameter.defaultValue;

		if ( limited.clamp(parameter.minimum, parameter.maximum) )
		{
			return "its default value is out of its limits";
		}

		const auto alignment = wordAlignment(*type);

		parameter.offset = (m_wordCount + alignment - 1) / alignment * alignment;
		m_wordCount = parameter.offset + Graphics::wordCount(*type);

		m_membersGLSL += '\t';
		m_membersGLSL += to_GLSLType(*type);
		m_membersGLSL += " u";
		m_membersGLSL += name;
		m_membersGLSL += ";\n";

		m_items.emplace_back(std::move(parameter));

		return nullptr;
	}

	const ShaderParameter *
	ShaderParameterList::find (std::string_view name) const noexcept
	{
		const auto parameterIt = std::ranges::find(m_items, name, &ShaderParameter::name);

		return parameterIt != m_items.cend() ? &*parameterIt : nullptr;
	}

	size_t
	ShaderParameterList::memoryOccupied () const noexcept
	{
		return m_membersGLSL.capacity() + (m_items.capacity() * sizeof(ShaderParameter));
	}
}
