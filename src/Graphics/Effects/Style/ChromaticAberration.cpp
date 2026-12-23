/*
 * src/Graphics/Effects/Style/ChromaticAberration.cpp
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

#include "ChromaticAberration.hpp"

/* STL inclusions. */
#include <cstdint>
#include <string>

/* Local inclusions. */
#include "Graphics/PostProcessor.hpp"
#include "Math/Vector.hpp"
#include "Randomizer.hpp"
#include "Saphir/Code.hpp"
#include "Saphir/FragmentShader.hpp"
#include "Saphir/Keys.hpp"
#include "Tracer.hpp"

namespace EmEn::Graphics::Effects::Style
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Saphir;
	using namespace Saphir::Keys;
	using namespace Graphics;

	namespace
	{
		/** @brief The choices that change the code. */
		constexpr uint32_t RadialBit{1U << 0U};
		constexpr uint32_t BarrelBit{1U << 1U};

		/** @brief The values the code reads. */
		enum class Parameter : std::uint8_t
		{
			Intensity,
			BarrelStrength,
			RedX,
			RedY,
			GreenX,
			GreenY,
			BlueX,
			BlueY
		};
	}

	ChromaticAberration::ChromaticAberration (float intensity) noexcept
		: m_intensity{intensity}
	{
		Randomizer< float > randomizer;

		m_redOffset[X] = randomizer.value(-intensity, intensity);
		m_redOffset[Y] = randomizer.value(-intensity, intensity);

		m_greenOffset[X] = randomizer.value(-intensity, intensity);
		m_greenOffset[Y] = randomizer.value(-intensity, intensity);

		m_blueOffset[X] = randomizer.value(-intensity, intensity);
		m_blueOffset[Y] = randomizer.value(-intensity, intensity);
	}

	void
	ChromaticAberration::captureState (MergedEffectState & state) const noexcept
	{
		state.setStructure((m_radial ? RadialBit : 0U) | (m_barrelEnabled ? BarrelBit : 0U));
		state.set< Parameter::Intensity >(m_intensity);
		state.set< Parameter::BarrelStrength >(m_barrelStrength);
		state.set< Parameter::RedX >(m_redOffset[X]);
		state.set< Parameter::RedY >(m_redOffset[Y]);
		state.set< Parameter::GreenX >(m_greenOffset[X]);
		state.set< Parameter::GreenY >(m_greenOffset[Y]);
		state.set< Parameter::BlueX >(m_blueOffset[X]);
		state.set< Parameter::BlueY >(m_blueOffset[Y]);
	}

	bool
	ChromaticAberration::generateFragmentShaderCode (Generator::Abstract & /*generator*/, FragmentShader & fragmentShader, const MergedEffectParameters & parameters) const noexcept
	{
		const auto radial = (parameters.structure() & RadialBit) != 0;
		const auto barrel = (parameters.structure() & BarrelBit) != 0;

		/* Step 1: Compute center-relative coordinates for radial/barrel modes. */
		Code{fragmentShader} <<
			"vec2 caCenter = " << ShaderVariable::Primary2DTextureCoordinates << " - vec2(0.5);";

		/* Step 2: Apply barrel distortion to UV if enabled.
		 * Barrel distortion warps UV coordinates outward based on distance from center,
		 * simulating CRT glass curvature. Applied before any RGB channel sampling. */
		if ( barrel )
		{
			fragmentShader.addComment("Barrel distortion (CRT glass curvature).");

			Code{fragmentShader} <<
				"float caR2 = dot(caCenter, caCenter);" << Line::End <<
				"vec2 caBarrel = caCenter * (1.0 + " << parameters.get< Parameter::BarrelStrength >() << " * caR2);";
		}
		else
		{
			Code{fragmentShader} <<
				"vec2 caBarrel = caCenter;";
		}

		Code{fragmentShader} <<
			"vec2 caBaseUV = caBarrel + vec2(0.5);";

		/* Step 3: Sample RGB channels based on aberration mode. */
		if ( radial )
		{
			fragmentShader.addComment("Radial chromatic aberration effect (lens dispersion).");

			/* Direction from center, scaled by distance. R pushed out, G neutral, B pulled in. */
			Code{fragmentShader} <<
				"vec2 caNorm = normalize(caCenter + vec2(0.0001));" << Line::End <<
				"float caDist = length(caCenter) * 2.0;" << Line::End <<
				"float caScale = caDist * caDist * " << parameters.get< Parameter::Intensity >() << ";" << Line::End <<
				"float caR = texture(" << Uniform::PrimarySampler << ", caBaseUV + caNorm * caScale * 1.0).r;" << Line::End <<
				"float caG = texture(" << Uniform::PrimarySampler << ", caBaseUV).g;" << Line::End <<
				"float caB = texture(" << Uniform::PrimarySampler << ", caBaseUV - caNorm * caScale * 0.8).b;" << Line::End <<
				PostProcessor::Fragment << " = vec4(caR, caG, caB, 1.0);";
		}
		else if ( !barrel )
		{
			fragmentShader.addComment("Linear chromatic aberration effect.");

			Code{fragmentShader} <<
				"float caR = texture(" << Uniform::PrimarySampler << ", caBaseUV + vec2(" << parameters.get< Parameter::RedX >() << ", " << parameters.get< Parameter::RedY >() << ")).r;" << Line::End <<
				"float caG = texture(" << Uniform::PrimarySampler << ", caBaseUV + vec2(" << parameters.get< Parameter::GreenX >() << ", " << parameters.get< Parameter::GreenY >() << ")).g;" << Line::End <<
				"float caB = texture(" << Uniform::PrimarySampler << ", caBaseUV + vec2(" << parameters.get< Parameter::BlueX >() << ", " << parameters.get< Parameter::BlueY >() << ")).b;" << Line::End <<
				PostProcessor::Fragment << " = vec4(caR, caG, caB, 1.0);";
		}
		else
		{
			fragmentShader.addComment("Barrel distortion only (no chromatic aberration).");

			Code{fragmentShader} <<
				PostProcessor::Fragment << " = texture(" << Uniform::PrimarySampler << ", caBaseUV);";
		}

		return true;
	}

	void
	ChromaticAberration::setIntensity (float intensity) noexcept
	{
		if ( intensity <= 0.0F )
		{
			Tracer::warning(ClassId, "Intensity must be > 0 !");

			return;
		}

		m_intensity = intensity;

		Randomizer< float > randomizer;

		m_redOffset[X] = randomizer.value(-intensity, intensity);
		m_redOffset[Y] = randomizer.value(-intensity, intensity);

		m_greenOffset[X] = randomizer.value(-intensity, intensity);
		m_greenOffset[Y] = randomizer.value(-intensity, intensity);

		m_blueOffset[X] = randomizer.value(-intensity, intensity);
		m_blueOffset[Y] = randomizer.value(-intensity, intensity);
	}

	void
	ChromaticAberration::setBarrelStrength (float strength) noexcept
	{
		if ( strength < 0.0F )
		{
			Tracer::warning(ClassId, "Barrel strength must be >= 0 !");

			return;
		}

		m_barrelStrength = strength;
	}
}
