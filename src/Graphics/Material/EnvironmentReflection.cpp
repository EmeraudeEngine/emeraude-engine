/*
 * src/Graphics/Material/EnvironmentReflection.cpp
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

#include "EnvironmentReflection.hpp"

/* STL inclusions. */
#include <memory>
#include <string>
#include <string_view>

/* Local inclusions. */
#include "Graphics/BindlessTextureManager.hpp"
#include "Graphics/IBLTexture.hpp"
#include "Saphir/AbstractVertexStage.hpp"
#include "Saphir/Code.hpp"
#include "Saphir/Declaration/Sampler.hpp"
#include "Saphir/Declaration/StageOutput.hpp"
#include "Saphir/FragmentShader.hpp"
#include "Saphir/Generator/Abstract.hpp"
#include "Saphir/Keys.hpp"
#include "Saphir/LightGenerator.hpp"
#include "Saphir/Program.hpp"
#include "Saphir/SetIndexes.hpp"
#include "Tracer.hpp"

namespace EmEn::Graphics::Material::EnvironmentReflection
{
	using namespace Saphir;
	using namespace Saphir::Keys;

	constexpr auto TracerTag{"EnvironmentReflection"};

	bool
	declareCameraPosition (Generator::Abstract & generator, AbstractVertexStage & vertexShader) noexcept
	{
		if ( !vertexShader.declare(Declaration::StageOutput{generator.getNextShaderVariableLocation(), GLSL::FloatVector3, CameraWorldPosition, GLSL::Flat}) )
		{
			return false;
		}

		/* NOTE: Read from the view block instead of computing inverse(ViewMatrix). The position is not a per-face datum, it is
		 * shared by the whole cubemap: always 'false'. */
		Code{vertexShader} << CameraWorldPosition << " = " << ViewUB(UniformBlock::Component::PositionWorldSpace, false) << ".xyz;";

		return true;
	}

	bool
	declareReflectionCoordinates (Generator::Abstract & generator, AbstractVertexStage & vertexShader) noexcept
	{
		if ( !vertexShader.declare(Declaration::StageOutput{generator.getNextShaderVariableLocation(), GLSL::FloatVector3, ShaderVariable::ReflectionTextureCoordinates, GLSL::Smooth}) )
		{
			return false;
		}

		/* NOTE: The world is Y-UP: a world direction samples the cubemap as-is. The position: see declareCameraPosition(). */
		Code{vertexShader} <<
			"vec3 reflectDir = reflect(normalize(" << ShaderVariable::PositionWorldSpace << ".xyz - " << ViewUB(UniformBlock::Component::PositionWorldSpace, false) << ".xyz), " << ShaderVariable::NormalWorldSpace << ");" << Line::End <<
			ShaderVariable::ReflectionTextureCoordinates << " = reflectDir;";

		return true;
	}

	void
	declareFrame (FragmentShader & fragmentShader, std::string_view normalVariable) noexcept
	{
		/* The frame every environment consumer reads (reflection, refraction, transmission, the clear coat's
		 * incident vector), declared ONCE per fragment shader by whichever of them comes first.
		 * ⚠️ WORLD space end to end: the cubemaps are sampled by world directions. The normal-mapped normal used
		 * to be TangentToWorldMatrix[0] · n.x + TangentToWorldMatrix[1] · n.y + NormalWorldSpace · n.z — two
		 * VIEW-space columns and a world one (TangentToWorldMatrix is NormalMatrix · (T, B, N) outside MDI).
		 * ⚠️ TWO-SIDED: turned toward the viewer by the rule the direct light already uses
		 * (LightGenerator.PBR.cpp, with V = -I). Unturned, a back face kept
		 * a normal pointing away: NdotV clamped to 0, the Fresnel pinned at 1 and F0 was lost — the back of a
		 * gold double-sided plate reflected as an untinted mirror (NormalTangentTest_back, macOS and Linux,
		 * 2026-09-22; glTF 2.0: a double-sided back face shades with its normal reversed). */
		Code{fragmentShader, Location::Top} <<
			"const vec3 reflectionI = normalize(" << ShaderVariable::PositionWorldSpace << ".xyz - " << CameraWorldPosition << ");" << Line::End <<
			"const vec3 reflectionNormalRaw = " << (!normalVariable.empty()
				? std::string{"normalize("} + ShaderVariable::WorldTBNMatrix + " * " + std::string{normalVariable} + ")"
				: std::string{"normalize("} + ShaderVariable::NormalWorldSpace + ")") << ";" << Line::End <<
			/* ⚠️ The side is the DRAWN FACET's, compared with the smooth geometric normal (the world frame's third
			 * column), the sign goes on the perturbed one: decided by the perturbed normal, a texel leaning away from a
			 * grazing view was mirrored on a front face; by the smooth one, a crest was (docs/caution-points.md § Two-sided
			 * normals). */
			"const vec3 reflectionFacet = cross(dFdx(" << ShaderVariable::PositionWorldSpace << ".xyz), dFdy(" << ShaderVariable::PositionWorldSpace << ".xyz));" << Line::End <<
			"const vec3 reflectionNormal = dot(" << (!normalVariable.empty()
				? std::string{ShaderVariable::WorldTBNMatrix} + "[2]"
				: std::string{"reflectionNormalRaw"}) << ", reflectionFacet) * dot(reflectionFacet, reflectionI) > 0.0 ? -reflectionNormalRaw : reflectionNormalRaw;";
	}

	bool
	generateReflection (const Generator::Abstract & generator, FragmentShader & fragmentShader, std::string_view normalVariable, const std::string & roughnessExpression) noexcept
	{
		/* NOTE: For automatic reflection with bindless textures, we use the scene's environment
		 * cubemap from the bindless array. No per-material reflection component is needed. */

		/* Get the bindless set index from the program. */
		const auto bindlessSetIndex = generator.shaderProgram()->setIndex(SetType::PerBindless);

		/* Enable the nonuniform qualifier extension. */
		fragmentShader.setExtensionBehavior(GLSL::Extension::NonUniformQualifier, GLSL::Extension::Require);

		/* The frame's IBL group comes from the view block (ViewIBLCubeIndex()): idempotent. */
		if ( !generator.declareViewUniformBlock(fragmentShader) )
		{
			return false;
		}

		/* Declare the global bindless cubemap array (unbounded). Several features and
		 * subsystems (materials, LightGenerator) declare it on use; a re-declaration is a
		 * silent no-op (see the Saphir declare de-duplication contract). */
		if ( !fragmentShader.declare(Declaration::Sampler{
			bindlessSetIndex,
			BindlessTextureManager::TextureCubeBinding,
			GLSL::SamplerCube,
			Bindless::TexturesCube,
			Declaration::Sampler::UnboundedArray}) )
		{
			Tracer::error(TracerTag, "Failed to declare bindless cubemap sampler array !");

			return false;
		}

		/* The prefiltered chain maps roughness 0..1 onto its mip levels (mip 0 is an exact
		 * copy of the environment: perfect mirrors keep their sharpness). */
		const auto prefilteredLOD = [] (const std::string & roughness) {
			return "clamp(" + roughness + ", 0.0, 1.0) * " + std::to_string(IBLTexture::PrefilteredMipLevels - 1) + ".0";
		};

		/* Generate the reflection sampling code using bindless textures. */
		if ( generator.highQualityEnabled() )
		{
			/* The environment frame (world-space normal facing the viewer + incident vector): ONE definition. */
			declareFrame(fragmentShader, normalVariable);

			/* The LOD follows the roughness WIDENED by the normal's pixel variance (geometric specular antialiasing,
			 * 2026-10-27, the light passes' code): a normal-mapped surface whose normal varies within the pixel reflects
			 * a blurrier environment than its material says. Differentiated on the UNTURNED normal. */
			const auto reflectionLOD = prefilteredLOD(SurfaceReflectionRoughness);

			/* NOTE: The world is Y-UP: a world direction samples the cubemap as-is (the former Y negation is gone). */
			Code(fragmentShader, Location::Top) <<
				LightGenerator::specularAntialiasedRoughness({.outputVariable = SurfaceReflectionRoughness, .normalExpression = "reflectionNormalRaw", .roughnessExpression = roughnessExpression}) << Line::End <<
				"const vec3 reflectDir = reflect(reflectionI, reflectionNormal);" << Line::End <<
				"const vec3 " << ShaderVariable::ReflectionTextureCoordinates << " = reflectDir;" << Line::End <<
				"const vec4 " << SurfaceReflectionColor << " = textureLod(" << Bindless::TexturesCube << "[" << GLSL::Functions::NonUniformEXT << "(" << ViewIBLCubeIndex(BindlessTextureManager::PrefilteredCubemapSlot) << ")]" << ", " << ShaderVariable::ReflectionTextureCoordinates << ", " << reflectionLOD << ");";
		}
		else
		{
			/* Low quality: use pre-computed reflection coordinates from vertex shader.
			 * NOTE: Reflection direction was already computed in vertex shader and passed via ReflectionTextureCoordinates.
			 * No antialiased roughness here: the low-quality path has no environment frame (no per-pixel normal). */
			const auto reflectionLOD = prefilteredLOD(roughnessExpression);

			Code(fragmentShader, Location::Top) <<
				"const vec4 " << SurfaceReflectionColor << " = textureLod(" << Bindless::TexturesCube << "[" << GLSL::Functions::NonUniformEXT << "(" << ViewIBLCubeIndex(BindlessTextureManager::PrefilteredCubemapSlot) << ")]" << ", " << ShaderVariable::ReflectionTextureCoordinates << ", " << reflectionLOD << ");";
		}

		return true;
	}
}
