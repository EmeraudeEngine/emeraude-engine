/*
 * src/Graphics/Material/SurfaceProgram.cpp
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

#include "SurfaceProgram.hpp"

/* STL inclusions. */
#include <initializer_list>
#include <utility>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "EnvironmentReflection.hpp"
#include "Graphics/Geometry/HeightfieldSurface.hpp"
#include "Graphics/Geometry/Interface.hpp"
#include "Helpers.hpp"
#include "Saphir/AbstractVertexStage.hpp"
#include "Saphir/Code.hpp"
#include "Saphir/FragmentShader.hpp"
#include "Saphir/Generator/Abstract.hpp"
#include "Saphir/Keys.hpp"
#include "Saphir/LightGenerator.hpp"
#include "Tracer.hpp"

namespace EmEn::Graphics::Material::SurfaceProgram
{
	using namespace Saphir;
	using namespace Saphir::Keys;

	std::string
	structuresGLSL (const Description & description) noexcept
	{
		std::string code{"\nconst float EmDefaultReactive = "};
		code += DefaultReactive;
		code += ";\n";
		code += "\nstruct SurfaceInput\n{\n";

		const std::initializer_list< std::pair< Requirement, const char * > > inputs{
			{Requirement::UV, "vec2 uv;"},
			{Requirement::UV1, "vec2 uv1;"},
			{Requirement::WorldPosition, "vec3 worldPosition; /* In metres. */"},
			{Requirement::WorldNormal, "vec3 worldNormal; /* Of the geometry. */"},
			{Requirement::VertexColor, "vec4 vertexColor;"},
			{Requirement::ViewDirection, "vec3 viewDirection; /* From the surface to the eye, world space. */"},
			{Requirement::Time, "float time; /* In seconds, from 0 to 3600: it stands still during a pause. */"},
			{Requirement::PerceptualQualityFactor, "float perceptualQualityFactor; /* One for the image: 1 at rest, down to 0 while the picture turns fast. */"},
			{Requirement::ViewSize, "vec2 viewSize; /* Of the view being drawn, in pixels. */"},
			{Requirement::SurfaceMasks, "vec4 masks; /* What the surface under the material paints here, from 0 to 1; zeros where it gives none. */"},
			{Requirement::TangentFrame, "mat3 tangentFrame; /* Columns: the tangent, the bitangent and the normal of the geometry, in the world, of length 1. */"}
		};

		for ( const auto & [requirement, member] : inputs )
		{
			if ( description.needs(requirement) )
			{
				code += std::string{"\t"} + member + "\n";
			}
		}

		code +=
			"\t" "float emReserved; /* GLSL refuses an empty structure. */" "\n"
			"};" "\n\n"
			"struct Surface" "\n"
			"{" "\n"
			"\t" "vec3 albedo; /* Linear. */" "\n"
			"\t" "float opacity;" "\n"
			"\t" "vec3 normal; /* Tangent space, +Y up. */" "\n"
			"\t" "float roughness;" "\n"
			"\t" "float metalness;" "\n"
			"\t" "float ambientOcclusion;" "\n"
			"\t" "vec3 emissive; /* In nits. */" "\n"
			"\t" "float reactive; /* From 0 to 1: how much the anti-aliasing forgets its history. Read with \"Time\" only. */" "\n"
			"};" "\n\n";

		return code;
	}

	bool
	requestVertexInputs (Generator::Abstract & generator, AbstractVertexStage & vertexShader, const AbstractSurface & material, const Description & description) noexcept
	{
		const auto * geometry = generator.getGeometryInterface();

		const auto refuse = [&description, geometry] (const char * missing) {
			TraceError{description.classId} << "The geometry '" << geometry->name() << "' has no " << missing << ", which the " << description.kind << " '" << description.name << "' requires !";

			return false;
		};

		if ( !checkPrimaryTextureCoordinates(generator, vertexShader, material, *geometry) || !checkSecondaryTextureCoordinates(vertexShader, material, *geometry) )
		{
			return false;
		}

		if ( ( description.needs(Requirement::TangentSpace) || description.needs(Requirement::TangentFrame) ) && !geometry->surfaceProvidesTangentSpace() )
		{
			return refuse("tangent space");
		}

		if ( !geometry->surfaceProvidesNormal() )
		{
			return refuse("normal");
		}

		if ( description.needs(Requirement::VertexColor) )
		{
			if ( !geometry->vertexColorEnabled() )
			{
				return refuse("vertex color");
			}

			if ( !vertexShader.requestSynthesizeInstruction(ShaderVariable::PrimaryVertexColor) )
			{
				return false;
			}
		}

		const auto isHighQuality = generator.highQualityEnabled();
		const auto positionScope = isHighQuality || description.needs(Requirement::WorldPosition) || description.needs(Requirement::ViewDirection) ? VariableScope::Both : VariableScope::Local;
		const auto normalScope = isHighQuality || description.needs(Requirement::WorldNormal) ? VariableScope::Both : VariableScope::Local;

		if ( !vertexShader.requestSynthesizeInstruction(ShaderVariable::PositionWorldSpace, positionScope) || !vertexShader.requestSynthesizeInstruction(ShaderVariable::NormalWorldSpace, normalScope) )
		{
			return false;
		}

		/* NOTE: The lighting reads the frame in high quality only; a surface which asks for it reads it at every quality. */
		const auto frameNeeded = description.needs(Requirement::TangentFrame) || ( isHighQuality && description.needs(Requirement::TangentSpace) );

		if ( frameNeeded && !vertexShader.requestSynthesizeInstruction(ShaderVariable::WorldTBNMatrix) )
		{
			return false;
		}

		if ( ( isHighQuality || description.needs(Requirement::ViewDirection) ) && !EnvironmentReflection::declareCameraPosition(generator, vertexShader) )
		{
			return false;
		}

		return isHighQuality || EnvironmentReflection::declareReflectionCoordinates(generator, vertexShader);
	}

	bool
	requestShadowVertexInputs (AbstractVertexStage & vertexShader, const Description & description) noexcept
	{
		const std::initializer_list< std::pair< Requirement, const char * > > variables{
			{Requirement::UV, ShaderVariable::Primary2DTextureCoordinates},
			{Requirement::UV1, ShaderVariable::Secondary2DTextureCoordinates},
			{Requirement::VertexColor, ShaderVariable::PrimaryVertexColor},
			{Requirement::WorldPosition, ShaderVariable::PositionWorldSpace},
			{Requirement::WorldNormal, ShaderVariable::NormalWorldSpace},
			{Requirement::TangentFrame, ShaderVariable::WorldTBNMatrix}
		};

		for ( const auto & [requirement, variable] : variables )
		{
			if ( description.needs(requirement) && !vertexShader.requestSynthesizeInstruction(variable) )
			{
				TraceError{description.classId} << "Unable to give '" << variable << "' to the shadow of the " << description.kind << " '" << description.name << "' !";

				return false;
			}
		}

		return true;
	}

	bool
	writeSurfaceCall (const Generator::Abstract & generator, FragmentShader & fragmentShader, const Description & description) noexcept
	{
		Code{fragmentShader, Location::Top} << "SurfaceInput emInput;" << Line::End << "emInput.emReserved = 0.0;";

		if ( description.needs(Requirement::UV) )
		{
			Code{fragmentShader, Location::Top} << "emInput.uv = " << ShaderVariable::Primary2DTextureCoordinates << ";";
		}

		if ( description.needs(Requirement::UV1) )
		{
			Code{fragmentShader, Location::Top} << "emInput.uv1 = " << ShaderVariable::Secondary2DTextureCoordinates << ";";
		}

		if ( description.needs(Requirement::WorldPosition) )
		{
			Code{fragmentShader, Location::Top} << "emInput.worldPosition = " << ShaderVariable::PositionWorldSpace << ".xyz;";
		}

		if ( description.needs(Requirement::WorldNormal) )
		{
			Code{fragmentShader, Location::Top} << "emInput.worldNormal = normalize(" << ShaderVariable::NormalWorldSpace << ");";
		}

		if ( description.needs(Requirement::TangentFrame) )
		{
			/* NOTE: An interpolated frame has no column of length 1 any more. */
			Code{fragmentShader, Location::Top} <<
				"emInput.tangentFrame = mat3(normalize(" << ShaderVariable::WorldTBNMatrix << "[0]), normalize(" << ShaderVariable::WorldTBNMatrix << "[1]), normalize(" << ShaderVariable::WorldTBNMatrix << "[2]));";
		}

		if ( description.needs(Requirement::VertexColor) )
		{
			Code{fragmentShader, Location::Top} << "emInput.vertexColor = " << ShaderVariable::PrimaryVertexColor << ";";
		}

		/* NOTE: Never in a shadow map: a surface which reads it casts none, or cannot be a cutout. */
		if ( description.needs(Requirement::ViewDirection) )
		{
			Code{fragmentShader, Location::Top} << "emInput.viewDirection = normalize(" << EnvironmentReflection::CameraWorldPosition << " - " << ShaderVariable::PositionWorldSpace << ".xyz);";
		}

		if ( description.needs(Requirement::Time) )
		{
			if ( !generator.declareViewUniformBlock(fragmentShader) )
			{
				TraceError{description.classId} << "Unable to give the time to the " << description.kind << " '" << description.name << "' !";

				return false;
			}

			Code{fragmentShader, Location::Top} << "emInput.time = " << ViewUB(UniformBlock::Component::AnimationTime, false) << ";";
		}

		if ( description.needs(Requirement::PerceptualQualityFactor) )
		{
			if ( !generator.declareViewUniformBlock(fragmentShader) )
			{
				TraceError{description.classId} << "Unable to give the perceptual quality factor to the " << description.kind << " '" << description.name << "' !";

				return false;
			}

			Code{fragmentShader, Location::Top} << "emInput.perceptualQualityFactor = " << ViewUB(UniformBlock::Component::PerceptualQualityFactor, false) << ";";
		}

		if ( description.needs(Requirement::ViewSize) )
		{
			if ( !generator.declareViewUniformBlock(fragmentShader) )
			{
				TraceError{description.classId} << "Unable to give the size of the view to the " << description.kind << " '" << description.name << "' !";

				return false;
			}

			Code{fragmentShader, Location::Top} << "emInput.viewSize = " << ViewUB(UniformBlock::Component::ViewProperties, false) << ".xy;";
		}

		if ( description.needs(Requirement::SurfaceMasks) )
		{
			/* NOTE: The masks are the terrain's: its surface set is declared in this stage with the frame rebuilt per
			 * pixel (the scene passes), never in a shadow map; the ocean declares another set under the same switch. */
			if ( fragmentShader.isHeightfieldPixelFrameEnabled() && !generator.isOceanSurfaceEnabled() )
			{
				Code{fragmentShader, Location::Top} << "emInput.masks = " << Geometry::HeightfieldSurface::MasksFunctionName << '(' << Geometry::HeightfieldSurface::PixelPositionVarying << ");";
			}
			else
			{
				Code{fragmentShader, Location::Top} << "emInput.masks = vec4(0.0);";
			}
		}

		Code{fragmentShader, Location::Top} << SurfaceCall;

		return true;
	}

	bool
	writeSurfaceResults (Generator::Abstract & generator, FragmentShader & fragmentShader, const Description & description) noexcept
	{
		if ( description.drawnAsError )
		{
			if ( !generator.declareViewUniformBlock(fragmentShader) )
			{
				return false;
			}

			/* NOTE: Divided by the pre-exposure the program applies: as visible at night as in the sun. */
			Code{fragmentShader, Location::Top} <<
				"emSurface.albedo = vec3(0.0);" << Line::End <<
				"emSurface.roughness = 1.0;" << Line::End <<
				"emSurface.emissive = vec3(1.0, 0.0, 1.0) / max(" << ViewUB(UniformBlock::Component::PreExposure, false) << ", 1.0e-9);";
		}

		/* NOTE: The results are bounded: a negative albedo or a roughness beyond 1 would spread through the history and the
		 * bloom. */
		Code{fragmentShader, Location::Top} <<
			"const vec4 " << SurfaceAlbedo << " = vec4(max(emSurface.albedo, vec3(0.0)), 1.0);" << Line::End <<
			"const float " << SurfaceRoughness << " = clamp(emSurface.roughness, 0.0, 1.0);" << Line::End <<
			"const float " << SurfaceMetalness << " = clamp(emSurface.metalness, 0.0, 1.0);" << Line::End <<
			"const float " << SurfaceAmbientOcclusion << " = clamp(emSurface.ambientOcclusion, 0.0, 1.0);" << Line::End <<
			"const vec4 " << SurfaceEmissive << " = vec4(max(emSurface.emissive, vec3(0.0)), 1.0);" << Line::End <<
			/* The indirect lighting leaves an emissive pixel alone: 0 where nothing is emitted. */
			"const float " << SurfaceEmissiveAmount << " = dot(" << SurfaceEmissive << ".rgb, vec3(1.0)) > 0.0 ? 1.0 : 0.0;";

		if ( description.blended )
		{
			Code{fragmentShader, Location::Top} << "const float " << SurfaceOpacity << " = clamp(emSurface.opacity, 0.0, 1.0);";
		}

		if ( description.needs(Requirement::TangentSpace) )
		{
			Code{fragmentShader, Location::Top} << "const vec3 " << SurfaceNormal << " = dot(emSurface.normal, emSurface.normal) > 1.0e-12 ? emSurface.normal : vec3(0.0, 0.0, 1.0);";
		}

		const auto * const normalVariable = description.needs(Requirement::TangentSpace) ? SurfaceNormal : "";

		if ( generator.bindlessTexturesEnabled() )
		{
			return EnvironmentReflection::generateReflection(generator, fragmentShader, normalVariable, SurfaceRoughness);
		}

		/* No environment to read: the light generator still names the variables (declareToLightGenerator()). */
		if ( generator.highQualityEnabled() )
		{
			EnvironmentReflection::declareFrame(fragmentShader, normalVariable);
		}

		Code{fragmentShader, Location::Top} << "const vec4 " << EnvironmentReflection::SurfaceReflectionColor << " = vec4(0.0);";

		return true;
	}

	void
	declareToLightGenerator (LightGenerator & lightGenerator, const Description & description) noexcept
	{
		lightGenerator.declareSurfaceAlbedo(SurfaceAlbedo);
		lightGenerator.declareSurfaceRoughness(SurfaceRoughness);
		lightGenerator.declareSurfaceMetalness(SurfaceMetalness);

		if ( description.needs(Requirement::TangentSpace) )
		{
			lightGenerator.declareSurfaceNormal(SurfaceNormal);
		}

		lightGenerator.declareSurfaceReflection(EnvironmentReflection::SurfaceReflectionColor, "1.0");
		/* The one of glass and of most dielectrics (F0 = 0.04), as StandardResource. */
		lightGenerator.declareSurfaceMaterialIOR("1.5");
		lightGenerator.declareSurfaceIBLIntensity("1.0");
		lightGenerator.declareSurfaceAutoIllumination(SurfaceEmissive, SurfaceEmissiveAmount);
		lightGenerator.declareSurfaceAmbientOcclusion(SurfaceAmbientOcclusion, "1.0");

		/* No lobe the resolve does not model, but it lights opaque pixels: deferredLightingEligible() says the same. */
		if ( description.blended )
		{
			lightGenerator.declareSurfaceOpacity(SurfaceOpacity);
			lightGenerator.declareDeferredLightingCondition("false");
		}
		else
		{
			lightGenerator.declareDeferredLightingCondition("true");
		}
	}
}
