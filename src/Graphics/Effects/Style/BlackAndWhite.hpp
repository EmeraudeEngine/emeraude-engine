/*
 * src/Graphics/Effects/Style/BlackAndWhite.hpp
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
#include <algorithm>
#include <array>
#include <cstdint>

/* Local inclusions for inheritances. */
#include "Graphics/MergedPostProcessEffect.hpp"

/* Local inclusions for usages. */
#include "Graphics/LiveValue.hpp"
#include "Math/Vector.hpp"
#include "PixelFactory/Color.hpp"

namespace EmEn::Graphics::Effects::Style
{
	/**
	 * @brief The black and white lens effect class.
	 * @extends EmEn::Graphics::MergedPostProcessEffect This is a framebuffer effect.
	 */
	class EMEN_API BlackAndWhite final : public MergedPostProcessEffect
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"BlackAndWhite"};

			/**
			 * @brief Luminance calculation mode enumeration.
			 */
			enum class EMEN_API Mode : std::uint8_t
			{
				/** @brief Luma Rec.709 : 0.2126R + 0.7152G + 0.0722B (HD/sRGB standard). */
				LumaRec709,
				/** @brief Luma Rec.601 : 0.2989R + 0.5866G + 0.1145B (SD standard). */
				LumaRec601,
				/** @brief Average : (R+G+B)/3. */
				Average,
				/** @brief Desaturation : (min+max)/2 (Photoshop-like). */
				Desaturation,
				/** @brief Lightness : min(R,G,B). */
				Lightness,
				/** @brief Value : max(R,G,B). */
				Value,
				/** @brief Custom weights : dot(rgb, weights) with user-defined vec3. */
				CustomWeights
			};

			/**
			 * @brief Constructs a black and white lens effect.
			 * @param mode The luminance calculation mode. Default LumaRec709.
			 */
			explicit
			BlackAndWhite (Mode mode = Mode::LumaRec709) noexcept
				: m_mode{mode}
			{

			}

			/** @copydoc EmEn::Graphics::MergedPostProcessEffect::captureState() */
			void captureState (MergedEffectState & state) const noexcept override;

			/** @copydoc EmEn::Graphics::MergedPostProcessEffect::generateFragmentShaderCode() */
			[[nodiscard]]
			bool generateFragmentShaderCode (Saphir::Generator::Abstract & generator, Saphir::FragmentShader & fragmentShader, const MergedEffectParameters & parameters) const noexcept override;

			/**
			 * @brief Sets the luminance calculation mode.
			 * @param mode The mode.
			 */
			void
			setMode (Mode mode) noexcept
			{
				m_mode = mode;
			}

			/**
			 * @brief Returns the luminance calculation mode.
			 * @return Mode
			 */
			[[nodiscard]]
			Mode
			mode () const noexcept
			{
				return m_mode;
			}

			/**
			 * @brief Sets custom RGB channel weights for CustomWeights mode.
			 * @param weights A vec3 of RGB weights.
			 */
			void
			setChannelWeights (const Base::Math::Vector< 3, float > & weights) noexcept
			{
				m_channelWeights[0] = weights[0];
				m_channelWeights[1] = weights[1];
				m_channelWeights[2] = weights[2];
			}

			/**
			 * @brief Returns the custom RGB channel weights.
			 * @return Base::Math::Vector< 3, float >
			 */
			[[nodiscard]]
			Base::Math::Vector< 3, float >
			channelWeights () const noexcept
			{
				return {m_channelWeights[0].get(), m_channelWeights[1].get(), m_channelWeights[2].get()};
			}

			/**
			 * @brief Sets the brightness offset.
			 * @param brightness Value in range [-1, 1].
			 */
			void 
			setBrightness (float brightness) noexcept
			{
				m_brightness = std::clamp(brightness, -1.0F, 1.0F);
			}

			/**
			 * @brief Returns the brightness offset.
			 * @return float
			 */
			[[nodiscard]]
			float 
			brightness () const noexcept
			{
				return m_brightness;
			}

			/**
			 * @brief Sets the contrast multiplier.
			 * @param contrast Value >= 0.
			 */
			void setContrast (float contrast) noexcept;

			/**
			 * @brief Returns the contrast multiplier.
			 * @return float
			 */
			[[nodiscard]]
			float 
			contrast () const noexcept
			{
				return m_contrast;
			}

			/**
			 * @brief Sets the gamma correction value.
			 * @param gamma Value > 0.
			 */
			void setGamma (float gamma) noexcept;

			/**
			 * @brief Returns the gamma correction value.
			 * @return float
			 */
			[[nodiscard]]
			float 
			gamma () const noexcept
			{
				return m_gamma;
			}

			/**
			 * @brief Sets the tint color applied to the B&W output.
			 * @param color A reference to a color (e.g. sepia, cyanotype, selenium).
			 */
			void 
			setTint (const Base::PixelFactory::Color< float > & color) noexcept
			{
				m_tint[0] = color.red();
				m_tint[1] = color.green();
				m_tint[2] = color.blue();
			}

			/**
			 * @brief Returns the tint color.
			 * @return Base::PixelFactory::Color< float >
			 */
			[[nodiscard]]
			Base::PixelFactory::Color< float >
			tint () const noexcept
			{
				return {m_tint[0].get(), m_tint[1].get(), m_tint[2].get(), 1.0F};
			}

			/**
			 * @brief Sets the posterize level count.
			 * @param levels 0 = disabled, >0 = number of discrete levels.
			 */
			void 
			setLevels (uint32_t levels) noexcept
			{
				m_levels = levels;
			}

			/**
			 * @brief Returns the posterize level count.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t 
			levels () const noexcept
			{
				return m_levels;
			}

		private:

			LiveValue< Mode > m_mode{Mode::LumaRec709};
			std::array< LiveValue< float >, 3 > m_channelWeights{LiveValue{0.2126F}, LiveValue{0.7152F}, LiveValue{0.0722F}};
			LiveValue< float > m_brightness{0.0F};
			LiveValue< float > m_contrast{1.0F};
			LiveValue< float > m_gamma{1.0F};
			std::array< LiveValue< float >, 3 > m_tint{LiveValue{1.0F}, LiveValue{1.0F}, LiveValue{1.0F}};
			LiveValue< uint32_t > m_levels{0};
	};
}
