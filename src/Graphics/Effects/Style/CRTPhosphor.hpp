/*
 * src/Graphics/Effects/Style/CRTPhosphor.hpp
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
	 * @brief The CRT phosphor grid lens effect class.
	 * @extends EmEn::Graphics::MergedPostProcessEffect This is a framebuffer effect.
	 *
	 * Simulates the visible RGB phosphor grid (aperture grille / shadow mask)
	 * pattern on CRT monitors, where individual red, green and blue phosphor
	 * columns are visible at close viewing distances.
	 */
	class EMEN_API CRTPhosphor final : public MergedPostProcessEffect
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"CRTPhosphor"};

			/**
			 * @brief Constructs a CRT phosphor grid lens effect.
			 * @param intensity The grid visibility (0 = invisible, 1 = full mask). Default 0.25.
			 */
			explicit
			CRTPhosphor (float intensity = 0.25F) noexcept
				: m_intensity{std::clamp(intensity, 0.0F, 1.0F)}
			{

			}

			/** @copydoc EmEn::Graphics::MergedPostProcessEffect::captureState() */
			void captureState (MergedEffectState & state) const noexcept override;

			/** @copydoc EmEn::Graphics::MergedPostProcessEffect::generateFragmentShaderCode() */
			[[nodiscard]]
			bool generateFragmentShaderCode (Saphir::Generator::Abstract & generator, Saphir::FragmentShader & fragmentShader, const MergedEffectParameters & parameters) const noexcept override;

			/**
			 * @brief Sets the phosphor grid visibility.
			 * @param intensity Value in range [0, 1].
			 */
			void
			setIntensity (float intensity) noexcept
			{
				m_intensity = std::clamp(intensity, 0.0F, 1.0F);
			}

			/**
			 * @brief Returns the phosphor grid visibility.
			 * @return float
			 */
			[[nodiscard]]
			float
			intensity () const noexcept
			{
				return m_intensity;
			}

			/**
			 * @brief Sets the phosphor triad scale.
			 * @param scale Value > 0. 1.0 = 3 pixels per RGB triad. Default 1.0.
			 */
			void setScale (float scale) noexcept;

			/**
			 * @brief Returns the phosphor triad scale.
			 * @return float
			 */
			[[nodiscard]]
			float
			scale () const noexcept
			{
				return m_scale;
			}

		private:

			LiveValue< float > m_intensity{0.25F};
			LiveValue< float > m_scale{1.0F};
	};
}
