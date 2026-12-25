/*
 * src/Saphir/VertexShader.cpp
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

#include "VertexShader.hpp"

/* Local inclusions. */
#include "Saphir/Keys.hpp"

namespace EmEn::Saphir
{
	bool
	VertexShader::onSourceCodeGeneration (Generator::Abstract & generator, std::stringstream & code, std::string & topInstructions, std::string & outputInstructions) noexcept
	{
		if ( !this->generatePerVertexCode(generator, topInstructions, outputInstructions) )
		{
			return false;
		}

		/* Specific input shader code declarations. */
		generateDeclarations(code, this->inputAttributes(), "Input vertex attributes (Vertex shader only)");

		/* Specific output shader code declarations. */
		generateDeclarations(code, this->stageOutputs(), "Stage outputs (To next stage)");
		generateDeclarations(code, this->outputBlocks(), "Output blocks (To next stage)");

		if ( m_invariantPosition )
		{
			code << "/* The same position, to the bit, in every program of the surface */" "\n" << Keys::GLSL::Invariant << ' ' << Keys::GLSL::Vertex::Out::Position << ";" "\n\n";
		}

		return true;
	}
}
