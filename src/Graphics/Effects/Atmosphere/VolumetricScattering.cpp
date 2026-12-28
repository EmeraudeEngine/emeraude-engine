/*
 * src/Graphics/Effects/Atmosphere/VolumetricScattering.cpp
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

#include "VolumetricScattering.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <iterator>
#include <string>
#include <utility>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/Air.hpp"
#include "Graphics/Effects/Shared/AirGridGLSL.hpp"
#include "Graphics/Effects/Shared/CSMSamplingGLSL.hpp"
#include "Graphics/Effects/Shared/MarchDitherGLSL.hpp"
#include "Graphics/Effects/Shared/MediaLayerGLSL.hpp"
#include "Graphics/Effects/Shared/ViewReconstructionGLSL.hpp"
#include "Graphics/FrameView.hpp"
#include "Graphics/PerceptualQualityFactor.hpp"
#include "Graphics/Renderer.hpp"
#include "Graphics/RenderTarget/Abstract.hpp"
#include "Graphics/ViewMatricesCascadedUBO.hpp"
#include "Math/Matrix.hpp"
#include "Math/Vector.hpp"
#include "PixelFactory/Color.hpp"
#include "Saphir/ShaderManager.hpp"
#include "Saphir/Types.hpp"
#include "Scenes/AtmosphericMedium.hpp"
#include "Scenes/Component/DirectionalLight.hpp"
#include "Scenes/LightSet.hpp"
#include "StaticVector.hpp"
#include "Tracer.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/LayoutManager.hpp"
#include "Vulkan/UniformBufferObject.hpp"

/* Forward declarations. */
namespace EmEn::Vulkan
{
	class DescriptorSetLayout;
}

static constexpr auto TracerTag{"VolumetricScatteringEffect"};

/* Compile-time size check. */
static_assert(sizeof(EmEn::Graphics::Effects::Atmosphere::VolumetricScattering::ScatteringPushConstants) == 88, "ScatteringPushConstants must be exactly 88 bytes !");

namespace
{
	using namespace EmEn;

	/* ---- GLSL Shader Sources ---- */

	/* Bindings: 0 scene colour, 1 depth, 2 material properties, 3 cascaded shadow map, 4 and 5 the media, 6 and 7 the
	 * sprites, 8 the cascade block, 9 the view reconstruction. 3 and 8 are declared by EMEN_CSM_SAMPLING_GLSL,
	 * which owns the whole sampling convention — never restate it here. ⚠️ It takes literals: they follow these. */
	constexpr uint32_t MediaBinding{4};
	constexpr uint32_t SpriteBinding{MediaBinding + Graphics::MediaLayerGLSL::SamplerCount};
	constexpr uint32_t CascadeBinding{SpriteBinding + Graphics::AirGridGLSL::SamplerCount};
	constexpr uint32_t ViewBinding{CascadeBinding + 1U};
	static_assert(CascadeBinding == 8, "EMEN_CSM_SAMPLING_GLSL below declares the cascade block at the binding 8 !");
	constexpr auto ScatteringHeader = R"GLSL(
#version 450

layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 0) uniform sampler2D sceneTex;
layout(set = 0, binding = 1) uniform sampler2D depthTex;
layout(set = 0, binding = 2) uniform sampler2D materialPropsTex;
)GLSL";

	constexpr auto ScatteringFragmentShader = R"GLSL(
layout(push_constant) uniform PushConstants
{
	/* The camera's forward axis: the cascade selection's view depth. */
	float cameraForwardX, cameraForwardY, cameraForwardZ;
	/* The medium. */
	float mediumDensity;
	float mediumHeightFalloff;
	float mediumBaseHeight;
	float mediumMaxDistance;
	float scatteringAlbedoR, scatteringAlbedoG, scatteringAlbedoB;
	float phaseAnisotropy;
	/* The light. */
	float lightDirX, lightDirY, lightDirZ;
	float lightIlluminanceR, lightIlluminanceG, lightIlluminanceB;
	/* March and shadow lookup. */
	float sampleCount;
	float cascadeCount;
	float shadowBias;
	/* 1 when this frame holds media to lay. */
	float mediaEnabled;
	/* 1 when this frame keeps the light of the sprites apart. */
	float spritesApart;
};
)GLSL" EMEN_CSM_SAMPLING_GLSL(3, 8) EMEN_MARCH_DITHER_GLSL R"GLSL(

const float EmPi = 3.14159265358979323846;
/* The air in front of a medium takes one more step for this many of the march. */
const int FrontStepShare = 4;

/* Henyey-Greenstein phase function, normalised over the sphere (integrates to 1 over 4*pi sr).
 * L. G. Henyey & J. L. Greenstein, "Diffuse radiation in the galaxy", 1941. */
float
henyeyGreenstein (float cosTheta, float anisotropy)
{
	float g = clamp(anisotropy, -0.95, 0.95);
	float g2 = g * g;
	float denominator = 1.0 + g2 - 2.0 * g * cosTheta;

	return (1.0 - g2) / (4.0 * EmPi * pow(max(denominator, 1.0e-4), 1.5));
}

/* What a ray gathers of the air: the light sent toward the eye, and the share let through. */
struct EmAir
{
	vec3 light;
	float transmittance;
};

/* Marches the air between two distances of a ray, on from what it gathered before them. */
EmAir
marchAir (EmAir air, vec3 origin, vec3 direction, float begin, float end, int steps, float dither, vec3 scatteredRadiance)
{
	float stepLength = (end - begin) / float(steps);
	float viewDepthPerMetre = dot(direction, vec3(cameraForwardX, cameraForwardY, cameraForwardZ));
	int cascades = int(cascadeCount);

	for ( int index = 0; index < steps; ++index )
	{
		float distanceAlongRay = begin + (float(index) + dither) * stepLength;
		vec3 samplePosition = origin + direction * distanceAlongRay;

		/* Extinction at this altitude. ⚠️ This is character-for-character the expression of
		 * Scenes::AtmosphericMedium::densityAt(), negation included: heightFalloff is a POSITIVE
		 * decay rate, so density must fall off going UP (+Y). The analytic form stays valid for
		 * either sign, which is exactly what made the same mistake silent in AtmosphericFog until
		 * the Y-up flip turned it into fog that thickened with altitude. */
		float sigmaT = mediumDensity * exp(-mediumHeightFalloff * (samplePosition.y - mediumBaseHeight));

		/* ⚠️ Cascade selection needs a VIEW-space depth and no fragment shader on the main render
		 * target can reach a view matrix (it travels as a VERTEX-stage push constant). It does not
		 * need one: the view depth of a point on the ray is its travelled distance projected onto
		 * the camera forward axis. */
		float viewDepth = distanceAlongRay * viewDepthPerMetre;

		/* THE shadow lookup — the convention lives in CSMSamplingGLSL.hpp and nowhere else. This
		 * is what the closed-form fog is structurally unable to do: it knows sky from not-sky, and
		 * nothing about what occludes the volume. */
		float visibility = emCSMVisibility(samplePosition, viewDepth, cascades, shadowBias);

		/* Energy-conserving analytic integration of the source over the step (Hillaire, Frostbite
		 * 2015): (1 - stepTransmittance) is the fraction extinguished within the step, which is
		 * also what it scatters. Accumulating `source * stepLength` instead overshoots as the
		 * optical depth per step grows, and blows up outright on a dense medium. */
		float stepTransmittance = exp(-sigmaT * stepLength);

		air.light += air.transmittance * scatteredRadiance * visibility * (1.0 - stepTransmittance);
		air.transmittance *= stepTransmittance;
	}

	return air;
}

void main()
{
	vec3 sceneColor = texture(sceneTex, vUV).rgb;
	float depth = texture(depthTex, vUV).r;

	/* The surface's offset from the camera, through the frame's inverse view-projection (ViewReconstructionGLSL): a sky
	 * pixel (the clear depth) reconstructs the far plane in its direction. Until 2026-10-25 the distance came from clip planes
	 * frozen at 0.1 / 1000 (up to 2.1x too far with a wide lens) and the ray from a signed tanHalfFovY. */
	vec3 relative = emRelativePosition(vUV, depth);
	vec3 rayDir = normalize(relative);
	vec3 cameraPosition = emView.cameraPosition.xyz;
	float cameraPosY = cameraPosition.y;

	/* How far to march: to the surface, or to the medium's own reach for a sky pixel.
	 * ⚠️ Unlike the screen-space god rays this replaces, there is NO off-screen gate: a
	 * world-space march scatters wherever the medium and the light both reach, including poses
	 * where the sun is behind the camera. Shafts appearing in such poses are correct, not a
	 * regression. */
	/* ⚠️ The sky is the clear value, exactly: a threshold beside it is a distance, and reads every mountain past it as sky. */
	bool isSky = emNothingDrawn(depth);
	float marchLength;

	if (isSky)
	{
		marchLength = mediumMaxDistance;
	}
	else
	{
		marchLength = min(length(relative), mediumMaxDistance);
	}

	/* ⚠️⚠️ Cap the march by the medium's OPTICAL reach, never by its maxDistance alone. The step
	 * size is marchLength / steps, and for a sky pixel marchLength IS maxDistance — 10 km on the
	 * reference scene. At 32 steps that is 312 m per step against a medium whose transmittance
	 * falls to 1/e in 67 m: the entire visible contribution lands inside the FIRST step, and the
	 * origin dither (a fraction of one step, by design) then scatters that single sample anywhere
	 * over 312 m per pixel. The result is full-amplitude per-pixel speckle — reported from the
	 * screen as "a pattern of black dots everywhere in the fog", and it is undersampling, not noise.
	 * Six extinction lengths leave 0.25 % of the light unaccounted for, which is far below what the
	 * tone mapper can show, and they bring the step back to a sane size (~15 m at the reference
	 * density) without touching the sample count. */
	float referenceDensity = mediumDensity * exp(-mediumHeightFalloff * (cameraPosY - mediumBaseHeight));

	if ( referenceDensity > 1.0e-6 )
	{
		marchLength = min(marchLength, 6.0 / referenceDensity);
	}

	int steps = int(max(sampleCount, 1.0));

	/* ⚠️ The march ORIGIN is dithered by a fraction of ONE step. Uniform steps do not produce
	 * noise, they produce coherent BANDING on any source smaller than a step, and banding is
	 * TAA-hostile — the rule and its measurements live in MarchDitherGLSL.hpp. */
	float ditherOffset = emInterleavedGradientNoise(gl_FragCoord.xy);

	/* Scattering angle: the light propagates along lightDir and leaves toward the camera, which is
	 * -rayDir, so cos(theta) = dot(lightDir, -rayDir). Forward scattering (g > 0) therefore peaks
	 * when looking TOWARD the source, which is the whole visual point of a shaft. */
	vec3 lightDir = vec3(lightDirX, lightDirY, lightDirZ);
	float cosTheta = -dot(lightDir, rayDir);
	float phase = henyeyGreenstein(cosTheta, phaseAnisotropy);

	vec3 scatteringAlbedo = vec3(scatteringAlbedoR, scatteringAlbedoG, scatteringAlbedoB);
	vec3 lightIlluminance = vec3(lightIlluminanceR, lightIlluminanceG, lightIlluminanceB);

	/* The radiance scattered toward the eye per unit of optical depth, before visibility. Units:
	 * lux / sr, so the accumulation below comes out in cd/m2 (nits) with no gain to calibrate. */
	vec3 scatteredRadiance = scatteringAlbedo * phase * lightIlluminance;

	EmAir air = EmAir(vec3(0.0), 1.0);

	/* The media of the pixel cut its march in two at their distance: the air in front of them, then the air behind. ⚠️ Never read inside a march over
	 * the whole ray: with the sky behind, its first step is longer than the way to a near smoke. */
	EmMediaLayer media = EmMediaLayer(vec3(0.0), 1.0, 0.0);

	if ( mediaEnabled > 0.5 )
	{
		media = emMediaLayer(ivec2(gl_FragCoord.xy));
	}

	bool holdsMedia = emHoldsMedia(media);
	float marchStart = 0.0;
	EmAir inFront = air;

	if ( holdsMedia )
	{
		marchStart = min(media.distance, marchLength);
		air = marchAir(air, cameraPosition, rayDir, 0.0, marchStart, max(steps / FrontStepShare, 1), ditherOffset, scatteredRadiance);
		inFront = air;
	}

	air = marchAir(air, cameraPosition, rayDir, marchStart, marchLength, steps, ditherOffset, scatteredRadiance);

	/* Per-pixel medium response, from the material-properties A channel's high nibble — the SAME
	 * lane AtmosphericFog reads, so a surface authored immune to fog is immune to both integrators.
	 * Immunity means transmittance 1 and no in-scatter, not a half measure. */
	vec4 materialProperties = texture(materialPropsTex, vUV);
	uint packedAlpha = uint(materialProperties.a * 255.0);
	float mediumResponse = float(packedAlpha >> 4u) / 15.0;

	air.transmittance = mix(1.0, air.transmittance, mediumResponse);
	air.light *= mediumResponse;

	/* ⚠️ The composite is a MULTIPLY on the chain colour plus an addition, not the pure add the
	 * screen-space god rays used. That is what single scattering IS: the medium both attenuates
	 * what is behind it and adds what it scatters. It is safe here because this effect owns both
	 * operands inside its own pass — it does not emit a combineContribution() snippet into the
	 * shared generated combine. The sprites took theirs when they were drawn (AirGridGLSL.hpp). */
	vec3 color = emLayAir(sceneColor, air.light, vec3(air.transmittance), spritesApart > 0.5);

	if ( holdsMedia )
	{
		color = emLayMedia(media, color, inFront.light, inFront.transmittance);
	}

	/* What a light laid after the temporal resolve crosses of it (IndirectPostProcessEffect::laidMedium()): the air, then the media.
	 * ⚠️ The air in closed form, never the march's: nothing accumulates what is laid after the resolve, and the dither of the march made the light
	 * shafts tremble (3 % of the pixels past 4 / 255 from one frame to the next). */
	float falloff = mediumHeightFalloff * rayDir.y;
	float airThickness = referenceDensity * (abs(falloff * marchLength) > 1.0e-3 ? (1.0 - exp(-falloff * marchLength)) / falloff : marchLength);
	float airCrossed = mix(1.0, exp(-max(airThickness, 0.0)), mediumResponse);

	outColor = vec4(color, -log(max(airCrossed * (holdsMedia ? media.transmittance : 1.0), 1.0e-6)));
}
)GLSL";
}

namespace EmEn::Graphics::Effects::Atmosphere
{
	using namespace Base;
	using namespace Vulkan;
	using namespace Saphir;

	/* ---- Lifecycle ---- */

	bool
	VolumetricScattering::create (uint32_t width, uint32_t height) noexcept
	{
		if ( !m_outputTarget.create(this->renderer(), width, height, VK_FORMAT_R16G16B16A16_SFLOAT, "VS_Output") )
		{
			TraceError{TracerTag} << "Failed to create output target !";

			return false;
		}

		/* ---- Descriptor set layout: 8 samplers (scene, depth, material properties, shadow map, the media, the sprites)
		 * plus 2 uniform buffers (the cascade block, the view reconstruction). Uniform buffers are
		 * laid out AFTER the samplers, which is what the shader declares. ---- */
		auto inputLayout = this->getInputLayout(CascadeBinding, 2);

		if ( inputLayout == nullptr )
		{
			return false;
		}

		/* ---- Pipeline layout ---- */
		{
			auto & layoutManager = this->renderer().layoutManager();

			const StaticVector< VkPushConstantRange, 4 > ranges{
				VkPushConstantRange{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(ScatteringPushConstants)}
			};

			StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > sets;
			sets.emplace_back(inputLayout);
			m_scatteringLayout = layoutManager.getPipelineLayout(sets, ranges);
		}

		if ( m_scatteringLayout == nullptr )
		{
			return false;
		}

		/* ---- Compile shaders ---- */
		const auto vertexModule = this->getFullscreenVertexShader();

		if ( vertexModule == nullptr )
		{
			TraceError{TracerTag} << "Failed to compile vertex shader !";

			return false;
		}

		const auto scatteringFragment = this->renderer().shaderManager().getShaderModuleFromSourceCode(this->renderer().device(), "VS_Scattering_FS", Saphir::ShaderType::FragmentShader, std::string{ScatteringHeader} + MediaLayerGLSL::sourceGLSL(MediaBinding) + AirGridGLSL::sourceGLSL(SpriteBinding) + ViewReconstructionGLSL::sourceGLSL(0, ViewBinding) + ScatteringFragmentShader);

		if ( scatteringFragment == nullptr )
		{
			TraceError{TracerTag} << "Failed to compile scattering fragment shader !";

			return false;
		}

		/* ---- Create pipeline ---- */
		m_scatteringPipeline = this->createFullscreenPipeline(ClassId, "VS_Scattering", vertexModule, scatteringFragment, m_scatteringLayout, m_outputTarget);

		if ( m_scatteringPipeline == nullptr )
		{
			return false;
		}

		/* ---- Per-frame descriptor sets and cascade uniform buffers ---- */
		m_scatteringPerFrame = this->createPerFrameDescriptorSets(inputLayout, ClassId, "VSDescSet");

		if ( m_scatteringPerFrame.empty() )
		{
			return false;
		}

		m_cascadeUBOs = this->createPerFrameUniformBuffers(sizeof(CSMCascadeBlock), ClassId, "VS_Cascade_Frame_UBO");

		return !m_cascadeUBOs.empty();
	}

	void
	VolumetricScattering::destroy () noexcept
	{
		m_cascadeUBOs.clear();
		m_scatteringPerFrame.clear();
		m_scatteringPipeline.reset();
		m_scatteringLayout.reset();
		m_outputTarget.destroy();
	}

	/* ---- Execute ---- */

	bool
	VolumetricScattering::laysMedia (const FrameContext & context) const noexcept
	{
		if ( context.view == nullptr || context.depth == nullptr || context.materialProperties == nullptr || context.medium == nullptr || context.lightSet == nullptr || context.frameView == nullptr )
		{
			return false;
		}

		const auto & light = context.lightSet->publishedMainLight(context.frameView->readStateIndex()).light;

		return light != nullptr && light->usesCSM() && light->shadowMap() != nullptr && light->shadowMap()->isReadyForRendering();
	}

	void
	VolumetricScattering::describeAir (const AirFrame & frame, AirDescription & air) const noexcept
	{
		if ( frame.frameView == nullptr || frame.lightSet == nullptr || frame.medium == nullptr )
		{
			return;
		}

		const auto sun = frame.lightSet->publishedMainLight(frame.frameView->readStateIndex());

		if ( sun.light == nullptr || !sun.light->usesCSM() )
		{
			return;
		}

		auto shadowMap = sun.light->shadowMap();

		if ( shadowMap == nullptr || !shadowMap->isReadyForRendering() )
		{
			return;
		}

		const auto direction = sun.direction.normalized();
		const auto & albedo = frame.medium->scatteringAlbedo();
		/* A switched-off sun scatters nothing: the medium still extinguishes. */
		const auto illuminance = sun.enabled ? sun.intensity * frame.preExposure : 0.0F;

		air.fog = AirDescription::Fog::Shadowed;
		air.shadowMap = std::move(shadowMap);
		air.cascadeCount = std::min(sun.light->cascadeCount(), 4U);
		air.shadowBias = sun.light->shadowBias();
		air.lightDirection = {direction.x(), direction.y(), direction.z()};
		air.scattered = {
			albedo.red() * sun.chromaticity[Base::Math::X] * illuminance,
			albedo.green() * sun.chromaticity[Base::Math::Y] * illuminance,
			albedo.blue() * sun.chromaticity[Base::Math::Z] * illuminance
		};
		air.directionality = frame.medium->phaseAnisotropy();
		air.density = frame.medium->density();
		air.heightFalloff = frame.medium->heightFalloff();
		air.baseHeight = frame.medium->baseHeight();
		air.maxDistance = frame.medium->maxDistance();
	}

	const TextureInterface &
	VolumetricScattering::execute (const CommandBuffer & commandBuffer, const TextureInterface & inputColor, const FrameContext & context) noexcept
	{
		const auto * inputDepth = context.depth;
		const auto * inputMaterialProperties = context.materialProperties;
		const auto * lightSet = context.lightSet;

		/* The view reconstruction is made with the chain (PostProcessor::configure() fails without it). */
		if ( context.view == nullptr )
		{
			return inputColor;
		}

		/* ⚠️ No medium, no scattering. A march through an atmosphere the scene never declared is a
		 * pass-through, not a march with invented parameters: there is exactly ONE place that
		 * describes the medium, and it is the scene. */
		const auto * medium = context.medium;

		if ( medium == nullptr )
		{
			if ( !m_missingMediumReported )
			{
				m_missingMediumReported = true;

				TraceWarning{TracerTag} << "The scene declares no atmospheric medium: the volumetric scattering is a no-op. Set one with Scene::setAtmosphericMedium().";
			}

			return inputColor;
		}

		/* ⚠️ This effect REQUIRES a CSM directional light, and passing through without one is the
		 * honest answer rather than a fallback. Its entire reason to exist over its slot sibling
		 * AtmosphericFog is the shadow lookup inside the volume; an unshadowed march is a more
		 * expensive way to compute what the closed-form fog already gives. */
		/* NOTE: The frame's sun (Scenes::LightSet::publishedMainLight()), never the live light. */
		const auto sun = lightSet != nullptr ? lightSet->publishedMainLight(context.frameView->readStateIndex()) : Scenes::LightSet::PublishedMainLight{};
		const auto & mainLight = sun.light;

		if ( mainLight == nullptr || !mainLight->usesCSM() || mainLight->shadowMap() == nullptr )
		{
			if ( !m_missingCSMLightReported )
			{
				m_missingCSMLightReported = true;

				TraceWarning{TracerTag} << "No cascaded-shadow-map directional light in the scene: the volumetric scattering is a no-op. Declare the sun with the CSM constructor, or use AtmosphericFog for an unshadowed medium.";
			}

			return inputColor;
		}

		const auto & shadowMap = mainLight->shadowMap();

		if ( !shadowMap->isReadyForRendering() )
		{
			return inputColor;
		}

		const auto frameIndex = this->renderer().currentFrameIndex();

		/* The camera's forward axis (the cascade selection), from the frame's view: the matrix that produced the
		 * depth buffer. Forward = negated row 2 (row 2 stores -forward). */
		const auto & frameView = *context.frameView;
		const auto & viewMat = frameView.viewMatrix();
		const auto fX = -viewMat(2, 0);
		const auto fY = -viewMat(2, 1);
		const auto fZ = -viewMat(2, 2);

		const auto lightDir = sun.direction.normalized();

		/* ⚠️⚠️ The source term takes the sun's ILLUMINANCE, in lux — NOT
		 * AtmosphericMedium::resolveLuminance(). That accessor is the contract of an effect that
		 * composites a LUMINANCE directly (AtmosphericFog: `mix(sceneColor, fogColor, fogAmount)`
		 * with fogColor = albedo * resolveLuminance), and with no authored luminance it returns
		 * E/pi. Feeding it to a radiative-transfer integral that already carries its own sigmaS and
		 * phase function is dimensionally wrong and under-reports by exactly pi. Measured before
		 * the fix on light-and-shadow-debug, pinned pose and exposure: mean luminance 188/255 with
		 * the E/pi form.
		 * ⚠️ Consequence to keep in mind rather than paper over: an authored
		 * AtmosphericMedium::setLuminance() has NO meaning for this integrator. It overrides a
		 * composited RESULT, and this pass computes the result instead of assuming it. Honouring it
		 * would mean inventing a convention the medium's contract does not define. */
		/* A switched-off sun scatters nothing — and its cascaded map is not rendered any more (its light suspends it),
		 * so a frozen map is multiplied by zero, never read as the current one (2026-10-05). The medium still
		 * extinguishes. */
		/* PRE-EXPOSURE (step 6, D8): × E_pre, the scale of the scene colour the inscatter is added to. */
		const auto lightIlluminance = sun.enabled ? sun.intensity * context.preExposure : 0.0F;
		const auto & lightColor = sun.chromaticity;

		/* ---- Upload the cascade block. The four matrices are 256 bytes on their own, well past
		 * the 128-byte push-constant floor, so they travel in a per-frame UBO. ---- */
		{
			const auto & cascadedView = static_cast< ViewMatricesCascadedUBO & >(shadowMap->viewMatrices());
			const auto cascadeCount = std::min(mainLight->cascadeCount(), 4U);

			CSMCascadeBlock cascadeBlock;

			for ( uint32_t cascade = 0; cascade < cascadeCount; ++cascade )
			{
				const auto & matrix = cascadedView.cascadeViewProjectionMatrix(frameView.readStateIndex(), cascade);

				std::memcpy(&cascadeBlock.matrices[static_cast< size_t >(cascade) * 16], matrix.data(), 16 * sizeof(float));

				*std::next(cascadeBlock.splitDistances.begin(), static_cast< std::ptrdiff_t >(cascade)) = cascadedView.splitDistance(frameView.readStateIndex(), cascade);
			}

			if ( !updateUniformBufferData(*m_cascadeUBOs[frameIndex], &cascadeBlock, sizeof(cascadeBlock)) )
			{
				return inputColor;
			}
		}

		/* ---- Bind the inputs ---- */
		static_cast< void >(m_scatteringPerFrame[frameIndex]->writeCombinedImageSampler(0, inputColor));

		if ( inputDepth != nullptr )
		{
			static_cast< void >(m_scatteringPerFrame[frameIndex]->writeCombinedImageSampler(1, *inputDepth));
		}

		if ( inputMaterialProperties != nullptr )
		{
			static_cast< void >(m_scatteringPerFrame[frameIndex]->writeCombinedImageSampler(2, *inputMaterialProperties));
		}

		if ( !shadowMap->writeCombinedImageSampler(*m_scatteringPerFrame[frameIndex], 3) )
		{
			return inputColor;
		}

		/* Without media the two bindings still need an image: the shader does not read it. */
		const auto withMedia = m_media.light != nullptr && m_media.transmittance != nullptr;

		static_cast< void >(m_scatteringPerFrame[frameIndex]->writeCombinedImageSampler(MediaBinding, withMedia ? *m_media.light : inputColor));
		static_cast< void >(m_scatteringPerFrame[frameIndex]->writeCombinedImageSampler(MediaBinding + 1U, withMedia ? *m_media.transmittance : inputColor));

		/* So do those of the sprites. */
		const auto withSprites = context.spriteLight != nullptr && context.reactive != nullptr;

		static_cast< void >(m_scatteringPerFrame[frameIndex]->writeCombinedImageSampler(SpriteBinding, withSprites ? *context.spriteLight : inputColor));
		static_cast< void >(m_scatteringPerFrame[frameIndex]->writeCombinedImageSampler(SpriteBinding + 1U, withSprites ? *context.reactive : inputColor));
		static_cast< void >(m_scatteringPerFrame[frameIndex]->writeUniformBufferObject(CascadeBinding, *m_cascadeUBOs[frameIndex]));
		static_cast< void >(m_scatteringPerFrame[frameIndex]->writeUniformBufferObject(ViewBinding, *context.view));

		/* ---- Push constants ---- */
		const ScatteringPushConstants scatteringPC{
			.cameraForwardX = fX,
			.cameraForwardY = fY,
			.cameraForwardZ = fZ,
			.mediumDensity = medium->density(),
			.mediumHeightFalloff = medium->heightFalloff(),
			.mediumBaseHeight = medium->baseHeight(),
			.mediumMaxDistance = medium->maxDistance(),
			.scatteringAlbedoR = medium->scatteringAlbedo().red(),
			.scatteringAlbedoG = medium->scatteringAlbedo().green(),
			.scatteringAlbedoB = medium->scatteringAlbedo().blue(),
			.phaseAnisotropy = medium->phaseAnisotropy(),
			.lightDirX = lightDir.x(),
			.lightDirY = lightDir.y(),
			.lightDirZ = lightDir.z(),
			.lightIlluminanceR = lightColor[Base::Math::X] * lightIlluminance,
			.lightIlluminanceG = lightColor[Base::Math::Y] * lightIlluminance,
			.lightIlluminanceB = lightColor[Base::Math::Z] * lightIlluminance,
			.sampleCount = static_cast< float >(detailCount({.setting = m_parameters.sampleCount, .leastShare = 0.5F}, context.frameView->perceptualQualityFactor())),
			.cascadeCount = static_cast< float >(std::min(mainLight->cascadeCount(), 4U)),
			.shadowBias = mainLight->shadowBias(),
			.mediaEnabled = withMedia ? 1.0F : 0.0F,
			.spritesApart = withSprites ? 1.0F : 0.0F
		};

		IndirectPostProcessEffect::recordFullscreenPass(
			commandBuffer,
			m_outputTarget,
			*m_scatteringPipeline,
			*m_scatteringLayout,
			*m_scatteringPerFrame[frameIndex],
			&scatteringPC,
			sizeof(ScatteringPushConstants)
		);

		this->publishLaidMedium(m_outputTarget, {1.0F, 1.0F, 1.0F});

		return m_outputTarget;
	}
}
