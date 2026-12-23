/*
 * src/Graphics/Effects/Style/Scanlines.hpp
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

/* Local inclusions for inheritances. */
#include "Graphics/MergedPostProcessEffect.hpp"

/* Local inclusions for usages. */
#include "Graphics/LiveValue.hpp"

namespace EmEn::Graphics::Effects::Style
{
	/**
	 * @brief The CRT scanlines lens effect class.
	 * @extends EmEn::Graphics::MergedPostProcessEffect This is a framebuffer effect.
	 *
	 * Simulates the horizontal scanlines visible on CRT monitors,
	 * where alternating bright and dark lines create the characteristic
	 * raster scan pattern.
	 */
	class EMEN_API Scanlines final : public MergedPostProcessEffect
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"Scanlines"};

			/**
			 * @brief Constructs a scanlines lens effect.
			 * @param intensity The darkness of gaps between scanlines (0 = off, 1 = full black). Default 0.3.
			 */
			explicit
			Scanlines (float intensity = 0.3F) noexcept
				: m_intensity{std::clamp(intensity, 0.0F, 1.0F)}
			{

			}

			/** @copydoc EmEn::Graphics::MergedPostProcessEffect::captureState() */
			void captureState (MergedEffectState & state) const noexcept override;

			/** @copydoc EmEn::Graphics::MergedPostProcessEffect::generateFragmentShaderCode() */
			[[nodiscard]]
			bool generateFragmentShaderCode (Saphir::Generator::Abstract & generator, Saphir::FragmentShader & fragmentShader, const MergedEffectParameters & parameters) const noexcept override;

			/**
			 * @brief Sets the scanline gap darkness intensity.
			 * @param intensity Value in range [0, 1].
			 */
			void
			setIntensity (float intensity) noexcept
			{
				m_intensity = std::clamp(intensity, 0.0F, 1.0F);
			}

			/**
			 * @brief Returns the scanline gap darkness intensity.
			 * @return float
			 */
			[[nodiscard]]
			float
			intensity () const noexcept
			{
				return m_intensity;
			}

			/**
			 * @brief Sets the width of the bright scanline in pixels.
			 * @param width Value > 0. Default 1.0.
			 */
			void setLineWidth (float width) noexcept;

			/**
			 * @brief Returns the bright scanline width.
			 * @return float
			 */
			[[nodiscard]]
			float
			lineWidth () const noexcept
			{
				return m_lineWidth;
			}

			/**
			 * @brief Sets the width of the dark gap between scanlines in pixels.
			 * @param width Value > 0. Default 1.0.
			 */
			void setGapWidth (float width) noexcept;

			/**
			 * @brief Returns the dark gap width.
			 * @return float
			 */
			[[nodiscard]]
			float
			gapWidth () const noexcept
			{
				return m_gapWidth;
			}

		private:

			LiveValue< float > m_intensity{0.3F};
			LiveValue< float > m_lineWidth{1.0F};
			LiveValue< float > m_gapWidth{1.0F};
	};
}
