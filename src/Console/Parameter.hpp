/*
 * src/Console/Parameter.hpp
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
#include <optional>
#include <string>
#include <vector>

/* Local inclusions for usages. */
#include "Argument.hpp"
#include "Types.hpp"

namespace EmEn::Console
{
	/**
	 * @brief One accepted value of a parameter restricted to named values (Parameter::amongChoices()).
	 */
	struct ParameterChoice final
	{
		std::string value; ///< The value, as it is typed and sent.
		std::string label; ///< What that value means, one line. Empty when the value says it by itself (a resource name).
	};

	/**
	 * @brief Declaration of one parameter of a typed console command.
	 * @note A declaration may add a TITLE (a human label) and ONE constraint: bounds on a number (atLeast(),
	 * atMost()) or a set of named values on a string (amongChoices()). A constraint is ENFORCED: an argument that
	 * breaks it is refused before the command runs, with an error naming the parameter, exactly like an argument
	 * of the wrong type; it is also published to a machine client (the MCP tool schema: `title`, `minimum`,
	 * `maximum`, `enum`). Each of these returns a completed COPY, so a declaration chains inside a brace list:
	 * `Parameter{"level", "Sea level, in metres.", 200}.titled("Sea level").atLeast(-1).atMost(2000)`.
	 * @note The author writes the name, the description and optionally a default value; the
	 * type and the arity are deduced from the callable by bindCommand() (see TypedBinding.hpp),
	 * which stores a resolved copy. A default value makes a plain `T` parameter optional:
	 * `Parameter{"frameCount", "Number of frames.", 5}` on an `int32_t` argument.
	 */
	class EMEN_LEAN_API Parameter final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"ConsoleParameter"};

			/**
			 * @brief Declares a parameter without a default value.
			 * @param name The parameter name, as shown in the usage and to a machine client [std::move].
			 * @param description One line saying what the value means, with its unit [std::move].
			 */
			Parameter (std::string name, std::string description) noexcept;

			/**
			 * @brief Declares a parameter with a boolean default value.
			 * @param name The parameter name [std::move].
			 * @param description One line saying what the value means [std::move].
			 * @param defaultValue The value used when the argument is omitted.
			 */
			Parameter (std::string name, std::string description, bool defaultValue) noexcept;

			/**
			 * @brief Declares a parameter with an integer default value.
			 * @param name The parameter name [std::move].
			 * @param description One line saying what the value means [std::move].
			 * @param defaultValue The value used when the argument is omitted.
			 */
			Parameter (std::string name, std::string description, int32_t defaultValue) noexcept;

			/**
			 * @brief Declares a parameter with a floating point default value.
			 * @param name The parameter name [std::move].
			 * @param description One line saying what the value means [std::move].
			 * @param defaultValue The value used when the argument is omitted.
			 */
			Parameter (std::string name, std::string description, float defaultValue) noexcept;

			/**
			 * @brief Declares a parameter with a string default value.
			 * @param name The parameter name [std::move].
			 * @param description One line saying what the value means [std::move].
			 * @param defaultValue The value used when the argument is omitted [std::move].
			 */
			Parameter (std::string name, std::string description, std::string defaultValue) noexcept;

			/**
			 * @brief Declares a parameter with a string literal default value.
			 * @note Without this overload a string literal would silently pick the bool overload.
			 * @param name The parameter name [std::move].
			 * @param description One line saying what the value means [std::move].
			 * @param defaultValue The value used when the argument is omitted.
			 */
			Parameter (std::string name, std::string description, const char * defaultValue) noexcept;

			/**
			 * @brief A double literal is refused: write a float literal (1.0F) or an integer.
			 * @note Deleted so `Parameter{"scale", "…", 1.0}` fails to compile with this message
			 * instead of an ambiguity between the int32_t, float and bool overloads.
			 */
			Parameter (std::string name, std::string description, double defaultValue) = delete;

			/**
			 * @brief Returns the parameter name.
			 * @return const std::string &
			 */
			[[nodiscard]]
			const std::string &
			name () const noexcept
			{
				return m_name;
			}

			/**
			 * @brief Returns the parameter description.
			 * @return const std::string &
			 */
			[[nodiscard]]
			const std::string &
			description () const noexcept
			{
				return m_description;
			}

			/**
			 * @brief Returns the default value, if one was declared.
			 * @return const std::optional< Argument > &
			 */
			[[nodiscard]]
			const std::optional< Argument > &
			defaultValue () const noexcept
			{
				return m_defaultValue;
			}

			/**
			 * @brief Returns the deduced type (ParameterType::Any until resolved by bindCommand()).
			 * @return ParameterType
			 */
			[[nodiscard]]
			ParameterType
			type () const noexcept
			{
				return m_type;
			}

			/**
			 * @brief Returns the deduced arity (ParameterArity::Required until resolved by bindCommand()).
			 * @return ParameterArity
			 */
			[[nodiscard]]
			ParameterArity
			arity () const noexcept
			{
				return m_arity;
			}

			/**
			 * @brief Returns whether the argument may be omitted (optional, variadic, or with a default).
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isOmittable () const noexcept
			{
				return m_arity != ParameterArity::Required || m_defaultValue.has_value();
			}

			/**
			 * @brief Returns a copy carrying a title: a short human label, shown beside the name.
			 * @param title The title [std::move].
			 * @return Parameter
			 */
			[[nodiscard]]
			Parameter titled (std::string title) const noexcept;

			/**
			 * @brief Returns a copy whose value must be at least a minimum. For an integer or a float parameter.
			 * @param minimum The lowest accepted value.
			 * @return Parameter
			 */
			[[nodiscard]]
			Parameter atLeast (int32_t minimum) const noexcept;

			/** @copydoc atLeast(int32_t) const */
			[[nodiscard]]
			Parameter atLeast (float minimum) const noexcept;

			/** @brief A double literal is refused, as for a default value: write 1.0F or an integer. */
			[[nodiscard]]
			Parameter atLeast (double minimum) const = delete;

			/**
			 * @brief Returns a copy whose value must be at most a maximum. For an integer or a float parameter.
			 * @param maximum The highest accepted value.
			 * @return Parameter
			 */
			[[nodiscard]]
			Parameter atMost (int32_t maximum) const noexcept;

			/** @copydoc atMost(int32_t) const */
			[[nodiscard]]
			Parameter atMost (float maximum) const noexcept;

			/** @brief A double literal is refused, as for a default value: write 1.0F or an integer. */
			[[nodiscard]]
			Parameter atMost (double maximum) const = delete;

			/**
			 * @brief Returns a copy whose value must be one of a set of named values. For a string parameter.
			 * @param choices The accepted values, each with what it means [std::move].
			 * @return Parameter
			 */
			[[nodiscard]]
			Parameter amongChoices (std::vector< ParameterChoice > choices) const noexcept;

			/**
			 * @brief Returns the title, empty when none was declared.
			 * @return const std::string &
			 */
			[[nodiscard]]
			const std::string &
			title () const noexcept
			{
				return m_title;
			}

			/**
			 * @brief Returns the lowest accepted value, if one was declared.
			 * @return const std::optional< Argument > &
			 */
			[[nodiscard]]
			const std::optional< Argument > &
			minimum () const noexcept
			{
				return m_minimum;
			}

			/**
			 * @brief Returns the highest accepted value, if one was declared.
			 * @return const std::optional< Argument > &
			 */
			[[nodiscard]]
			const std::optional< Argument > &
			maximum () const noexcept
			{
				return m_maximum;
			}

			/**
			 * @brief Returns the accepted named values, empty when the parameter is not restricted to a set.
			 * @return const std::vector< ParameterChoice > &
			 */
			[[nodiscard]]
			const std::vector< ParameterChoice > &
			choices () const noexcept
			{
				return m_choices;
			}

			/**
			 * @brief Returns whether a constraint was declared (bounds or named values).
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isConstrained () const noexcept
			{
				return m_minimum.has_value() || m_maximum.has_value() || !m_choices.empty();
			}

			/**
			 * @brief Returns the constraint in words: "-1 to 2000", "at least 1", "at most 64",
			 * "one of: heightmap, diamond-square"; empty without a constraint.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string constraintText () const noexcept;

			/**
			 * @brief Returns whether an argument satisfies the declared constraint.
			 * @note The argument is expected to convert to the parameter's type already (the console checks the
			 * type first); a value that does not convert, or a non-finite float under a bound, is not accepted.
			 * @param argument The argument.
			 * @return bool True without a constraint.
			 */
			[[nodiscard]]
			bool accepts (const Argument & argument) const noexcept;

			/**
			 * @brief Checks the constraint DECLARATION against the resolved type: bounds on a number only, finite
			 * and ordered; named values on a string only, none empty nor repeated; never both; a default value that
			 * satisfies it.
			 * @param error Receives the reason when the declaration is invalid.
			 * @return bool
			 */
			[[nodiscard]]
			bool validateConstraint (std::string & error) const noexcept;

			/**
			 * @brief Returns a copy completed with the type and arity deduced from the callable.
			 * @param type The deduced type.
			 * @param arity The deduced arity.
			 * @return Parameter
			 */
			[[nodiscard]]
			Parameter resolved (ParameterType type, ParameterArity arity) const noexcept;

		private:

			std::string m_name;
			std::string m_description;
			std::optional< Argument > m_defaultValue;
			std::string m_title;
			std::optional< Argument > m_minimum;
			std::optional< Argument > m_maximum;
			std::vector< ParameterChoice > m_choices;
			ParameterType m_type{ParameterType::Any};
			ParameterArity m_arity{ParameterArity::Required};
	};

	/**
	 * @brief Returns the lowercase name of a parameter type, as shown in the usage ("integer", "float", …).
	 * @param type The parameter type.
	 * @return const char *
	 */
	[[nodiscard]]
	EMEN_API const char * to_cstring (ParameterType type) noexcept;
}
