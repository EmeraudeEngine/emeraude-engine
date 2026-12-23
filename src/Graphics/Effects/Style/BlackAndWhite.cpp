/*
 * src/Graphics/Effects/Style/BlackAndWhite.cpp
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

#include "BlackAndWhite.hpp"

/* STL inclusions. */
#include <cstdint>
#include <string>

/* Local inclusions. */
#include "Graphics/PostProcessor.hpp"
#include "Logging/Severity.hpp"
#include "Saphir/Code.hpp"
#include "Saphir/FragmentShader.hpp"
#include "Saphir/Keys.hpp"
#include "Tracer.hpp"

namespace EmEn::Graphics::Effects::Style
{
	using namespace Base;
	using namespace Saphir;
	using namespace Saphir::Keys;
	using namespace Graphics;

	namespace
	{
		/** @brief The values the code reads. */
		enum class Parameter : std::uint8_t
		{
			RedWeight,
			GreenWeight,
			BlueWeight,
			Contrast,
			Brightness,
			Gamma,
			Levels,
			RedTint,
			GreenTint,
			BlueTint
		};
	}

	void
	BlackAndWhite::captureState (MergedEffectState & state) const noexcept
	{
		state.setStructure(static_cast< uint32_t >(m_mode.get()));
		state.set< Parameter::RedWeight >(m_channelWeights[0]);
		state.set< Parameter::GreenWeight >(m_channelWeights[1]);
		state.set< Parameter::BlueWeight >(m_channelWeights[2]);
		state.set< Parameter::Contrast >(m_contrast);
		state.set< Parameter::Brightness >(m_brightness);
		state.set< Parameter::Gamma >(m_gamma);
		state.set< Parameter::Levels >(static_cast< float >(m_levels.get()));
		state.set< Parameter::RedTint >(m_tint[0]);
		state.set< Parameter::GreenTint >(m_tint[1]);
		state.set< Parameter::BlueTint >(m_tint[2]);
	}

	bool
	BlackAndWhite::generateFragmentShaderCode (Generator::Abstract & /*generator*/, FragmentShader & fragmentShader, const MergedEffectParameters & parameters) const noexcept
	{
		fragmentShader.addComment("Black and white effect.");

		/* Step 1: Luminance calculation (depends on mode). */
		switch ( static_cast< Mode >(parameters.structure()) )
		{
			case Mode::LumaRec709 :
				Code{fragmentShader} <<
					"float bwLuma = dot(" << PostProcessor::Fragment << ".rgb, vec3(0.2126, 0.7152, 0.0722));";
				break;

			case Mode::LumaRec601 :
				Code{fragmentShader} <<
					"float bwLuma = dot(" << PostProcessor::Fragment << ".rgb, vec3(0.2989, 0.5866, 0.1145));";
				break;

			case Mode::Average :
				Code{fragmentShader} <<
					"float bwLuma = dot(" << PostProcessor::Fragment << ".rgb, vec3(1.0 / 3.0));";
				break;

			case Mode::Desaturation :
				Code{fragmentShader} <<
					"float bwLuma = (min(min(" << PostProcessor::Fragment << ".r, " << PostProcessor::Fragment << ".g), " << PostProcessor::Fragment << ".b) + max(max(" << PostProcessor::Fragment << ".r, " << PostProcessor::Fragment << ".g), " << PostProcessor::Fragment << ".b)) * 0.5;";
				break;

			case Mode::Lightness :
				Code{fragmentShader} <<
					"float bwLuma = min(min(" << PostProcessor::Fragment << ".r, " << PostProcessor::Fragment << ".g), " << PostProcessor::Fragment << ".b);";
				break;

			case Mode::Value :
				Code{fragmentShader} <<
					"float bwLuma = max(max(" << PostProcessor::Fragment << ".r, " << PostProcessor::Fragment << ".g), " << PostProcessor::Fragment << ".b);";
				break;

			case Mode::CustomWeights :
				Code{fragmentShader} <<
					"float bwLuma = dot(" << PostProcessor::Fragment << ".rgb, vec3(" << parameters.get< Parameter::RedWeight >() << ", " << parameters.get< Parameter::GreenWeight >() << ", " << parameters.get< Parameter::BlueWeight >() << "));";
				break;
		}

		/* Step 2: Contrast + Brightness (always emitted, noop when default). */
		Code{fragmentShader} <<
			"bwLuma = clamp((bwLuma - 0.5) * " << parameters.get< Parameter::Contrast >() << " + 0.5 + " << parameters.get< Parameter::Brightness >() << ", 0.0, 1.0);";

		/* Step 3: Gamma (nothing at 1.0). */
		Code{fragmentShader} <<
			"if ( abs(" << parameters.get< Parameter::Gamma >() << " - 1.0) > 0.001 )" << Line::End <<
			"{" << Line::End <<
			"	bwLuma = pow(bwLuma, 1.0 / " << parameters.get< Parameter::Gamma >() << ");" << Line::End <<
			"}";

		/* Step 4: Posterize (nothing at 0 level). */
		Code{fragmentShader} <<
			"if ( " << parameters.get< Parameter::Levels >() << " > 0.0 )" << Line::End <<
			"{" << Line::End <<
			"	bwLuma = floor(bwLuma * " << parameters.get< Parameter::Levels >() << " + 0.5) / " << parameters.get< Parameter::Levels >() << ";" << Line::End <<
			"}";

		/* Step 5: Tint + output. */
		Code{fragmentShader} <<
			PostProcessor::Fragment << " = vec4(vec3(bwLuma) * vec3(" << parameters.get< Parameter::RedTint >() << ", " << parameters.get< Parameter::GreenTint >() << ", " << parameters.get< Parameter::BlueTint >() << "), " << PostProcessor::Fragment << ".a);";

		return true;
	}

	void
	BlackAndWhite::setContrast (float contrast) noexcept
	{
		if ( contrast < 0.0F )
		{
			Tracer::warning(ClassId, "Contrast must be >= 0 !");

			return;
		}

		m_contrast = contrast;
	}

	void
	BlackAndWhite::setGamma (float gamma) noexcept
	{
		if ( gamma <= 0.0F )
		{
			Tracer::warning(ClassId, "Gamma must be > 0 !");

			return;
		}

		m_gamma = gamma;
	}
}
