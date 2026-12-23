/*
 * src/Graphics/Effects/Resolve/FXAASharpen.hpp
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
	 * @brief Combined FXAA 3.11 Quality 12 + CAS-style sharpening, compiled into the
	 * final post-process shader.
	 * @note DISPLAY effect: operates on display-referred (post-tonemap) values inside the
	 * final fullscreen pass — it costs zero extra render pass, zero render target.
	 * Successor of the retired Effects::Resolve::FXAASharpen single-pass effect.
	 * Add it to the scene through PostProcessStack::addDisplayEffect().
	 * @warning This effect OVERRIDES the fragment fetching: placed after other effects, it
	 * starts a full-screen pass.
	 * Based on Timothy Lottes' FXAA 3.11 (NVIDIA) and AMD FidelityFX CAS.
	 * @extends EmEn::Graphics::MergedPostProcessEffect This effect generates fragment shader code.
	 */
	class EMEN_API FXAASharpen final : public MergedPostProcessEffect
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"DisplayFXAASharpen"};

			/** @brief Effect parameters. */
			struct EMEN_API Parameters
			{
				float subpixelQuality{0.75F};	/**< 0=off, 0.75=default, 1=max subpixel AA */
				float edgeThreshold{0.166F};	 /**< Lower = more edges detected (0.125-0.333) */
				float edgeThresholdMin{0.0833F}; /**< Dark area minimum threshold (0.0312-0.0833) */
				float sharpness{0.5F};		   /**< 0.0 = off, 0.5 = moderate, 1.0+ = strong */
			};

			/**
			 * @brief Constructs a display FXAA + sharpen effect.
			 */
			FXAASharpen () noexcept = default;

			/**
			 * @brief Constructs a display FXAA + sharpen effect.
			 * @param parameters The effect parameters.
			 */
			explicit
			FXAASharpen (const Parameters & parameters) noexcept
				: m_subpixelQuality{parameters.subpixelQuality},
				m_edgeThreshold{parameters.edgeThreshold},
				m_edgeThresholdMin{parameters.edgeThresholdMin},
				m_sharpness{parameters.sharpness}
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
				m_subpixelQuality = parameters.subpixelQuality;
				m_edgeThreshold = parameters.edgeThreshold;
				m_edgeThresholdMin = parameters.edgeThresholdMin;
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
				return {.subpixelQuality = m_subpixelQuality, .edgeThreshold = m_edgeThreshold, .edgeThresholdMin = m_edgeThresholdMin, .sharpness = m_sharpness};
			}

		private:

			/** @copydoc EmEn::Graphics::MergedPostProcessEffect::overrideFragmentFetching() */
			[[nodiscard]]
			bool
			overrideFragmentFetching () const noexcept override
			{
				return true;
			}

			LiveValue< float > m_subpixelQuality{0.75F};
			LiveValue< float > m_edgeThreshold{0.166F};
			LiveValue< float > m_edgeThresholdMin{0.0833F};
			LiveValue< float > m_sharpness{0.5F};
	};
}
