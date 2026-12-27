/*
 * src/Saphir/Declaration/InputAttribute.cpp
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

#include "InputAttribute.hpp"

/* STL inclusions. */
#include <sstream>

/* Local inclusions. */
#include "Graphics/Types.hpp"

namespace EmEn::Saphir::Declaration
{
	using namespace Saphir::Keys;
	using namespace Graphics;

	Key
	getVertexAttributeVariableType (VertexAttributeType vertexAttribute) noexcept
	{
		switch ( vertexAttribute )
		{
			case VertexAttributeType::VertexColor :
				return GLSL::FloatVector4;

			case VertexAttributeType::Position :
			case VertexAttributeType::Binormal :
			case VertexAttributeType::Tangent :
			case VertexAttributeType::Normal :
			case VertexAttributeType::Primary3DTextureCoordinates :
			case VertexAttributeType::Secondary3DTextureCoordinates :
				return GLSL::FloatVector3;

			case VertexAttributeType::Primary2DTextureCoordinates :
			case VertexAttributeType::Secondary2DTextureCoordinates :
				return GLSL::FloatVector2;

			case VertexAttributeType::ModelMatrixR0 :
			case VertexAttributeType::ModelMatrixR1 :
			case VertexAttributeType::ModelMatrixR2 :
			case VertexAttributeType::ModelMatrixR3 :
			case VertexAttributeType::PreviousModelMatrixR0 :
			case VertexAttributeType::PreviousModelMatrixR1 :
			case VertexAttributeType::PreviousModelMatrixR2 :
			case VertexAttributeType::PreviousModelMatrixR3 :
				return GLSL::Matrix4;

			case VertexAttributeType::NormalModelMatrixR0 :
			case VertexAttributeType::NormalModelMatrixR1 :
			case VertexAttributeType::NormalModelMatrixR2 :
				return GLSL::Matrix3;

			case VertexAttributeType::ModelPosition :
			case VertexAttributeType::ModelScaling :
				return GLSL::FloatVector3;

			case VertexAttributeType::BoneInfluence :
			case VertexAttributeType::BoneWeight :
				return GLSL::FloatVector4;
		}

		return nullptr;
	}

	Key
	getVertexAttributeVariableName (VertexAttributeType vertexAttribute) noexcept
	{
		switch ( vertexAttribute )
		{
			case VertexAttributeType::Position :
				return Attribute::Position;

			case VertexAttributeType::Binormal :
				return Attribute::Binormal;

			case VertexAttributeType::Tangent :
				return Attribute::Tangent;

			case VertexAttributeType::Normal :
				return Attribute::Normal;

			case VertexAttributeType::VertexColor :
				return Attribute::Color;

			case VertexAttributeType::Primary2DTextureCoordinates :
				return Attribute::Primary2DTextureCoordinates;

			case VertexAttributeType::Primary3DTextureCoordinates :
				return Attribute::Primary3DTextureCoordinates;

			case VertexAttributeType::Secondary2DTextureCoordinates :
				return Attribute::Secondary2DTextureCoordinates;

			case VertexAttributeType::Secondary3DTextureCoordinates :
				return Attribute::Secondary3DTextureCoordinates;

			case VertexAttributeType::ModelMatrixR0 :
			case VertexAttributeType::ModelMatrixR1 :
			case VertexAttributeType::ModelMatrixR2 :
			case VertexAttributeType::ModelMatrixR3 :
				return Attribute::ModelMatrix;

			case VertexAttributeType::PreviousModelMatrixR0 :
			case VertexAttributeType::PreviousModelMatrixR1 :
			case VertexAttributeType::PreviousModelMatrixR2 :
			case VertexAttributeType::PreviousModelMatrixR3 :
				return Attribute::PreviousModelMatrix;

			case VertexAttributeType::NormalModelMatrixR0 :
			case VertexAttributeType::NormalModelMatrixR1 :
			case VertexAttributeType::NormalModelMatrixR2 :
				return Attribute::NormalModelMatrix;

			case VertexAttributeType::ModelPosition :
				return Attribute::ModelPosition;

			case VertexAttributeType::ModelScaling :
				return Attribute::ModelScaling;

			case VertexAttributeType::BoneInfluence :
				return Attribute::BoneInfluence;

			case VertexAttributeType::BoneWeight :
				return Attribute::BoneWeight;
		}

		return nullptr;
	}

	std::string
	InputAttribute::sourceCode () const noexcept
	{
		std::stringstream code;

		code <<
			GLSL::Layout << " (" << GLSL::Location << " = " << std::to_string(m_location) << ") " <<
			GLSL::In << ' ' << m_type << ' ' << m_name;

		if ( m_arraySize > 0 )
		{
			code << '[' << m_arraySize << ']';
		}

		code << ";" "\n";

		return code.str();
	}

	bool
	InputAttribute::isModelMatrixAttribute () const noexcept
	{
		switch ( static_cast< VertexAttributeType >(m_location) )
		{
			case VertexAttributeType::ModelMatrixR0 :
			case VertexAttributeType::ModelMatrixR1 :
			case VertexAttributeType::ModelMatrixR2 :
			case VertexAttributeType::ModelMatrixR3 :
			case VertexAttributeType::PreviousModelMatrixR0 :
			case VertexAttributeType::PreviousModelMatrixR1 :
			case VertexAttributeType::PreviousModelMatrixR2 :
			case VertexAttributeType::PreviousModelMatrixR3 :
			case VertexAttributeType::NormalModelMatrixR0 :
			case VertexAttributeType::NormalModelMatrixR1 :
			case VertexAttributeType::NormalModelMatrixR2 :
				return true;

			case VertexAttributeType::Position :
			case VertexAttributeType::Tangent :
			case VertexAttributeType::Binormal :
			case VertexAttributeType::Normal :
			case VertexAttributeType::Primary2DTextureCoordinates :
			case VertexAttributeType::Primary3DTextureCoordinates :
			case VertexAttributeType::Secondary2DTextureCoordinates :
			case VertexAttributeType::Secondary3DTextureCoordinates :
			case VertexAttributeType::VertexColor :
			case VertexAttributeType::ModelPosition :
			case VertexAttributeType::ModelScaling :
			case VertexAttributeType::BoneInfluence :
			case VertexAttributeType::BoneWeight :
				return false;
		}

		return false;
	}

	bool
	InputAttribute::isModelMatricesVBOAttribute () const noexcept
	{
		/* NOTE: By its location. Until December 2026 its name was compared to the one of the type ("ModelMatrix" against
		 * "vaModelMatrix"), which never matched: nothing was ever refused. */
		const auto attribute = static_cast< VertexAttributeType >(m_location);

		return this->isModelMatrixAttribute() || attribute == VertexAttributeType::ModelPosition || attribute == VertexAttributeType::ModelScaling;
	}
}
