/*
 * src/Saphir/LightGenerator.PBR.cpp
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
#include <cstdint>
#include <memory>
#include <string>

/* Local inclusions. */
#include "Code.hpp"
#include "Declaration/Function.hpp"
#include "Declaration/OutputBlock.hpp"
#include "Declaration/Sampler.hpp"
#include "Generator/Abstract.hpp"
#include "Graphics/BindlessTextureManager.hpp"
#include "Graphics/Effects/Shared/LightFalloffGLSL.hpp"
#include "Graphics/Effects/Shared/SmokeShadowGLSL.hpp"
#include "Graphics/Effects/Shared/LineLightGLSL.hpp"
#include "Graphics/Effects/Shared/SeaCausticsGLSL.hpp"
#include "Graphics/OceanWaves.hpp"
#include "Graphics/Types.hpp"
#include "PixelFactory/Types.hpp"
#include "Saphir/AbstractVertexStage.hpp"
#include "Saphir/Declaration/Types.hpp"
#include "Saphir/FragmentShader.hpp"
#include "Saphir/Keys.hpp"
#include "Saphir/Program.hpp"
#include "Saphir/SetIndexes.hpp"
#include "Vulkan/AbstractObject.hpp"

namespace EmEn::Saphir
{
	using namespace Base;
	using namespace Base::PixelFactory;
	using namespace Graphics;
	using namespace Saphir::Keys;
	using namespace Vulkan;

	bool
	LightGenerator::generateLineLightFunctions (FragmentShader & fragmentShader) noexcept
	{
		/* Heitz & Hill 2017, the analytic line integral of the cosine distribution D = cos θ / π — the ONE copy shared with
		 * RTGI, RTR and the probes (Graphics/Effects/Shared/LineLightGLSL.hpp). */
		Declaration::Function fpo{"ltcFpo", GLSL::Float};
		fpo.addInParameter(GLSL::Float, "d");
		fpo.addInParameter(GLSL::Float, "l");
		Code{fpo, Location::Output} << EMEN_LTC_FPO_BODY_GLSL;

		Declaration::Function fwt{"ltcFwt", GLSL::Float};
		fwt.addInParameter(GLSL::Float, "d");
		fwt.addInParameter(GLSL::Float, "l");
		Code{fwt, Location::Output} << EMEN_LTC_FWT_BODY_GLSL;

		Declaration::Function diffuse{"ltcLineDiffuse", GLSL::Float};
		diffuse.addInParameter(GLSL::FloatVector3, "a");
		diffuse.addInParameter(GLSL::FloatVector3, "b");
		Code{diffuse, Location::Output} << EMEN_LTC_LINE_DIFFUSE_BODY_GLSL;

		Declaration::Function integral{"ltcLineIntegral", GLSL::Float};
		integral.addInParameter(GLSL::Matrix3, "inverseMatrix");
		integral.addInParameter(GLSL::Matrix3, "cofactor");
		integral.addInParameter(GLSL::FloatVector3, "p1");
		integral.addInParameter(GLSL::FloatVector3, "p2");
		Code{integral, Location::Output} <<
			/* The segment in the cosine's configuration, and the width factor the transform applies across it. */
			"const vec3 orthogonal = cross(p1, p2);" << Line::End <<
			"const float orthogonalLength = length(orthogonal);" << Line::End <<
			"if ( orthogonalLength < 1.0e-8 ) { return 0.0; }" << Line::End <<
			"return ltcLineDiffuse(inverseMatrix * p1, inverseMatrix * p2) / length(cofactor * (orthogonal / orthogonalLength));";

		return fragmentShader.declare(fpo) && fragmentShader.declare(fwt) && fragmentShader.declare(diffuse) && fragmentShader.declare(integral);
	}

	void
	LightGenerator::generatePBRBRDFFunctions (FragmentShader & fragmentShader) const noexcept
	{
		/* Fresnel-Schlick approximation. */
		{
			Declaration::Function fresnelSchlick{"emFresnelSchlick", GLSL::FloatVector3};
			fresnelSchlick.addInParameter(GLSL::Float, "cosTheta");
			fresnelSchlick.addInParameter(GLSL::FloatVector3, "F0");
			Code{fresnelSchlick, Location::Output} << "return F0 + (1.0 - F0) * pow(clamp(1.0 - cosTheta, 0.0, 1.0), 5.0);";

			fragmentShader.declare(fresnelSchlick);
		}

		/* Normal Distribution Function (GGX/Trowbridge-Reitz). */
		{
			Declaration::Function distributionGGX{"emDistributionGGX", GLSL::Float};
			distributionGGX.addInParameter(GLSL::FloatVector3, "N");
			distributionGGX.addInParameter(GLSL::FloatVector3, "H");
			distributionGGX.addInParameter(GLSL::Float, "roughness");
			Code{distributionGGX, Location::Output} <<
				"float a = roughness * roughness;" << Line::End <<
				"float a2 = a * a;" << Line::End <<
				"float NdotH = max(dot(N, H), 0.0);" << Line::End <<
				"float NdotH2 = NdotH * NdotH;" << Line::End <<
				"float denom = (NdotH2 * (a2 - 1.0) + 1.0);" << Line::End <<
				"return a2 / (3.14159265 * denom * denom);";

			fragmentShader.declare(distributionGGX);
		}

		/* Geometry function (Schlick-GGX). */
		{
			Declaration::Function geometrySchlickGGX{"emGeometrySchlickGGX", GLSL::Float};
			geometrySchlickGGX.addInParameter(GLSL::Float, "NdotV");
			geometrySchlickGGX.addInParameter(GLSL::Float, "roughness");
			Code{geometrySchlickGGX, Location::Output} <<
				"float r = roughness + 1.0;" << Line::End <<
				"float k = (r * r) / 8.0;" << Line::End <<
				"return NdotV / (NdotV * (1.0 - k) + k);";

			fragmentShader.declare(geometrySchlickGGX);
		}

		/* Geometry function (Smith's method). */
		{
			Declaration::Function geometrySmith{"emGeometrySmith", GLSL::Float};
			geometrySmith.addInParameter(GLSL::FloatVector3, "N");
			geometrySmith.addInParameter(GLSL::FloatVector3, "V");
			geometrySmith.addInParameter(GLSL::FloatVector3, "L");
			geometrySmith.addInParameter(GLSL::Float, "roughness");
			Code{geometrySmith, Location::Output} <<
				"float NdotV = max(dot(N, V), 0.0);" << Line::End <<
				"float NdotL = max(dot(N, L), 0.0);" << Line::End <<
				"return emGeometrySchlickGGX(NdotV, roughness) * emGeometrySchlickGGX(NdotL, roughness);";

			fragmentShader.declare(geometrySmith);
		}

		/* Charlie Normal Distribution Function (for sheen/cloth). */
		if ( m_useSheen )
		{
			Declaration::Function distributionCharlie{"emDistributionCharlie", GLSL::Float};
			distributionCharlie.addInParameter(GLSL::FloatVector3, "N");
			distributionCharlie.addInParameter(GLSL::FloatVector3, "H");
			distributionCharlie.addInParameter(GLSL::Float, "roughness");
			Code{distributionCharlie, Location::Output} <<
				"float NdotH = max(dot(N, H), 0.0);" << Line::End <<
				"float invAlpha = 1.0 / roughness;" << Line::End <<
				"float cos2h = NdotH * NdotH;" << Line::End <<
				"float sin2h = max(1.0 - cos2h, 0.0078125);" << Line::End <<
				"return (2.0 + invAlpha) * pow(sin2h, invAlpha * 0.5) / (2.0 * 3.14159265);";

			fragmentShader.declare(distributionCharlie);
		}

		/* Ashikhmin visibility function (for sheen/cloth). */
		if ( m_useSheen )
		{
			Declaration::Function visibilityAshikhmin{"emVisibilityAshikhmin", GLSL::Float};
			visibilityAshikhmin.addInParameter(GLSL::Float, "NdotV");
			visibilityAshikhmin.addInParameter(GLSL::Float, "NdotL");
			Code{visibilityAshikhmin, Location::Output} <<
				"return 1.0 / (4.0 * (NdotL + NdotV - NdotL * NdotV));";

			fragmentShader.declare(visibilityAshikhmin);
		}

		/* Anisotropic GGX Normal Distribution Function. */
		if ( m_useAnisotropy )
		{
			Declaration::Function distributionGGXAniso{"emDistributionGGXAniso", GLSL::Float};
			distributionGGXAniso.addInParameter(GLSL::FloatVector3, "N");
			distributionGGXAniso.addInParameter(GLSL::FloatVector3, "H");
			distributionGGXAniso.addInParameter(GLSL::FloatVector3, "T");
			distributionGGXAniso.addInParameter(GLSL::FloatVector3, "B");
			distributionGGXAniso.addInParameter(GLSL::Float, "at");
			distributionGGXAniso.addInParameter(GLSL::Float, "ab");
			Code{distributionGGXAniso, Location::Output} <<
				"float TdotH = dot(T, H);" << Line::End <<
				"float BdotH = dot(B, H);" << Line::End <<
				"float NdotH = max(dot(N, H), 0.0);" << Line::End <<
				"float f = (TdotH * TdotH) / (at * at) + (BdotH * BdotH) / (ab * ab) + NdotH * NdotH;" << Line::End <<
				"return 1.0 / (3.14159265 * at * ab * f * f);";

			fragmentShader.declare(distributionGGXAniso);
		}

		/* Anisotropic Smith-GGX height-correlated visibility function.
		 * Includes the BRDF denominator 1/(4*NdotV*NdotL).
		 * Reference: Heitz 2014, "Understanding the Masking-Shadowing Function in Microfacet-Based BRDFs". */
		if ( m_useAnisotropy )
		{
			Declaration::Function visibilityAniso{"emVisibilityAniso", GLSL::Float};
			visibilityAniso.addInParameter(GLSL::FloatVector3, "T");
			visibilityAniso.addInParameter(GLSL::FloatVector3, "B");
			visibilityAniso.addInParameter(GLSL::FloatVector3, "N");
			visibilityAniso.addInParameter(GLSL::FloatVector3, "V");
			visibilityAniso.addInParameter(GLSL::FloatVector3, "L");
			visibilityAniso.addInParameter(GLSL::Float, "at");
			visibilityAniso.addInParameter(GLSL::Float, "ab");
			Code{visibilityAniso, Location::Output} <<
				"float TdotV = dot(T, V);" << Line::End <<
				"float BdotV = dot(B, V);" << Line::End <<
				"float NdotV = max(dot(N, V), 0.001);" << Line::End <<
				"float TdotL = dot(T, L);" << Line::End <<
				"float BdotL = dot(B, L);" << Line::End <<
				"float NdotL = max(dot(N, L), 0.001);" << Line::End <<
				"float lambdaV = NdotL * sqrt(at * at * TdotV * TdotV + ab * ab * BdotV * BdotV + NdotV * NdotV);" << Line::End <<
				"float lambdaL = NdotV * sqrt(at * at * TdotL * TdotL + ab * ab * BdotL * BdotL + NdotL * NdotL);" << Line::End <<
				"return 0.5 / (lambdaV + lambdaL + 0.0001);";

			fragmentShader.declare(visibilityAniso);
		}

		/* Thin-film iridescence (Airy equation for 3 RGB wavelengths). */
		if ( m_useIridescence )
		{
			LightGenerator::declareIridescenceFunctions(fragmentShader);
		}
	}

	bool
	LightGenerator::generatePBRVertexShader (Generator::Abstract & generator, AbstractVertexStage & vertexShader, LightType lightType, bool enableShadowMap, bool enableColorProjection) const noexcept
	{
		/* A line light passes its flat view matrix (4 locations), a spot its cone axis besides the distance vector. */
		uint32_t lightBlockLocations = 1;

		if ( lightType == LightType::Line )
		{
			lightBlockLocations = 4;
		}
		else if ( lightType == LightType::Spot )
		{
			lightBlockLocations = 2;
		}

		Declaration::OutputBlock lightBlock{LightBlock, generator.getNextShaderVariableLocation(lightBlockLocations), ShaderVariable::Light};

		/* NOTE: In cubemap mode, the view matrix comes from the UBO indexed by gl_ViewIndex,
		 * not from the push constant. */
		const auto viewMatrixSource = vertexShader.isCubemapModeEnabled() ?
			ViewUB(UniformBlock::Component::ViewMatrix, true) :
			MatrixPC(PushConstant::Component::ViewMatrix);

		if ( lightType == LightType::Line )
		{
			/* The polyline is integrated in VIEW space, per fragment: the fragment stage has no view matrix on the main
			 * render target (a push constant, vertex stage only), so it travels flat. */
			vertexShader.addComment("The line light: the view matrix its polyline is brought to view space with, per fragment.");

			lightBlock.addMember(Declaration::VariableType::Matrix4, LineViewMatrix, GLSL::Flat);

			if ( !vertexShader.requestSynthesizeInstruction(ShaderVariable::PositionViewSpace, VariableScope::Both) )
			{
				return false;
			}

			Code{vertexShader, Location::Output} << LightGenerator::variable(LineViewMatrix) << " = " << viewMatrixSource << ";";
		}
		else if ( lightType == LightType::Directional )
		{
			vertexShader.addComment("Compute the light direction in view space (Normalized vector).");

			lightBlock.addMember(Declaration::VariableType::FloatVector3, RayDirectionViewSpace, GLSL::Smooth);

			Code{vertexShader, Location::Output} << LightGenerator::variable(RayDirectionViewSpace) << " = normalize((" << viewMatrixSource << " * " << this->lightDirectionWorldSpace() << ").xyz);";
		}
		else
		{
			vertexShader.addComment("Compute the light direction in view space (Distance vector).");

			lightBlock.addMember(Declaration::VariableType::FloatVector3, Distance, GLSL::Smooth);

			if ( !vertexShader.requestSynthesizeInstruction(ShaderVariable::PositionViewSpace, VariableScope::Both) )
			{
				return false;
			}

			Code{vertexShader} << "const vec4 " << LightPositionViewSpace << " = " << viewMatrixSource << " * " << this->lightPositionWorldSpace() << ';';

			Code{vertexShader, Location::Output} << LightGenerator::variable(Distance) << " = " << ShaderVariable::PositionViewSpace << ".xyz - " << LightPositionViewSpace << ".xyz;";
		}

		if ( lightType == LightType::Spot )
		{
			lightBlock.addMember(Declaration::VariableType::FloatVector3, SpotLightDirectionViewSpace, GLSL::Smooth);

			Code{vertexShader, Location::Output} << LightGenerator::variable(SpotLightDirectionViewSpace) << " = normalize((" << viewMatrixSource << " * " << this->lightDirectionWorldSpace() << ").xyz);";
		}

		/* NOTE: For all light types - PBR needs normal in view space. */
		if ( !vertexShader.requestSynthesizeInstruction(ShaderVariable::NormalViewSpace, VariableScope::ToNextStage) )
		{
			return false;
		}

		/* NOTE: If normal mapping is used, we need the TBN matrix to transform tangent-space
		 * normals to view space in the fragment shader.
		 * ⚠️ A CLEAR COAT normal map needs it just as much: `clearcoatNormalTexture` is a
		 * tangent-space normal map, authored against the mesh's UV layout exactly like the base
		 * one. It used to be resolved against a frame built procedurally from N — the trick
		 * anisotropy uses, which is right for a DIRECTION field and wrong for a normal map: the
		 * map's X and Y then point along axes that have nothing to do with the texture's own, and
		 * the authored relief cannot appear. So the matrix is requested whenever EITHER map is
		 * present. */
		if ( m_useNormalMapping || !m_surfaceClearCoatNormal.empty() )
		{
			if ( !vertexShader.requestSynthesizeInstruction(ShaderVariable::ViewTBNMatrix, VariableScope::ToNextStage) )
			{
				return false;
			}
		}

		/* NOTE: PBR always needs position for view direction calculation. */
		if ( lightType == LightType::Directional )
		{
			if ( !vertexShader.requestSynthesizeInstruction(ShaderVariable::PositionViewSpace, VariableScope::ToNextStage) )
			{
				return false;
			}
		}

		/* The volumetric clouds' shadow (Sep 2026) and the one of the smoke (Dec 2026, every kind of light) are
		 * looked up in the fragment stage from the WORLD position, on every pass that can reach the bindless
		 * table — the CSM passes forward it already, the others get it here. One vec4 varying, and no new
		 * program: the lookup is a branch, see generatePBRFragmentShader(). */
		if ( generator.bindlessTexturesEnabled() )
		{
			if ( !vertexShader.requestSynthesizeInstruction(ShaderVariable::PositionWorldSpace, VariableScope::ToNextStage) )
			{
				return false;
			}
		}

		/* NOTE: Projection coordinates are needed for shadow mapping AND/OR color projection.
		 * The UBO contains viewProjectionMatrix when shadow mapping or color projection is enabled.
		 * Point lights use cubemap direction for 3D lookup (shadow and color projection).
		 * CSM mode requires PositionWorldSpace (shadow-only, CSM-specific). */
		if ( enableShadowMap || enableColorProjection )
		{
			const bool useCSM = renderPassUsesCSM(m_renderPassType);

			vertexShader.addComment("Compute the projection coordinates for next stage.");

			if ( enableShadowMap && useCSM )
			{
				/* NOTE: CSM computes the light-space position in the fragment shader, from the
				 * world-space position. The cascade itself is selected on VIEW-space depth, and
				 * the view matrix is not reachable from a fragment shader on the main render
				 * target: its view UBO does not carry one (it travels as a push constant, vertex
				 * stage only). Hence the view-space position is forwarded as well. */
				if ( !vertexShader.requestSynthesizeInstruction(ShaderVariable::PositionWorldSpace, VariableScope::ToNextStage) )
				{
					return false;
				}

				if ( !vertexShader.requestSynthesizeInstruction(ShaderVariable::PositionViewSpace, VariableScope::ToNextStage) )
				{
					return false;
				}

				/* ⚠️ Normal-offset shadows need the WORLD normal, which the light pass does not
				 * otherwise interpolate — it synthesizes the VIEW-space one, and later than the
				 * shadow block. Requested only when the offset is actually enabled, so a scale of 0
				 * costs neither a varying nor an interpolator. */
				if ( m_normalOffsetScale > 0.0F && !vertexShader.requestSynthesizeInstruction(ShaderVariable::NormalWorldSpace, VariableScope::ToNextStage) )
				{
					return false;
				}
			}

			/* ⚠️⚠️ The PCF kernel rotation is hashed from the WORLD position — see the note in
			 * generate2DShadowMapPCFCode(). The varying must therefore exist on EVERY PCF path, not
			 * just the CSM one, which is the only path that used to need it. Referencing it without
			 * requesting it emitted a fragment shader that could not compile, and a shader that
			 * cannot compile calls setBroken() on the instance, which removes the renderable from
			 * the scene ENTIRELY — a disappearing object, not an error the eye can attribute. */
			if ( enableShadowMap && m_PCFEnabled && !useCSM )
			{
				if ( !vertexShader.requestSynthesizeInstruction(ShaderVariable::PositionWorldSpace, VariableScope::ToNextStage) )
				{
					return false;
				}
			}

			if ( !useCSM )
			{
				/* NOTE: Point lights use cubemap shadow maps (true = cubemap mode).
				 * Other light types use 2D shadow maps with viewProjectionMatrix. */
				if ( !this->generateVertexShaderShadowMapCode(generator, vertexShader, lightType == LightType::Point) )
				{
					return false;
				}
			}
		}

		return vertexShader.declare(lightBlock);
	}

	bool
	LightGenerator::declaresSeaReactive (const Generator::Abstract & generator) const noexcept
	{
		return Graphics::renderPassIsDirectionalLightPass(m_renderPassType) && generator.bindlessTexturesEnabled() && !m_surfaceIsVolumeInterface;
	}

	bool
	LightGenerator::generatePBRFragmentShader (const Generator::Abstract & generator, FragmentShader & fragmentShader, LightType lightType, [[maybe_unused]] bool enableShadowMap, [[maybe_unused]] bool enableColorProjection) const noexcept
	{
		const auto lightSetIndex = generator.shaderProgram()->setIndex(SetType::PerLight);

		const bool useCSM = renderPassUsesCSM(m_renderPassType);

		/* NOTE: Shadow sampler is declared when shadow mapping is enabled.
		 * Point lights use cubemap shadow maps (samplerCube) for omnidirectional shadows.
		 * Directional lights with CSM use 2D array shadow maps (sampler2DArrayShadow).
		 * Other light types use 2D shadow maps (sampler2DShadow) with hardware comparison. */
		if ( enableShadowMap )
		{
			if ( lightType == LightType::Point )
			{
				/* NOTE: Point lights use a cubemap sampler for omnidirectional shadow lookup. */
				if ( !fragmentShader.declare(Declaration::Sampler{lightSetIndex, 1, GLSL::SamplerCube, Uniform::ShadowMapSampler}) )
				{
					return false;
				}
			}
			else if ( useCSM )
			{
				/* NOTE: CSM uses a 2D array shadow sampler for cascade layers. */
				if ( !fragmentShader.declare(Declaration::Sampler{lightSetIndex, 1, GLSL::Sampler2DArrayShadow, Uniform::ShadowMapSampler}) )
				{
					return false;
				}
			}
			else
			{
				if ( !fragmentShader.declare(Declaration::Sampler{lightSetIndex, 1, GLSL::Sampler2DShadow, Uniform::ShadowMapSampler}) )
				{
					return false;
				}
			}
		}

		/* The line light's LTC tables (Graphics::LTCTexture) at binding 1 of its set — where a shadowed light has its map. */
		if ( lightType == LightType::Line && !fragmentShader.declare(Declaration::Sampler{lightSetIndex, 1, GLSL::Sampler2DArray, LTCTablesSampler}) )
		{
			return false;
		}

		/* NOTE: Color projection uses bindless textures. When enabled, declare the appropriate
		 * bindless sampler array and enable the nonuniform qualifier extension. */
		if ( enableColorProjection )
		{
			const auto bindlessSetIndex = generator.shaderProgram()->setIndex(SetType::PerBindless);

			fragmentShader.setExtensionBehavior(GLSL::Extension::NonUniformQualifier, GLSL::Extension::Require);

			if ( lightType == LightType::Point )
			{
				if ( !fragmentShader.declare(Declaration::Sampler{bindlessSetIndex, BindlessTextureManager::TextureCubeBinding, GLSL::SamplerCube, Bindless::TexturesCube, Declaration::Sampler::UnboundedArray}) )
				{
					return false;
				}

				if ( !fragmentShader.declare(Declaration::Sampler{bindlessSetIndex, BindlessTextureManager::TextureCubeArrayBinding, GLSL::SamplerCubeArray, Bindless::TexturesCubeArray, Declaration::Sampler::UnboundedArray}) )
				{
					return false;
				}
			}
			else
			{
				if ( !fragmentShader.declare(Declaration::Sampler{bindlessSetIndex, BindlessTextureManager::Texture2DBinding, GLSL::Sampler2D, Bindless::Textures2D, Declaration::Sampler::UnboundedArray}) )
				{
					return false;
				}
			}
		}

		/* The clouds' Beer shadow map is a bindless 2D texture (de-duplicated if the colour projection
		 * declared the array already). */
		const bool enableCloudShadow = lightType == LightType::Directional && generator.bindlessTexturesEnabled();

		if ( enableCloudShadow )
		{
			const auto bindlessSetIndex = generator.shaderProgram()->setIndex(SetType::PerBindless);

			fragmentShader.setExtensionBehavior(GLSL::Extension::NonUniformQualifier, GLSL::Extension::Require);

			if ( !fragmentShader.declare(Declaration::Sampler{bindlessSetIndex, BindlessTextureManager::Texture2DBinding, GLSL::Sampler2D, Bindless::Textures2D, Declaration::Sampler::UnboundedArray}) )
			{
				return false;
			}
		}

		/* The smoke of the explosions is read in the bindless 3D array, whatever the light. */
		const bool enableSmokeShadow = generator.bindlessTexturesEnabled();

		if ( enableSmokeShadow )
		{
			const auto bindlessSetIndex = generator.shaderProgram()->setIndex(SetType::PerBindless);

			fragmentShader.setExtensionBehavior(GLSL::Extension::NonUniformQualifier, GLSL::Extension::Require);

			if ( !fragmentShader.declare(Declaration::Sampler{bindlessSetIndex, BindlessTextureManager::Texture3DBinding, GLSL::Sampler3D, Bindless::Textures3D, Declaration::Sampler::UnboundedArray}) )
			{
				return false;
			}

			Declaration::Function smokeShadow{"emSmokeShadow", GLSL::Float};
			smokeShadow.addInParameter(GLSL::UIntVector3, "smoke");
			smokeShadow.addInParameter(GLSL::FloatVector3, "position");
			smokeShadow.addInParameter(GLSL::FloatVector3, "toLight");
			smokeShadow.addInParameter(GLSL::Float, "lightDistance");
			/* ⚠️ The name of the array, as Bindless::Textures3D gives it. */
			smokeShadow.addInstruction(EMEN_SMOKE_SHADOW_BODY_GLSL("uBindlessTextures3D"));

			if ( !fragmentShader.declare(smokeShadow) )
			{
				return false;
			}
		}

		/* Generate the PBR BRDF helper functions. */
		this->generatePBRBRDFFunctions(fragmentShader);

		/* GEOMETRIC SPECULAR ANTIALIASING of the direct lights (2026-10-27), the G-buffer's code
		 * (LightGenerator::specularAntialiasedRoughness()). A normal-mapped surface whose normal varies within the pixel
		 * (the FFT ocean's ripples) put the WHOLE pixel at the lobe's peak: sub-pixel sun glints tens of times above
		 * white. Point-sampled, they hid their surplus behind the tone curve's saturation; the motion blur spread them over
		 * 2-3 pixels and they burst into view the moment the camera moved (water-world, TAA off, owner 2026-10-27).
		 * ⚠️ Taken HERE, before any `discard` of an unlit fragment and before the two-sided flip of N: derivatives need
		 * uniform control flow, and a flip boundary would read as a huge variance. The sign does not change the variance
		 * anywhere else (the squared derivatives of N and -N are equal). */
		{
			const std::string surfaceRoughness = m_surfaceRoughness.empty() ? "0.5" : m_surfaceRoughness;

			fragmentShader.addComment("Geometric specular antialiasing: the roughness widened by the normal's pixel variance.");

			if ( m_useNormalMapping && !m_surfaceNormalVector.empty() )
			{
				Code{fragmentShader} << "const vec3 pbrAntialiasingNormal = normalize(transpose(" << ShaderVariable::ViewTBNMatrix << ") * " << m_surfaceNormalVector << ");" << Line::End;
			}
			else
			{
				Code{fragmentShader} << "const vec3 pbrAntialiasingNormal = normalize(" << ShaderVariable::NormalViewSpace << ");" << Line::End;
			}

			Code{fragmentShader} << LightGenerator::specularAntialiasedRoughness({.outputVariable = PBRFilteredRoughness, .normalExpression = "pbrAntialiasingNormal", .roughnessExpression = surfaceRoughness}) << Line::Blank;

			/* The clear coat is a second GGX lobe, glossy by nature: filtered along ITS normal — its own map when it has
			 * one, the base's otherwise, exactly the Ncc the lobe shades with below. The sheen is not filtered (owner
			 * decision 2026-10-27, as Filament): a soft retro-reflective lobe that hardly aliases. */
			if ( m_useClearCoat )
			{
				if ( !m_surfaceClearCoatNormal.empty() )
				{
					Code{fragmentShader} << "const vec3 pbrClearCoatAntialiasingNormal = normalize(transpose(" << ShaderVariable::ViewTBNMatrix << ") * " << m_surfaceClearCoatNormal << ");" << Line::End;
				}
				else
				{
					Code{fragmentShader} << "const vec3 pbrClearCoatAntialiasingNormal = pbrAntialiasingNormal;" << Line::End;
				}

				Code{fragmentShader} << LightGenerator::specularAntialiasedRoughness({.outputVariable = PBRClearCoatFilteredRoughness, .normalExpression = "pbrClearCoatAntialiasingNormal", .roughnessExpression = m_surfaceClearCoatRoughness}) << Line::Blank;
			}
		}

		std::string rayDirectionViewSpace;

		if ( lightType == LightType::Line )
		{
			if ( !generateLineLightFunctions(fragmentShader) )
			{
				return false;
			}

			/* The polyline in view space, and its point closest to the fragment: the representative direction of the
			 * secondary lobes (clear coat, sheen, subsurface) and the distance of the reach window. */
			fragmentShader.addComment("Line light: the polyline in view space and its point closest to the fragment.");

			Code{fragmentShader} <<
				"const int linePointCount = clamp(int(" << LightUB(UniformBlock::Component::PointCount) << "), 0, " << LineLightMaxPoints << ");" << Line::End <<
				"const vec3 lineFragment = " << ShaderVariable::PositionViewSpace << ".xyz;" << Line::End <<
				"vec3 linePoints[" << LineLightMaxPoints << "];" << Line::End <<
				"for ( int index = 0; index < " << LineLightMaxPoints << "; ++index ) { linePoints[index] = (" << LightGenerator::variable(LineViewMatrix) << " * vec4(" << LightUB(UniformBlock::Component::Points) << "[index].xyz, 1.0)).xyz; }" << Line::End <<
				"vec3 lineClosest = linePoints[0];" << Line::End <<
				"float lineClosestDistance = 3.4e38;" << Line::End <<
				"for ( int index = 0; index + 1 < linePointCount; ++index )" << Line::End <<
				"{" << Line::End <<
				"	const vec3 segmentStart = linePoints[index];" << Line::End <<
				"	const vec3 segment = linePoints[index + 1] - segmentStart;" << Line::End <<
				"	const vec3 candidate = segmentStart + segment * clamp(dot(lineFragment - segmentStart, segment) / max(dot(segment, segment), 1.0e-12), 0.0, 1.0);" << Line::End <<
				"	const float candidateDistance = length(lineFragment - candidate);" << Line::End <<
				"	if ( candidateDistance < lineClosestDistance ) { lineClosestDistance = candidateDistance; lineClosest = candidate; }" << Line::End <<
				"}" << Line::End <<
				"const vec3 " << RayDirectionViewSpace << " = lineClosestDistance > 1.0e-6 ? (lineFragment - lineClosest) / lineClosestDistance : vec3(0.0, 0.0, 1.0);" << Line::End;

			rayDirectionViewSpace = RayDirectionViewSpace;
		}
		else if ( lightType != LightType::Directional )
		{
			fragmentShader.addComment("Compute the ray direction in view space.");

			Code{fragmentShader} << "const vec3 " << RayDirectionViewSpace << " = normalize(" << LightGenerator::variable(Distance) << ");";

			rayDirectionViewSpace = RayDirectionViewSpace;
		}
		else
		{
			rayDirectionViewSpace = LightGenerator::variable(RayDirectionViewSpace);
		}

		Code{fragmentShader} << "float " << LightFactor << " = 1.0;" << Line::End;

		/* NOTE: The photometric falloff [Point+Spot]: the windowed inverse square SHARED with RTGI, RTR and the probes
		 * (Graphics/Effects/Shared/LightFalloffGLSL.hpp) — `I / d²` lux inside the radius, zero at it. ⚠️ It was
		 * `max(1 - (d/r)², 0)` here from 2026-08-12 (1c1d94ba deleted the inverse square) to 2026-09-25: a candela was
		 * not a physical quantity and the radius was the dimmer. */
		/* A line light's distance falloff is in its integral (the line subtends less solid angle further away): only the
		 * reach window applies, the inverse square's own window (docs: light attenuation, one helper for every lane). */
		if ( lightType == LightType::Line )
		{
			fragmentShader.addComment("The reach window over the light factor [Line]: the integral carries the falloff.");

			Code{fragmentShader} <<
				"if ( " << this->lightRadius() << " > 0.0 )" << Line::End <<
				"{" << Line::End <<
				"	const float lineReach = clamp(1.0 - pow(lineClosestDistance / " << this->lightRadius() << ", 4.0), 0.0, 1.0);" << Line::End <<
				"	" << LightFactor << " *= lineReach * lineReach;" << Line::End <<
				"}" << Line::End <<
				"if ( linePointCount < 2 ) { " << LightFactor << " = 0.0; }" << Line::End;

			if ( m_discardUnlitFragment )
			{
				Code{fragmentShader} << "if ( " << LightFactor << " <= 0.0 ) { discard; }" << Line::End;
			}
		}
		else if ( lightType != LightType::Directional )
		{
			fragmentShader.addComment("The photometric falloff over the light factor [Point+Spot]: windowed inverse square.");

			const auto lightRadiusVar = this->lightRadius();

			Declaration::Function falloff{"emLightFalloff", GLSL::Float};
			falloff.addInParameter(GLSL::Float, "lightDistance");
			falloff.addInParameter(GLSL::Float, "lightRadius");

			Code{falloff, Location::Output} << EMEN_LIGHT_FALLOFF_BODY_GLSL;

			fragmentShader.declare(falloff);

			Code{fragmentShader} << LightFactor << " *= emLightFalloff(length(" << LightGenerator::variable(Distance) << "), " << lightRadiusVar << ");" << Line::End;

			if ( m_discardUnlitFragment )
			{
				Code{fragmentShader} << "if ( " << LightFactor << " <= 0.0 ) { discard; }" << Line::End;
			}
		}

		/* NOTE: Check the spot-light influence. */
		if ( lightType == LightType::Spot )
		{
			fragmentShader.addComment("Compute the cone influence over the light factor [Spot].");

			const auto innerCosAngle = this->lightInnerCosAngle();
			const auto outerCosAngle = this->lightOuterCosAngle();

			Code{fragmentShader} <<
				"if ( " << LightFactor << " > 0.0 )" << Line::End <<
				'{' << Line::End <<
				"	const float theta = dot(" << rayDirectionViewSpace << ", " << LightGenerator::variable(SpotLightDirectionViewSpace) << ");" << Line::End <<
				/* ⚠️ THE GUARD IS LOAD-BEARING: epsilon is ZERO for a HARD-EDGED spot.
				 * inner == outer is not a degenerate case, it is how a hard cone edge is
				 * expressed — and it is exactly what USD's `shaping:cone:softness = 0`
				 * means, which is what every fixture of a Kit export declares. Unguarded,
				 * the division is 0/0 for the fragments ON the edge and x/0 elsewhere;
				 * the result is driver-dependent and it came back as a PURE BLACK FRAME
				 * on 25 correctly-placed 3750 cd ceiling spots, with no error anywhere.
				 * The ray-traced path (RTR/RTGI) has always guarded it the same way. */
				"	const float epsilon = max(" << innerCosAngle << " - " << outerCosAngle << ", 0.0001);" << Line::End <<
				"	const float spotFactor = clamp((theta - " << outerCosAngle << ") / epsilon, 0.0, 1.0);" << Line::End <<
				"	" << LightFactor << " *= spotFactor;" << Line::End <<
				'}' << Line::End;

			if ( m_discardUnlitFragment )
			{
				Code{fragmentShader} << "if ( " << LightFactor << " <= 0.0 ) { discard; }" << Line::End;
			}
		}

		/* NOTE: Shadow map influence is computed when shadow mapping is enabled. */
		if ( enableShadowMap )
		{
			fragmentShader.addComment("Compute the shadow influence over the light factor.");

			/* Where the surface is, which is not where the geometry is when it has a relief (declareSurfaceRelief()). */
			std::string shadowPositionWorldSpace{std::string{ShaderVariable::PositionWorldSpace} + ".xyz"};
			std::string shadowPositionLightSpace{ShaderVariable::PositionLightSpace};
			std::string shadowDirectionWorldSpace{"DirectionWorldSpace"};

			if ( !m_surfaceRelief.empty() )
			{
				if ( lightType == LightType::Point )
				{
					shadowDirectionWorldSpace = "reliefDirectionWorldSpace";

					Code{fragmentShader} << "const vec4 " << shadowDirectionWorldSpace << " = DirectionWorldSpace - vec4(" << m_surfaceRelief << ", 0.0);";
				}
				else if ( useCSM )
				{
					shadowPositionWorldSpace = "reliefPositionWorldSpace";

					Code{fragmentShader} << "const vec3 " << shadowPositionWorldSpace << " = " << ShaderVariable::PositionWorldSpace << ".xyz + " << m_surfaceRelief << ";";
				}
				else
				{
					shadowPositionLightSpace = "reliefPositionLightSpace";

					Code{fragmentShader} << "const vec4 " << shadowPositionLightSpace << " = " << ShaderVariable::PositionLightSpace << " + " << LightUB(UniformBlock::Component::ViewProjectionMatrix) << " * vec4(" << m_surfaceRelief << ", 0.0);";
				}
			}

			switch ( lightType )
			{
				case LightType::Directional :
					if ( useCSM )
					{
						/* NOTE: CSM needs the world-space position for the cascade matrix, the
						 * view-space position for the cascade selection depth, and the cascade
						 * matrices / split distances from the light UBO. */
						Code{fragmentShader} << this->generateCSMShadowMapCode(
							Uniform::ShadowMapSampler,
							shadowPositionWorldSpace,
							std::string(ShaderVariable::PositionViewSpace),
							LightUB(UniformBlock::Component::CascadeViewProjectionMatrices),
							LightUB(UniformBlock::Component::CascadeSplitDistances),
							LightUB(UniformBlock::Component::CascadeCount),
							LightUB(UniformBlock::Component::ShadowBias),
							ShaderVariable::NormalWorldSpace,
							LightUB(UniformBlock::Component::DirectionWorldSpace) + ".xyz",
							fragmentShader
						) << Line::Blank;
					}
					else if ( m_PCFEnabled )
					{
						Code{fragmentShader} << this->generate2DShadowMapPCFCode(Uniform::ShadowMapSampler, shadowPositionLightSpace, std::string(ShaderVariable::PositionWorldSpace) + ".xyz") << Line::Blank;
					}
					else
					{
						Code{fragmentShader} << this->generate2DShadowMapCode(Uniform::ShadowMapSampler, shadowPositionLightSpace) << Line::Blank;
					}
					break;

				case LightType::Point :
					/* NOTE: Point lights use cubemap shadow maps. The direction from fragment to light
					 * is used as the lookup vector. Depth is linearized using the light radius as far plane.
					 * nearFar.y = radius is used to convert stored depth to world-space distance. */
					if ( m_PCFEnabled )
					{
						Code{fragmentShader} << this->generate3DShadowMapPCFCode(Uniform::ShadowMapSampler, shadowDirectionWorldSpace, "vec2(0.1, " + this->lightRadius() + ")", std::string(ShaderVariable::PositionWorldSpace) + ".xyz") << Line::End;
					}
					else
					{
						Code{fragmentShader} << this->generate3DShadowMapCode(Uniform::ShadowMapSampler, shadowDirectionWorldSpace, "vec2(0.1, " + this->lightRadius() + ")") << Line::End;
					}
					break;

				case LightType::Spot :
					if ( m_PCFEnabled )
					{
						Code{fragmentShader} << this->generate2DShadowMapPCFCode(Uniform::ShadowMapSampler, shadowPositionLightSpace, std::string(ShaderVariable::PositionWorldSpace) + ".xyz") << Line::End;
					}
					else
					{
						Code{fragmentShader} << this->generate2DShadowMapCode(Uniform::ShadowMapSampler, shadowPositionLightSpace) << Line::End;
					}
					break;

				case LightType::Line :
					/* NOTE: A line light casts no shadow (no LineLightPass shadow variant exists), so this is never
					 * reached; the neutral factor keeps the program valid if a variant is ever requested. */
					Code{fragmentShader} << "const float shadowFactor = 1.0;" << Line::End;
					break;
			}

			Code{fragmentShader} << LightFactor << " *= shadowFactor;" << Line::End;
		}

		/* PBR Cook-Torrance BRDF computation. */
		fragmentShader.addComment("PBR Cook-Torrance BRDF computation.");

		/* Get the surface properties. */
		const std::string albedo = m_surfaceAlbedo.empty() ? "vec3(1.0)" : m_surfaceAlbedo + ".rgb";
		/* The antialiased roughness declared at the top of the shader (every lobe of the base layer reads it). */
		std::string roughness{PBRFilteredRoughness};

		/* A surface which stands for many (declareSurfaceNormalAgreement()): one lobe around the mean normal shines as one smooth
		 * sheet, up to five times as much as its leaves with the sun behind the viewer. The spread of the normals widens the lobe:
		 * the concentration of a von Mises-Fisher lobe from the length a of its mean, k = a (3 - a^2) / (1 - a^2) (Banerjee et al.,
		 * *Clustering on the Unit Hypersphere using von Mises-Fisher Distributions*, JMLR 6, 2005), then alpha'^2 = alpha^2 + 2 / k. An
		 * agreement of 1 gives the roughness back. */
		if ( !m_surfaceNormalAgreement.empty() )
		{
			roughness = "pbrSpreadRoughness";

			Code{fragmentShader} <<
				"const float pbrAgreementSquared = " << m_surfaceNormalAgreement << " * " << m_surfaceNormalAgreement << ";" << Line::End <<
				"const float pbrNormalSpread = 2.0 * (1.0 - pbrAgreementSquared) / max(" << m_surfaceNormalAgreement << " * (3.0 - pbrAgreementSquared), 1.0e-3);" << Line::End <<
				"const float pbrFilteredAlpha = " << PBRFilteredRoughness << " * " << PBRFilteredRoughness << ";" << Line::End <<
				"const float " << roughness << " = sqrt(sqrt(clamp(pbrFilteredAlpha * pbrFilteredAlpha + pbrNormalSpread, 0.0, 1.0)));" << Line::Blank;
		}
		const std::string metalness = m_surfaceMetalness.empty() ? "0.0" : m_surfaceMetalness;

		/* Compute the view direction and normal.
		 * If normal mapping is used, transform the tangent-space normal to view space.
		 * transpose(ViewTBNMatrix) transforms from tangent space to view space. */
		if ( m_useNormalMapping && !m_surfaceNormalVector.empty() )
		{
			Code{fragmentShader} <<
				"const mat3 pbrTangentToView = transpose(" << ShaderVariable::ViewTBNMatrix << ");" << Line::End <<
				"vec3 N = normalize(pbrTangentToView * " << m_surfaceNormalVector << ");" << Line::End <<
				"const vec3 V = normalize(-" << ShaderVariable::PositionViewSpace << ".xyz);" << Line::End <<
				/* Two-sided lighting: orient the shading normal toward the viewer. Unlike a
				 * gl_FrontFacing test (winding-dependent), the facet really drawn decides (the derivatives of the
				 * position), so a back-facing surface with a correct normal (e.g. a ground) stays lit.
				 * ⚠️⚠️ The question is on which side of the DRAWN FACET the viewer is, compared with the side the smooth
				 * geometric normal (the frame's third column) is on; the sign then goes on the perturbed one. The smooth
				 * normal alone turns over along a crest, where it leans past the eye on a facet still seen from the
				 * front: black slopes on a terrain (2026-12-25). Decided by the perturbed normal itself, every texel whose normal map
				 * leans away from a grazing view was turned UPSIDE DOWN on a front face — NdotL <= 0 whatever
				 * the light — and the direct light left hard black texel blobs on the `terrain` ground
				 * (docs/caution-points.md § Two-sided normals, 2026-09-28). A texel facing away on a front
				 * face is legitimate: it keeps its normal, the BRDF clamps its NdotV. */
				"const vec3 drawnFacet = cross(dFdx(" << ShaderVariable::PositionViewSpace << ".xyz), dFdy(" << ShaderVariable::PositionViewSpace << ".xyz));" << Line::End <<
				"N = dot(pbrTangentToView[2], drawnFacet) * dot(drawnFacet, V) < 0.0 ? -N : N;" << Line::End <<
				"const vec3 L = -" << rayDirectionViewSpace << ";" << Line::End <<
				"const vec3 H = normalize(V + L);" << Line::Blank;
		}
		else
		{
			Code{fragmentShader} <<
				"vec3 N = normalize(" << ShaderVariable::NormalViewSpace << ");" << Line::End <<
				"const vec3 V = normalize(-" << ShaderVariable::PositionViewSpace << ".xyz);" << Line::End <<
				/* Two-sided lighting: orient the shading normal toward the viewer (see above). */
				"const vec3 drawnFacet = cross(dFdx(" << ShaderVariable::PositionViewSpace << ".xyz), dFdy(" << ShaderVariable::PositionViewSpace << ".xyz));" << Line::End <<
				"N = dot(N, drawnFacet) * dot(drawnFacet, V) < 0.0 ? -N : N;" << Line::End <<
				"const vec3 L = -" << rayDirectionViewSpace << ";" << Line::End <<
				"const vec3 H = normalize(V + L);" << Line::Blank;
		}

		/* Compute F0 (reflectance at normal incidence). */
		if ( m_useMaterialIOR )
		{
			if ( m_useKHRSpecular )
			{
				Code{fragmentShader} <<
					"/* F0: reflectance at normal incidence from material IOR + KHR_materials_specular. */" << Line::End <<
					"const float materialIOR = " << m_surfaceMaterialIOR << ";" << Line::End <<
					"const float dielectricF0 = pow((materialIOR - 1.0) / (materialIOR + 1.0), 2.0);" << Line::End <<
					"const vec3 F0 = mix(min(vec3(dielectricF0) * " << m_surfaceKHRSpecularColor << ".rgb * " << m_surfaceKHRSpecularFactor << ", vec3(1.0)), " << albedo << ", " << metalness << ");" << Line::Blank;
			}
			else
			{
				Code{fragmentShader} <<
					"/* F0: reflectance at normal incidence from material IOR (KHR_materials_ior). */" << Line::End <<
					"const float materialIOR = " << m_surfaceMaterialIOR << ";" << Line::End <<
					"const float dielectricF0 = pow((materialIOR - 1.0) / (materialIOR + 1.0), 2.0);" << Line::End <<
					"const vec3 F0 = mix(vec3(dielectricF0), " << albedo << ", " << metalness << ");" << Line::Blank;
			}
		}
		else
		{
			Code{fragmentShader} <<
				"/* F0: reflectance at normal incidence. Dielectrics use 0.04, metals use albedo. */" << Line::End <<
				"const vec3 F0 = mix(vec3(0.04), " << albedo << ", " << metalness << ");" << Line::Blank;
		}

		/* Declare iridescence local variables if enabled. */
		if ( m_useIridescence )
		{
			Code{fragmentShader} <<
				"/* Iridescence: thin-film interference parameters. */" << Line::End <<
				"const float iridescenceFactor = " << m_surfaceIridescenceFactor << ";" << Line::End <<
				"const float iridescenceIOR = " << m_surfaceIridescenceIOR << ";" << Line::End <<
				/* ⚠️ SPEC, not a placeholder: KHR_materials_iridescence says the film thickness comes
				 * from the thickness texture's G channel as `mix(min, max, texture.g)`, and that
				 * WITHOUT that texture the thickness is the MAXIMUM. It used to read
				 * `mix(min, max, 0.5)` — the midpoint — which is a different colour at every angle
				 * and cannot match a reference. The expression is shared with the ambient pass so
				 * the two cannot drift apart again. */
				"const float iridescenceThickness = " << this->iridescenceThicknessExpression() << ";" << Line::Blank;
		}

		if ( m_useAnisotropy )
		{
			/* Anisotropic BRDF: build tangent frame, apply rotation, compute directional roughness. */
			/* Derive T/B from the shading normal N.
			 * This gives a smooth tangent frame everywhere, avoiding per-vertex
			 * tangent interpolation artifacts (UV seam discontinuities). */
			if ( !m_surfaceAnisotropyDirection.empty() )
			{
				/* Per-pixel direction from KHR_materials_anisotropy texture (RG = direction, B = strength). */
				Code{fragmentShader} <<
					"/* Anisotropy: build tangent frame from N with per-pixel direction (KHR_materials_anisotropy). */" << Line::End <<
					"const float anisoValue = " << m_surfaceAnisotropy << ";" << Line::End <<
					"const vec2 anisoDir = " << m_surfaceAnisotropyDirection << ";" << Line::End <<
					"const float texRotation = atan(anisoDir.y, anisoDir.x);" << Line::End <<
					"const float anisoRotation = texRotation + " << m_surfaceAnisotropyRotation << " * 2.0 * 3.14159265;" << Line::End <<
					"const vec3 T0 = abs(N.y) < 0.999 ? normalize(cross(N, vec3(0.0, 1.0, 0.0))) : normalize(cross(N, vec3(1.0, 0.0, 0.0)));" << Line::End <<
					"const vec3 B0 = cross(N, T0);" << Line::End <<
					"const float cosR = cos(anisoRotation);" << Line::End <<
					"const float sinR = sin(anisoRotation);" << Line::End <<
					"const vec3 T = T0 * cosR + B0 * sinR;" << Line::End <<
					"const vec3 B = -T0 * sinR + B0 * cosR;" << Line::End <<
					"const float alphaRoughness = " << roughness << " * " << roughness << ";" << Line::End <<
					/* ⚠️ KHR_materials_anisotropy's own formula, verbatim from the extension's
					 * implementation notes and the Khronos Sample Renderer's brdf.glsl, which
					 * agree word for word. It widens ONE axis toward the isotropic ceiling rather
					 * than scaling both apart, which is what makes anisotropy vanish at roughness
					 * 1.0 as the extension requires: alphaRoughness is then 1.0 and mix(1, 1, s²)
					 * is 1.0 on both axes. The previous `alphaRoughness * (1 ± anisoValue)` put
					 * at = 2.0 (outside a GGX alpha's valid range) and ab = 0.0 there, and the
					 * lobe still stretched x1.84 where the spec mandates x1. */
					"const float at = mix(alphaRoughness, 1.0, anisoValue * anisoValue);" << Line::End <<
					"const float ab = clamp(alphaRoughness, 0.001, 1.0);" << Line::Blank;
			}
			else
			{
				/* Uniform rotation from UBO only (no direction texture). */
				Code{fragmentShader} <<
					"/* Anisotropy: build tangent frame from N and apply rotation. */" << Line::End <<
					"const float anisoValue = " << m_surfaceAnisotropy << ";" << Line::End <<
					"const float anisoRotation = " << m_surfaceAnisotropyRotation << " * 2.0 * 3.14159265;" << Line::End <<
					"const vec3 T0 = abs(N.y) < 0.999 ? normalize(cross(N, vec3(0.0, 1.0, 0.0))) : normalize(cross(N, vec3(1.0, 0.0, 0.0)));" << Line::End <<
					"const vec3 B0 = cross(N, T0);" << Line::End <<
					"const float cosR = cos(anisoRotation);" << Line::End <<
					"const float sinR = sin(anisoRotation);" << Line::End <<
					"const vec3 T = T0 * cosR + B0 * sinR;" << Line::End <<
					"const vec3 B = -T0 * sinR + B0 * cosR;" << Line::End <<
					"const float alphaRoughness = " << roughness << " * " << roughness << ";" << Line::End <<
					/* ⚠️ KHR_materials_anisotropy's own formula, verbatim from the extension's
					 * implementation notes and the Khronos Sample Renderer's brdf.glsl, which
					 * agree word for word. It widens ONE axis toward the isotropic ceiling rather
					 * than scaling both apart, which is what makes anisotropy vanish at roughness
					 * 1.0 as the extension requires: alphaRoughness is then 1.0 and mix(1, 1, s²)
					 * is 1.0 on both axes. The previous `alphaRoughness * (1 ± anisoValue)` put
					 * at = 2.0 (outside a GGX alpha's valid range) and ab = 0.0 there, and the
					 * lobe still stretched x1.84 where the spec mandates x1. */
					"const float at = mix(alphaRoughness, 1.0, anisoValue * anisoValue);" << Line::End <<
					"const float ab = clamp(alphaRoughness, 0.001, 1.0);" << Line::Blank;
			}

			/* Compute Cook-Torrance BRDF with anisotropic NDF and visibility. */
			if ( m_useIridescence )
			{
				Code{fragmentShader} <<
					"/* Cook-Torrance BRDF components (anisotropic + iridescence). */" << Line::End <<
					"const float NDF = emDistributionGGXAniso(N, H, T, B, at, ab);" << Line::End <<
					"const float V_aniso = emVisibilityAniso(T, B, N, V, L, at, ab);" << Line::End <<
					"const vec3 F_base = emFresnelSchlick(max(dot(H, V), 0.0), F0);" << Line::End <<
					"const vec3 F_iridescence = emEvalIridescence(1.0, iridescenceIOR, max(dot(H, V), 0.0), iridescenceThickness, F0);" << Line::End <<
					"const vec3 F = mix(F_base, F_iridescence, iridescenceFactor);" << Line::Blank;
			}
			else
			{
				Code{fragmentShader} <<
					"/* Cook-Torrance BRDF components (anisotropic). */" << Line::End <<
					"const float NDF = emDistributionGGXAniso(N, H, T, B, at, ab);" << Line::End <<
					"const float V_aniso = emVisibilityAniso(T, B, N, V, L, at, ab);" << Line::End <<
					"const vec3 F = emFresnelSchlick(max(dot(H, V), 0.0), F0);" << Line::Blank;
			}

			/* Specular contribution (visibility already includes 1/(4*NdotV*NdotL)). */
			Code{fragmentShader} <<
				"/* Specular contribution (anisotropic). */" << Line::End <<
				"const vec3 specular = NDF * V_aniso * F;" << Line::Blank;
		}
		else
		{
			/* Compute the Cook-Torrance BRDF components. */
			if ( m_useIridescence )
			{
				Code{fragmentShader} <<
					"/* Cook-Torrance BRDF components (iridescence). */" << Line::End <<
					"const float NDF = emDistributionGGX(N, H, " << roughness << ");" << Line::End <<
					"const float G = emGeometrySmith(N, V, L, " << roughness << ");" << Line::End <<
					"const vec3 F_base = emFresnelSchlick(max(dot(H, V), 0.0), F0);" << Line::End <<
					"const vec3 F_iridescence = emEvalIridescence(1.0, iridescenceIOR, max(dot(H, V), 0.0), iridescenceThickness, F0);" << Line::End <<
					"const vec3 F = mix(F_base, F_iridescence, iridescenceFactor);" << Line::Blank;
			}
			else
			{
				Code{fragmentShader} <<
					"/* Cook-Torrance BRDF components. */" << Line::End <<
					"const float NDF = emDistributionGGX(N, H, " << roughness << ");" << Line::End <<
					"const float G = emGeometrySmith(N, V, L, " << roughness << ");" << Line::End <<
					"const vec3 F = emFresnelSchlick(max(dot(H, V), 0.0), F0);" << Line::Blank;
			}

			/* Compute the specular contribution. */
			Code{fragmentShader} <<
				"/* Specular contribution. */" << Line::End <<
				"const vec3 numerator = NDF * G * F;" << Line::End <<
				"const float denominator = 4.0 * max(dot(N, V), 0.0) * max(dot(N, L), 0.0) + 0.0001;" << Line::End <<
				"const vec3 specular = numerator / denominator;" << Line::Blank;
		}

		/* Compute the diffuse contribution with energy conservation.
		 * ⚠️ KHR_materials_transmission composes the two lobes as
		 * mix(diffuse_brdf, specular_btdf, transmissionFactor): what the surface lets THROUGH is
		 * not also diffusely reflected. The diffuse lobe of every light pass is therefore reduced
		 * by the transmission factor here. The transmitted half belongs to the AMBIENT pass alone
		 * — see the note where the back-lit term used to be, further down. */
		const auto transmissionEnergySplit = m_useTransmission
			? " * (1.0 - " + m_surfaceTransmissionFactor + ")"
			: std::string{};

		Code{fragmentShader} <<
			"/* Energy conservation: kD + kS = 1.0, metals have no diffuse. */" << Line::End <<
			"const vec3 kS = F;" << Line::End <<
			"const vec3 kD = (vec3(1.0) - kS) * (1.0 - " << metalness << ")" << transmissionEnergySplit << ";" << Line::Blank;

		/* Compute the final lighting. */
		Code{fragmentShader} <<
			"/* Final NdotL factor. */" << Line::End <<
			"const float NdotL = max(dot(N, L), 0.0);" << Line::Blank;

		/* A surface which stands for many (declareSurfaceNormalAgreement()): the mean of max(n.l, 0) over its normals. It is half the
		 * sum of the mean of n.l, exact from the mean normal, and of the mean of |n.l|, taken from the second moment of a cosine-power lobe
		 * folded toward the viewer (an agreement a gives the order-2 coefficient (2a - 1) / (2 - a)). Within 0.02 of a
		 * Monte Carlo for every agreement from 0.5 to 1 and every angle; a = 1 gives the plain clamped cosine back. */
		std::string diffuseCosine{"NdotL"};

		if ( !m_surfaceNormalAgreement.empty() )
		{
			diffuseCosine = "diffuseNdotL";

			Code{fragmentShader} <<
				"const float normalSecondMoment = clamp((2.0 * " << m_surfaceNormalAgreement << " - 1.0) / (2.0 - " << m_surfaceNormalAgreement << "), 0.0, 1.0);" << Line::End <<
				"const float meanNormalCosine = dot(N, L);" << Line::End <<
				"const float diffuseNdotL = max(0.5 * (" << m_surfaceNormalAgreement << " * meanNormalCosine + sqrt(0.25 * (1.0 - normalSecondMoment) + normalSecondMoment * meanNormalCosine * meanNormalCosine)), 0.0);" << Line::Blank;
		}

		/* NOTE: Color projection. Default vec3(1.0) is a no-op on multiply.
		 * When enabled, the texture is sampled using projection coordinates. */
		{
			Code{fragmentShader} << "vec3 projectionColor = vec3(1.0);" << Line::End;

			if ( enableColorProjection )
			{
				fragmentShader.addComment("Sample the color projection texture from the bindless array.");

				if ( lightType == LightType::Point )
				{
					/* ⚠️ NEGATED: 'DirectionWorldSpace' is the FRAGMENT -> LIGHT vector, and a gobo
					 * must be sampled along the direction the light EMITS, light -> fragment. The
					 * two are antipodal, so sampling the raw vector returns the OPPOSITE cubemap
					 * face — measured on 'global-illumination --demo-options 0,1', which projects
					 * the AxisDebug cubemap from the room's only omni: the ceiling above the light
					 * read MAGENTA (-Y) and the floor GREEN (+Y), exactly swapped.
					 * The point-light SHADOW lookup right above takes the same vector and negates
					 * it inside generate3DShadowMapCode() for the same reason; this site was simply
					 * missed when that one was fixed. */
					Code{fragmentShader} <<
						"{ const uint cpIdx = floatBitsToUint(" << LightUB(UniformBlock::Component::ColorProjectionIndex) << ");" << Line::End <<
						"  const uint cpFrameBits = floatBitsToUint(" << LightUB(UniformBlock::Component::ColorProjectionFrameIndex) << ");" << Line::End <<
						"  const vec3 cpDir = -DirectionWorldSpace.xyz;" << Line::End <<
						"  if ( cpIdx != 0xFFFFFFFFu && cpFrameBits == 0xFFFFFFFFu ) { projectionColor = texture(" << Bindless::TexturesCube << "[" << GLSL::Functions::NonUniformEXT << "(cpIdx)], cpDir).rgb; }" << Line::End <<
						"  if ( cpIdx != 0xFFFFFFFFu && cpFrameBits != 0xFFFFFFFFu ) { projectionColor = texture(" << Bindless::TexturesCubeArray << "[" << GLSL::Functions::NonUniformEXT << "(cpIdx)], vec4(cpDir, float(cpFrameBits))).rgb; } }" << Line::End;
				}
				else if ( !useCSM )
				{
					Code{fragmentShader} <<
						"{ const uint cpIdx = floatBitsToUint(" << LightUB(UniformBlock::Component::ColorProjectionIndex) << ");" << Line::End <<
						"  if ( cpIdx != 0xFFFFFFFFu )" << Line::End <<
						"  { const vec3 projCoords = " << ShaderVariable::PositionLightSpace << ".xyz / " << ShaderVariable::PositionLightSpace << ".w;" << Line::End <<
						"	projectionColor = texture(" << Bindless::Textures2D << "[" << GLSL::Functions::NonUniformEXT << "(cpIdx)], projCoords.xy).rgb; } }" << Line::End;
				}

				Code{fragmentShader} <<
					"{ const float cpBoost = " << LightUB(UniformBlock::Component::ColorProjectionBoost) << ";" << Line::End <<
					"  if ( cpBoost > 0.0 ) { projectionColor = vec3(1.0) + projectionColor * cpBoost; } }" << Line::End;
			}
		}

		/* ⚠️ THE VOLUMETRIC CLOUDS' SHADOW (Sep 2026) — a Beer shadow map (S. Hillaire, *Physically
		 * Based Sky, Atmosphere and Cloud Rendering in Frostbite*, SIGGRAPH 2016): per texel of a map
		 * seen from the sun, the depth along the light where the clouds START, their mean extinction
		 * and their total optical depth. A receiver at depth d sees
		 * exp(-min(total, mean * max(d - front, 0))): 1 above the clouds, the full optical depth
		 * under them, a ramp INSIDE one — a treetop in a low cloud is half shadowed, not black.
		 * The light carries the map's matrix and bindless slot (Scenes::Component::DirectionalLight);
		 * a slot of 0xFFFFFFFF (no cloud, or not the main sun) skips the lookup — a uniform branch. */
		Code{fragmentShader} << "float cloudShadow = 1.0;" << Line::End;

		if ( enableCloudShadow )
		{
			Code{fragmentShader} <<
				"{ const uint csIdx = floatBitsToUint(" << LightUB(UniformBlock::Component::CloudShadowIndex) << ");" << Line::End <<
				"  if ( csIdx != 0xFFFFFFFFu )" << Line::End <<
				"  { const vec4 csMap = " << LightUB(UniformBlock::Component::CloudShadowMatrix) << " * vec4(" << ShaderVariable::PositionWorldSpace << ".xyz, 1.0);" << Line::End <<
				"	if ( all(greaterThanEqual(csMap.xy, vec2(0.0))) && all(lessThanEqual(csMap.xy, vec2(1.0))) )" << Line::End <<
				"	{ const vec3 beer = textureLod(" << Bindless::Textures2D << "[" << GLSL::Functions::NonUniformEXT << "(csIdx)], csMap.xy, 0.0).rgb;" << Line::End <<
				"	  cloudShadow = exp(-min(beer.b, beer.g * max(csMap.z - beer.r, 0.0))); } } }" << Line::End;
		}

		/* ⚠️ THE SUN UNDER A SEA (Nov 2026, engine item underwater-caustics-and-depth-light; owner decisions 2026-11-23
		 * and 2026-11-25) — what the light's own path through the water does to it, on every surface under the sea
		 * level, seen from above through the surface as from under it:
		 *  - it crosses the surface (Schlick's transmission, F0 = 0.02) and refracts (n = 1.33);
		 *  - it is absorbed along its path, per channel: exp(-attenuation × depth / cos(refracted angle)) — the red goes
		 *    first, a deep seabed is dim and blue;
		 *  - the waves focus it — the CAUSTICS. A ray that crosses the surface at x lands at
		 *    x' = x + path × (the refracted direction - k ∇h(x)), k = 1 - 1/n, so the irradiance is
		 *    1 / |det(I - k × path × H)|, H the Hessian of the wave height: Graphics::OceanWaves' curvature cascades,
		 *    read through the bindless table at the point of the level the ray crossed. Each cascade is read at the mip
		 *    whose texel is the softening × the depth × the cascade's weight: the waves shorter than that have crossed
		 *    their focus above the receiver and their light is spread again — that low-pass is what turns the sharp net
		 *    of a shallow water into the soft dapple of a deep one. A sheltered water keeps the sheltered share of each
		 *    cascade (the shelter map), like the surface itself; its waves are that much flatter, so they focus that
		 *    much deeper and their low-pass is that much narrower (the weight above).
		 * The light carries it all (Scenes::SeaLight), as it carries the clouds' shadow;
		 * a light that carries no sea skips it on a uniform branch. The sea's OWN surface is not under itself.
		 * The depth is taken from where the surface really STANDS near the level (owner, 2026-11-25, on screen: a beach
		 * a wave had just left still showed the caustics): the displacement cascades, read at the lattice point one
		 * round of x - D(x) lands on, within the waves' reach of the level; deeper, the level at rest is close enough.
		 * ⚠️ One branch of the refraction map only: past the first fold the true irradiance is a sum over several
		 * surface points; the low-pass above is what keeps the single branch honest. ⚠️ The surface read here is the
		 * cascades' sum, not the drawn mesh's interpolation (Generator::ocSurfaceRiseAt()): a centimetre apart at most
		 * on the finest cell, and the mesh's own fade of a cascade with the distance is not applied.
		 * References: J. Guardado, D. Sánchez-Crespo, "Rendering Water Caustics", GPU Gems, ch. 2, 2004 (the
		 * refracted-ray model); E. Wallace, "WebGL Water", 2011 (the irradiance as an area ratio of the refracted
		 * wavefront). */
		Code{fragmentShader} << "vec3 seaLight = vec3(1.0);" << Line::End;

		if ( enableCloudShadow && !m_surfaceIsVolumeInterface )
		{
			/* What the caustics ask of the temporal passes (the reactive mask, written by the scene generator): the
			 * pattern moves over a still receiver, no motion vector follows it, and a history nobody warns averages it —
			 * temporal anti-aliasing halved its contrast (graphics doc 45). The value is the caustics' WEIGHT at the
			 * fragment (their strength, their fade with the depth), not the gain of this frame: the dark gap a bright line
			 * has just left must give up its history as well. Bounded under 0.5: a GRADED request (the resolve keeps less
			 * of its history), never the mark that throws a history away (owner decision, 2026-11-25). */
			Code{fragmentShader} << "float " << SeaReactiveVariable << " = 0.0;" << Line::End;

			/* The caustics' gain: the ONE statement the water volume's shafts share (SeaCausticsGLSL.hpp). */
			{
				Declaration::Function level{"emSeaCurvatureLevel", GLSL::Float};
				level.addInParameter(GLSL::Float, "blur");
				level.addInParameter(GLSL::Float, "texels");
				level.addInParameter(GLSL::Float, "cascadeSize");
				level.addInstruction(Graphics::SeaCausticsGLSL::CurvatureLevelBody);

				Declaration::Function gain{"emSeaCausticGain", GLSL::Float};
				gain.addInParameter(GLSL::FloatVector3, "curvature");
				gain.addInParameter(GLSL::Float, "path");
				gain.addInstruction(Graphics::SeaCausticsGLSL::CausticGainBody);

				if ( !fragmentShader.declare(level) || !fragmentShader.declare(gain) )
				{
					return false;
				}
			}

			const std::string textures{Bindless::Textures2D};
			const std::string nonUniform{GLSL::Functions::NonUniformEXT};
			const std::string position = std::string{ShaderVariable::PositionWorldSpace} + ".xyz";
			const auto curvatureTexels = std::to_string(Graphics::OceanWaves::Resolution) + ".0";

			Code{fragmentShader} <<
				"{ /* The pixel's footprint on the receiver, taken BEFORE any branch: a derivative inside non-uniform control" << Line::End <<
				"   * flow is undefined (Metal answered a coarser one: the caustics came out blurred on macOS, 2026-11-25). */" << Line::End <<
				"  const vec2 slFootprint = max(abs(dFdx((" << position << ").xz)), abs(dFdy((" << position << ").xz)));" << Line::End <<
				"  const float slPixel = max(slFootprint.x, slFootprint.y);" << Line::End <<
				"  const vec4 slWater = " << LightUB(UniformBlock::Component::SeaWater) << ";" << Line::End <<
				"  const vec4 slSurface = " << LightUB(UniformBlock::Component::SeaSurface) << ";" << Line::End <<
				"  const float slRest = slWater.w - (" << position << ").y;" << Line::End <<
				"  if ( " << LightUB(UniformBlock::Component::SeaTuning) << ".y > 0.5 && slRest > -slSurface.w )" << Line::End <<
				"  { const vec4 slCascades = " << LightUB(UniformBlock::Component::SeaCascades) << ";" << Line::End <<
				"	const vec4 slTextures = " << LightUB(UniformBlock::Component::SeaTextures) << ";" << Line::End <<
				"	const vec4 slShelter = " << LightUB(UniformBlock::Component::SeaShelter) << ";" << Line::End <<
				"	const vec4 slShares = " << LightUB(UniformBlock::Component::SeaShares) << ";" << Line::End <<
				"	const uint slShelterSlot = floatBitsToUint(slTextures.w);" << Line::End <<
				"	const bool slMoving = slShelterSlot != 0xFFFFFFFFu;" << Line::End <<
				"	/* Where the surface really stands over this point, near the level: the displacement cascades, read at the" << Line::End <<
				"	 * lattice point one round of x - D(x) lands on. Past the waves' reach the level at rest is close enough. */" << Line::End <<
				"	float slRise = 0.0;" << Line::End <<
				"	if ( slMoving && slRest < slSurface.w )" << Line::End <<
				"	{ const float slOpenHere = textureLod(" << textures << "[" << nonUniform << "(slShelterSlot)], ((" << position << ").xz - slShelter.xy) * slShelter.zw, 0.0).r;" << Line::End <<
				"	  vec2 slLattice = (" << position << ").xz;" << Line::End <<
				"	  for ( int slRound = 0; slRound < 2; ++slRound )" << Line::End <<
				"	  { vec3 slDisplacement = vec3(0.0);" << Line::End <<
				"		for ( int slCascade = 0; slCascade < 3; ++slCascade )" << Line::End <<
				"		{ const uint slSlot = floatBitsToUint(slSurface[slCascade]);" << Line::End <<
				"		  const float slWeight = mix(slShares[slCascade], 1.0, slOpenHere);" << Line::End <<
				"		  if ( slSlot != 0xFFFFFFFFu && slWeight > 0.0 )" << Line::End <<
				"		  { slDisplacement += slWeight * textureLod(" << textures << "[" << nonUniform << "(slSlot)], slLattice / slCascades[slCascade], 0.0).xyz; } }" << Line::End <<
				"		if ( slRound == 0 ) { slLattice = (" << position << ").xz - slDisplacement.xz; } else { slRise = slDisplacement.y; } }" << Line::End <<
				"	  slRise *= 1.0 - smoothstep(0.5 * slSurface.w, slSurface.w, slRest); }" << Line::End <<
				"	const float slDepth = slRest + slRise;" << Line::End <<
				"	if ( slDepth > 0.0 )" << Line::End <<
				"	{ const vec3 slDown = normalize(" << LightUB(UniformBlock::Component::DirectionWorldSpace) << ".xyz);" << Line::End <<
				"	  const float slCosIncident = clamp(-slDown.y, 0.0, 1.0);" << Line::End <<
				"	  const float slSinRefracted = sqrt(max(1.0 - slCosIncident * slCosIncident, 0.0)) / 1.33;" << Line::End <<
				"	  const float slCosRefracted = sqrt(max(1.0 - slSinRefracted * slSinRefracted, 0.0));" << Line::End <<
				"	  const float slPath = slDepth / slCosRefracted;" << Line::End <<
				"	  seaLight = (1.0 - (0.02 + 0.98 * pow(1.0 - slCosIncident, 5.0))) * exp(-slWater.xyz * slPath);" << Line::End <<
				"	  if ( slCascades.w > 0.0 && slMoving )" << Line::End <<
				"	  { const float slHorizontal = length(slDown.xz);" << Line::End <<
				"		const vec2 slAxis = slHorizontal > 1.0e-5 ? slDown.xz / slHorizontal : vec2(0.0);" << Line::End <<
				"		const vec2 slCrossing = (" << position << ").xz - slAxis * (slSinRefracted / slCosRefracted) * slDepth;" << Line::End <<
				"		const float slOpen = textureLod(" << textures << "[" << nonUniform << "(slShelterSlot)], (slCrossing - slShelter.xy) * slShelter.zw, 0.0).r;" << Line::End <<
				"		vec3 slCurvature = vec3(0.0);" << Line::End <<
				"		for ( int slCascade = 0; slCascade < 3; ++slCascade )" << Line::End <<
				"		{ const uint slSlot = floatBitsToUint(slTextures[slCascade]);" << Line::End <<
				"		  if ( slSlot != 0xFFFFFFFFu )" << Line::End <<
				"		  { const float slWeight = mix(slShares[slCascade], 1.0, slOpen);" << Line::End <<
				"			const float slLevel = emSeaCurvatureLevel(max(slShares.w * slDepth * slWeight, slPixel), " << curvatureTexels << ", slCascades[slCascade]);" << Line::End <<
				"			slCurvature += slWeight * textureLod(" << textures << "[" << nonUniform << "(slSlot)], slCrossing / slCascades[slCascade], slLevel).xyz; } }" << Line::End <<
				"		const float slCaustic = emSeaCausticGain(slCurvature, slPath);" << Line::End <<
				"		const float slDrawn = clamp(slCascades.w, 0.0, 1.0) * exp(-slDepth / max(" << LightUB(UniformBlock::Component::SeaTuning) << ".x, 0.01));" << Line::End <<
				"		seaLight *= mix(1.0, slCaustic, slDrawn);" << Line::End <<
				"		" << SeaReactiveVariable << " = 0.49 * clamp(" << LightUB(UniformBlock::Component::SeaTuning) << ".z, 0.0, 1.0) * slDrawn; } } } }" << Line::End;
		}

		/* ⚠️ THE SHADOW OF THE SMOKE (Dec 2026, owner decision: the sun AND the lamps) — what the smoke of the explosions lets
		 * through between the fragment and the light: a ray through the coarse density of each one it crosses
		 * (Graphics/Effects/Shared/SmokeShadowGLSL.hpp). A view without any smoke skips it on a uniform branch, a light too weak to
		 * be seen too. */
		if ( enableSmokeShadow )
		{
			const std::string position = std::string{ShaderVariable::PositionWorldSpace} + ".xyz";
			const auto smoke = ViewUB(UniformBlock::Component::SmokeShadow, false);

			std::string toLight;

			switch ( lightType )
			{
				case LightType::Directional :
					/* Farther than any explosion. */
					toLight = "-normalize(" + LightUB(UniformBlock::Component::DirectionWorldSpace) + ".xyz) * 1.0e6";
					break;

				case LightType::Point :
				case LightType::Spot :
					toLight = this->lightPositionWorldSpace() + ".xyz - " + position;
					break;

				case LightType::Line :
					/* Its nearest point stands for the whole line, as for its reach. */
					toLight = "transpose(mat3(" + std::string{LightGenerator::variable(LineViewMatrix)} + ")) * (lineClosest - lineFragment)";
					break;
			}

			Code{fragmentShader} <<
				"if ( " << smoke << ".x != 0u && " << LightFactor << " * " << this->lightIntensity() << " * " << ViewUB(UniformBlock::Component::PreExposure, false) << " > " EMEN_SMOKE_SHADOW_LEAST_LIGHT_GLSL " )" << Line::End <<
				"{ const vec3 smokeToLight = " << toLight << ";" << Line::End <<
				"  const float smokeLightDistance = max(length(smokeToLight), 1.0e-4);" << Line::End <<
				"  " << LightFactor << " *= emSmokeShadow(" << smoke << ".xyz, " << position << ", smokeToLight / smokeLightDistance, smokeLightDistance); }" << Line::End;
		}

		/* Compute radiance and final output. */
		if ( lightType == LightType::Line )
		{
			/* ⚠️ THE LINE LIGHT'S INTEGRALS — Linearly Transformed Cosines (Heitz, Dupuy, Hill, Neubelt, SIGGRAPH 2016) over
			 * line segments (Heitz & Hill, SIGGRAPH 2017 course): for a thin Lambertian tube of radius R and radiance Le, the
			 * solid-angle integral of a clamped cosine lobe over the tube is R × the closed-form line integral (verified
			 * against a brute-force cylinder integral to 0.2 %, 2026-09-30). The reflected radiance of the BASE lobe is
			 * therefore Le × (kD × albedo × Idiffuse + Ispecular × (F0 × magnitude + (1 − F0) × Fresnel)) — exact up to the
			 * LTC fit, summed over the polyline's segments. The tables are indexed by the perceptual roughness (√α) and
			 * √(1 − N·V). */
			fragmentShader.addComment("Line light: the LTC integrals over the polyline (base lobe).");

			Code{fragmentShader} <<
				"const float ltcNdotV = clamp(dot(N, V), 0.0, 1.0);" << Line::End <<
				"const vec2 ltcUV = vec2(clamp(" << roughness << ", 0.0, 1.0), sqrt(1.0 - ltcNdotV)) * (63.0 / 64.0) + vec2(0.5 / 64.0);" << Line::End <<
				"const vec4 ltcMatrix = texture(" << LTCTablesSampler << ", vec3(ltcUV, 0.0));" << Line::End <<
				"const vec4 ltcAmplitude = texture(" << LTCTablesSampler << ", vec3(ltcUV, 1.0));" << Line::End <<
				"const mat3 ltcInverse = mat3(vec3(ltcMatrix.x, 0.0, ltcMatrix.y), vec3(0.0, 1.0, 0.0), vec3(ltcMatrix.z, 0.0, ltcMatrix.w));" << Line::End <<
				"const mat3 ltcCofactor = inverse(transpose(ltcInverse));" << Line::End <<
				/* The frame of the fit: N up, the view in its x-z plane (any tangent when V is along N). */
				"vec3 ltcTangent = V - N * dot(V, N);" << Line::End <<
				"ltcTangent = dot(ltcTangent, ltcTangent) > 1.0e-8 ? normalize(ltcTangent) : normalize(cross(N, abs(N.y) < 0.99 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));" << Line::End <<
				"const mat3 ltcFrame = transpose(mat3(ltcTangent, cross(N, ltcTangent), N));" << Line::End <<
				"float lineDiffuse = 0.0;" << Line::End <<
				"float lineSpecular = 0.0;" << Line::End <<
				"for ( int index = 0; index + 1 < linePointCount; ++index )" << Line::End <<
				"{" << Line::End <<
				"	const vec3 p1 = ltcFrame * (linePoints[index] - lineFragment);" << Line::End <<
				"	const vec3 p2 = ltcFrame * (linePoints[index + 1] - lineFragment);" << Line::End <<
				"	lineDiffuse += ltcLineDiffuse(p1, p2);" << Line::End <<
				"	lineSpecular += ltcLineIntegral(ltcInverse, ltcCofactor, p1, p2);" << Line::End <<
				"}" << Line::End <<
				"lineDiffuse *= " << LightUB(UniformBlock::Component::TubeRadius) << ";" << Line::End <<
				"lineSpecular *= " << LightUB(UniformBlock::Component::TubeRadius) << ";" << Line::End <<
				"const vec3 lineSpecularColor = lineSpecular * (F0 * ltcAmplitude.x + (vec3(1.0) - F0) * ltcAmplitude.y);" << Line::End <<
				"const vec3 lineRadiance = " << this->lightColor() << ".rgb * " << this->lightIntensity() << " * " << LightFactor << ";" << Line::End <<
				/* The secondary lobes (clear coat, sheen, subsurface, anisotropy) are punctual formulas `BRDF × radiance ×
				 * N·L` along the representative direction: this radiance makes their diffuse part equal to the integral.
				 * The ratio is capped where the closest point grazes the horizon. */
				"const vec3 radiance = lineRadiance * (3.14159265 * lineDiffuse / max(NdotL, 0.05));" << Line::Blank;
		}
		else
		{
			Code{fragmentShader} <<
				"/* Light radiance. */" << Line::End <<
				"const vec3 radiance = " << this->lightColor() << ".rgb * projectionColor * cloudShadow * seaLight * " << this->lightIntensity() << " * " << LightFactor << ";" << Line::Blank;
		}

		/* Fragment color output. */
		if ( m_fragmentColor.empty() )
		{
			return false;
		}

		if ( m_useOpacity )
		{
			Code{fragmentShader, Location::Top} << "vec4 " << m_fragmentColor << " = vec4(0.0, 0.0, 0.0, " << m_surfaceOpacityAmount << ");";
		}
		else
		{
			Code{fragmentShader, Location::Top} << "vec4 " << m_fragmentColor << " = vec4(0.0, 0.0, 0.0, 1.0);";
		}

		/* Apply diffuse and specular contributions. */
		if ( m_useClearCoat && m_useSubsurface )
		{
			/* Compute clear coat normal (Ncc). */
			if ( !m_surfaceClearCoatNormal.empty() )
			{
				Code{fragmentShader} <<
					"/* Clear coat normal from its own map, resolved in the mesh TANGENT space — the\n"
					"   space it was authored in, the same one the base normal map uses. */" << Line::End <<
					"const vec3 Ncc = normalize(transpose(" << ShaderVariable::ViewTBNMatrix << ") * " << m_surfaceClearCoatNormal << ");" << Line::End;
			}
			else
			{
				Code{fragmentShader} <<
					"/* No separate clear coat normal: use surface normal. */" << Line::End <<
					"const vec3 Ncc = N;" << Line::End;
			}

			Code{fragmentShader} <<
				"/* Clear coat second specular lobe. */" << Line::End <<
				"const float ccRoughness = " << PBRClearCoatFilteredRoughness << ";" << Line::End <<
				"const float ccFactor = " << m_surfaceClearCoatFactor << ";" << Line::End <<
				"const vec3 Fc = emFresnelSchlick(max(dot(H, V), 0.0), vec3(0.04));" << Line::End <<
				"const float Dc = emDistributionGGX(Ncc, H, ccRoughness);" << Line::End <<
				"const float Gc = emGeometrySmith(Ncc, V, L, ccRoughness);" << Line::End <<
				"const vec3 ccSpec = (Dc * Gc * Fc) / (4.0 * max(dot(Ncc, V), 0.0) * max(dot(Ncc, L), 0.0) + 0.0001);" << Line::Blank <<
				"/* SSS wrap diffuse with clear coat energy conservation. */" << Line::End <<
				"const float sssIntensity = " << m_surfaceSubsurfaceIntensity << ";" << Line::End <<
				"const vec3 sssColor = " << m_surfaceSubsurfaceColor << ".rgb;" << Line::End <<
				"const float sssWrap = sssIntensity;" << Line::End <<
				"const float NdotLWrap = max((dot(N, L) + sssWrap) / (1.0 + sssWrap), 0.0);" << Line::End <<
				"const float wrapFactor = smoothstep(0.0, sssWrap, NdotLWrap) * (1.0 - smoothstep(sssWrap, 1.0, NdotLWrap));" << Line::End <<
				"vec3 sssDiffuse = kD * " << albedo << " / 3.14159265 * NdotLWrap;" << Line::End <<
				"sssDiffuse = mix(sssDiffuse, sssDiffuse * sssColor, wrapFactor * sssWrap);" << Line::End <<
				"const vec3 baseLighting = (sssDiffuse + specular) * (vec3(1.0) - ccFactor * Fc);" << Line::End <<
				m_fragmentColor << ".rgb += (baseLighting + ccFactor * ccSpec) * radiance;";
		}
		else if ( m_useSubsurface )
		{
			Code{fragmentShader} <<
				"/* SSS wrap diffuse replaces standard Lambertian. */" << Line::End <<
				"const float sssIntensity = " << m_surfaceSubsurfaceIntensity << ";" << Line::End <<
				"const vec3 sssColor = " << m_surfaceSubsurfaceColor << ".rgb;" << Line::End <<
				"const float sssWrap = sssIntensity;" << Line::End <<
				"const float NdotLWrap = max((dot(N, L) + sssWrap) / (1.0 + sssWrap), 0.0);" << Line::End <<
				"const float wrapFactor = smoothstep(0.0, sssWrap, NdotLWrap) * (1.0 - smoothstep(sssWrap, 1.0, NdotLWrap));" << Line::End <<
				"vec3 sssDiffuse = kD * " << albedo << " / 3.14159265 * NdotLWrap;" << Line::End <<
				"sssDiffuse = mix(sssDiffuse, sssDiffuse * sssColor, wrapFactor * sssWrap);" << Line::End <<
				m_fragmentColor << ".rgb += (sssDiffuse + specular) * radiance;";
		}
		else if ( m_useClearCoat )
		{
			/* Compute clear coat normal (Ncc). */
			if ( !m_surfaceClearCoatNormal.empty() )
			{
				Code{fragmentShader} <<
					"/* Clear coat normal from its own map, resolved in the mesh TANGENT space — the\n"
					"   space it was authored in, the same one the base normal map uses. */" << Line::End <<
					"const vec3 Ncc = normalize(transpose(" << ShaderVariable::ViewTBNMatrix << ") * " << m_surfaceClearCoatNormal << ");" << Line::End;
			}
			else
			{
				Code{fragmentShader} <<
					"/* No separate clear coat normal: use surface normal. */" << Line::End <<
					"const vec3 Ncc = N;" << Line::End;
			}

			Code{fragmentShader} <<
				"/* Clear coat second specular lobe. */" << Line::End <<
				"const float ccRoughness = " << PBRClearCoatFilteredRoughness << ";" << Line::End <<
				"const float ccFactor = " << m_surfaceClearCoatFactor << ";" << Line::End <<
				"const vec3 Fc = emFresnelSchlick(max(dot(H, V), 0.0), vec3(0.04));" << Line::End <<
				"const float Dc = emDistributionGGX(Ncc, H, ccRoughness);" << Line::End <<
				"const float Gc = emGeometrySmith(Ncc, V, L, ccRoughness);" << Line::End <<
				"const vec3 ccSpec = (Dc * Gc * Fc) / (4.0 * max(dot(Ncc, V), 0.0) * max(dot(Ncc, L), 0.0) + 0.0001);" << Line::Blank <<
				"/* Apply PBR lighting with clear coat energy conservation. */" << Line::End <<
				"const vec3 baseLighting = (kD * " << albedo << " / 3.14159265 + specular) * (vec3(1.0) - ccFactor * Fc);" << Line::End <<
				m_fragmentColor << ".rgb += (baseLighting + ccFactor * ccSpec) * radiance * NdotL;";
		}
		else if ( lightType == LightType::Line )
		{
			Code{fragmentShader} <<
				"/* Apply the line light: the LTC integrals (exact base lobe). */" << Line::End <<
				m_fragmentColor << ".rgb += (kD * " << albedo << " * lineDiffuse + lineSpecularColor) * lineRadiance;";
		}
		else
		{
			Code{fragmentShader} <<
				"/* Apply PBR lighting. */" << Line::End <<
				m_fragmentColor << ".rgb += (kD * " << albedo << " / 3.14159265 * " << diffuseCosine << " + specular * NdotL) * radiance;";
		}

		/* THE VOLUME SEEN IN ITS INTERFACE'S MIRROR (declareSurfaceVolumeInterface(): a sea seen from under it). On the
		 * back face the lobes above are null — the shading normal faces the eye, the light stands on the other side —
		 * and the surface's own diffuse lobe is zero by construction (the transmission takes its whole energy). What
		 * the reflecting part of the surface shows from inside is the volume, lit through the surface: its diffuse
		 * reflectance under this light, on the surface's OUTWARD normal, weighted by the interface's reflectance. The
		 * sky's share is the ambient pass's. */
		if ( m_surfaceIsVolumeInterface && lightType != LightType::Line )
		{
			Code{fragmentShader} <<
				"/* The volume in the interface's mirror, from inside it. */" << Line::End <<
				"if ( !gl_FrontFacing )" << Line::End <<
				"{" << Line::End <<
				"\t" "const float interfaceNdotV = max(dot(N, V), 0.0);" << Line::End <<
				this->interfaceFresnelDeclaration("interfaceNdotV") <<
				"\t" << m_fragmentColor << ".rgb += " << m_surfaceVolumeReflectance << " / 3.14159265 * radiance * max(dot(-N, L), 0.0) * interfaceFresnel;" << Line::End <<
				"}" << Line::Blank;
		}

		/* SSS back-lit transmittance (applies after main diffuse/specular regardless of clear coat). */
		if ( m_useSubsurface )
		{
			if ( m_useSubsurfaceThicknessMap )
			{
				Code{fragmentShader} <<
					Line::Blank <<
					"/* SSS back-lit transmittance with thickness map. */" << Line::End <<
					"const float sssRadius = " << m_surfaceSubsurfaceRadius << ";" << Line::End <<
					"const float thickness = " << m_surfaceSubsurfaceThickness << ";" << Line::End <<
					"const float NdotLBack = max(dot(-N, L), 0.0);" << Line::End <<
					"const vec3 sssTransmittance = " << m_surfaceSubsurfaceColor << ".rgb * exp(-thickness / sssRadius) * NdotLBack * " << m_surfaceSubsurfaceIntensity << ";" << Line::End <<
					m_fragmentColor << ".rgb += sssTransmittance * radiance;";
			}
			else
			{
				Code{fragmentShader} <<
					Line::Blank <<
					"/* SSS back-lit transmittance (no thickness map, uniform thin assumption). */" << Line::End <<
					"const float sssRadius = " << m_surfaceSubsurfaceRadius << ";" << Line::End <<
					"const float NdotLBack = max(dot(-N, L), 0.0);" << Line::End <<
					"const vec3 sssTransmittance = " << m_surfaceSubsurfaceColor << ".rgb * exp(-0.5 / sssRadius) * NdotLBack * " << m_surfaceSubsurfaceIntensity << ";" << Line::End <<
					m_fragmentColor << ".rgb += sssTransmittance * radiance;";
			}
		}

		/* Sheen lobe (applies after main lighting for fabric-like materials). */
		if ( m_useSheen )
		{
			Code{fragmentShader} <<
				Line::Blank <<
				"/* Sheen lobe (Charlie NDF + Ashikhmin visibility). */" << Line::End <<
				"const vec3 sheenColor = " << m_surfaceSheenColor << ".rgb;" << Line::End <<
				"const float sheenRoughness = " << m_surfaceSheenRoughness << ";" << Line::End <<
				"const float Dsheen = emDistributionCharlie(N, H, sheenRoughness);" << Line::End <<
				"const float Vsheen = emVisibilityAshikhmin(max(dot(N, V), 0.0), NdotL);" << Line::End <<
				"const vec3 sheenSpec = sheenColor * Dsheen * Vsheen;" << Line::End <<
				"/* Energy conservation: approximate directional albedo of the sheen layer. */" << Line::End <<
				"const float sheenDFG = 0.157 * sheenRoughness + 0.04;" << Line::End <<
				"const float sheenScaling = 1.0 - max(max(sheenColor.r, sheenColor.g), sheenColor.b) * sheenDFG;" << Line::End <<
				m_fragmentColor << ".rgb = " << m_fragmentColor << ".rgb * sheenScaling + sheenSpec * radiance * NdotL;";
		}

		/* ⚠⚠ NO transmission term in a light pass — deliberately, and it is NOT an omission.
		 *
		 * Transmission is what the viewer sees THROUGH the surface. That is a view-dependent
		 * lookup of the scene behind the fragment (grab pass, or the environment cubemap when the
		 * grab pass is unavailable), and the AMBIENT pass owns it: it is the pass that declares
		 * SurfaceTransmissionColor and composes it against the reflection with a Fresnel split.
		 * A punctual light contributes nothing to it — it cannot see what is behind the glass.
		 *
		 * This block used to add 'albedo * beerAbsorption * max(dot(-N, L), 0.0) * transmissionFactor
		 * * radiance' on top of an undiminished diffuse BRDF. Two defects in one term: it was an
		 * ADDITION where the spec asks for a mix, and it used the ALBEDO where the transmitted
		 * colour is the scene behind. With a key light in the 100 000 lux range it swamped the
		 * ambient pass's correct result and turned every transmissive material milky white
		 * (IridescentDishWithOlives.glb, 2026-08-28). The diffuse reduction that replaces it is
		 * applied to kD above.
		 *
		 * If a back-lit look is ever wanted for thin translucent materials — leaves, paper, skin —
		 * that is SUBSURFACE SCATTERING, which has its own term a few lines above and its own
		 * material component. Do not reintroduce it here. */

		/* NOTE: IBL (reflection/refraction from environment cubemap) is handled ONLY in the ambient pass.
		 * This prevents IBL accumulation when multiple lights are present.
		 * Direct light passes only compute Cook-Torrance BRDF for specular highlights from each light source.
		 * The IBLIntensity parameter in the ambient pass controls the cubemap contribution. */

		return true;
	}
}
