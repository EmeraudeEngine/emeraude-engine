/*
 * src/Console/Parameter.cpp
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

#include "Parameter.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <system_error>
#include <utility>

/* Local inclusions. */
#include "Argument.hpp"
#include "CommandSignature.hpp"
#include "Types.hpp"

namespace EmEn::Console
{
	Parameter::Parameter (std::string name, std::string description) noexcept
		: m_name{std::move(name)},
		m_description{std::move(description)}
	{

	}

	Parameter::Parameter (std::string name, std::string description, bool defaultValue) noexcept
		: m_name{std::move(name)},
		m_description{std::move(description)},
		m_defaultValue{Argument{defaultValue}}
	{

	}

	Parameter::Parameter (std::string name, std::string description, int32_t defaultValue) noexcept
		: m_name{std::move(name)},
		m_description{std::move(description)},
		m_defaultValue{Argument{defaultValue}}
	{

	}

	Parameter::Parameter (std::string name, std::string description, float defaultValue) noexcept
		: m_name{std::move(name)},
		m_description{std::move(description)},
		m_defaultValue{Argument{defaultValue}}
	{

	}

	Parameter::Parameter (std::string name, std::string description, std::string defaultValue) noexcept
		: m_name{std::move(name)},
		m_description{std::move(description)},
		m_defaultValue{Argument{std::move(defaultValue)}}
	{

	}

	Parameter::Parameter (std::string name, std::string description, const char * defaultValue) noexcept
		: m_name{std::move(name)},
		m_description{std::move(description)},
		m_defaultValue{Argument{std::string{defaultValue != nullptr ? defaultValue : ""}}}
	{

	}

	namespace
	{
		/**
		 * @brief Writes a bound as text: an integer as it is, a float in its shortest exact form.
		 * @param bound The bound (an integer or a float argument).
		 * @return std::string
		 */
		[[nodiscard]]
		std::string
		boundText (const Argument & bound) noexcept
		{
			if ( bound.type() == ArgumentType::Integer )
			{
				return std::to_string(bound.asInteger());
			}

			std::array< char, 32 > buffer{};

			auto * const first = std::to_address(buffer.begin());

			if ( const auto [end, code] = std::to_chars(first, std::to_address(buffer.end()), bound.asFloat()); code == std::errc{} )
			{
				return std::string{first, static_cast< size_t >(std::distance(first, end))};
			}

			return {};
		}

		/**
		 * @brief Returns a bound as a float, whatever it was declared as.
		 * @param bound The bound (an integer or a float argument).
		 * @return float
		 */
		[[nodiscard]]
		float
		boundAsFloat (const Argument & bound) noexcept
		{
			return bound.type() == ArgumentType::Integer ? static_cast< float >(bound.asInteger()) : bound.asFloat();
		}

		/**
		 * @brief Checks the bounds a parameter declares: on a number only, of its type, finite, in order, alone.
		 * @param parameter The parameter.
		 * @param error The reason of a refusal.
		 * @return bool
		 */
		[[nodiscard]]
		bool
		validateBounds (const Parameter & parameter, std::string & error) noexcept
		{
			const auto & minimum = parameter.minimum();
			const auto & maximum = parameter.maximum();

			if ( !minimum.has_value() && !maximum.has_value() )
			{
				return true;
			}

			if ( !parameter.choices().empty() )
			{
				error = "parameter '" + parameter.name() + "' declares both bounds and named values";

				return false;
			}

			if ( parameter.type() != ParameterType::Integer && parameter.type() != ParameterType::Float )
			{
				error = "parameter '" + parameter.name() + "' declares bounds but is a " + to_cstring(parameter.type());

				return false;
			}

			for ( const auto * bound : {&minimum, &maximum} )
			{
				if ( !bound->has_value() )
				{
					continue;
				}

				/* An integer parameter takes integer bounds only: a float bound could not be compared exactly. */
				if ( parameter.type() == ParameterType::Integer && (*bound)->type() != ArgumentType::Integer )
				{
					error = "the integer parameter '" + parameter.name() + "' declares a float bound";

					return false;
				}

				if ( (*bound)->type() == ArgumentType::Float && !std::isfinite((*bound)->asFloat()) )
				{
					error = "parameter '" + parameter.name() + "' declares a bound that is not finite";

					return false;
				}
			}

			if ( minimum.has_value() && maximum.has_value() && boundAsFloat(*minimum) > boundAsFloat(*maximum) )
			{
				error = "parameter '" + parameter.name() + "' declares a minimum above its maximum";

				return false;
			}

			return true;
		}

		/**
		 * @brief Checks the named values a parameter declares: on a string only, none empty, none twice.
		 * @param parameter The parameter.
		 * @param error The reason of a refusal.
		 * @return bool
		 */
		[[nodiscard]]
		bool
		validateChoices (const Parameter & parameter, std::string & error) noexcept
		{
			const auto & choices = parameter.choices();

			if ( choices.empty() )
			{
				return true;
			}

			if ( parameter.type() != ParameterType::String )
			{
				error = "parameter '" + parameter.name() + "' declares named values but is a " + to_cstring(parameter.type());

				return false;
			}

			for ( size_t index = 0; index < choices.size(); ++index )
			{
				if ( choices[index].value.empty() )
				{
					error = "parameter '" + parameter.name() + "' declares an empty named value";

					return false;
				}

				const auto sameValue = [&value = choices[index].value] (const ParameterChoice & other) {
					return other.value == value;
				};

				if ( std::any_of(choices.cbegin(), choices.cbegin() + static_cast< std::ptrdiff_t >(index), sameValue) )
				{
					error = "parameter '" + parameter.name() + "' declares the named value '" + choices[index].value + "' twice";

					return false;
				}
			}

			return true;
		}
	}

	Parameter
	Parameter::titled (std::string title) const noexcept
	{
		Parameter copy{*this};
		copy.m_title = std::move(title);

		return copy;
	}

	Parameter
	Parameter::atLeast (int32_t minimum) const noexcept
	{
		Parameter copy{*this};
		copy.m_minimum = Argument{minimum};

		return copy;
	}

	Parameter
	Parameter::atLeast (float minimum) const noexcept
	{
		Parameter copy{*this};
		copy.m_minimum = Argument{minimum};

		return copy;
	}

	Parameter
	Parameter::atMost (int32_t maximum) const noexcept
	{
		Parameter copy{*this};
		copy.m_maximum = Argument{maximum};

		return copy;
	}

	Parameter
	Parameter::atMost (float maximum) const noexcept
	{
		Parameter copy{*this};
		copy.m_maximum = Argument{maximum};

		return copy;
	}

	Parameter
	Parameter::amongChoices (std::vector< ParameterChoice > choices) const noexcept
	{
		Parameter copy{*this};
		copy.m_choices = std::move(choices);

		return copy;
	}

	std::string
	Parameter::constraintText () const noexcept
	{
		if ( !m_choices.empty() )
		{
			std::string text{"one of: "};

			for ( size_t index = 0; index < m_choices.size(); ++index )
			{
				if ( index > 0 )
				{
					text += ", ";
				}

				text += m_choices[index].value;
			}

			return text;
		}

		if ( m_minimum.has_value() && m_maximum.has_value() )
		{
			return boundText(*m_minimum) + " to " + boundText(*m_maximum);
		}

		if ( m_minimum.has_value() )
		{
			return "at least " + boundText(*m_minimum);
		}

		if ( m_maximum.has_value() )
		{
			return "at most " + boundText(*m_maximum);
		}

		return {};
	}

	bool
	Parameter::accepts (const Argument & argument) const noexcept
	{
		if ( !m_choices.empty() )
		{
			std::string value;

			if ( !convertArgument(argument, value) )
			{
				return false;
			}

			return std::ranges::any_of(m_choices, [&value] (const ParameterChoice & choice) {
				return choice.value == value;
			});
		}

		if ( !m_minimum.has_value() && !m_maximum.has_value() )
		{
			return true;
		}

		/* NOTE: An integer parameter is compared as an integer (exact over the whole int32_t range); a float
		 * parameter as a float, and a non-finite value satisfies no bound. */
		if ( m_type == ParameterType::Integer )
		{
			int32_t value = 0;

			if ( !convertArgument(argument, value) )
			{
				return false;
			}

			if ( m_minimum.has_value() && m_minimum->type() == ArgumentType::Integer && value < m_minimum->asInteger() )
			{
				return false;
			}

			return !m_maximum.has_value() || m_maximum->type() != ArgumentType::Integer || value <= m_maximum->asInteger();
		}

		float value = 0.0F;

		if ( !convertArgument(argument, value) || !std::isfinite(value) )
		{
			return false;
		}

		if ( m_minimum.has_value() && value < boundAsFloat(*m_minimum) )
		{
			return false;
		}

		return !m_maximum.has_value() || value <= boundAsFloat(*m_maximum);
	}

	bool
	Parameter::validateConstraint (std::string & error) const noexcept
	{
		if ( !validateBounds(*this, error) || !validateChoices(*this, error) )
		{
			return false;
		}

		if ( m_defaultValue.has_value() && !this->accepts(*m_defaultValue) )
		{
			error = "the default value of '" + m_name + "' breaks its own constraint (" + this->constraintText() + ")";

			return false;
		}

		return true;
	}

	Parameter
	Parameter::resolved (ParameterType type, ParameterArity arity) const noexcept
	{
		Parameter copy{*this};
		copy.m_type = type;
		copy.m_arity = arity;

		return copy;
	}

	const char *
	to_cstring (ParameterType type) noexcept
	{
		switch ( type )
		{
			case ParameterType::Boolean :
				return "boolean";

			case ParameterType::Integer :
				return "integer";

			case ParameterType::Float :
				return "float";

			case ParameterType::String :
				return "string";

			case ParameterType::Any :
				break;
		}

		return "any";
	}
}
