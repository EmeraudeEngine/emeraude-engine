/*
 * src/Graphics/Effects/Style/Vignetting.cpp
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

#include "Vignetting.hpp"

/* STL inclusions. */
#include <cstdint>
#include <string>

/* Local inclusions. */
#include "Graphics/PostProcessor.hpp"
#include "Saphir/Code.hpp"
#include "Saphir/FragmentShader.hpp"
#include "Saphir/Keys.hpp"
#include "Tracer.hpp"

namespace EmEn::Graphics::Effects::Style
{
	using namespace Saphir;
	using namespace Saphir::Keys;
	using namespace Graphics;

	namespace
	{
		/** @brief The values the code reads. */
		enum class Parameter : std::uint8_t
		{
			Intensity,
			InnerRadius,
			OuterRadius,
			Exponent,
			InverseExponent
		};
	}

	void
	Vignetting::captureState (MergedEffectState & state) const noexcept
	{
		/* A roundness of 1 is the circle, x² + y². */
		const float exponent = m_roundness * 2.0F;

		state.set< Parameter::Intensity >(m_intensity);
		state.set< Parameter::InnerRadius >(m_radius);
		state.set< Parameter::OuterRadius >(m_radius + m_softness);
		state.set< Parameter::Exponent >(exponent);
		state.set< Parameter::InverseExponent >(1.0F / exponent);
	}

	bool
	Vignetting::generateFragmentShaderCode (Generator::Abstract & /*generator*/, FragmentShader & fragmentShader, const MergedEffectParameters & parameters) const noexcept
	{
		fragmentShader.addComment("Vignetting effect (parametric radial darkening).");

		/* Step 1: Compute normalized coordinates centered at screen middle.
		 * Uses push constant frameSize (vec2) for aspect-correct UV. */
		Code{fragmentShader} <<
			"vec2 vigUV = gl_FragCoord.xy / " << PostProcessingPC(PushConstant::Component::FrameSize) << " - 0.5;";

		/* Step 2: Aspect ratio correction so the vignette is round, not stretched. */
		Code{fragmentShader} <<
			"float vigAspect = " << PostProcessingPC(PushConstant::Component::FrameSize) << ".x / " << PostProcessingPC(PushConstant::Component::FrameSize) << ".y;" << Line::End <<
			"vigUV.x *= vigAspect;";

		/* Step 3: Compute distance from center using configurable roundness.
		 * roundness=1.0 gives a circle (Euclidean), roundness=2.0 approaches a rectangle. */
		Code{fragmentShader} <<
			"float vigDist = length(vigUV);" << Line::End <<
			"if ( " << parameters.get< Parameter::Exponent >() << " != 2.0 )" << Line::End <<
			"{" << Line::End <<
			"	vigDist = pow(pow(abs(vigUV.x), " << parameters.get< Parameter::Exponent >() << ") + pow(abs(vigUV.y), " << parameters.get< Parameter::Exponent >() << "), " << parameters.get< Parameter::InverseExponent >() << ");" << Line::End <<
			"}";

		/* Step 4: Smoothstep falloff from radius to radius+softness. */
		Code{fragmentShader} <<
			"float vigFactor = 1.0 - smoothstep(" << parameters.get< Parameter::InnerRadius >() << ", " << parameters.get< Parameter::OuterRadius >() << ", vigDist) * " << parameters.get< Parameter::Intensity >() << ";";

		/* Step 5: Apply vignette to fragment. */
		Code{fragmentShader} <<
			PostProcessor::Fragment << ".rgb *= vigFactor;";

		return true;
	}

	void
	Vignetting::setSoftness (float softness) noexcept
	{
		if ( softness <= 0.0F )
		{
			Tracer::warning(ClassId, "Softness must be > 0 !");

			return;
		}

		m_softness = softness;
	}

	void
	Vignetting::setRoundness (float roundness) noexcept
	{
		if ( roundness <= 0.0F )
		{
			Tracer::warning(ClassId, "Roundness must be > 0 !");

			return;
		}

		m_roundness = roundness;
	}
}
