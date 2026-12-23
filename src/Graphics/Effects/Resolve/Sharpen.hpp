/*
 * src/Graphics/Effects/Resolve/Sharpen.hpp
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

/* Local inclusions for inheritances. */
#include "Graphics/MergedPostProcessEffect.hpp"

/* Local inclusions for usages. */
#include "Graphics/LiveValue.hpp"

namespace EmEn::Graphics::Effects::Resolve
{
	/**
	 * @brief Adaptive contrast sharpening (CAS-style), compiled into the final
	 * post-process shader.
	 * @note DISPLAY effect: operates on display-referred (post-tonemap) values inside
	 * the final fullscreen pass — it costs zero extra render pass, zero render target.
	 * Successor of the retired Effects::Resolve::Sharpen single-pass effect.
	 * Add it to the scene through PostProcessStack::addDisplayEffect().
	 * @extends EmEn::Graphics::MergedPostProcessEffect This effect generates fragment shader code.
	 */
	class EMEN_API Sharpen final : public MergedPostProcessEffect
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"DisplaySharpen"};

			/** @brief Effect parameters. */
			struct EMEN_API Parameters
			{
				float sharpness{0.5F}; /**< 0.0 = off, 0.5 = moderate, 1.0+ = strong */
			};

			/**
			 * @brief Constructs a display sharpen effect.
			 */
			Sharpen () noexcept = default;

			/**
			 * @brief Constructs a display sharpen effect.
			 * @param parameters The effect parameters.
			 */
			explicit
			Sharpen (const Parameters & parameters) noexcept
				: m_sharpness{parameters.sharpness}
			{

			}

			/** @copydoc EmEn::Graphics::MergedPostProcessEffect::captureState() */
			void captureState (MergedEffectState & state) const noexcept override;

			/** @copydoc EmEn::Graphics::MergedPostProcessEffect::generateFragmentShaderCode() */
			[[nodiscard]]
			bool generateFragmentShaderCode (Saphir::Generator::Abstract & generator, Saphir::FragmentShader & fragmentShader, const MergedEffectParameters & parameters) const noexcept override;

			/**
			 * @brief Sets the effect parameters.
			 * @param parameters A reference to the parameters.
			 */
			void
			setParameters (const Parameters & parameters) noexcept
			{
				m_sharpness = parameters.sharpness;
			}

			/**
			 * @brief Returns the effect parameters.
			 * @return Parameters
			 */
			[[nodiscard]]
			Parameters
			parameters () const noexcept
			{
				return {.sharpness = m_sharpness};
			}

		private:

			LiveValue< float > m_sharpness{0.5F};
	};
}
