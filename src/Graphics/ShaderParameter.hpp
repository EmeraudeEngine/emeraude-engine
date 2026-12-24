/*
 * src/Graphics/ShaderParameter.hpp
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
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions for usages. */
#include "Math/Vector.hpp"
#include "PixelFactory/Color.hpp"

namespace EmEn::Graphics
{
	/** @brief The types a parameter declared by a shader file (an effect, a material) can have. */
	enum class ShaderParameterType : uint8_t
	{
		Float,
		Integer,
		Boolean,
		Vector2,
		Vector3,
		Vector4,
		Color ///< Four channels, given to the GLSL as written: display codes for an effect, linear for a material.
	};

	/**
	 * @brief A value of a parameter of a shader file, with its type.
	 * @note Kept as the 32-bit words the uniform block receives.
	 */
	class EMEN_API ShaderValue final
	{
		public:

			/** @brief The most words a value takes. */
			static constexpr size_t MaxWords{4};

			/** @brief Constructs a null float. */
			ShaderValue () noexcept = default;

			/** @brief Constructs a float. @param value The value. */
			explicit
			ShaderValue (float value) noexcept
				: m_words{std::bit_cast< uint32_t >(value)}
			{

			}

			/** @brief Constructs an integer. @param value The value. */
			explicit
			ShaderValue (int32_t value) noexcept
				: m_words{std::bit_cast< uint32_t >(value)},
				m_type{ShaderParameterType::Integer}
			{

			}

			/** @brief Constructs a boolean. @param value The value. */
			explicit
			ShaderValue (bool value) noexcept
				: m_words{value ? 1U : 0U},
				m_type{ShaderParameterType::Boolean}
			{

			}

			/** @brief Constructs a vector of two floats. @param value The value. */
			explicit
			ShaderValue (const Base::Math::Vector< 2, float > & value) noexcept
				: m_words{std::bit_cast< uint32_t >(value[Base::Math::X]), std::bit_cast< uint32_t >(value[Base::Math::Y])},
				m_type{ShaderParameterType::Vector2}
			{

			}

			/** @brief Constructs a vector of three floats. @param value The value. */
			explicit
			ShaderValue (const Base::Math::Vector< 3, float > & value) noexcept
				: m_words{std::bit_cast< uint32_t >(value[Base::Math::X]), std::bit_cast< uint32_t >(value[Base::Math::Y]), std::bit_cast< uint32_t >(value[Base::Math::Z])},
				m_type{ShaderParameterType::Vector3}
			{

			}

			/** @brief Constructs a vector of four floats. @param value The value. */
			explicit
			ShaderValue (const Base::Math::Vector< 4, float > & value) noexcept
				: m_words{std::bit_cast< uint32_t >(value[Base::Math::X]), std::bit_cast< uint32_t >(value[Base::Math::Y]), std::bit_cast< uint32_t >(value[Base::Math::Z]), std::bit_cast< uint32_t >(value[Base::Math::W])},
				m_type{ShaderParameterType::Vector4}
			{

			}

			/** @brief Constructs a color. @param value The value. */
			explicit
			ShaderValue (const Base::PixelFactory::Color< float > & value) noexcept
				: m_words{std::bit_cast< uint32_t >(value.red()), std::bit_cast< uint32_t >(value.green()), std::bit_cast< uint32_t >(value.blue()), std::bit_cast< uint32_t >(value.alpha())},
				m_type{ShaderParameterType::Color}
			{

			}

			/**
			 * @brief Constructs a value from the words of a uniform block.
			 * @param type The type.
			 * @param words The words, the ones the type does not use being 0.
			 */
			ShaderValue (ShaderParameterType type, const std::array< uint32_t, MaxWords > & words) noexcept
				: m_words{words},
				m_type{type}
			{

			}

			/**
			 * @brief Returns the type.
			 * @return ShaderParameterType
			 */
			[[nodiscard]]
			ShaderParameterType
			type () const noexcept
			{
				return m_type;
			}

			/**
			 * @brief Returns the words, the ones the type does not use being 0.
			 * @return const std::array< uint32_t, MaxWords > &
			 */
			[[nodiscard]]
			const std::array< uint32_t, MaxWords > &
			words () const noexcept
			{
				return m_words;
			}

			/**
			 * @brief Returns whether every float of the value is finite. True for an integer or a boolean.
			 * @return bool
			 */
			[[nodiscard]]
			bool isFinite () const noexcept;

			/**
			 * @brief Brings the value, each component of a vector, within limits. A boolean is left as it is.
			 * @pre isFinite().
			 * @param minimum The lower limit, if any.
			 * @param maximum The upper limit, if any.
			 * @return bool Whether the value was changed.
			 */
			bool clamp (const std::optional< float > & minimum, const std::optional< float > & maximum) noexcept;

		private:

			std::array< uint32_t, MaxWords > m_words{};
			ShaderParameterType m_type{ShaderParameterType::Float};
	};

	/** @brief A parameter a shader file declares. */
	struct ShaderParameter final
	{
		std::string name; ///< As the JSON file writes it: the GLSL reads it with a 'u' before.
		ShaderValue defaultValue;
		std::optional< float > minimum;
		std::optional< float > maximum;
		uint32_t offset{0}; ///< In the uniform block (std140), in 32-bit words.
	};

	/**
	 * @brief Returns the GLSL type of a parameter.
	 * @param type The type.
	 * @return const char *
	 */
	[[nodiscard]]
	EMEN_API const char * to_GLSLType (ShaderParameterType type) noexcept;

	/**
	 * @brief Returns the number of 32-bit words of a type.
	 * @param type The type.
	 * @return uint32_t
	 */
	[[nodiscard]]
	EMEN_API uint32_t wordCount (ShaderParameterType type) noexcept;

	/**
	 * @brief Returns the name of a type, as the JSON file writes it.
	 * @param type The type.
	 * @return const char *
	 */
	[[nodiscard]]
	EMEN_API const char * to_cstring (ShaderParameterType type) noexcept;

	/**
	 * @brief Returns a type from its name.
	 * @param name The name.
	 * @return std::optional< ShaderParameterType > Nothing for an unknown name.
	 */
	[[nodiscard]]
	EMEN_API std::optional< ShaderParameterType > to_ShaderParameterType (std::string_view name) noexcept;

	/**
	 * @brief The parameters a shader file declares, placed in a uniform block (std140).
	 * @note Shared by the file effects and the file materials: one format, one set of refusals.
	 */
	class EMEN_API ShaderParameterList final
	{
		public:

			/* JSON keys. */
			static constexpr auto JKType{"Type"};
			static constexpr auto JKValue{"Value"};
			static constexpr auto JKMin{"Min"};
			static constexpr auto JKMax{"Max"};

			/** @brief The most parameters one file can declare. */
			static constexpr size_t MaxParameters{32};

			/** @brief The most 32-bit words the parameters can take: MaxParameters vectors of four. */
			static constexpr size_t MaxWords{MaxParameters * ShaderValue::MaxWords};

			/** @brief The most characters of a parameter's name. */
			static constexpr size_t MaxNameLength{48};

			/**
			 * @brief Returns whether a name can be a parameter's: PascalCase, letters and digits only.
			 * @note The GLSL reads it with a 'u' before: 'int' would give 'uint', 'vec2' 'uvec2', both reserved. The upper case
			 * first letter excludes them all.
			 * @param name The name.
			 * @return bool
			 */
			[[nodiscard]]
			static bool isValidName (std::string_view name) noexcept;

			/**
			 * @brief Reads a value of a given type.
			 * @param node The JSON value.
			 * @param type The type.
			 * @return std::optional< ShaderValue > Nothing when the JSON value is not of the type.
			 */
			[[nodiscard]]
			static std::optional< ShaderValue > readValue (const Json::Value & node, ShaderParameterType type) noexcept;

			/**
			 * @brief Reads a parameter and places it after the others.
			 * @param name Its name.
			 * @param node Its description: "Type", "Value", and optionally "Min" and "Max".
			 * @return const char * The reason of the refusal, nullptr when the parameter is added. A refusal changes nothing.
			 */
			[[nodiscard]]
			const char * add (const std::string & name, const Json::Value & node) noexcept;

			/**
			 * @brief Returns a parameter from its name.
			 * @param name The name.
			 * @return const ShaderParameter * nullptr for an unknown name. Valid until the next add().
			 */
			[[nodiscard]]
			const ShaderParameter * find (std::string_view name) const noexcept;

			/**
			 * @brief Returns the parameters, in the order of the uniform block.
			 * @return const std::vector< ShaderParameter > &
			 */
			[[nodiscard]]
			const std::vector< ShaderParameter > &
			items () const noexcept
			{
				return m_items;
			}

			/**
			 * @brief Returns the members of the uniform block, one GLSL line per parameter. Empty without a parameter.
			 * @return const std::string &
			 */
			[[nodiscard]]
			const std::string &
			membersGLSL () const noexcept
			{
				return m_membersGLSL;
			}

			/**
			 * @brief Returns the 32-bit words the parameters take, the padding between them included.
			 * @return uint32_t At most MaxWords.
			 */
			[[nodiscard]]
			uint32_t
			wordCount () const noexcept
			{
				return m_wordCount;
			}

			/**
			 * @brief Returns the bytes the list holds beside itself.
			 * @return size_t
			 */
			[[nodiscard]]
			size_t memoryOccupied () const noexcept;

		private:

			std::vector< ShaderParameter > m_items;
			std::string m_membersGLSL;
			uint32_t m_wordCount{0};
	};
}
