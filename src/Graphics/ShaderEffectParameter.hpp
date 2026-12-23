/*
 * src/Graphics/ShaderEffectParameter.hpp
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

/* Local inclusions for usages. */
#include "Math/Vector.hpp"
#include "PixelFactory/Color.hpp"

namespace EmEn::Graphics
{
	/** @brief The types a parameter of a file effect can have. */
	enum class ShaderEffectParameterType : uint8_t
	{
		Float,
		Integer,
		Boolean,
		Vector2,
		Vector3,
		Vector4,
		Color ///< Four display codes (sRGB), as the image the effect works on.
	};

	/**
	 * @brief A value of a parameter of a file effect, with its type.
	 * @note Kept as the 32-bit words the uniform block receives.
	 */
	class EMEN_API ShaderEffectValue final
	{
		public:

			/** @brief The most words a value takes. */
			static constexpr size_t MaxWords{4};

			/** @brief Constructs a null float. */
			ShaderEffectValue () noexcept = default;

			/** @brief Constructs a float. @param value The value. */
			explicit
			ShaderEffectValue (float value) noexcept
				: m_words{std::bit_cast< uint32_t >(value)}
			{

			}

			/** @brief Constructs an integer. @param value The value. */
			explicit
			ShaderEffectValue (int32_t value) noexcept
				: m_words{std::bit_cast< uint32_t >(value)},
				m_type{ShaderEffectParameterType::Integer}
			{

			}

			/** @brief Constructs a boolean. @param value The value. */
			explicit
			ShaderEffectValue (bool value) noexcept
				: m_words{value ? 1U : 0U},
				m_type{ShaderEffectParameterType::Boolean}
			{

			}

			/** @brief Constructs a vector of two floats. @param value The value. */
			explicit
			ShaderEffectValue (const Base::Math::Vector< 2, float > & value) noexcept
				: m_words{std::bit_cast< uint32_t >(value[Base::Math::X]), std::bit_cast< uint32_t >(value[Base::Math::Y])},
				m_type{ShaderEffectParameterType::Vector2}
			{

			}

			/** @brief Constructs a vector of three floats. @param value The value. */
			explicit
			ShaderEffectValue (const Base::Math::Vector< 3, float > & value) noexcept
				: m_words{std::bit_cast< uint32_t >(value[Base::Math::X]), std::bit_cast< uint32_t >(value[Base::Math::Y]), std::bit_cast< uint32_t >(value[Base::Math::Z])},
				m_type{ShaderEffectParameterType::Vector3}
			{

			}

			/** @brief Constructs a vector of four floats. @param value The value. */
			explicit
			ShaderEffectValue (const Base::Math::Vector< 4, float > & value) noexcept
				: m_words{std::bit_cast< uint32_t >(value[Base::Math::X]), std::bit_cast< uint32_t >(value[Base::Math::Y]), std::bit_cast< uint32_t >(value[Base::Math::Z]), std::bit_cast< uint32_t >(value[Base::Math::W])},
				m_type{ShaderEffectParameterType::Vector4}
			{

			}

			/** @brief Constructs a color. @param value The value, display codes (sRGB). */
			explicit
			ShaderEffectValue (const Base::PixelFactory::Color< float > & value) noexcept
				: m_words{std::bit_cast< uint32_t >(value.red()), std::bit_cast< uint32_t >(value.green()), std::bit_cast< uint32_t >(value.blue()), std::bit_cast< uint32_t >(value.alpha())},
				m_type{ShaderEffectParameterType::Color}
			{

			}

			/**
			 * @brief Returns the type.
			 * @return ShaderEffectParameterType
			 */
			[[nodiscard]]
			ShaderEffectParameterType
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
			ShaderEffectParameterType m_type{ShaderEffectParameterType::Float};
	};

	/** @brief A parameter a file effect declares. */
	struct ShaderEffectParameter final
	{
		std::string name; ///< As the JSON file writes it: the GLSL reads it with a 'u' before.
		ShaderEffectValue defaultValue;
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
	EMEN_API const char * to_GLSLType (ShaderEffectParameterType type) noexcept;

	/**
	 * @brief Returns the number of 32-bit words of a type.
	 * @param type The type.
	 * @return uint32_t
	 */
	[[nodiscard]]
	EMEN_API uint32_t wordCount (ShaderEffectParameterType type) noexcept;

	/**
	 * @brief Returns the name of a type, as the JSON file writes it.
	 * @param type The type.
	 * @return const char *
	 */
	[[nodiscard]]
	EMEN_API const char * to_cstring (ShaderEffectParameterType type) noexcept;

	/**
	 * @brief Returns a type from its name.
	 * @param name The name.
	 * @return std::optional< ShaderEffectParameterType > Nothing for an unknown name.
	 */
	[[nodiscard]]
	EMEN_API std::optional< ShaderEffectParameterType > to_ShaderEffectParameterType (std::string_view name) noexcept;
}
