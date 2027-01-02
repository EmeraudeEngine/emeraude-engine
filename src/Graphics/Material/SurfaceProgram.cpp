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
#include <algorithm>
#include <initializer_list>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "EnvironmentReflection.hpp"
#include "Graphics/BindlessTextureManager.hpp"
#include "Graphics/Effects/Shared/SeaWavesGLSL.hpp"
#include "Graphics/Geometry/HeightfieldSurface.hpp"
#include "Graphics/Geometry/Interface.hpp"
#include "Graphics/Material/Interface.hpp"
#include "Graphics/ReliefThresholds.hpp"
#include "Helpers.hpp"
#include "Saphir/AbstractVertexStage.hpp"
#include "Saphir/Code.hpp"
#include "Saphir/Declaration/Function.hpp"
#include "Saphir/Declaration/Sampler.hpp"
#include "Saphir/Declaration/StageOutput.hpp"
#include "Saphir/FragmentShader.hpp"
#include "Saphir/Generator/Abstract.hpp"
#include "Saphir/Keys.hpp"
#include "Saphir/LightGenerator.hpp"
#include "Saphir/Program.hpp"
#include "Saphir/SetIndexes.hpp"
#include "Tracer.hpp"

namespace EmEn::Graphics::Material::SurfaceProgram
{
	using namespace Saphir;
	using namespace Saphir::Keys;

	namespace
	{
		/**
		 * @brief Declares the four functions of the waves of the scene's sea (Requirement::SeaWaves).
		 * @note With the bindless table they read the textures of the sea through the two functions the caustics'
		 * light path shares; without it the sea is at rest for them.
		 * @param generator The generator of the program.
		 * @param fragmentShader The fragment shader.
		 * @return bool False when a declaration is refused.
		 */
		[[nodiscard]]
		bool
		declareSeaWaves (const Generator::Abstract & generator, FragmentShader & fragmentShader) noexcept
		{
			if ( !generator.declareViewUniformBlock(fragmentShader) )
			{
				return false;
			}

			const auto waves = ViewUB(UniformBlock::Component::SeaWaves, false);
			const auto readable = generator.bindlessTexturesEnabled();

			if ( readable )
			{
				fragmentShader.setExtensionBehavior(GLSL::Extension::NonUniformQualifier, GLSL::Extension::Require);

				/* NOTE: Another part of the program may have declared the table already: declared again, it is ignored. */
				if ( !fragmentShader.declare(Declaration::Sampler{
					generator.shaderProgram()->setIndex(SetType::PerBindless),
					BindlessTextureManager::Texture2DBinding,
					GLSL::Sampler2D,
					Bindless::Textures2D,
					Declaration::Sampler::UnboundedArray}) )
				{
					return false;
				}

				if ( !LightGenerator::declareSeaWavesFunctions(fragmentShader) )
				{
					return false;
				}
			}

			Declaration::Function weights{SeaWeightsFunction, GLSL::FloatVector3};
			weights.addInParameter(GLSL::FloatVector2, "position");

			if ( readable )
			{
				weights.addInstruction(
					"\tconst uint shelterSlot = floatBitsToUint(" + waves + "[1].w);\n"
					"\tif ( shelterSlot == 0xFFFFFFFFu )\n"
					"\t{\n"
					"\t\treturn vec3(0.0);\n"
					"\t}\n"
					"\treturn " + std::string{SeaWavesGLSL::CascadeWeightsFunction} + "(position, " + waves + "[2], " + waves + "[3], shelterSlot);\n");
			}
			else
			{
				weights.addInstruction("\treturn vec3(0.0);\n");
			}

			Declaration::Function height{SeaWaveHeightFunction, GLSL::Float};
			height.addInParameter(GLSL::FloatVector3, "weights");
			height.addInstruction(
				"\tconst vec3 kept = weights * " + waves + "[4].xyz;\n"
				"\treturn sqrt(dot(kept, kept));\n");

			Declaration::Function openHeight{SeaOpenWaveHeightFunction, GLSL::Float};
			openHeight.addInstruction(readable ? "\treturn length(" + waves + "[4].xyz);\n" : std::string{"\treturn 0.0;\n"});

			Declaration::Function rise{SeaRiseFunction, GLSL::Float};
			rise.addInParameter(GLSL::FloatVector2, "position");
			rise.addInParameter(GLSL::FloatVector3, "weights");
			rise.addInstruction(readable
				? "\treturn " + std::string{SeaWavesGLSL::RiseFunction} + "(position, weights, " + waves + "[0], " + waves + "[1], " + waves + "[3].w);\n"
				: std::string{"\treturn 0.0;\n"});

			return fragmentShader.declare(weights) && fragmentShader.declare(height) && fragmentShader.declare(openHeight) && fragmentShader.declare(rise);
		}

		/* The sizes in pixels at which a parallax is whole and at which it ends, where no terrain gives its own. */
		constexpr auto ParallaxPixelsText{"vec2(2.0, 1.0)"};
		static_assert(ReliefThresholds{}.geometryMinimum == 2.0F && ReliefThresholds{}.parallaxMinimum == 1.0F, "ParallaxPixelsText is (ReliefThresholds::geometryMinimum, ReliefThresholds::parallaxMinimum).");

		/**
		 * @brief Fills 'emInput.relief' and 'emInput.metresPerUV' (Requirement::ReliefView).
		 * @note The share the geometry leaves is the one a standard material's parallax takes
		 * (StandardResource::generateFragmentShaderCode()): on a terrain's detail window the band of the view, handed flat
		 * by the mesh stage; nothing on another mesh-shading surface; everything in a program without mesh stage.
		 * @param generator The generator of the program.
		 * @param fragmentShader The fragment shader. Its stage inputs are connected.
		 * @param description The material.
		 * @return bool False when the block of the view is refused.
		 */
		[[nodiscard]]
		bool
		writeReliefView (const Generator::Abstract & generator, FragmentShader & fragmentShader, const Description & description) noexcept
		{
			if ( !generator.declareViewUniformBlock(fragmentShader) )
			{
				return false;
			}

			const bool onTerrain = fragmentShader.isHeightfieldPixelFrameEnabled() && !generator.isOceanSurfaceEnabled();
			const bool handed = std::ranges::any_of(fragmentShader.stageInputs(), [] (const auto & input) {
				return std::string_view{input.name()} == SurfaceReliefBandVarying;
			});
			const std::string surface{Geometry::HeightfieldSurface::UniformBlockInstance};
			std::string left{"1.0"};

			if ( handed )
			{
				left = std::string{"("} + SurfaceReliefBandVarying + ".y > 0.0 ? smoothstep(" + SurfaceReliefBandVarying + ".x, " + SurfaceReliefBandVarying + ".y, emReliefDistance) : 1.0)";
			}
			else if ( generator.shaderProgram()->hasMeshShader() )
			{
				left = "0.0";
			}

			std::string metres{"1.0"};

			if ( onTerrain )
			{
				metres = "1.0 / max(" + surface + ".textureCoordinates.x, 1.0e-12)";
			}
			else if ( description.needs(Requirement::UV) )
			{
				metres = std::string{"length(dFdx("} + ShaderVariable::PositionWorldSpace + ".xyz)) / max(length(dFdx(" + ShaderVariable::Primary2DTextureCoordinates + ")), 1.0e-12)";
			}

			Code{fragmentShader, Location::Top} <<
				"const float emReliefDistance = max(length(" << EnvironmentReflection::CameraWorldPosition << " - " << ShaderVariable::PositionWorldSpace << ".xyz), 0.001);" << Line::End <<
				"emInput.relief = vec4(" << left << ", abs(" << ViewUB(UniformBlock::Component::ProjectionMatrix, false) << "[1][1]) * " << ViewUB(UniformBlock::Component::ViewProperties, false) << ".y * 0.5 / emReliefDistance, " <<
					( onTerrain ? surface + ".height.zw" : std::string{ParallaxPixelsText} ) << ");" << Line::End <<
				"emInput.metresPerUV = " << metres << ";";

			return true;
		}
	}

	std::string
	standaloneFunctionsGLSL (const Description & description) noexcept
	{
		std::string code;

		if ( description.needs(Requirement::SeaWaves) )
		{
			code.append("vec3 ").append(SeaWeightsFunction).append(" (vec2 position) { return vec3(0.0); }\n");
			code.append("float ").append(SeaWaveHeightFunction).append(" (vec3 weights) { return 0.0; }\n");
			code.append("float ").append(SeaOpenWaveHeightFunction).append(" () { return 0.0; }\n");
			code.append("float ").append(SeaRiseFunction).append(" (vec2 position, vec3 weights) { return 0.0; }\n\n");
		}

		return code;
	}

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
			{Requirement::TangentFrame, "mat3 tangentFrame; /* Columns: the tangent, the bitangent and the normal of the geometry, in the world, of length 1. */"},
			{Requirement::SeaLevel, "vec2 sea; /* x: the level at rest of the scene's sea, the world Y in metres; y: 1 with a sea, 0 without. */"},
			{Requirement::ReliefOffset, "vec3 reliefOffset; /* From the pixel back to its place before the relief of a mesh-shading surface, in the world; zero elsewhere. */"},
			{Requirement::ReliefView, "vec4 relief; /* x: the share of a relief the geometry does not draw here; y: the pixels one metre covers here; z, w: the pixels of depth where a parallax is whole, and where it ends. */"},
			{Requirement::ReliefView, "float metresPerUV; /* The metres one unit of 'uv' covers on the surface. */"}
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
		const auto readsCamera = description.needs(Requirement::ViewDirection) || description.needs(Requirement::ReliefView);
		const auto positionScope = isHighQuality || description.needs(Requirement::WorldPosition) || readsCamera ? VariableScope::Both : VariableScope::Local;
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

		if ( ( isHighQuality || readsCamera ) && !EnvironmentReflection::declareCameraPosition(generator, vertexShader) )
		{
			return false;
		}

		/* On a terrain's detail window, the band the surface hands its relief over in: a parallax carries the rest. */
		if ( description.needs(Requirement::ReliefView) && generator.shaderProgram()->hasMeshShader() && generator.isHeightfieldSurfaceEnabled() )
		{
			if ( !vertexShader.declare(Declaration::StageOutput{generator.getNextShaderVariableLocation(), GLSL::FloatVector2, SurfaceReliefBandVarying, GLSL::Flat}) )
			{
				return false;
			}

			Code{vertexShader} << SurfaceReliefBandVarying << " = " << MatrixPC(PushConstant::Component::MeshSurfaceRelief) << ".xy;";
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

		if ( description.needs(Requirement::SeaLevel) )
		{
			if ( !generator.declareViewUniformBlock(fragmentShader) )
			{
				TraceError{description.classId} << "Unable to give the sea of the scene to the " << description.kind << " '" << description.name << "' !";

				return false;
			}

			Code{fragmentShader, Location::Top} << "emInput.sea = " << ViewUB(UniformBlock::Component::SeaLevel, false) << ".xy;";
		}

		if ( description.needs(Requirement::ReliefOffset) )
		{
			/* NOTE: Handed by the mesh stage of a mesh-shading surface whose material asks for it
			 * (Saphir::Generator::generateMeshShadingSurface()); the stage inputs are connected before this call. */
			const bool handed = std::ranges::any_of(fragmentShader.stageInputs(), [] (const auto & input) {
				return std::string_view{input.name()} == SurfaceReliefOffsetVarying;
			});

			Code{fragmentShader, Location::Top} << "emInput.reliefOffset = " << ( handed ? SurfaceReliefOffsetVarying : "vec3(0.0)" ) << ";";
		}

		if ( description.needs(Requirement::ReliefView) && !writeReliefView(generator, fragmentShader, description) )
		{
			TraceError{description.classId} << "Unable to give the view of its relief to the " << description.kind << " '" << description.name << "' !";

			return false;
		}

		if ( description.needs(Requirement::SeaWaves) && !declareSeaWaves(generator, fragmentShader) )
		{
			TraceError{description.classId} << "Unable to give the waves of the sea to the " << description.kind << " '" << description.name << "' !";

			return false;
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
