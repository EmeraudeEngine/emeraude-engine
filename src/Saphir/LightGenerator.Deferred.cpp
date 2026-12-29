/*
 * src/Saphir/LightGenerator.Deferred.cpp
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

#include "LightGenerator.hpp"

/* STL inclusions. */
#include <array>
#include <cstdint>
#include <sstream>
#include <string>

/* Local inclusions. */
#include "Declaration/Sampler.hpp"
#include "Graphics/BindlessTextureManager.hpp"
#include "Graphics/DeferredLightResolve.hpp"
#include "Graphics/Effects/Shared/DeferredGeometryGLSL.hpp"
#include "Graphics/Types.hpp"
#include "Saphir/Declaration/Function.hpp"
#include "Saphir/Declaration/UniformBlock.hpp"
#include "Saphir/Keys.hpp"

/* Forward declarations. */
namespace EmEn
{
	class Settings;
}

namespace EmEn::Saphir
{
	using namespace Graphics;
	using namespace Saphir::Keys;

	std::string
	LightGenerator::deferredDirectionalFragmentShader (Settings & settings, DeferredDirectionalShadow shadow, bool writesReactive) noexcept
	{
		constexpr uint32_t LightSet{1};
		constexpr uint32_t BindlessSet{2};

		/* The pass type only names the generator here: every branch below is this function's. The shadow is applied before the pixel is
		 * thrown away: a surface which refuses the shadows decides last. */
		LightGenerator generator{settings, RenderPassType::DirectionalLightPass};
		generator.m_discardUnlitFragment = false;

		std::stringstream code;

		code <<
			"#version 450" "\n"
			"#extension " << GLSL::Extension::NonUniformQualifier << " : " << GLSL::Extension::Require << "\n\n"

			"layout(location = 0) out vec4 outColor;" "\n";

		if ( writesReactive )
		{
			code << "layout(location = 1) out float outReactive;" "\n";
		}

		code <<
			DeferredGeometryGLSL::DeclarationsGLSL <<
			LightGenerator::getUniformBlock(LightSet, 0, LightType::Directional, shadow != DeferredDirectionalShadow::None, false).sourceCode() << '\n';

		switch ( shadow )
		{
			case DeferredDirectionalShadow::None :
				break;

			case DeferredDirectionalShadow::Classic :
				code << Declaration::Sampler{LightSet, 1, GLSL::Sampler2DShadow, Uniform::ShadowMapSampler}.sourceCode();
				break;

			case DeferredDirectionalShadow::Cascades :
				code << Declaration::Sampler{LightSet, 1, GLSL::Sampler2DArrayShadow, Uniform::ShadowMapSampler}.sourceCode();
				break;
		}

		code <<
			Declaration::Sampler{BindlessSet, BindlessTextureManager::Texture2DBinding, GLSL::Sampler2D, Bindless::Textures2D, Declaration::Sampler::UnboundedArray}.sourceCode() <<
			Declaration::Sampler{BindlessSet, BindlessTextureManager::Texture3DBinding, GLSL::Sampler3D, Bindless::Textures3D, Declaration::Sampler::UnboundedArray}.sourceCode() <<
			DeferredGeometryGLSL::FunctionsGLSL << '\n';

		for ( const auto & function : LightGenerator::baseLobeFunctions() )
		{
			code << function.sourceCode() << '\n';
		}

		for ( const auto & function : LightGenerator::normalSpreadFunctions() )
		{
			code << function.sourceCode() << '\n';
		}

		for ( const auto & function : LightGenerator::seaCausticsFunctions() )
		{
			code << function.sourceCode() << '\n';
		}

		for ( const auto & function : LightGenerator::seaWavesFunctions() )
		{
			code << function.sourceCode() << '\n';
		}

		code << LightGenerator::smokeShadowFunction().sourceCode() << '\n';

		if ( shadow == DeferredDirectionalShadow::Cascades )
		{
			code << generator.cascadeSampleFunction().sourceCode() << '\n';
		}

		const auto direction = LightUB(UniformBlock::Component::DirectionWorldSpace) + ".xyz";

		code <<
			"void main ()" "\n"
			"{" "\n"
			"	const ivec2 pixel = ivec2(gl_FragCoord.xy);" "\n"
			"	const vec4 materialProperties = texelFetch(materialPropertiesTex, pixel, 0);" "\n"
			"	const uint surfaceBits = uint(materialProperties.r * 255.0 + 0.5);" "\n\n"

			"	/* Every other surface keeps its forward pass (LightGenerator::materialPropertiesExpression()). */" "\n"
			"	if ( (surfaceBits & " << DeferredLightResolve::DeferredDirectionalLightingBit << "u) == 0u )" "\n"
			"	{" "\n"
			"		discard;" "\n"
			"	}" "\n\n"

			"	/* The normal is already turned toward the viewer, from the side of the facet drawn: never from itself. */" "\n"
			"	const vec4 normalRoughness = texelFetch(normalsTex, pixel, 0);" "\n"
			"	const vec3 N = normalize(normalRoughness.xyz);" "\n"
			"	const vec3 L = emDeferredViewDirection(-" << direction << ");" "\n"
			"	const float NdotL = max(dot(N, L), 0.0);" "\n\n"

			"	/* A surface which stands for many (an imposter): the light of all its normals, not of their mean alone. */" "\n"
			"	const float normalAgreement = " << LightGenerator::unpackedNormalAgreement("materialProperties") << ";" "\n"
			"	const float diffuseNdotL = normalAgreement < 1.0 ? emSpreadDiffuseCosine(dot(N, L), normalAgreement) : NdotL;" "\n\n"

			"	/* The light is behind the surface: nothing to look for. */" "\n"
			"	if ( diffuseNdotL <= 0.0 )" "\n"
			"	{" "\n"
			"		discard;" "\n"
			"	}" "\n\n"

			"	const float depth = texelFetch(depthTex, pixel, 0).r;" "\n"
			"	const vec3 viewPosition = emDeferredViewPosition(gl_FragCoord.xy, depth);" "\n"
			"	const vec3 worldPosition = emDeferredWorldPosition(viewPosition);" "\n"
			"	float " << LightFactor << " = 1.0;" "\n\n";

		if ( shadow != DeferredDirectionalShadow::None )
		{
			code <<
				"	/* The shadow is looked for from the near side of what the depth buffer and the rounding can tell apart:" "\n"
				"	 * a position rounded behind the surface is in its own shadow. A surface which stands for many casts its shadow from behind" "\n"
				"	 * itself already (StandardResource::ImposterShadowMargin): a second margin would light the far woods too much. */" "\n"
				"	const float shadowDepth = normalAgreement < 1.0 ? depth : emDeferredNearerDepth(depth);" "\n"
				"	const vec3 shadowPosition = emDeferredWorldPosition(emDeferredViewPosition(gl_FragCoord.xy, shadowDepth));" "\n\n";

			if ( shadow == DeferredDirectionalShadow::Cascades )
			{
				/* ⚠️ The normal offset, when a setting asks for it, moves along the SHADING normal: the G-buffer holds no other one. */
				code << generator.generateCSMShadowMapCode(
					Uniform::ShadowMapSampler,
					"shadowPosition",
					"viewPosition",
					LightUB(UniformBlock::Component::CascadeViewProjectionMatrices),
					LightUB(UniformBlock::Component::CascadeSplitDistances),
					LightUB(UniformBlock::Component::CascadeCount),
					LightUB(UniformBlock::Component::ShadowBias),
					"(emDeferredWorldPosition(N) - emDeferredWorldPosition(vec3(0.0)))",
					direction
				);
			}
			else
			{
				code << "	const vec4 " << ShaderVariable::PositionLightSpace << " = " << LightUB(UniformBlock::Component::ViewProjectionMatrix) << " * vec4(shadowPosition, 1.0);" "\n\n";
				code << (generator.m_PCFEnabled ?
					generator.generate2DShadowMapPCFCode(Uniform::ShadowMapSampler, ShaderVariable::PositionLightSpace, "shadowPosition") :
					generator.generate2DShadowMapCode(Uniform::ShadowMapSampler, ShaderVariable::PositionLightSpace));
			}

			code <<
				"	/* An instance which receives no shadow says so. */" "\n"
				"	" << LightFactor << " *= (surfaceBits & " << DeferredLightResolve::RefusedShadowsBit << "u) != 0u ? 1.0 : shadowFactor;" "\n\n"

				"	if ( " << LightFactor << " <= 0.0 )" "\n"
				"	{" "\n"
				"		discard;" "\n"
				"	}" "\n\n";
		}

		code <<
			"	float cloudShadow = 1.0;" "\n"
			"	" << LightGenerator::cloudShadowCode("worldPosition") << '\n' <<
			"	vec3 seaLight = vec3(1.0);" "\n"
			"	float " << SeaReactiveVariable << " = 0.0;" "\n"
			/* Eight reads for the footprint: only when the light goes through a sea. */
			"	" << LightGenerator::seaLightCode("worldPosition", "(" + LightUB(UniformBlock::Component::SeaTuning) + ".y > 0.5 ? emDeferredFootprint(pixel, depth, worldPosition) : vec2(0.0))") << '\n' <<
			"	const uvec3 smoke = uvec3(emDeferred.smokeCasters, emDeferred.smokeSlots & 0xFFFFu, emDeferred.smokeSlots >> 16u);" "\n"
			"	" << LightGenerator::smokeShadowCode({
				.smoke = "smoke",
				.preExposure = "emDeferred.preExposure",
				.lightFactor = LightFactor,
				.intensity = generator.lightIntensity(),
				.position = "worldPosition",
				/* Farther than any explosion. */
				.toLight = "-normalize(" + direction + ") * 1.0e6"
			}) << '\n' <<

			"	/* normals.a = the roughness widened by the specular antialiasing + round(metalness) * 2 (SceneRendering's packing);" "\n"
			"	 * albedo.a = the diffuse weight, 1 - metalness: a surface which carries the bit does not transmit. */" "\n"
			"	const float surfaceRoughness = normalRoughness.a >= 1.5 ? normalRoughness.a - 2.0 : normalRoughness.a;" "\n"
			"	const float roughness = normalAgreement < 1.0 ? emSpreadRoughness(surfaceRoughness, normalAgreement) : surfaceRoughness;" "\n"
			"	const vec4 albedoWeight = texelFetch(albedoTex, pixel, 0);" "\n"
			"	const vec3 albedo = albedoWeight.rgb;" "\n"
			"	const float metalness = clamp(1.0 - albedoWeight.a, 0.0, 1.0);" "\n"
			"	const vec3 F0 = mix(vec3(0.04), albedo, metalness);" "\n\n"

			"	/* The forward pass's base lobe, term for term (LightGenerator.PBR.cpp). */" "\n"
			"	const vec3 V = normalize(-viewPosition);" "\n"
			"	const vec3 H = normalize(V + L);" "\n"
			"	const float NDF = emDistributionGGX(N, H, roughness);" "\n"
			"	const float G = emGeometrySmith(N, V, L, roughness);" "\n"
			"	const vec3 F = emFresnelSchlick(max(dot(H, V), 0.0), F0);" "\n"
			"	const vec3 specular = (NDF * G * F) / (4.0 * max(dot(N, V), 0.0) * NdotL + 0.0001);" "\n"
			"	const vec3 kD = (vec3(1.0) - F) * (1.0 - metalness);" "\n"
			"	const vec3 radiance = " << generator.lightColor() << ".rgb * cloudShadow * seaLight * " << generator.lightIntensity() << " * " << LightFactor << ";" "\n\n"

			"	outColor = vec4((kD * albedo / 3.14159265 * diffuseNdotL + specular * NdotL) * radiance * emDeferred.preExposure, 0.0);" "\n";

		if ( writesReactive )
		{
			code << "	outReactive = " << SeaReactiveVariable << ";" "\n";
		}

		code << "}" "\n";

		return code.str();
	}
}
