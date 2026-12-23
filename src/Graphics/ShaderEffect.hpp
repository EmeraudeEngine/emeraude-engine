/*
 * src/Graphics/ShaderEffect.hpp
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
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

/* Local inclusions for inheritances. */
#include "DirectPostProcessEffect.hpp"

/* Local inclusions for usages. */
#include "Mutex.hpp"
#include "ShaderEffectParameter.hpp"
#include "ThreadSafety.hpp"

/* Forward declarations. */
namespace EmEn::Graphics
{
	class ShaderEffectResource;
}

namespace EmEn::Graphics
{
	/**
	 * @brief An effect written in a GLSL file (ShaderEffectResource), with its own values: what a camera or a stack lists.
	 * @note Drawn in a full-screen pass of its own: it reads the result of the effects before it. It is not drawn as long as its
	 * file has not compiled once.
	 * @note Thread-safe: a value can be set while the effect is drawn, and never compiles anything.
	 * @extends EmEn::Graphics::DirectPostProcessEffect This is an effect of the final image.
	 */
	class EMEN_API ShaderEffect final : public DirectPostProcessEffect
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"ShaderEffect"};

			/**
			 * @brief Constructs an effect with the default values of its file.
			 * @param resource The effect file. It may still be loading. A null one gives an effect that draws nothing.
			 */
			explicit ShaderEffect (std::shared_ptr< ShaderEffectResource > resource) noexcept;

			/** @brief Destructor. */
			~ShaderEffect () override;

			/** @brief Copy constructor. */
			ShaderEffect (const ShaderEffect & copy) noexcept = delete;

			/** @brief Move constructor. */
			ShaderEffect (ShaderEffect && copy) noexcept = delete;

			/** @brief Copy assignment. @return ShaderEffect & */
			ShaderEffect & operator= (const ShaderEffect & copy) noexcept = delete;

			/** @brief Move assignment. @return ShaderEffect & */
			ShaderEffect & operator= (ShaderEffect && copy) noexcept = delete;

			/** @copydoc EmEn::Graphics::PostProcessEffect::label() const */
			[[nodiscard]]
			const char *
			label () const noexcept override
			{
				return ClassId;
			}

			/** @copydoc EmEn::Graphics::DirectPostProcessEffect::asShaderEffect() */
			[[nodiscard]]
			const ShaderEffect *
			asShaderEffect () const noexcept override
			{
				return this;
			}

			/** @copydoc EmEn::Graphics::DirectPostProcessEffect::requiresDepth() */
			[[nodiscard]]
			bool requiresDepth () const noexcept override;

			/** @copydoc EmEn::Graphics::DirectPostProcessEffect::requiresNormals() */
			[[nodiscard]]
			bool requiresNormals () const noexcept override;

			/**
			 * @brief Returns the effect file.
			 * @return const std::shared_ptr< ShaderEffectResource > &
			 */
			[[nodiscard]]
			const std::shared_ptr< ShaderEffectResource > &
			resource () const noexcept
			{
				return m_resource;
			}

			/**
			 * @brief Sets the value of a parameter. The next frame shows it.
			 * @note A value out of the limits of the parameter is brought back to the nearest one. While the file is loading, the
			 * value is kept and judged once it is loaded: a refusal is then only traced.
			 * @param name The name of the parameter, as the file declares it.
			 * @param value The value, of the declared type.
			 * @return bool False for an unknown name, another type or a value that is not finite.
			 */
			bool setParameter (std::string_view name, const ShaderEffectValue & value) noexcept;

			/**
			 * @brief Sets the value of a parameter from a type that has a parameter type.
			 * @tparam value_t float, int32_t, bool, a vector of floats or a color.
			 * @param name The name of the parameter, as the file declares it.
			 * @param value The value.
			 * @return bool
			 */
			template< typename value_t >
			requires std::is_constructible_v< ShaderEffectValue, const value_t & > && (!std::is_same_v< value_t, ShaderEffectValue >)
			bool
			setParameter (std::string_view name, const value_t & value) noexcept
			{
				return this->setParameter(name, ShaderEffectValue{value});
			}

			/**
			 * @brief Returns the value of a parameter.
			 * @param name The name of the parameter.
			 * @return std::optional< ShaderEffectValue > Nothing for an unknown name, or while the file is loading.
			 */
			[[nodiscard]]
			std::optional< ShaderEffectValue > parameter (std::string_view name) const noexcept;

			/**
			 * @brief RENDER THREAD. Copies the values as the uniform block of the shader holds them.
			 * @pre The resource is loaded.
			 * @param words The block, in 32-bit words, at least ShaderEffectResource::MaxParameterWords.
			 */
			void captureValues (std::span< uint32_t > words) const noexcept;

		private:

			/** @brief Gives every parameter a value: its default, then the ones set while the file was loading. */
			void resolveValues () const noexcept EMEN_REQUIRES(m_valuesAccess);

			/** @brief Sets a value of the loaded resource. */
			bool assign (std::string_view name, ShaderEffectValue value) const noexcept EMEN_REQUIRES(m_valuesAccess);

			const std::shared_ptr< ShaderEffectResource > m_resource;
			mutable Base::Mutex m_valuesAccess;
			/* Mutable: the values exist only once the file is loaded, so the first reading resolves them. */
			mutable std::vector< ShaderEffectValue > m_values EMEN_GUARDED_BY(m_valuesAccess); ///< In the order of the parameters.
			mutable std::vector< std::pair< std::string, ShaderEffectValue > > m_pendingValues EMEN_GUARDED_BY(m_valuesAccess); ///< Set while loading.
			mutable bool m_resolved EMEN_GUARDED_BY(m_valuesAccess){false};
	};
}
